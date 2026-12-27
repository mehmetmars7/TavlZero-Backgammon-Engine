#pragma once
// Reversible prediction for table storage. This is a codec, NEVER a game
// evaluation. A bad prediction costs extra correction bytes, never accuracy.
#include "race/domain.hpp"
#include <cstring>
#include <memory>
#ifdef __AVX512F__
#include <immintrin.h>
#endif

namespace race::sweep {

constexpr int K = 20;
constexpr int lanes = 16;
inline int padded(int n) { return ((n + lanes - 1) / lanes) * lanes; }
using Cell = uint64_t;
constexpr uint32_t unit15 = 32767;

struct Forecast {
    struct Policy {
        static constexpr uint64_t s = 1ull << 42;
        uint64_t mean = 0;
        uint64_t f[K+1]{}, g[K+1]{};
    };
    // Two signed (nonnegative) 15-bit integers per word. Transposed by
    // pip group so the inner loop computes consecutive matrix entries.
    struct Group {
        int stride = 0;
        std::vector<uint32_t> survive;
    };
    std::vector<Group> groups;
    std::vector<std::array<uint32_t,K/2>> mass;
    static constexpr uint64_t u = Policy::s;

    Forecast(const Index& x, const Moves& m): groups(x.maxp+1), mass(x.size()) {
        for (int p = 1; p <= x.maxp; ++p) {
            auto& g = groups[p];
            g.stride = padded(x.width(p));
            g.survive.resize(g.stride * K/2);
        }
        std::vector<Policy> a(x.size());
        std::fill_n(a[0].f, K+1, u);
        std::fill_n(a[0].g, K+1, u);
        for (int i = 1; i < x.size(); ++i) {
            auto& t = a[i];
            auto& row = m.rows[i];
            for (int r = 0; r < 21; ++r) {
                const int w = rolls[r].weight();
                int best = m.kids[row.at[r]];
                uint64_t f[K]{};
                for (uint32_t k = row.at[r]; k < row.at[r+1]; ++k) {
                    const int j = m.kids[k];
                    if (a[j].mean < a[best].mean) best = j;
                    for (int b = 0; b < K; ++b) f[b] = std::max(f[b], a[j].f[b]);
                }
                t.mean += w * a[best].mean;
                for (int b = 1; b <= K; ++b) {
                    t.f[b] += w * f[b-1];
                    t.g[b] += w * a[best].g[b-1];
                }
            }
            t.mean = u + (t.mean + 18) / 36;
            const int p = x.v[i].pip;
            auto& g = groups[p];
            uint32_t last = 0;
            for (int b = 1; b <= K; ++b) {
                t.f[b] = (t.f[b] + 35) / 36;
                t.g[b] /= 36;
                uint32_t c = (unit15 * (t.f[b] + t.g[b]) + u) / (2 * u);
                int h = (b - 1) / 2;
                int shift = (b - 1) % 2 * 16;
                g.survive[h * g.stride + i - x.first[p]] |= (unit15 - c) << shift;
                mass[i][h] |= (c - last) << shift;
                last = c;
            }
        }
    }
    static inline uint32_t dot(uint32_t a, uint32_t b) {
        return (a & 65535u) * (b & 65535u) + (a >> 16) * (b >> 16);
    }
    // Return the predicted loss on a grid of 2^30. Any values above
    // deadline K go to K+1. The decoder uses identical integer operations.
    void losses(int p, int j, uint32_t* result) const {
        const Group& g = groups[p];
        const int n = g.stride;
        int first = 0, last = K/2;
        while (first < last && !mass[j][first]) ++first;
        while (first < last && !mass[j][last-1]) --last;
#ifdef __AVX512F__
        for (int c = 0; c < n; c += 16) {
            __m512i sum = _mm512_setzero_si512();
            for (int k = first; k < last; ++k) {
                __m512i a = _mm512_loadu_si512(g.survive.data() + k*n + c);
                __m512i b = _mm512_set1_epi32(mass[j][k]);
#ifdef __AVX512VNNI__
                sum = _mm512_dpwssd_epi32(sum, a, b);
#elif defined(__AVX512BW__)
                sum = _mm512_add_epi32(sum, _mm512_madd_epi16(a, b));
#else
                __m512i lo = _mm512_set1_epi32(65535);
                sum = _mm512_add_epi32(sum, _mm512_mullo_epi32(_mm512_and_si512(a,lo), _mm512_and_si512(b,lo)));
                sum = _mm512_add_epi32(sum, _mm512_mullo_epi32(_mm512_srli_epi32(a,16), _mm512_srli_epi32(b,16)));
#endif
            }
            _mm512_storeu_si512(result+c, sum);
        }
#else
        std::fill_n(result, n, 0u);
        for (int k = first; k < last; ++k) {
            const uint32_t b = mass[j][k];
            for (int c = 0; c < n; ++c)
                result[c] += dot(g.survive[k*n+c], b);
        }
#endif
    }
};

struct Patch {
    uint16_t column;
    int16_t turns;
};
static_assert(sizeof(Patch) == 4);

struct Codec {
    int bits;
    const Forecast* fc;
    Cell scale;
    Codec(int b, const Forecast* f): bits(b), fc(f), scale(Cell{1} << b) {
        if (b < 8 || b > 46 || (b >= 32 && !fc))
            throw std::invalid_argument("residue format supports 8..46 bits");
    }
    inline Cell base(uint32_t loss) const {
        // Add half a wrap, so the signed correction is a subtraction
        // of unsigned integers, defined modulo 2^64 even near zero.
        return scale - (Cell(loss) << (bits - 30)) - (Cell{1} << 31);
    }
    // Store each cell minus the start of its predicted window modulo 2^32.
    // If it is outside the window, record the signed number of extra wraps.
    void encode(int p, int j, int n, const Cell* src, uint32_t* dst,
                std::vector<Patch>& patches, uint32_t* scratch) const {
        if (bits < 32) {
            for (int i = 0; i < n; ++i) dst[i] = uint32_t(src[i]);
            return;
        }
        fc->losses(p, j, scratch);
        for (int i = 0; i < n; ++i) {
            const Cell delta = src[i] - base(scratch[i]);
            dst[i] = uint32_t(delta);
            if (delta >> 32) {
                const uint32_t high = uint32_t(delta >> 32);
                int64_t s = high & 0x80000000u ? int64_t(high) - (1ll << 32) : high;
                if (s < INT16_MIN || s > INT16_MAX)
                    throw std::overflow_error("residue too large");
                patches.push_back({uint16_t(i), int16_t(s)});
            }
        }
    }
    void decode(int p, int j, int n, const uint32_t* src, Cell* dst,
                const Patch* patch, int n_patch, uint32_t* scratch) const {
        if (bits < 32) {
            for (int i = 0; i < n; ++i) dst[i] = src[i];
            return;
        }
        fc->losses(p, j, scratch);
        for (int i = 0; i < n; ++i) dst[i] = src[i] + base(scratch[i]);
        for (int k = 0; k < n_patch; ++k) {
            auto a = patch[k];
            dst[a.column] += Cell(a.turns) << 32;
        }
    }
};

} // namespace race::sweep
