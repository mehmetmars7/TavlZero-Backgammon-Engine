// Standalone reusable one-sided deadline and policy database, RCP1 and RCP2.
// Only the legal menus for a single active layout per worker are stored.
#include "switching.hpp"
#include "staged.hpp"
#include <omp.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>
#include <sys/resource.h>

using namespace race;
namespace pf=race::profile;
using pf::View;
using pf::Num;
using pf::Score;
using pf::Code;
using Clock=std::chrono::steady_clock;
namespace fs=std::filesystem;
struct Options {
    pf::Geometry f;
    int policies=5,limit=8000000;
    std::string path,shapes;
    bool report=false, switching=false, compact=false, stages=false, defer=false;
    Options(int argc,char** argv) {
        for (int i=1;i<argc;++i) {
            std::string opt=argv[i];
            auto value=[&]() {
                if (++i==argc) throw std::invalid_argument("missing value for "+opt);
                return std::string(argv[i]);
            };
            if (opt=="--men") f.n=integer(value());
            else if (opt=="--distance") f.distance=integer(value());
            else if (opt=="--outside") f.max_out=integer(value());
            else if (opt=="--all-counts") f.initial=false;
            else if (opt=="--shapes") shapes=value();
            else if (opt=="--table") path=value();
            else if (opt=="--policies") policies=integer(value());
            else if (opt=="--layout-limit") limit=integer(value());
            else if (opt=="--plan") report=true;
            else if (opt=="--defer-output") defer=true;
            else if (opt=="--switch") switching=true;
            else if (opt=="--compact") compact=true;
            else if (opt=="--stages") stages=true;
            else throw std::invalid_argument("unknown option "+opt);
        }
        f.validate();
        if (!shapes.empty()) {
            if ((!compact && !stages) || limit<1)
                throw std::invalid_argument("--shapes requires --stages or --compact and positive limit");
            std::vector<Board> roots;
            std::ifstream file(shapes);
            std::string row;
            while (std::getline(file,row)) {
                if (!row.empty() && row.back()=='\r') row.pop_back();
                if (!row.empty() && row[0]!='#') roots.push_back(parse(row));
            }
            if (file.bad() || !file.eof()) throw std::invalid_argument("cannot read shape file");
            auto list=pf::Ideal::close(f,roots,limit);
            f.ideal=std::make_shared<const pf::Ideal>(f,std::move(list));
            std::cout << "outside shapes " << f.ideal->list.size() << std::endl;
        }
        if (stages && (compact || switching || policies>5))
            throw std::invalid_argument("use --stages alone with one to five stationary policies");
        if (switching && policies!=7) throw std::invalid_argument("--switch requires --policies 7");
        if (policies<1 || policies>pf::max_bank || limit<=0 || f.size()>uint64_t(limit)
            || (!report && (path.empty() || fs::exists(path) || fs::exists(path+".part"))))
            throw std::invalid_argument("check output path, policy count and layout limit");
        uint16_t machine=1;
        if (!*reinterpret_cast<unsigned char*>(&machine)) throw std::runtime_error("requires little-endian");
    }
    std::string header(size_t words) const {
        std::ostringstream s;
        s << (f.ideal ? (switching ? "RCI2 " : "RCI1 ") : (switching ? "RCP2 " : "RCP1 ")) << f.n << ' ' << f.distance << ' ' << f.max_out << ' '
          << f.initial << ' ' << policies << ' ' << f.size() << ' ' << words;
        if (f.ideal) s << ' ' << f.ideal->list.size();
        auto line=s.str();
        line.resize((line.size()+8)/8*8-1,' ');
        return line+'\n';
    }
};
struct PolicyCosts { Score a[5]{}; };

// All rolled choices on one board use only completed lower pip bands.
// Every row stores the upper envelope and each separate feasible CDF
// over [e,h). Before e all curves are zero and at h they are one.
class Builder {
    const Options& o;
    std::vector<uint64_t> directory;
    std::vector<View> v;
    std::vector<Code> payload;
    std::vector<PolicyCosts> costs;
    std::vector<switching::Clock> clocks;
    int n;
    std::array<std::array<Num,pf::max_turns+1>,6> powers{};
public:
    template<class Catalog>
    Builder(const Options& o,const Catalog& x,size_t length)
        :o(o),directory(x.size(),UINT64_MAX),v(x.size()),payload(length),
         costs(x.size()),clocks(o.switching?x.size():0),n(o.policies) {
        pf::Ranking rank(o.f);
        size_t at=0;
        for (int i=0;i<x.size();++i) {
            auto b=x.v[i].key;
            const auto [e,h]=timing(b);
            if (h<e || h>pf::max_turns) throw std::logic_error("bad support");
            v[i]={payload.empty() ? nullptr : payload.data()+at,e,h,n};
            const uint64_t pos=rank(b);
            if (pos>=directory.size() || directory[pos]!=UINT64_MAX)
                throw std::logic_error("multiset rank collision");
            directory[pos]=v[i].record(at);
            at+=(n+1)*(h-e);
        }
        if (o.switching) clocks[0].prepare(v[0],0);
        if (at!=length) throw std::logic_error("payload sizing mismatch");
        for (int j=1;j<=5;++j) for (int t=0;t<=pf::max_turns;++t)
            powers[j][t]=Num(1)<<pf::power(j,t);
    }
    template<class Generator>
    uint64_t build(int i,Generator& gen,switching::Menu& menu) {
        const int active=o.switching?1:n;
        const int e=v[i].e,h=v[i].h;
        Num sum[pf::max_bank+1][pf::max_turns+1];
        for (int j=0;j<=active;++j) std::fill(sum[j]+e,sum[j]+h,0);
        uint64_t edges=0;
        int ir=0;
        for (Roll r:rolls) {
            const auto& z=gen.moves(i,r);
            edges+=z.size();
            if (o.switching) menu.add(ir++,z);
            int best[pf::max_bank+1];
            std::fill_n(best,n+1,z.front());
            Code maxima[pf::max_turns+1];
            std::fill(maxima+e,maxima+h,0);
            for (int k:z) {
                const auto& c=v[k];
                // Four- or two-die legal leaves strictly advance the latest
                // possible finish by at least one on every full turn.
                if (c.h>=h || k>=i) throw std::logic_error("nondecreasing child horizon");
                int a=std::max(e,c.e+1),b=std::min(h,c.h+1);
                for (int t=a;t<b;++t)
                    maxima[t]=std::max(maxima[t],c.data[t-1-c.e]);
                if (c.h+1<h) std::fill(maxima+std::max(e,c.h+1),maxima+h,~Code(0));
                for (int j=1;j<=std::min(active,5);++j) {
                    int m=best[j];
                    const Score l=costs[k].a[j-1],u=costs[m].a[j-1];
                    if (l<u || (l==u && k<m)) best[j]=k;
                }
                for (int j=6;j<=active;++j) {
                    int m=best[j];
                    if (k!=m && (pf::lex_better(c,v[m],j) ||
                       (k<m && !pf::lex_better(v[m],c,j)))) best[j]=k;
                }
            }
            const unsigned w=r.weight();
            for (int t=e;t<h;++t) sum[0][t]+=w*pf::unpack(maxima[t]);
            for (int j=1;j<=active;++j) {
                auto& c=v[best[j]];
                for (int t=e;t<h;++t) sum[j][t]+=w*c.get(j,t-1);
            }
        }
        commit(i,active,sum);
        if (o.switching) switching::improve(i,menu,v,clocks,[&](int z){return costs[z].a[0];});
        return edges;
    }

    void commit(int i,int active,Num sum[][pf::max_turns+1]) {
        const int e=v[i].e,h=v[i].h;
        for (int j=0;j<=active;++j) {
            Num last=0;
            Score cost=0;
            if (j>0 && j<=5) for (int t=0;t<e;++t) cost+=Score(powers[j][t])*pf::unit;
            for (int t=e;t<h;++t) {
                const auto code=pf::pack((sum[j][t]+(j==0?35:0))/36,j==0);
                const auto p=pf::unpack(code);
                if (p<last || p>pf::unit || (j>0 && p>v[i].get(0,t)))
                    throw std::logic_error("incorrect rounding or monotonicity");
                last=p;
                const_cast<Code*>(v[i].data)[j*(h-e)+t-e]=code;
                if (j>0 && j<=5) cost+=Score(powers[j][t])*(pf::unit-p);
            }
            if (j>0 && j<=5) costs[i].a[j-1]=cost;
        }
    }

    using Suffixes=staged::Suffixes<std::vector<PolicyCosts>>;
    Suffixes suffixes(const compact::Index& index) const {
        return Suffixes(index,v,costs,n);
    }
    uint64_t staged(int i,const Suffixes& g) {
        const int e=v[i].e,h=v[i].h;
        if (e<1) throw std::logic_error("live layout must have positive earliest turn");
        Num sum[6][pf::max_turns+1];
        for (int j=0;j<=n;j++) std::fill(sum[j]+e,sum[j]+h,0);
        auto steps=g.build(i,[&](Roll r,const Code* best,const Code* envelope) {
            const unsigned w=r.weight();
            for (int t=e;t<h;t++) sum[0][t]+=w*pf::unpack(envelope[t-1]);
            for (int j=1;j<=n;j++) {
                const auto& c=v[best[j-1]];
                if (c.h>=h) throw std::logic_error("bad staged horizon");
                for (int t=e;t<h;t++) sum[j][t]+=w*c.get(j,t-1);
            }
        });
        commit(i,n,sum);
        return steps;
    }

    // The graph and scratch arrays have no role at publication time.
    // Release them before touching the file cache for a large output.
    void write() {
        std::vector<View>().swap(v);
        std::vector<PolicyCosts>().swap(costs);
        std::vector<switching::Clock>().swap(clocks);
        if (o.defer) {
            std::cout<<"ready to write, expecting publish on stdin"<<std::endl;
            std::string token;
            if (!(std::cin>>token) || token!="publish")
                throw std::runtime_error("output cancelled");
        }
        if (fs::exists(o.path) || fs::exists(o.path+".part"))
            throw std::runtime_error("output already exists");
        std::ofstream out;
        out.exceptions(std::ios::failbit|std::ios::badbit);
        out.open(o.path+".part",std::ios::binary);
        out << o.header(payload.size());
        if (o.f.ideal) {
            const auto& shapes=o.f.ideal->list;
            out.write(reinterpret_cast<const char*>(shapes.data()),shapes.size()*sizeof(Board));
        }
        out.write(reinterpret_cast<const char*>(directory.data()),directory.size()*sizeof(uint64_t));
        out.write(reinterpret_cast<const char*>(payload.data()),payload.size()*sizeof(Code));
        out.close();
        fs::rename(o.path+".part",o.path);
    }
};

int main(int argc,char** argv) try {
    const auto start=Clock::now();
    auto elapsed=[&](){ return std::chrono::duration<double>(Clock::now()-start).count(); };
    Options opt(argc,argv);
    size_t words=0;
    int max_turn=0;
    std::vector<size_t> widths(1+opt.f.n*opt.f.distance);
    opt.f.each([&](Board b,int p) {
        ++widths[p];
        const auto [e,h]=timing(b);
        words+=(h-e)*(1+opt.policies);
        max_turn=std::max(max_turn,h);
    });
    size_t bytes=opt.header(words).size()+8*opt.f.size()+4*words;
    if (opt.f.ideal) bytes+=sizeof(Board)*opt.f.ideal->list.size();
    std::cout << "layouts " << opt.f.size()-1 << " policies " << opt.policies
              << " max_turn " << max_turn << " payload_words " << words
              << " bytes " << bytes << " workers " << omp_get_max_threads() << std::endl;
    if (opt.stages) {
        size_t capacity[7]{};
        for (size_t p=1;p<widths.size();++p) {
            size_t column=(2*p+opt.f.n+4)/6+opt.policies;
            capacity[p%7]=std::max(capacity[p%7],widths[p]*staged::slots*column);
        }
        size_t peak=std::accumulate(capacity,capacity+7,size_t(0));
        size_t per_row=sizeof(Layout)+sizeof(int)+sizeof(uint64_t)+sizeof(View)+sizeof(PolicyCosts);
        std::cout << "stage_words " << peak << " array_bytes "
                  << (peak+words)*sizeof(Code)+per_row*opt.f.size() << std::endl;
    }
    if (opt.report) return 0;
    uint64_t edges=0;
    std::optional<Builder> ready;
    if (opt.stages) {
        compact::Index idx(opt.f);
        auto& db=ready.emplace(opt,idx,words);
        auto graph=db.suffixes(idx);
        std::cout << "staged index " << elapsed() << std::endl;
        #pragma omp parallel reduction(+:edges)
        {
            for (int p=1;p<=idx.maxp;p++) {
                #pragma omp single
                graph.prepare(p);
                #pragma omp for schedule(dynamic,96)
                for (int i=idx.first[p];i<idx.first[p+1];i++) edges+=db.staged(i,graph);
                #pragma omp master
                if (p%10==0 || p==idx.maxp)
                    std::cout << "pips " << p << " done " << idx.first[p+1]-1 << " wall "
                              << elapsed() << std::endl;
            }
        }
        std::cout << "peak_stage_words " << graph.peak << std::endl;
    } else if (opt.compact) {
        compact::Index idx(opt.f);
        auto& db=ready.emplace(opt,idx,words);
        compact::Window graph(idx);
        std::cout << "compact index " << elapsed() << std::endl;
        #pragma omp parallel reduction(+:edges)
        {
            compact::Turns gen(graph);
            switching::Menu menu;
            for (int p=1;p<=idx.maxp;++p) {
                #pragma omp single
                graph.prepare(p);
                #pragma omp for schedule(dynamic,48)
                for (int i=idx.first[p];i<idx.first[p+1];++i) {
                    graph.fill(i);
                    edges+=db.build(i,gen,menu);
                }
                #pragma omp master
                if (p%10==0 || p==idx.maxp)
                    std::cout << "pips " << p << " done " << idx.first[p+1]-1 << " wall "
                              << elapsed() << std::endl;
            }
        }
        std::cout << "single_moves " << graph.total << " peak_list_slots " << graph.peak << std::endl;
    } else {
        Index idx(opt.f,opt.limit);
        auto& db=ready.emplace(opt,idx,words);
        std::cout << "index " << elapsed() << std::endl;
        Steps graph(idx);
        std::cout << "single_moves " << graph.kids.size() << " setup " << elapsed() << std::endl;
        #pragma omp parallel reduction(+:edges)
        {
            Generator gen(graph);
            switching::Menu menu;
            for (int p=1;p<=idx.maxp;++p) {
                #pragma omp for schedule(dynamic,24)
                for (int i=idx.first[p]; i<idx.first[p+1]; ++i) edges+=db.build(i,gen,menu);
                #pragma omp master
                if (p%10==0 || p==idx.maxp)
                    std::cout << "pips " << p << " done " << idx.first[p+1]-1 << " wall "
                              << elapsed() << std::endl;
            }
        }
    }
    std::cout<<"compute_seconds "<<elapsed()<<std::endl;
    ready->write();
    rusage u{};
    getrusage(RUSAGE_SELF,&u);
    std::cout << (opt.stages ? "single_moves " : "edges ") << edges << " wall " << elapsed() << " rss_kib " << u.ru_maxrss << std::endl;
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';return 1;
}
