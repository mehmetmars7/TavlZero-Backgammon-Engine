// One-sided conditional disclosure bounds.
#include "../src/profiles.hpp"
#include "witness.hpp"
#include "packet_mass.hpp"
#include <chrono>
#include <iostream>
#include <omp.h>
#include <sys/resource.h>

namespace fs=std::filesystem;
namespace {
using namespace race;
namespace pf=profile;
using pf::Num;
using pf::Score;
using pf::View;
using Small=uint16_t;
using Mass=uint32_t;
using Monotonic=std::chrono::steady_clock;
constexpr int K=8,P=7;
constexpr int limit=32;
constexpr int maximum_columns=1280;
constexpr Mass A=1u<<26;
constexpr Num S=pf::unit,eps=Num(1)<<21;
static_assert(A==mass::scale && K==mass::count);
constexpr auto& kernels=mass::shapes;

void require(bool ok,const std::string& msg) {
    if (!ok) throw std::logic_error(msg);
}
Num sub(Num a,Num b) {return a>b?a-b:0;}

// Each entry consists of the child ID and a flag for a mixed roll.
// Common choices at a given roll contribute to every policy's sum.
struct PolicySet {
    int use[P][21]{};
    int shared=0;
};
struct Builder {
    const internal::ProfileData& data;
    int depth,times,cols;
    Monotonic::time_point start=Monotonic::now();
    Index ids;
    Moves game;
    size_t n;
    std::vector<int> rank;
    std::vector<View> v;
    std::vector<PolicySet> policies;
    std::vector<Small> payload;
    Builder(const internal::ProfileData& p,int j,int t)
        :data(p),depth(j),times(t),cols(t*K),ids(p.family,2'000'000),game(ids),n(ids.size()),
        rank(n),v(n),policies(n),payload(n*(j+1)*(cols+1)) {
        std::vector<bool> seen(n);
        for (int i=0;i<ids.size();++i) {
            const Board x=ids.v[i].key;
            auto k=(*data.rank)(x);
            require(k<n && !seen[k],"profile ranking");
            seen[k]=true;
            rank[i]=int(k);
            v[i]=*data.get(x);
            auto [e,h]=timing(x);
            require(v[i].e==e && v[i].h==h,"profile support disagreement");
        }
        report("graph",int(game.kids.size()));
    }
    void report(const char *stage,int id) const {
        rusage u{};
        getrusage(RUSAGE_SELF,&u);
        std::cout<<stage<<" "<<id<<" wall "
                 <<std::chrono::duration<double>(Monotonic::now()-start).count()
                 <<" rss_kib "<<u.ru_maxrss<<std::endl;
    }

    void identify() {
        switching::recover(ids,game,v,[&](int i,const auto& chosen,const auto&) {
            auto &set=policies[i];
            int pos=0;
            for (int pass=0;pass<2;++pass) for (int r=0;r<21;++r) {
                bool same=true;
                for (int j=1;j<P;++j) same&=chosen[j][r]==chosen[0][r];
                if (same!=(pass==0)) continue;
                for (int j=0;j<P;++j)
                    set.use[j][pos]=2*chosen[j][r]+rolls[r].weight()-1;
                ++pos;
                set.shared+=same;
            }
        });
        report("witnesses_ok",P);
    }

    template<typename V>
    void store(int i,int d,const V* values,int shift) {
        auto* row=payload.data()+(size_t(rank[i])*(depth+1)+d)*(cols+1);
        V high=0;
        for (int k=0;k<cols;++k) high=std::max(high,values[k]);
        Num up=Num(high)<<shift;
        int e=up ? std::max(0,64-__builtin_clzll(up)-15):0;
        *row++=Small(e);
        for (int k=0;k<cols;++k)
            row[k]=Small((Num(values[k])<<shift)>>e);
    }
    // Calculate a substochastic transfer. Every column sum fits:
    // 36*2^26 < 2^32. The inputs describe complete surviving masses.
    void transfer(int i,const Mass* f,Mass* out,int width) const {
        const auto& set=policies[i];
        Mass fixed[maximum_columns],trial[maximum_columns];
        std::fill_n(fixed,width,0);
        auto add=[&](Mass* __restrict score,int code) {
            const auto* row=f+size_t(code>>1)*width;
            if (code&1) for (int k=0;k<width;++k) score[k]+=row[k]*2;
            else for (int k=0;k<width;++k) score[k]+=row[k];
        };
        for (int r=0;r<set.shared;++r) add(fixed,set.use[0][r]);
        if (set.shared==21) {
            for (int k=0;k<width;++k) out[k]=fixed[k]/36;
            return;
        }
        for (int m=0;m<P;++m) {
            std::copy_n(fixed,width,trial);
            for (int r=set.shared;r<21;++r) add(trial,set.use[m][r]);
            if (!m) std::copy_n(trial,width,out);
            else for (int k=0;k<width;++k) out[k]=std::min(out[k],trial[k]);
        }
        for (int k=0;k<width;++k) out[k]/=36;
    }
    // The target layout has higher pips than every source. Updating
    // in descending pip order therefore applies exactly one transfer.
    void forward(std::vector<Mass>& f) const {
        for (int p=ids.maxp;p>0;--p) {
            #pragma omp parallel for if(ids.width(p)>300) schedule(static)
            for (int i=ids.first[p];i<ids.first[p+1];++i)
                transfer(i,f.data(),f.data()+size_t(i)*cols,cols);
        }
    }
    void packets() {
        std::vector<Mass> residual(n*times),layers(n*cols);
        for (int h=0;h<=depth;++h) {
            for (int p=ids.maxp;p>0;--p) {
                #pragma omp parallel for if(ids.width(p)>300) schedule(static)
                for (int i=ids.first[p];i<ids.first[p+1];++i) {
                    auto* m=residual.data()+size_t(i)*times;
                    if (!h) {
                        for (int t=1;t<=times;++t) {
                            Num mass=S;
                            for (int j=1;j<=P;++j)
                                mass=std::min(mass,sub(v[i].get(j,t),
                                    std::min(v[i].get(0,t-1),v[i].get(j,t-1)+(t-1)*eps)));
                            m[t-1]=Mass(mass>>22);
                        }
                    } else {
                        Mass tmp[limit];
                        transfer(i,residual.data(),tmp,times);
                        std::copy_n(tmp,times-1,m+1);
                        int best=36;
                        for (int j=0;j<P;++j) {
                            int off=0;
                            for (int c:policies[i].use[j]) if (c<2) off+=1+c;
                            best=std::min(best,off);
                        }
                        m[0]=A*best/36;
                    }
                    auto* dest=layers.data()+size_t(i)*cols;
                    mass::extract(m,times,dest);
                }
            }
            const int j=depth-h;
            for (int a=0;a<j;++a) forward(layers);
            for (int i=1;i<ids.size();++i)
                store(i,j,layers.data()+size_t(i)*cols,22);
            report("packed_observations",j);
        }
    }

    void weighted(Num* dest,int i,int base,bool lower) const {
        Num f[limit+4];
        const auto a=v[i];
        for (int j=0;j<times+4;++j) {
            int t=base+j;
            Num val=a.get(0,t);
            f[j]=lower && t<a.h ? sub(val,eps*t) : val;
        }
        for (int t=0;t<times;++t) {
            for (int k=0;k<K;++k) {
                Num total=0;
                for (int a=0;a<kernels[k].n;++a)
                    total+=kernels[k].w[a]*f[t+a];
                dest[t*K+k]=total;
            }
        }
    }
    void losses() {
        std::fill(payload.begin(),payload.end(),Small(0));
        std::vector<Num> b(n*cols);
        for (int i=0;i<ids.size();++i)
            weighted(b.data()+size_t(i)*cols,i,0,false);
        const int width=cols;
        for (int d=1;d<=depth+1;++d) {
            for (int p=ids.maxp;p>0;--p) {
                #pragma omp parallel for if(ids.width(p)>300) schedule(static)
                for (int i=ids.first[p];i<ids.first[p+1];++i) {
                    Num best[K*limit],loss[K*limit];
                    auto* sum=b.data()+size_t(i)*width;
                    std::fill_n(sum,width,0);
                    const auto *row=game.rows[i].at;
                    for (int r=0;r<21;++r) {
                        auto start=row[r],end=row[r+1];
                        auto child=[&](uint32_t at) {
                            return b.data()+size_t(game.kids[at])*width;
                        };
                        std::copy_n(child(start),width,best);
                        for (auto z=start+1;z<end;++z) {
                            auto u=child(z);
                            for (int k=0;k<width;++k) best[k]=std::max(best[k],u[k]);
                        }
                        for (int k=0;k<width;++k) sum[k]+=best[k]*rolls[r].weight();
                    }
                    weighted(loss,i,d,true);
                    for (int k=0;k<width;++k) {
                        sum[k]=(sum[k]+35)/36;
                        loss[k]=sub(loss[k],sum[k]);
                    }
                    store(i,d-1,loss,0);
                }
            }
            report("undisclosed_moves",d);
        }
    }
    void run(const std::string& path) {
        std::string tmp=path+".part";
        std::ofstream f;
        f.exceptions(std::ios::failbit|std::ios::badbit);
        f.open(tmp,std::ios::binary);
        std::ostringstream s;
        s<<"RPK2 "<<n<<' '<<depth<<' '<<times<<' '<<K<<' '<<data.digest;
        auto line=s.str();
        line.resize((line.size()+64)/64*64-1,' ');
        f<<line<<'\n';
        identify();
        packets();
        auto write=[&](){
            f.write(reinterpret_cast<const char*>(payload.data()),payload.size()*sizeof(Small));
            f.flush();
        };
        write();
        std::vector<PolicySet>().swap(policies);
        losses();
        write();
        f.close();
        fs::rename(tmp,path);
        internal::File file(path);
        std::cout<<"bytes "<<file.length<<" sha256 "<<file.hash()<<std::endl;
        report("saved",depth);
    }
};
#include "progressive.hpp"
} // namespace

int main(int argc,char** argv) try {
    if (argc!=6 && argc!=7) throw std::invalid_argument(
        "packets PROFILE SHA J T0 NEW_RPK | PROFILE SHA BITS T0 NEW_RPG MAX_DELAY");
    const int j=race::integer(argv[3]),t=race::integer(argv[4]);
    std::string path=argv[5];
    require(j>=0 && j<=20 && t>=2 && t<=limit,"use J=0..20 T0=2..32");
    require(!fs::exists(path) && !fs::exists(path+".part"),"archive already exists");
    race::internal::ProfileData base(argv[1],argv[2]);
    require(base.n==7 && !std::memcmp(base.file.raw,"RCP2",4),"need RCP2 with all policies");
    if (argc==7) {
        const int d=race::integer(argv[6]);
        require(j>0 && j<=12 && d>=0 && d<=4 && (1+j*(d+1))*(t+1)<=maximum_columns,
                "progressive geometry unsupported");
        Progressive(base,j,t,d).save(path);
    } else Builder(base,j,t).run(path);
    return 0;
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';return 1;
}
