#include "support.hpp"
#include "../src/profiles.hpp"
#include <chrono>
#include <iostream>
#include <omp.h>
#include <sys/resource.h>

namespace fs=std::filesystem;
using namespace race;
using namespace race::abstract;
namespace pf=race::profile;
using pf::Num;
using pf::Code;
constexpr auto U=pf::unit;
using Clock=std::chrono::steady_clock;
namespace {
constexpr int stages=19;
constexpr int limit=pf::max_turns;
constexpr int zero=0;
int stage(int b,int uses) { return uses ? 3*(b-1)+uses : zero; }
int high(int p,int n) { return (2*p+n+4)/6; }
int width(int p,int n) {return high(p,n)+4;}

struct Options {
    int m=15;
    bool initial=false,plan=false,residue=false;
    std::string file,sha,output;
    explicit Options(int argc,char** argv) {
        for (int i=1;i<argc;++i) {
            std::string a=argv[i];
            auto next=[&]() {
                if (++i>=argc) throw std::invalid_argument("missing option value");
                return std::string(argv[i]);
            };
            if (a=="--men") m=integer(next());
            else if (a=="--initial") initial=true;
            else if (a=="--residue") residue=true;
            else if (a=="--plan") plan=true;
            else if (a=="--table") output=next();
            else if (a=="--profiles") {file=next();sha=next();}
            else throw std::invalid_argument("unknown option "+a);
        }
        if (!plan && (sha.size()!=64 || file.empty() || output.empty() ||
                      fs::exists(output) || fs::exists(output+".part")))
            throw std::invalid_argument("abstract --men N [--initial] [--residue] --profiles FILE DIGEST --table NEWFILE");
        if (plan) sha.assign(64,'0');
    }
    std::string header(uint64_t count,size_t words) const {
        std::ostringstream os;
        os<<(residue?"RAB2 ":"RAB1 ")<<m<<" 23 15 "<<initial<<" 1 "<<count<<' '<<words<<' '<<sha;
        auto line=os.str();
        line.resize((line.size()+8)/8*8-1,' ');
        return line+'\n';
    }
};

// Each working stage stores one value for sum_t(1-L(t)), then
// U followed by L. Width is H+4 so a child reached by one die can
// serve the full physical horizon of its parent without padding work.
struct Row {
    Num* data=nullptr;
    int stride=0;
    Num* up() const {return data+1;}
    Num* down() const {return data+1+stride;}
    Num cost() const {return data[0];}
    void finish(int end) const {
        std::fill(up()+end,up()+stride,U);
        std::fill(down()+end,down()+stride,U);
        Num c=0;
        for (int i=0;i<end;++i) c+=U-down()[i];
        data[0]=c;
    }
};
struct Node {
    Num* data=nullptr;
    int width=0;
    Row at(int i) const {return {data+size_t(i)*(1+2*width),width};}
    size_t length() const {return size_t(stages)*(1+2*width);}
};
struct Item { uint32_t h; uint16_t k,D; };

struct Target {
    Num up[limit+1],down[limit+1];
    void average(const Target& t,int w,int size) {
        for (int i=0;i<size;++i) {
            up[i]+=w*t.up[i];
            down[i]+=w*t.down[i];
        }
    }
    void save(Row dest,int end) const {
        std::copy_n(up,end,dest.up());
        std::copy_n(down,end,dest.down());
        dest.finish(end);
    }
};

struct Sources {
    // index 0 represents an unconditionally available home source.
    // 1..7 are outside source categories. Mixed-order continuations
    // have already been reduced within each category.
    int end;
    Row best[8]{};
    Target& dest;
    explicit Sources(int n,Target& t):end(n),dest(t) {
        std::fill_n(dest.up,end,0);
    }
    void insert(int category,Row v) {
        const Num* u=v.up();
        for (int i=0;i<end;++i) dest.up[i]=std::max(dest.up[i],u[i]);
        if (!best[category].data || v.cost()<best[category].cost()) best[category]=v;
    }
    void complete(const Supports::Cell& s) {
        Num cost=UINT64_MAX;
        if (best[0].data) {
            cost=best[0].cost();
            std::copy_n(best[0].down(),end,dest.down);
        }
        for (unsigned cover:s.covers) {
            unsigned mask=cover;
            auto first=best[__builtin_ctz(mask)+1];
            mask&=mask-1;
            if (first.cost()>=cost) continue;
            if (!mask) {
                cost=first.cost();
                std::copy_n(first.down(),end,dest.down);
                continue;
            }
            Num scratch[limit+1];
            std::copy_n(first.down(),end,scratch);
            for (;mask;mask&=mask-1) {
                Row r=best[__builtin_ctz(mask)+1];
                const Num* u=r.down();
                for (int i=0;i<end;++i) scratch[i]=std::min(scratch[i],u[i]);
            }
            Num value=0;
            for (int i=0;i<end;++i) value+=U-scratch[i];
            if (value<cost) {
                std::copy_n(scratch,end,dest.down);
                cost=value;
            }
        }
        if (cost==UINT64_MAX) throw std::logic_error("missing witness");
    }
};

struct Home {
    Board x=0;
    int n=0,p=0;
    std::array<int,7> plus{};
    std::array<std::array<int,7>,7> moved{};
    std::array<uint32_t,16> first{};
};
struct Geometry {
    const Options& opt;
    Ranking rank;
    Index index;
    std::vector<Home> homes;
    std::vector<uint64_t> directory;
    std::array<uint64_t,17> words{};
    size_t scratch=0;
    explicit Geometry(const Options& o)
        :opt(o),rank(o.m,o.initial,o.residue),index({o.m,6,0,false}),
         homes(index.size()),directory(rank.rows) {
        std::array<std::array<size_t,346>,16> layers{};
        for (int i=0;i<index.size();++i) {
            auto& h=homes[i];
            h.x=index.v[i].key;
            h.n=men(h.x);
            h.p=pips(h.x);
            for (int a=1;a<=6;++a) {
                if (h.n<o.m) h.plus[a]=index.id.at(h.x+unit(a));
                for (int s=a+1;s<=6;++s) if (count(h.x,s))
                    h.moved[a][s]=index.id.at(h.x-unit(s)+unit(s-a));
            }
            if (o.residue) {
                for (int d=1;d<=6;++d) for (int s=1;s<=d;++s) if (count(h.x,s))
                    h.moved[d][s]=index.id.at(h.x-unit(s)+unit(6+s-d));
                h.first[0]=uint32_t(rank.residue_rank(h.x,h.n,0));
                const int span=rank.span(h.n,count(h.x,6));
                for (int q=0;q<span;++q) {
                    int p=h.p+6*q,t=high(p,h.n),e=(h.n+q+3)/4;
                    const auto id=h.first[0]+q;
                    if (p>23*h.n || t>limit || t<e || id>=rank.rows || directory[id])
                        throw std::logic_error("bad residue geometry");
                    directory[id]=pf::View{nullptr,e,t,1}.record(0);
                    if (q) layers[h.n][p]+=Node{nullptr,width(p,h.n)}.length();
                }
                continue;
            }
            for (int k=0;k<=o.m-h.n;++k) {
                int n=h.n+k;
                if (k && o.initial && n!=o.m) continue;
                h.first[k]=uint32_t(rank(Shape(h.x,n,k,k)));
                for (int D=k;D<=17*k;++D) {
                    int p=h.p+6*k+D;
                    int e=Shape(h.x,n,k,D).early(),t=high(p,n);
                    if (t>limit || t<e) throw std::logic_error("horizon outside limits");
                    auto id=h.first[k]+D-k;
                    if (id>=rank.rows || directory[id]) throw std::logic_error("bad abstract rank");
                    directory[id]=pf::View{nullptr,e,t,1}.record(0);
                    if (k) layers[n][p]+=Node{nullptr,width(p,n)}.length();
                }
            }
        }
        uint64_t sum=0;
        for (int n=0;n<=o.m;++n) {
            size_t active=0;
            for (int p=0;p<=23*n;++p) {
                active+=layers[n][p];
                if (p>=7) active-=layers[n][p-7];
                scratch=std::max(scratch,active);
            }
            words[n]=sum;
            const auto final=n<o.m ? rank.start[n+1][0] : rank.rows;
            for (size_t i=rank.start[n][0];i<final;++i) {
                auto& v=directory[i];
                if (i && !v) throw std::logic_error("abstract rank gap");
                v|=sum;
                sum+=2*((v>>56)-((v>>48)&255));
            }
        }
        words[o.m+1]=sum;
        std::cout<<"rows "<<rank.rows<<" nonhome "<<rank.rows-index.size()
                 <<" words "<<sum<<" bytes "<<o.header(rank.rows,sum).size()+8*rank.rows+4*sum
                 <<" live_scratch_mib "<<double(scratch)/131072
                 <<" workers "<<omp_get_max_threads()<<std::endl;
    }
};

struct Builder {
    const Geometry& g;
    Supports support;
    std::vector<Node> all;
    std::vector<Num> homeData;
    std::vector<Code> payload;
    uint64_t offset=0;
    std::ofstream output;
    size_t checks=0;
    explicit Builder(const Geometry& geo)
        :g(geo),support(g.opt.m),all(g.rank.rows) {
        load();
    }
    void load() {
        internal::ProfileData source(g.opt.file,g.opt.sha);
        if (source.family.n<g.opt.m || source.family.distance<6)
            throw std::invalid_argument("profile lacks home coverage");
        size_t at=0;
        for (const auto& h:g.homes) {
            Node raw{nullptr,width(h.p,h.n)};
            at+=raw.length();
        }
        homeData.resize(at);
        at=0;
        for (const auto& h:g.homes) {
            auto view=source.get(h.x);
            if (!view || !view->n) throw std::logic_error("missing home witness");
            auto& v=all[h.first[0]];
            v={homeData.data()+at,width(h.p,h.n)};
            at+=v.length();
            auto t=v.at(0);
            const int end=high(h.p,h.n);
            for (int i=0;i<end;++i) {
                t.up()[i]=view->get(0,i);
                t.down()[i]=view->get(1,i);
            }
            t.finish(end);
            for (int d=1;d<=6;++d) for (int j=1;j<=3;++j) {
                Row dest=v.at(stage(d,j));
                if (!h.x) {dest.finish(0);continue;}
                std::fill_n(dest.up(),end,0);
                Num cost=UINT64_MAX;
                Board winner=0;
                each_step(h.x,d,[&](Board z,Step) {
                    const auto& child=g.homes[g.index.id.at(z)];
                    auto row=all[child.first[0]].at(stage(d,j-1));
                    if (end>row.stride) throw std::logic_error("short home horizon");
                    for (int i=0;i<end;++i) dest.up()[i]=std::max(dest.up()[i],row.up()[i]);
                    if (row.cost()<cost || (row.cost()==cost && z<winner)) {
                        std::copy_n(row.down(),end,dest.down());
                        cost=row.cost();winner=z;
                    }
                });
                if (cost==UINT64_MAX) throw std::logic_error("missing home choice");
                dest.finish(end);
            }
        }
    }
    void record(unsigned i,bool clip) {
        auto id=g.directory[i];
        int e=(id>>48)&255,h=id>>56;
        const auto start=(id&(U-1))-offset;
        if (start+2*(h-e)>payload.size()) throw std::logic_error("invalid archive offset");
        const auto row=all[i].at(0);
        Num l=0,u=0;
        for (int t=0;t<h;++t) {
            auto& low=row.down()[t];
            auto& up=row.up()[t];
            if (low>up || up>U || up<u || low<l || (t<e && (low || up)))
                throw std::logic_error("invalid abstract CDF");
            u=up;l=low;
            if (t<e) continue;
            auto a=pf::pack(up,true),b=pf::pack(low,false);
            payload[start+(t-e)]=a;
            payload[start+h-e+t-e]=b;
            if (clip) {
                up=pf::unpack(a);
                low=pf::unpack(b);
            } else if (up!=pf::unpack(a) || low!=pf::unpack(b))
                throw std::logic_error("non-canonical home row");
        }
        if (clip) row.finish(h);
    }
    Node node(int home,int k,int D) const {
        if (k<0 || D<k || D>17*k) throw std::logic_error("illegal aggregate transition");
        return all[g.homes[home].first[k]+D-k];
    }

    struct Children {
        Node outside[7][8]{};
        std::array<Node,5> home[7]{};
        int count[7]{};
    };
    Children alternatives(const Home& h,int k,int D) const {
        Children c;
        for (int d=1;d<=6;++d) {
            for (int s=d+1;s<=6;++s) if (h.moved[d][s])
                c.home[d][c.count[d]++]=node(h.moved[d][s],k,D);
            const auto allowed=support.get(d,k,D).possible;
            for (int j=1;j<=d;++j) if (allowed&(1<<(j-1)))
                c.outside[d][j]=node(h.plus[6+j-d],k-1,D-j);
            if (allowed&(1<<d)) {
                Node more=all[h.first[k]+D-d-k];
                for (int j=d+1;j<=7;++j) c.outside[d][j]=more;
            }
        }
        return c;
    }
    Children lifts(const Home& h,int q) const {
        Children c;
        for (int d=1;d<=6;++d) for (int s=1;s<=6;++s) if (int j=h.moved[d][s]) {
            auto& dest=g.homes[j];
            int next=q-(s<=d);
            if (next<0 || next>=g.rank.span(dest.n,count(dest.x,6)))
                throw std::logic_error("bad lifted child");
            Node child=all[dest.first[0]+next];
            if (!child.data) throw std::logic_error("missing lifted child");
            c.outside[d][s]=child;
            if (s>d) c.home[d][c.count[d]++]=child;
        }
        return c;
    }
    static void moves(Sources& s,const Children& c,const Supports::Cell& allowed,
                      int first,int next) {
        for (int i=0;i<c.count[first];++i) s.insert(0,c.home[first][i].at(next));
        for (unsigned mask=allowed.possible;mask;mask&=mask-1) {
            int j=__builtin_ctz(mask)+1;
            s.insert(j,c.outside[first][j].at(next));
        }
    }
    void solve(const Item& x,int p,int n) {
        const int k=x.k,D=x.D,H=high(p,n);
        const auto& home=g.homes[x.h];
        const unsigned id=home.first[k]+D-k;
        Node v=all[id];
        Children c=g.opt.residue ? lifts(home,D) : alternatives(home,k,D);
        Supports::Cell masks;
        if (g.opt.residue) masks=Supports::lifted(home.x,D);
        Target t,avg{};
        for (int b=1;b<=6;++b) {
            const auto& allowed=g.opt.residue ? masks : support.get(b,k,D);
            for (int j=1;j<=4;++j) {
                Sources cur(H,t);
                moves(cur,c,allowed,b,stage(b,j-1));
                cur.complete(allowed);
                if (j<4) t.save(v.at(stage(b,j)),H);
                else avg.average(t,1,H);
            }
            for (int a=1;a<b;++a) {
                Sources cur(H,t);
                moves(cur,c,allowed,a,stage(b,1));
                moves(cur,c,allowed,b,stage(a,1));
                cur.complete(allowed);
                avg.average(t,2,H);
            }
        }
        const int e=(g.directory[id]>>48)&255;
        Row root=v.at(zero);
        std::fill_n(root.up(),e,0);
        std::fill_n(root.down(),e,0);
        for (int i=e;i<H;++i) {
            root.up()[i]=(avg.up[i-1]+35)/36;
            root.down()[i]=avg.down[i-1]/36;
        }
        record(id,true);
    }
    void build(int n,Clock::time_point start) {
        offset=g.words[n];
        payload.resize(g.words[n+1]-offset);
        std::vector<std::vector<Item>> list(n*23+1);
        for (size_t i=0;i<g.homes.size();++i) {
            const Home& h=g.homes[i];
            if (h.n>n) continue;
            const int k=n-h.n;
            if (!k) record(h.first[0],false);
            if (g.opt.residue) {
                if (k) continue;
                for (int q=1;q<g.rank.span(n,count(h.x,6));++q)
                    list[h.p+6*q].push_back({uint32_t(i),0,uint16_t(q)});
                continue;
            }
            if (!k) continue;
            if (g.opt.initial && n!=g.opt.m) continue;
            for (int D=k;D<=k*17;++D)
                list[h.p+6*k+D].push_back({uint32_t(i),uint16_t(k),uint16_t(D)});
        }
        std::array<std::vector<Num>,7> live;
        for (int p=1;p<=n*23;++p) {
            auto& layer=live[p%7];
            const auto& v=list[p];
            const int stride=width(p,n);
            const auto len=Node{nullptr,stride}.length();
            if (layer.capacity()<len*v.size()) std::vector<Num>(len*v.size()).swap(layer);
            else layer.resize(len*v.size());
            for (size_t i=0;i<v.size();++i) {
                const Item x=v[i];
                auto id=g.homes[x.h].first[x.k]+x.D-x.k;
                all[id]={layer.data()+i*len,stride};
            }
            int bad=0;
            #pragma omp parallel for if(v.size()>1000) schedule(static) reduction(|:bad)
            for (size_t i=0;i<v.size();++i) {
                try {solve(v[i],p,n);}
                catch (const std::exception&) { bad=1; }
            }
            if (bad) throw std::logic_error("failed at n="+std::to_string(n)+" p="+std::to_string(p));
            checks+=v.size();
            if (n>=10 && !v.empty() && p%30==0) report(n,p,start);
        }
        if (!payload.empty())
            output.write(reinterpret_cast<const char*>(payload.data()),payload.size()*sizeof(Code));
        output.flush();
        report(n,n*23,start);
    }
    void report(int n,int p,Clock::time_point start) const {
        rusage u{};
        getrusage(RUSAGE_SELF,&u);
        std::cout<<"men "<<n<<" pips "<<p<<" outside_rows "<<checks<<" wall "
                 <<std::chrono::duration<double>(Clock::now()-start).count()
                 <<" rss_kib "<<u.ru_maxrss<<std::endl;
    }
    void run(Clock::time_point start) {
        const auto tmp=g.opt.output+".part";
        output.exceptions(std::ios::badbit|std::ios::failbit);
        output.open(tmp,std::ios::binary);
        output<<g.opt.header(g.rank.rows,g.words[g.opt.m+1]);
        output.write(reinterpret_cast<const char*>(g.directory.data()),g.rank.rows*8);
        for (int n=0;n<=g.opt.m;++n) build(n,start);
        if (checks+g.homes.size()!=g.rank.rows) throw std::logic_error("missing abstract rows");
        output.close();
        fs::rename(tmp,g.opt.output);
    }
};
} // namespace
int main(int argc,char** argv) try {
    const auto start=Clock::now();
    Options o(argc,argv);
    Geometry g(o);
    if (!o.plan) Builder(g).run(start);
    return 0;
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';return 1;
}
