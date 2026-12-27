#pragma once
#include "race/domain.hpp"
#include "race/profile.hpp"
#include "race/exact_order.hpp"
#include "race/delta_order.hpp"
#include "race/exact_layout.hpp"
#include "race/matrix.hpp"
#include "race/solver.hpp"
#include <openssl/evp.h>
#include <openssl/sha.h>
#include <fstream>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <filesystem>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace race::internal {

constexpr const char* three_sha = "d8f9ec525f8215ceb68d5685311c7076c124655b0cdb0d90117d1174faf223e6";
constexpr const char* six_sha = "83a70422d29a223f974d7bfe5e8f2782a3f6c22ae150a29646e65a23dd799a51";

inline std::string sha256(const unsigned char* ptr, size_t bytes) {
    unsigned char result[SHA256_DIGEST_LENGTH];
    if (!SHA256(ptr,bytes,result)) throw std::runtime_error("SHA256 unavailable");
    std::ostringstream s;
    for (auto c : result) s << std::setfill('0') << std::setw(2) << std::hex << int(c);
    return s.str();
}

class File {
public:
    const unsigned char* raw;
    size_t length;
    explicit File(const std::string& path) {
        int fd = open(path.c_str(), O_RDONLY);
        if (fd < 0) throw std::invalid_argument("cannot open data file " + path);
        struct stat st{};
        if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size < 8) {
            close(fd);
            throw std::invalid_argument("not a readable table file");
        }
        length = size_t(st.st_size);
        void* p = mmap(nullptr, length, PROT_READ, MAP_PRIVATE, fd, 0);
        close(fd);
        if (p == MAP_FAILED) throw std::runtime_error("mapping table failed");
        raw = static_cast<const unsigned char*>(p);
    }
    ~File() { munmap(const_cast<unsigned char*>(raw), length); }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    std::string hash() const { return sha256(raw,length); }
    std::string line(size_t& offset, size_t max_size = 512) const {
        if (offset >= length) throw std::invalid_argument("short header");
        const auto* p = raw+offset;
        auto* end = static_cast<const unsigned char*>(std::memchr(p,'\n',std::min(length-offset,max_size)));
        if (!end) throw std::invalid_argument("bad table header");
        offset += end-p+1;
        return {reinterpret_cast<const char*>(p), size_t(end-p)};
    }
    void check_length(size_t start, size_t width, size_t n) const {
        if (!width || start > length || (length-start)/width!=n || (length-start)%width)
            throw std::invalid_argument("table size mismatch");
    }
};

struct PairKey {
    Board x, y;
    bool operator==(const PairKey& k) const { return x == k.x && y == k.y; }
};
struct PairHash {
    size_t operator()(const PairKey& k) const {
        return BoardHash{}(k.x) ^ (BoardHash{}(k.y)*0x9e3779b97f4a7c15ULL);
    }
};
inline Int pow36(unsigned long n) {
    Int z;
    mpz_ui_pow_ui(z.get_mpz_t(),36,n);
    return z;
}

class Table {
    File file;
    size_t start = 0;
    int bits = 0;
    size_t width = 0;
    Int factor;
    std::unique_ptr<Index> layout;
    std::unique_ptr<order::Format> ranks_file;
    std::unique_ptr<order::ExactFormat> ties_file;
    std::unique_ptr<order::PipFormat> pip_file;
    std::unique_ptr<order::DeltaFormat> delta_file;
    std::unique_ptr<exact_layout::Plan> precise;
    std::vector<matrix::Descriptor> factors;
    std::vector<Int> multiples;
    std::vector<size_t> offsets;
    std::vector<std::vector<int>> ranks;
    std::unordered_map<Board,int,BoardHash> id;
    std::unordered_map<PairKey,uint64_t,PairHash> selected;

    void compressed(std::istringstream& hdr) {
        size_t count;
        int maxp,rank,power;
        std::string root,extra;
        if (start!=matrix::header_size ||
            !(hdr>>bits>>count>>maxp>>rank>>power>>root) || (hdr>>extra) ||
            root.size()!=64 || root.find_first_not_of("0123456789abcdef")!=std::string::npos ||
            bits<12 || bits>42 || !count || count>500000 || maxp<1 || maxp>180 ||
            rank<8 || rank>matrix::rank_limit || rank%8 || power<0 || power>2)
            throw std::invalid_argument("invalid RMX1 header");
        factors.resize(size_t(maxp)*maxp);
        auto metadata=start+8*count+matrix::descriptor_size*factors.size();
        if (metadata>file.length) throw std::invalid_argument("truncated RMX1 index");
        std::vector<Layout> v={{0,0}};
        v.reserve(count+1);
        for (size_t i=0;i<count;i++) {
            uint64_t key;
            std::memcpy(&key,file.raw+start+8*i,8);
            if (!key) throw std::invalid_argument("invalid RMX1 layout");
            validate(key,key);
            Layout x{key,pips(key)};
            if (!by_pips(v.back(),x)) throw std::invalid_argument("unordered RMX1 keys");
            v.push_back(x);
        }
        layout=std::make_unique<Index>(std::move(v));
        if (layout->maxp!=maxp) throw std::invalid_argument("RMX1 pip limit");
        std::vector<std::pair<size_t,size_t>> spans;
        for (int p=1;p<=maxp;p++) for (int q=1;q<=maxp;q++) {
            int nx=layout->width(p),ny=layout->width(q);
            auto h=matrix::index(maxp,p,q);
            auto& f=factors[h];
            auto* descriptor=file.raw+start+8*count+matrix::descriptor_size*h;
            f.load(descriptor);
            if (!nx || !ny) {
                if (f.rank || f.offset) throw std::invalid_argument("extra RMX1 block");
                continue;
            }
            auto size=matrix::align(matrix::byte_count(nx,ny,bits,f.rank));
            if (f.rank>unsigned(rank) || f.offset%8 || f.offset<metadata ||
                f.offset>file.length || size>file.length-f.offset)
                throw std::invalid_argument("invalid RMX1 block extent");
            if (f.rank) {
                auto* a=reinterpret_cast<const matrix::Digit*>(file.raw+f.offset);
                if (!matrix::valid(a,a+size_t(nx)*f.rank,nx,ny,f.rank))
                    throw std::invalid_argument("unsafe RMX1 dot product");
            }
            spans.emplace_back(f.offset,size);
        }
        std::sort(spans.begin(),spans.end());
        for (auto [offset,size]:spans) {
            if (offset!=metadata) throw std::invalid_argument("non-partitioning RMX1 directory");
            metadata+=size;
        }
        if (metadata!=file.length) throw std::invalid_argument("trailing RMX1 data");
    }

    void rectangular(Family family, size_t count) {
        if (family.distance > 12 || family.size() > 1500000 || family.size()-1 != count)
            throw std::invalid_argument("invalid family header");
        layout = std::make_unique<Index>(family);
        const int d = layout->maxp + 1;
        offsets.resize(d*d);
        size_t n = 0;
        for (int t=2; t<=2*layout->maxp; ++t) {
            for (int p=std::max(1,t-layout->maxp); p<=std::min(t-1,layout->maxp); ++p) {
                const int q=t-p;
                offsets[p*d+q] = n;
                n += size_t(layout->width(p))*layout->width(q);
            }
        }
        file.check_length(start,width,n);
    }
    void prt() {
        width = 48;
        factor = pow36(125-66);
        // PRT1 ranks layouts by increasing pip count, then packed key.
        for (int i=0; i<923; ++i) file.line(start);
        rectangular({6,6,0,false},923);
    }
    void rac() {
        width = 24;
        factor = pow36(125-25);
        std::vector<Board> keys;
        for (int i=0; i<2599; ++i) {
            Board k = parse(file.line(start));
            keys.push_back(k);
            id.emplace(k,i);
        }
        ranks.resize(24);
        int nr[24]{};
        for (int h=1; h<=23; ++h) {
            for (Board k : keys) ranks[h].push_back(top(k)+h<=24 ? nr[h]++ : -1);
        }
        size_t count = keys.size(); // skip the exact terminal row
        for (auto j : keys) {
            offsets.push_back(count);
            count += nr[top(j)];
        }
        file.check_length(start,width,count);
    }
    void tagged(std::istringstream& hdr) {
        size_t n;
        if (!(hdr >> bits >> n) || bits < 8 || bits > 46 || n > file.length/6)
            throw std::invalid_argument("bad selected values header");
        selected.reserve(n);
        for (size_t i=0; i<n; ++i) {
            std::istringstream line(file.line(start));
            uint64_t a,b,c;
            if (!(line >> a >> b >> c) || c > (1ull << bits) ||
                !selected.emplace(PairKey{a,b},c).second)
                throw std::invalid_argument("invalid selected value");
            validate(a,b);
        }
        if (start != file.length) throw std::invalid_argument("extra selected values");
    }
public:
    std::string digest;
    Table(const std::string& path, const std::string& trusted): file(path), digest(file.hash()) {
        uint16_t endian = 1;
        if (*reinterpret_cast<unsigned char*>(&endian)!=1)
            throw std::runtime_error("tables require a little-endian machine");
        if (!trusted.empty() && trusted != digest)
            throw std::invalid_argument("table SHA256 mismatch");
        std::istringstream header(file.line(start));
        std::string tag;
        header >> tag;
        if (digest == three_sha) rac();
        else if (digest == six_sha) prt();
        else if (trusted.empty())
            throw std::invalid_argument("unknown table digest, supply a verified SHA256 for generated data");
        else if (tag=="RMX1") compressed(header);
        else if (tag=="RDE1") {
            Family family;
            size_t n;
            if (!(header >> family.n >> family.distance >> family.max_out >> family.initial >> n)
                || family.distance>12 || n>1500000 || family.size()-1!=n)
                throw std::invalid_argument("invalid RDE1 header");
            layout=std::make_unique<Index>(family);
            precise=std::make_unique<exact_layout::Plan>(*layout,family.n,start);
            if (precise->length!=file.length) throw std::invalid_argument("bad RDE1 length");
            multiples.resize(precise->sequence.size()+2*layout->maxp+1);
            for (int k:precise->sequence) {
                const auto& r=precise->block(k);
                multiples.at(k)=exact_layout::product(250-r.a,250-r.b);
            }
        }
        else if (tag=="RPO1" || tag=="RDO1") {
            Family family;
            size_t count,total;
            std::string source;
            if (!(header>>family.n>>family.distance>>family.max_out>>family.initial>>count>>total>>source)
                || source.size()!=64 || count>1500000 || family.distance>12 || family.size()!=count+1)
                throw std::invalid_argument("invalid RPO1 header");
            bits=1; // no numerical contents
            layout=std::make_unique<Index>(family);
            pip_file=std::make_unique<order::PipFormat>(*layout);
            if (total!=pip_file->total) throw std::invalid_argument("invalid RPO1 row");
            if (tag=="RPO1") file.check_length(start,pip_file->bytes(),count);
            else {
                int stride;
                if (!(header>>stride) || stride<=0 || stride>1500000)
                    throw std::invalid_argument("invalid RDO1 stride");
                delta_file=std::make_unique<order::DeltaFormat>(*pip_file,file.raw+start);
                delta_file->check(file.length-start);
            }
        }
        else if (tag=="REO1") {
            Family family;
            size_t count;
            unsigned stride;
            std::string source;
            if (!(header >> family.n >> family.distance >> family.max_out >> family.initial
                  >> count >> stride >> source) || source.size()!=64 || count>1500000
                  || family.distance>12 || family.size()-1!=count)
                throw std::invalid_argument("invalid REO1 header");
            bits=order::ExactFormat::bits;
            ties_file=std::make_unique<order::ExactFormat>(count,stride);
            file.check_length(start,ties_file->bytes(),count);
            layout=std::make_unique<Index>(family);
        }
        else if (tag=="RDP1" || tag=="RIR1") {
            Family family;
            size_t count;
            if (!(header >> family.n >> family.distance >> family.max_out >>
                  family.initial >> bits >> count) || bits<8 || bits>46)
                throw std::invalid_argument("invalid RDP1 header");
            if (tag=="RIR1") {
                unsigned stride;
                std::string source;
                if (!(header>>stride>>source) || source.size()!=64 ||
                    family.distance>12 || family.size()-1!=count || count>1500000)
                    throw std::invalid_argument("invalid RIR1 header");
                ranks_file=std::make_unique<order::Format>(count,stride);
                file.check_length(start,ranks_file->bytes(),count);
                layout=std::make_unique<Index>(family);
            } else {
                width = bits<32 ? 4 : 8;
                rectangular(family,count);
            }
        } else if (tag=="RQS1") tagged(header);
        else throw std::invalid_argument("unknown table type");
    }
    bool exact() const { return bits == 0; }
    bool ranked() const { return ranks_file || ties_file || pip_file; }
    bool exact_order() const { return ties_file || pip_file; }
    Int grid() const { return denominator()>>bits; }
    std::optional<order::Entry> rank(Board x,Board y,bool cross=false) const {
        if (!ranked() || !x || !y) return std::nullopt;
        auto a=layout->id.find(x), b=layout->id.find(y);
        if (a==layout->id.end() || b==layout->id.end()) return std::nullopt;
        if (pip_file) {
            const auto i=size_t(a->second-1);
            const unsigned r=delta_file ? delta_file->rank(i,b->second,cross) :
                pip_file->rank(file.raw+start+i*pip_file->bytes(),b->second,cross);
            return order::Entry{0,2,r,r,0};
        }
        if (ties_file)
            return ties_file->decode(file.raw+start+(a->second-1)*ties_file->bytes(),b->second-1);
        auto v=ranks_file->decode(file.raw+start+(a->second-1)*ranks_file->bytes(),b->second-1);
        if (v.lower>v.upper || v.upper>(1ull<<bits))
            throw std::runtime_error("invalid center samples");
        return v;
    }
    // A common outward grid allows interpolation bounds or exact entries
    // inside adaptive backups. Do not use these in a commitment-only DP.
    std::optional<profile::Band> band(Board x,Board y) const {
        using profile::Score;
        if (pip_file || !x || !y) return {};
        if (ranked()) {
            const auto v=rank(x,y);
            if (!v) return {};
            const uint64_t e=v->radius ? std::min(unsigned(horizon(x,y)),v->radius) : 0;
            const uint64_t lo=2*v->lower>e ? 2*v->lower-e : 0;
            const uint64_t hi=std::min(uint64_t(2)<<bits,2*v->upper+e);
            return profile::Band{Score(lo)<<(95-bits),Score(hi)<<(95-bits)};
        }
        const auto cut=get(x,y);
        if (!cut) return {};
        static const Int step=denominator()>>96;
        auto rounded=[](const Int& v,bool up) {
            Int q;
            if (up) mpz_cdiv_q(q.get_mpz_t(),v.get_mpz_t(),step.get_mpz_t());
            else mpz_fdiv_q(q.get_mpz_t(),v.get_mpz_t(),step.get_mpz_t());
            if (mpz_sgn(q.get_mpz_t())<0 || mpz_sizeinbase(q.get_mpz_t(),2)>97)
                throw std::logic_error("invalid table bound");
            Score r=0;
            mpz_export(&r,nullptr,1,sizeof(r),0,0,q.get_mpz_t());
            return r;
        };
        return profile::Band{rounded(cut->lo,false),rounded(cut->hi,true)};
    }
    std::optional<Interval> get(Board x, Board y) const {
        if (!x || !y || pip_file) return std::nullopt;
        uint64_t center = 0;
        if (ranked()) {
            auto v=rank(x,y);
            if (!v) return std::nullopt;
            const uint64_t e=std::min(unsigned(horizon(x,y)),v->radius);
            const uint64_t lo=2*v->lower>e ? 2*v->lower-e : 0;
            const uint64_t hi=std::min(uint64_t(2)<<bits,2*v->upper+e);
            const Int step=denominator()>>(bits+1);
            return Interval{step*lo,step*hi};
        }
        if (!selected.empty()) {
            auto f=selected.find({x,y});
            if (f==selected.end()) return std::nullopt;
            center=f->second;
        } else {
            size_t index;
            if (layout) {
                auto a=layout->id.find(x), b=layout->id.find(y);
                if (a==layout->id.end() || b==layout->id.end()) return std::nullopt;
                const int i=a->second,j=b->second,p=layout->v[i].pip,q=layout->v[j].pip;
                if (!factors.empty()) {
                    auto r=matrix::interval(file.raw,factors[matrix::index(layout->maxp,p,q)],bits,
                        layout->width(p),layout->width(q),i-layout->first[p],j-layout->first[q]);
                    if (r.hi>(uint64_t(1)<<bits)) throw std::invalid_argument("bad RMX1 numerator");
                    const uint64_t e=horizon(x,y);
                    const uint64_t lo=2*r.lo>e ? 2*r.lo-e : 0;
                    const uint64_t hi=std::min(uint64_t(2)<<bits,2*r.hi+e);
                    const Int step=denominator()>>(bits+1);
                    return Interval{step*lo,step*hi};
                }
                if (precise) {
                    const auto& r=precise->get(p,q);
                    const auto k=p*(layout->maxp+1)+q;
                    const size_t pos=size_t(j-layout->first[q])*layout->width(p)+i-layout->first[p];
                    Int v;
                    mpz_import(v.get_mpz_t(),r.width,-1,1,0,0,file.raw+r.at+pos*r.width);
                    v*=multiples[k];
                    if (v>denominator()) throw std::runtime_error("invalid exact grid value");
                    return Interval::point(v);
                }
                index=offsets[p*(layout->maxp+1)+q] +
                      size_t(j-layout->first[q])*layout->width(p) + i-layout->first[p];
            } else {
                auto i=id.find(x),j=id.find(y);
                if (i==id.end() || j==id.end()) return std::nullopt;
                int r = ranks[top(y)][i->second];
                if (r<0) throw std::invalid_argument("contact remains");
                index = offsets[j->second] + r;
            }
            const auto* data=file.raw+start+index*width;
            if (!bits) {
                Int v;
                mpz_import(v.get_mpz_t(),width,-1,1,0,0,data);
                v *= factor;
                return Interval::point(v);
            }
            std::memcpy(&center,data,width);
            if (center>(1ull<<bits)) throw std::invalid_argument("invalid rounded numerator");
        }
        const uint64_t e = horizon(x,y);
        const Int step = denominator()>>(bits+1);
        const uint64_t l = 2*center > e ? 2*center-e : 0;
        const uint64_t h = std::min(uint64_t(2)<<bits, 2*center+e);
        return Interval{step*l,step*h};
    }
};
} // namespace race::internal
