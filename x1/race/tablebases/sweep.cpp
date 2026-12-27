// Table construction for closed domains of separated races. All integer
// updates. No need to materialize the Cartesian product in RAM or on disk.
#include "archive.hpp"
#include "kernel.hpp"
#ifdef RACE_GPU
#include "gpu/graph.hpp"
#endif
#include <cmath>
#include <deque>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <sstream>
#include <sys/resource.h>

using namespace race;
using namespace race::sweep;

struct Options {
    Family family;
    int bits = 39, ram = 1024, disk = 0, last = 0;
    bool check = false;
#ifdef RACE_GPU
    int threshold=8192;
#endif
    std::string scratch, table, scores, ledger, slice_rows, slices;
    std::vector<std::string> watch;
    Options(int argc, char** argv) {
        for (int i = 1; i < argc; ++i) {
            std::string flag = argv[i];
            auto arg = [&]() -> std::string {
                if (++i >= argc) throw std::invalid_argument("missing argument to " + flag);
                return argv[i];
            };
            if (flag == "--men") family.n = integer(arg());
            else if (flag == "--distance") family.distance = integer(arg());
            else if (flag == "--outside") family.max_out = integer(arg());
            else if (flag == "--all-counts") family.initial = false;
            else if (flag == "--bits") bits = integer(arg());
            else if (flag == "--memory-mib") ram = integer(arg());
            else if (flag == "--disk-mib") disk = integer(arg());
            else if (flag == "--scratch") scratch = arg();
            else if (flag == "--table") table = arg();
            else if (flag == "--scores") scores = arg();
            else if (flag == "--ledger") ledger = arg();
            else if (flag == "--slice-rows") slice_rows = arg();
            else if (flag == "--slices") slices = arg();
            else if (flag == "--watch") watch.push_back(arg());
            else if (flag == "--stop-after") last = integer(arg());
            else if (flag == "--check") check = true;
#ifdef RACE_GPU
            else if (flag == "--device-min") {
                threshold=integer(arg());
                if (threshold<0) throw std::invalid_argument("negative device threshold");
            }
#endif
            else throw std::invalid_argument("unknown option " + flag);
        }
        family.validate();
        if (family.distance > 12 || family.size() > 1500000 || ram < 0 || disk < 0 ||
            bits < 8 || bits > 46 || last < 0 || (disk && scratch.empty()))
            throw std::invalid_argument("unsupported family, precision, or memory limit");
        if (slice_rows.empty() != slices.empty()) throw std::invalid_argument("supply --slices with --slice-rows");
        if ((watch.empty() != scores.empty()) || (last && !table.empty()))
            throw std::invalid_argument("supply --watch with --scores, and use --table only on a full run");
        uint16_t endian = 1;
        if (*reinterpret_cast<const unsigned char*>(&endian) != 1)
            throw std::runtime_error("files require little-endian hardware");
    }
};

struct Record {
    std::ofstream out;
    std::string name;
    Record() = default;
    explicit Record(std::string path): name(std::move(path)) {
        if (name.empty()) return;
        if (fs::exists(name) || fs::exists(name + ".part"))
            throw std::invalid_argument("choose a new output path " + name);
        out.exceptions(std::ios_base::badbit | std::ios_base::failbit);
        out.open(name + ".part", std::ios::binary);
    }
    void finish() {
        if (name.empty()) return;
        out.close();
        fs::rename(name + ".part", name);
    }
};

struct Watch {
    using Pair = std::pair<int, int>;
    const Index& x;
    Record scores;
    std::vector<std::vector<Pair>> tags;
    uint64_t count = 0, written = 0;
    int width;
    Watch(const Options& o, const Index& index): x(index), scores(o.scores),
        tags((x.maxp+1)*(x.maxp+1)), width(x.maxp+1) {
        for (auto& path : o.watch) {
            std::ifstream f(path);
            if (!f) throw std::runtime_error("cannot open " + path);
            std::string line;
            while (std::getline(f, line)) {
                if (line.empty() || line[0] == '#' || line.rfind("id\t",0)==0) continue;
                std::istringstream row(line);
                std::string id, a, b;
                int d, e;
                if (!(row >> id >> a >> b >> d >> e)) throw std::invalid_argument("watch expects id x y d1 d2");
                Board u = parse(a), v = parse(b);
                validate(u,v);
                const int i = x.id.at(u), j = x.id.at(v);
                tag(i,j);
                Roll r{d,e};
                r.validate();
                for (Board w : leaves(u, r)) if (w) tag(j,x.id.at(w));
            }
            if (f.bad()) throw std::runtime_error("read error " + path);
        }
        for (auto& t : tags) {
            std::sort(t.begin(), t.end());
            t.erase(std::unique(t.begin(),t.end()),t.end());
            count += t.size();
        }
        if (!o.scores.empty())
            scores.out << "RQS1 " << o.bits << ' ' << count << '\n';
    }
    void tag(int i, int j) { tags[x.v[i].pip*width + x.v[j].pip].emplace_back(j,i); }
    void capture(int p, int q, const Cell* data) {
        auto& t = tags[p*width+q];
        for (auto [j,i] : t) {
            Cell v = data[size_t(j-x.first[q])*x.width(p) + i-x.first[p]];
            scores.out << uint64_t(x.v[i].key) << ' ' << uint64_t(x.v[j].key) << ' ' << v << '\n';
        }
        written += t.size();
        std::vector<Pair>().swap(t);
    }
};

// Optional dense projection V(i,j) on selected second layouts j.
// Used for universal-move experiments over every compatible table opponent.
struct Slices {
    Record file;
    const Index& x;
    size_t start = 0, written = 0, expected = 0;
    std::vector<std::vector<std::pair<int,int>>> rows;
    Slices(const Options& o, const Index& index): file(o.slices), x(index), rows(x.maxp+1) {
        if (o.slices.empty()) return;
        std::ifstream f(o.slice_rows);
        std::string word;
        std::vector<int> ids;
        while (f >> word) {
            int j = x.id.at(parse(word));
            if (!j) throw std::invalid_argument("slices require live layouts");
            ids.push_back(j);
        }
        if (!f.eof() || ids.empty()) throw std::invalid_argument("unreadable slice list");
        std::sort(ids.begin(),ids.end());
        ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
        file.out << "RPS1 " << o.bits << ' ' << x.size()-1 << ' ' << ids.size() << '\n';
        auto key = [&](int i) {
            uint64_t k = x.v[i].key;
            file.out.write(reinterpret_cast<const char*>(&k), 8);
        };
        for (int i = 1; i < x.size(); ++i) key(i);
        for (int i = 0; i < int(ids.size()); ++i) {
            const int j = ids[i];
            rows[x.v[j].pip].emplace_back(j,i);
            key(j);
        }
        start = file.out.tellp();
        expected = ids.size() * (x.size()-1);
    }
    void capture(int p, int q, const Cell* data) {
        for (auto [j,i] : rows[q]) {
            const auto* values = data+size_t(j-x.first[q])*x.width(p);
            file.out.seekp(start + (size_t(i)*(x.size()-1)+x.first[p]-1)*8);
            file.out.write(reinterpret_cast<const char*>(values),8*x.width(p));
            written += x.width(p);
        }
    }
    void finish() {
        if (written != expected) throw std::logic_error("missing projection");
        file.finish();
    }
};

struct Sweep {
    const Options& o;
    Index x;
    Moves m;
    std::unique_ptr<Forecast> forecast;
    Codec codec;
    IO io;
    Watch watch;
    Slices slices;
    Record table, ledger;
    std::vector<std::vector<int>> order;
    std::vector<std::vector<Part*>> retire;
    std::deque<Part*> fifo;
    std::unique_ptr<Part[]> blocks;
    std::vector<Cell*> addr;
    Mapping<Cell> decoded;
    Mapping<uint32_t> scratch;
    std::vector<Cell> output;
    std::vector<Hash> hashes;
    double load_time = 0, kernel_time = 0, save_time = 0;
    size_t max_decoded = 0;
    uint64_t total_reads = 0;
    int dim;
#ifdef RACE_GPU
    gpu::Graph device;
#endif
    double start = omp_get_wtime();

    explicit Sweep(const Options& opt): o(opt), x(o.family), m(x),
        forecast(o.bits >= 32 ? std::make_unique<Forecast>(x,m) : nullptr),
        codec(o.bits, forecast.get()), io(o.ram, o.disk, o.scratch, o.check),
        watch(o,x), slices(o,x), table(o.table), ledger(o.ledger), order(x.maxp+1),
        retire(2*x.maxp+25), blocks(new Part[(x.maxp+1)*(x.maxp+1)]),
        addr(x.size()), dim(x.maxp+1) {
        for (int p = 1; p <= x.maxp; ++p) {
            auto& t = order[p];
            t.resize(x.width(p));
            std::iota(t.begin(),t.end(),x.first[p]);
            std::stable_sort(t.begin(),t.end(),[&](int a,int b) { return m.uses[a] > m.uses[b]; });
        }
#ifdef RACE_GPU
        device.init(x,m,order);
#endif
        if (!o.table.empty()) {
            const auto& f = o.family;
            table.out << "RDP1 " << f.n << ' ' << f.distance << ' ' << f.max_out << ' '
                      << f.initial << ' ' << o.bits << ' ' << x.size()-1 << '\n';
        }
        if (!o.ledger.empty()) ledger.out << "p\tq\trows\tcolumns\tsha256_u64_le\n";
    }
    Part& block(int p, int q) { return blocks[p*dim + q]; }

    size_t load(int p, int q) {
        const int stride = padded(x.width(q));
        const int end = std::min(24,p-1);
        int rows = 1;
        for (int d = 1; d <= end; ++d) {
            for (int i : order[p-d]) rows += (m.uses[i] >> d) & 1u;
        }
        const size_t n = size_t(rows)*stride;
        max_decoded = std::max(max_decoded,n);
        if (decoded.length < n) decoded.grow(n + n/16);
        auto* ptr = decoded.ptr;
        addr[0] = ptr;
        std::fill_n(ptr, stride, Cell{});
        ptr += stride;
        // Stale pointers may not survive a resize or cross a band boundary.
        std::fill(addr.begin()+x.first[std::max(1,p-24)], addr.begin()+x.first[p], nullptr);
        for (int d = 1; d <= end; ++d) {
            for (int i : order[p-d]) if (m.uses[i] & (1u << d)) {
                addr[i] = ptr;
                ptr += stride;
            }
            block(q,p-d).unpack(io,x,m,codec,order[p-d],q,d,addr,scratch);
        }
        if (ptr != decoded.ptr+n) throw std::logic_error("incomplete slab");
        return n;
    }

    void save(int p, int q) {
        watch.capture(p,q,output.data());
        slices.capture(p,q,output.data());
        if (!o.table.empty()) {
            if (o.bits < 32) {
                std::vector<uint32_t> low(output.begin(),output.end());
                table.out.write(reinterpret_cast<const char*>(low.data()),low.size()*4);
            } else table.out.write(reinterpret_cast<const char*>(output.data()),output.size()*8);
        }
        if (!o.ledger.empty()) {
            auto h = digest(output.data(),output.size()*8);
            ledger.out << p << '\t' << q << '\t' << x.width(q) << '\t' << x.width(p)
                       << '\t' << hex(h) << '\n';
            hashes.push_back(h);
        }
        auto& b = block(p,q);
        b.pack(io,x,m,codec,order[q],p,q,output.data());
        retire[b.expiry].push_back(&b);
        fifo.push_back(&b);
        while (io.ram > io.ram_limit) {
            if (fifo.empty()) throw std::logic_error("bad archive size");
            fifo.front()->spill(io);
            fifo.pop_front();
        }
    }

    void compute(int p, int q) {
        const int nx = x.width(p), ny = x.width(q);
        if (!nx || !ny) return;
        const double before = omp_get_wtime();
        [[maybe_unused]] const size_t words=load(p,q);
        output.resize(size_t(nx)*ny);
        const double loaded = omp_get_wtime();
#ifdef RACE_GPU
        if (output.size()>=size_t(o.threshold)) {
            device.run(p,x.first[p],nx,ny,padded(ny),codec.scale,decoded.ptr,words,output.data());
            if (o.check) {
                std::vector<Cell> check(output.size());
                kernel(m,addr,x.first[p],nx,ny,codec.scale,check.data());
                if (check!=output) throw std::logic_error("CPU/device mismatch");
            }
        } else
#endif
            kernel(m,addr,x.first[p],nx,ny,codec.scale,output.data());
        const double done = omp_get_wtime();
        if (o.check && *std::max_element(output.begin(), output.end()) > codec.scale)
            throw std::logic_error("value out of range");
        save(p,q);
        io.values += output.size();
        total_reads += uint64_t(ny) * (m.rows[x.first[p+1]-1].at[21] - m.rows[x.first[p]].at[0]);
        load_time += loaded-before;
        kernel_time += done-loaded;
        save_time += omp_get_wtime()-done;
    }

    void report(int t) const {
        rusage ru{};
        getrusage(RUSAGE_SELF,&ru);
        std::cout << std::fixed << std::setprecision(3)
                  << "diagonal " << t << " cells " << io.values
                  << " reads " << total_reads << " wall " << omp_get_wtime()-start
                  << " load " << load_time << " update " << kernel_time << " save " << save_time
                  << " rss_mib " << ru.ru_maxrss/1024 << " ram_mib " << io.ram/mib(1)
                  << " disk_mib " << io.disk/mib(1) << " in_mib " << io.bytes_in/mib(1)
                  << " out_mib " << io.bytes_out/mib(1) << " patches_pct "
                  << 100.*io.corrections/std::max(uint64_t(1),io.values)
                  << " tagged " << watch.written << std::endl;
    }

    void run() {
        std::cout << "layouts " << x.size()-1 << " edges " << m.kids.size()
                  << " bits " << o.bits << " threads " << omp_get_max_threads()
                  << " requested " << watch.count << std::endl;
        const int cap = o.last ? std::min(o.last, 2*x.maxp) : 2*x.maxp;
        for (int t = 2; t <= cap; ++t) {
            for (int p = std::max(1,t-x.maxp); p <= std::min(t-1,x.maxp); ++p)
                compute(p,t-p);
            for (auto* b : retire[t]) b->retire(io);
            if (!o.ledger.empty()) ledger.out.flush();
            if (!o.scores.empty()) watch.scores.out.flush();
            if (t % 2 == 0 || t == cap) report(t);
        }
        for (int t = cap+1; t < int(retire.size()); ++t) for (auto* b : retire[t]) b->retire(io);
        if (io.ram || io.disk) throw std::logic_error("archive leak");
        if (!o.scratch.empty()) fs::remove(io.dir);
        bool complete = cap == 2*x.maxp;
        uint64_t n = x.size()-1;
        if (complete && (io.values != n*n || total_reads != n*m.kids.size() ||
                         watch.written != watch.count))
            throw std::logic_error("coverage mismatch");
        if (complete) {
            watch.scores.finish();
            slices.finish();
            table.finish();
            ledger.finish();
        }
#ifdef RACE_GPU
#ifdef RACE_GPU_HOST_TEST
        std::cout<<"device_layout_host_test";
#else
        std::cout<<"cuda";
#endif
        std::cout<<" calls "<<device.calls<<" cells "<<device.cells<<std::endl;
#endif
        std::cout << (complete ? "complete" : "partial")
                  << " ram_peak_mib " << io.ram_peak/mib(1)
                  << " disk_peak_mib " << io.disk_peak/mib(1)
                  << " slab_max_mib " << max_decoded*8/mib(1)
                  << " decoded " << io.decoded << " encoded_bytes " << io.packed;
        if (!hashes.empty()) std::cout << " root " << hex(digest(hashes.data(),hashes.size()*sizeof(Hash)));
        std::cout << std::endl;
    }
};

int main(int argc, char** argv) try {
    const double start = omp_get_wtime();
    Options o(argc,argv);
    Sweep s(o);
    std::cout << "setup_seconds " << omp_get_wtime()-start << std::endl;
    s.run();
    std::cout << "total_seconds " << omp_get_wtime()-start << std::endl;
} catch (const std::exception& e) {
    std::cerr << "sweep: " << e.what() << '\n';
    return 1;
}
