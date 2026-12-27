#pragma once

#include "forecast.hpp"
#include <openssl/sha.h>
#include <filesystem>
#include <memory>
#include <string>
#include <stdexcept>
#include <cerrno>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <omp.h>

namespace race::sweep {
namespace fs = std::filesystem;
using Hash = std::array<unsigned char,SHA256_DIGEST_LENGTH>;

inline Hash digest(const void* data, size_t n) {
    Hash h{};
    if (!SHA256(static_cast<const unsigned char*>(data), n, h.data()))
        throw std::runtime_error("SHA256 failure");
    return h;
}
inline std::string hex(const Hash& hash) {
    std::string out;
    const char* alphabet = "0123456789abcdef";
    for (auto b : hash) {
        out.push_back(alphabet[b >> 4]);
        out.push_back(alphabet[b & 15]);
    }
    return out;
}
inline size_t mib(size_t n) { return n * 1024 * 1024; }

// One unfragmented allocation per live block, returned as soon as it expires.
template<class T> struct Mapping {
    T* ptr = nullptr;
    size_t length = 0;
    Mapping() = default;
    Mapping(const Mapping&) = delete;
    Mapping& operator=(const Mapping&) = delete;
    ~Mapping() { release(); }
    void release() {
        if (ptr) munmap(ptr, length * sizeof(T));
        ptr = nullptr;
        length = 0;
    }
    void grow(size_t n) {
        if (length >= n) return;
        release();
        void* data = mmap(nullptr, n*sizeof(T), PROT_READ | PROT_WRITE,
                          MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (data == MAP_FAILED) throw std::bad_alloc();
        ptr = static_cast<T*>(data);
        length = n;
#ifdef MADV_HUGEPAGE
        if (length*sizeof(T) >= mib(2)) madvise(data, length*sizeof(T), MADV_HUGEPAGE);
#endif
    }
};

struct IO {
    size_t ram = 0, disk = 0;
    size_t ram_peak = 0, disk_peak = 0;
    uint64_t bytes_in = 0, bytes_out = 0, packed = 0, corrections = 0, decoded = 0;
    uint64_t values = 0;
    size_t ram_limit, disk_limit;
    fs::path dir;
    bool check = false;
    IO(size_t memory_mib, size_t disk_mib, fs::path scratch, bool strict):
        ram_limit(mib(memory_mib)), disk_limit(mib(disk_mib)),
        dir(std::move(scratch)), check(strict) {
        if (!dir.empty() && !fs::create_directory(dir))
            throw std::invalid_argument("scratch directory must be new");
    }
    void record() {
        ram_peak = std::max(ram_peak, ram);
        disk_peak = std::max(disk_peak, disk);
    }
};

struct File {
    int id;
    explicit File(const fs::path& path, bool create) {
        id = open(path.c_str(), create ? O_WRONLY | O_CREAT | O_EXCL : O_RDONLY, 0600);
        if (id < 0) throw std::runtime_error(path.string() + ": " + strerror(errno));
    }
    File(const File&) = delete;
    void transfer(void* v, size_t n, size_t offset, bool writing) {
        auto* p = static_cast<char*>(v);
        while (n) {
            auto bytes = writing ? pwrite(id, p, n, offset) : pread(id, p, n, offset);
            if (bytes < 0 && errno == EINTR) continue;
            if (bytes <= 0) throw std::runtime_error("short scratch transfer");
            n -= bytes;
            p += bytes;
            offset += bytes;
        }
    }
    void finish() {
        const int fd = std::exchange(id,-1);
        if (close(fd)) throw std::runtime_error("scratch close failed");
    }
    ~File() { if (id >= 0) close(id); }
};

// Each segment stores consecutive rows in a permutation sorted by future
// uses. Unneeded segments are skipped entirely on later sweeps.
struct Segment {
    uint32_t start, length, uses;
    int begin, end;
    Hash hash;
};
struct Part {
    std::vector<Segment> seg;
    Mapping<uint32_t> memory;
    fs::path file;
    size_t bytes = 0;
    uint32_t uses = 0;
    int expiry = 0;
    bool live = false;

    void spill(IO& a) {
        if (!memory.ptr || !live) return;
        if (a.dir.empty() || a.disk + bytes > a.disk_limit)
            throw std::runtime_error("increase memory or available scratch budget");
        File out(file, true);
        out.transfer(memory.ptr, bytes, 0, true);
        out.finish();
        memory.release();
        a.ram -= bytes;
        a.disk += bytes;
        a.bytes_out += bytes;
        a.record();
    }
    void retire(IO& a) {
        if (!live) return;
        if (memory.ptr) {
            a.ram -= bytes;
            memory.release();
        } else {
            if (!fs::remove(file)) throw std::runtime_error("missing scratch file");
            a.disk -= bytes;
        }
        std::vector<Segment>().swap(seg);
        live = false;
    }

    void pack(IO& a, const Index& x, const Moves& m, const Codec& codec,
              const std::vector<int>& order, int p, int q, const Cell* values) {
        const int nx = x.width(p), ny = x.width(q), base = x.first[q];
        if (nx > 65535 || uint64_t(nx)*ny*2 > UINT32_MAX)
            throw std::length_error("enlarge sweep column/offset format");
        const size_t n = size_t(nx) * ny;
        std::vector<uint32_t> raw(n);
        std::vector<std::vector<Patch>> extra(ny);
        uint64_t exceptions = 0;
        int failed = 0;
        #pragma omp parallel if(n >= 32768) reduction(+:exceptions) reduction(|:failed)
        {
            std::vector<uint32_t> tmp(padded(nx));
            std::vector<Cell> back(a.check ? nx : 0);
            #pragma omp for schedule(static)
            for (int k = 0; k < ny; ++k) {
                const int j = order[k];
                const auto* src = values + size_t(j-base)*nx;
                auto* dst = raw.data() + size_t(k)*nx;
                auto& e = extra[k];
                codec.encode(p, j, nx, src, dst, e, tmp.data());
                exceptions += e.size();
                if (a.check) {
                    codec.decode(p, j, nx, dst, back.data(), e.data(), int(e.size()), tmp.data());
                    if (!std::equal(back.begin(), back.end(), src)) failed = 1;
                }
            }
        }
        if (failed) throw std::logic_error("residue roundtrip failed");
        a.corrections += exceptions;
        bytes = 4 * (n + exceptions + ny);
        a.packed += bytes;
        if (bytes > size_t(UINT32_MAX)*4) throw std::length_error("block offset overflow");
        memory.grow(bytes/4);
        size_t offset = 0;
        for (int k = 0; k < ny;) {
            const int first = k;
            const size_t begin = offset;
            uint32_t mask = 0;
            // Bound damage from combining uncommon lags with common rows.
            const int cap = std::max(32, std::min(256, 262144/nx));
            for (; k < ny && k < first + cap; ++k) {
                auto extra_bits = m.uses[order[k]] & ~mask;
                if (k >= first + 8 && extra_bits) break;
                mask |= m.uses[order[k]];
                memory.ptr[offset++] = extra[k].size();
                std::memcpy(memory.ptr + offset, raw.data() + size_t(k)*nx, nx*4);
                offset += nx;
                for (auto z : extra[k])
                    memory.ptr[offset++] = uint32_t(z.column) | (uint32_t(uint16_t(z.turns)) << 16);
            }
            uses |= mask;
            seg.push_back({uint32_t(begin), uint32_t(offset-begin), mask, first, k, {}});
        }
        if (offset*4 != bytes) throw std::logic_error("segment size mismatch");
        #pragma omp parallel for if(n >= 32768)
        for (size_t k = 0; k < seg.size(); ++k) {
            auto& s = seg[k];
            s.hash = digest(memory.ptr + s.start, 4*size_t(s.length));
        }
        file = a.dir / (std::to_string(p) + "-" + std::to_string(q) + ".blk");
        expiry = p + q + (uses ? 31 - __builtin_clz(uses) : 0);
        live = true;
        a.ram += bytes;
        a.record();
    }

    void unpack(IO& a, const Index& x, const Moves& m, const Codec& codec,
                const std::vector<int>& order, int p, int d, std::vector<Cell*>& addr,
                Mapping<uint32_t>& scratch) {
        const uint32_t bit = uint32_t{1} << d;
        if (!(uses & bit)) return;
        if (!live) throw std::logic_error("expired dependency");
        const int nx = x.width(p);
        auto* data = memory.ptr;
        if (!data) {
            scratch.grow(bytes/4);
            data = scratch.ptr;
            File in(file, false);
            for (auto& s : seg) if (s.uses & bit) {
                in.transfer(data+s.start, 4*size_t(s.length), 4*size_t(s.start), false);
                a.bytes_in += 4*size_t(s.length);
            }
            in.finish();
        }

        // Only touch the rows which have this exact remaining pip lag.
        int corrupt = 0;
        uint64_t decoded = 0;
        #pragma omp parallel if(bytes >= 131072) reduction(|:corrupt) reduction(+:decoded)
        {
            std::vector<uint32_t> tmp(padded(nx));
            #pragma omp for schedule(dynamic,1)
            for (size_t k = 0; k < seg.size(); ++k) {
                auto& s = seg[k];
                if (!(s.uses & bit)) continue;
                if ((!memory.ptr || a.check) &&
                    digest(data+s.start, 4*size_t(s.length)) != s.hash) {
                    corrupt = 1;
                    continue;
                }
                const auto* ptr = data + s.start;
                for (int r = s.begin; r < s.end; ++r) {
                    int j = order[r];
                    const int patches = *ptr++;
                    if (m.uses[j] & bit) {
                        auto* out = addr[j];
                        codec.decode(p, j, nx, ptr, out, nullptr, 0, tmp.data());
                        for (int t = 0; t < patches; ++t) {
                            uint32_t w = ptr[nx+t];
                            Cell high = w >> 16;
                            if (high & 32768) high -= 65536;
                            out[w & 65535u] += high << 32;
                        }
                        std::fill(out+nx, out+padded(nx), Cell{});
                        decoded += nx;
                    }
                    ptr += nx + patches;
                }
                if (ptr != data+s.start+s.length) corrupt = 1;
            }
        }
        if (corrupt) throw std::runtime_error("scratch integrity error in " + file.string());
        a.decoded += decoded;
    }
};
} // namespace race::sweep
