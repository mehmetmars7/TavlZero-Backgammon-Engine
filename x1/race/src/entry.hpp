#pragma once
// Abstract the moment the last checker enters home. Retain the actual
// pending dice, a necessary lower bound on the entrant's distance, and
// an optional resource for the remaining number of outside die uses.
#include "profiles.hpp"
#include "capacity.hpp"

namespace race::entry {
namespace pf=race::profile;
using pf::Num;
using pf::View;
using pf::Score;
using pf::Band;
constexpr Num U=pf::unit;
constexpr int H=pf::max_turns;
constexpr int HOME=33;
constexpr int SUFFIX=54;
template<int N> struct Envelope {
    std::array<Num,N+1> upper{},lower{};
    bool present=false;
    Num up(int t) const { return t>N ? U : upper[t]; }
    Num down(int t) const { return t>N ? U : lower[t]; }
    void append(const Envelope& other) {
        if (!other.present) return;
        if (!present) { *this=other;return; }
        for (int t=0;t<=N;++t) {
            upper[t]=std::max(upper[t],other.upper[t]);
            lower[t]=std::min(lower[t],other.lower[t]);
        }
    }
    Num mean() const {
        Num a=0;
        for (Num m:lower) a+=U-m;
        return a;
    }
};
using Small=Envelope<HOME>;
using Curve=Envelope<H>;

// Just before the entry die the man is at 7 or farther. Thus at entry
// at least one man is >= 7-last. A mixed suffix has a single die. Two
// or three pending dice necessarily have the same face as the entry.
inline int key(int last,int repeats,int face) {
    if (!repeats) return last-1;
    if (repeats==1) return 6+(last-1)*6+face-1;
    return 42+(repeats-2)*6+last-1;
}
inline int earliest(int p,int S) { return std::max(1,(p-S+5)/6); }
struct Shape {
    int n=0,p=0,S=0,E=0;
    explicit Shape(Board x) {
        while (x) {
            int d=top(x);
            ++n;p+=d;S+=std::min(d,6);E+=(d-1)/6;
            x-=unit(d);
        }
    }
};

struct Access {
    const internal::ProfileData* home=nullptr;
    std::vector<const internal::ProfileData*> banks;
    std::optional<View> get(Board x) const {
        for (const auto* f:banks) if (auto v=f->get(x)) return v;
        return {};
    }
};

class Atlas {
    // buckets[n][54*q + key(last,pending,face)]
    std::array<std::vector<Small>,16> buckets;
    std::array<std::vector<Curve>,16> outside;
    void insert(int n,int q,int highest,int repeat,int face,const Small& bound) {
        auto* a=buckets[n].data()+SUFFIX*q;
        int lo=7-highest,hi=6;
        if (repeat>=2) { if (lo>face) return;lo=hi=face; }
        for (int d=lo;d<=hi;++d) a[key(d,repeat,face)].append(bound);
    }

    void init_home() {
        const Index index({15,6,0,false});
        const Steps steps(index);
        const int count=index.size();
        std::vector<Small> start(count),a(count),b(count);
        std::vector<Num> cost(count);
        for (int i=0;i<count;++i) {
            const auto x=index.v[i].key;
            const auto row=source.get(x);
            if (!row || row->h>HOME || !row->n)
                throw std::invalid_argument("entry requires all 15-man home profiles");
            start[i].present=true;
            for (int t=0;t<=HOME;++t) {
                start[i].upper[t]=row->get(0,t);
                start[i].lower[t]=row->get(1,t);
            }
            if (x) insert(men(x),pips(x),top(x),0,0,start[i]);
        }
        for (int die=1;die<=6;++die) {
            a=start;
            for (int k=1;k<=3;++k) {
                for (int i=0;i<count;++i) cost[i]=a[i].mean();
                for (int i=0;i<count;++i) {
                    const auto& row=steps.rows[i];
                    int best=steps.kids[row.at[die-1]];
                    auto& v=b[i];
                    v=a[best];
                    for (unsigned j=row.at[die-1]+1;j<row.at[die];++j) {
                        int z=steps.kids[j];
                        if (cost[z]<cost[best] || (cost[z]==cost[best] && z<best)) best=z;
                        for (int t=0;t<=HOME;++t) v.upper[t]=std::max(v.upper[t],a[z].upper[t]);
                    }
                    v.lower=a[best].lower;
                    Board x=index.v[i].key;
                    if (x) insert(men(x),pips(x),top(x),k,die,v);
                }
                a.swap(b);
            }
        }
    }

    template<class Prior>
    Curve average(int n,int p,int S,int E,Prior prior) const {
        const int h=std::min(H,(2*p+n+4)/6);
        Curve output;
        output.present=true;
        for (Roll r:rolls) {
            const int m=r.uses(),remaining=p-r.a-(m-1)*r.b;
            const int need=std::max(E-m,earliest(remaining,S));
            const Curve* cont=nullptr;
            if (remaining>=n+6*need) cont=&prior(remaining,need);
            Small home;
            if (E<=m && remaining<=S) {
                for (int order=0;order<r.weight();++order) {
                    int a=order?r.b:r.a,b=order?r.a:r.b;
                    for (int j=E;j<=m;++j) {
                        const int q=p-a-(j-1)*b;
                        if (q<n || q>S) continue;
                        home.append(bucket(n,q,key(j>1?b:a,m-j,b)));
                    }
                }
            }
            if (!cont && !home.present) {
                // A relaxed (p,E) state can itself be unreachable. Such
                // a branch must not exclude any genuine continuation.
                if (S==6*n && E==1) throw std::logic_error("empty outside entry");
                for (int t=1;t<h;++t) output.upper[t]+=r.weight()*U;
                continue;
            }
            const auto w=r.weight();
            for (int t=1;t<h;++t) {
                Num u=0,l=U;
                if (cont) { u=cont->upper[t-1];l=cont->lower[t-1]; }
                if (home.present) {
                    u=std::max(u,home.up(t-1));l=std::min(l,home.down(t-1));
                }
                output.upper[t]+=u*w;output.lower[t]+=l*w;
            }
        }
        for (int t=1;t<h;++t) {
            output.upper[t]=(output.upper[t]+35)/36;
            output.lower[t]/=36;
        }
        std::fill(output.upper.begin()+h,output.upper.end(),U);
        std::fill(output.lower.begin()+h,output.lower.end(),U);
        return output;
    }

public:
    Access source;
    explicit Atlas(const std::vector<std::unique_ptr<internal::ProfileData>>& banks) {
        for (const auto& f:banks) {
            source.banks.push_back(f.get());
            if (f->family.n==15 && f->family.distance>=6) source.home=f.get();
        }
        if (!source.home) throw std::invalid_argument("entry requires 15-man home profiles");
        for (int n=1;n<=15;++n) buckets[n].resize((6*n+1)*SUFFIX);
        init_home();
        for (int n=1;n<=15;++n) {
            auto& v=outside[n];
            v.resize(23*n+1);
            for (int p=n+6;p<=23*n;++p)
                v[p]=average(n,p,6*n,1,[&](int q,int) -> const Curve& {
                    return v[q];
                });
        }
    }
    const Small& bucket(int n,int q,int slot) const {
        return buckets[n][q*SUFFIX+slot];
    }
    const Curve& fast(int n,int p) const {
        return outside[n][p];
    }

    // Decreasing p and fixed n,S form a small DAG. Keep references stable
    // inside each query. The exact layout need not occur in the atlas.
    template<class Host>
    Curve restricted(Shape x,Host& host) const {
        if (!x.E) throw std::logic_error("home in outside bound");
        std::unordered_map<int,Curve> memo;
        auto rec=[&](auto&& self,int p,int e)->const Curve& {
            const int k=p*64+e;
            auto found=memo.find(k);
            if (found!=memo.end()) return found->second;
            host.visit();
            ++host.stats.entry_nodes;
            auto c=average(x.n,p,x.S,e,[&](int q,int f)->const Curve&{
                return self(self,q,f);
            });
            return memo.emplace(k,std::move(c)).first->second;
        };
        return rec(rec,x.p,x.E);
    }
};

// A two-row Q48 transient view. Row zero is an upper bound on the
// deadline envelope. Row one is a lower bound for a single legal policy.
struct Surface {
    Num words[2*(H+1)]{};
    int e=0,h=0;
    View view() const { return {nullptr,e,h,1,words}; }
    void set(Board x,const Curve& c,const internal::Curves& capacities) {
        auto time=timing(x);
        e=time.earliest; h=time.latest;
        if (!c.present || e<1 || h>H || h<e) throw std::logic_error("invalid entry duration");
        Num u=0,g=0;
        for (int t=e;t<h;++t) {
            Num a=std::min(c.upper[t],Num(capacities.f[t])<<17);
            // Any upper may be tightened retrospectively. A carried
            // lower bound remains a lower bound at later deadlines.
            g=std::max(g,c.lower[t]);
            if (u>a || g>a) throw std::logic_error("invalid entry band");
            words[2*(t-e)]=u=a;
            words[2*(t-e)+1]=g;
        }
    }
};

struct Side {
    std::optional<View> profile;
    Surface generated;
    View view() const { return profile ? *profile : generated.view(); }
};
inline Side quick(const Atlas& atlas,Board x,const internal::Curves& cap) {
    Side b;
    b.profile=atlas.source.get(x);
    if (!b.profile) {
        Shape u(x);
        if (!u.E) throw std::logic_error("missing home profile");
        b.generated.set(x,atlas.fast(u.n,u.p),cap);
    }
    return b;
}
} // namespace race::entry

namespace race::entry {
// Queue strategy before reaching a certified bank. A turn consists of
// advancing the nearest outsider on every die. Once all are home take
// exact bearoffs if possible and otherwise play the high man. Choose an
// entire order from the two alternatives using their continuation means.
inline Board queue_leave(Board x,Roll r,bool reverse) {
    for (int a=0;a<r.uses() && x;++a) {
        int d=(a==0)!=reverse ? r.a : r.b;
        int b=top(x);
        if (b>6) {
            b=7;
            while (!count(x,b)) ++b;
        } else if (count(x,d)) b=d;
        x-=unit(b);
        if (b>d) x+=unit(b-d);
    }
    return x;
}

struct Policy {
    std::array<Num,H+1> values{};
    Num mean=0;
    int h=0;
    void finish(int t) {
        h=t;
        mean=0;
        for (int i=0;i<h;++i) mean+=U-values[i];
        std::fill(values.begin()+h,values.end(),U);
    }
};
struct QueueRow {
    Board x=0;
    int d=0;
    Policy witness;
};
struct Projected {
    unsigned key=0;
    Curve value;
};
class Service {
    Atlas atlas;
    std::vector<QueueRow> memo;
    std::vector<Projected> projections;

    template<class Host>
    const Curve& restricted(Board x,Host& host) {
        const Shape s(x);
        const unsigned key=((s.n*346+s.p)*91+s.S)*64+s.E;
        auto& v=projections[(uint64_t(key)*2654435761u)%projections.size()];
        if (v.key!=key) v={key,atlas.restricted(s,host)};
        else ++host.stats.hits;
        return v.value;
    }
    template<class Host>
    Policy queue(Board x,int d,Host& host) {
        Policy out;
        if (auto a=atlas.source.get(x)) {
            for (int j=a->e;j<a->h;++j) out.values[j]=a->get(1,j);
            out.finish(a->h);
            return out;
        }
        const int h=timing(x).latest;
        if (!d) {
            const auto& c=atlas.fast(men(x),pips(x));
            std::copy_n(c.lower.begin(),h,out.values.begin());
            out.finish(h);
            return out;
        }
        d=std::min(h,d);
        auto& slot=memo[(BoardHash{}(x)+d*2654435761u)%memo.size()];
        if (slot.x==x && slot.d==d) {
            ++host.stats.hits;
            return slot.witness;
        }
        host.visit();
        ++host.stats.entry_nodes;
        for (Roll r:rolls) {
            host.check();
            Board z=queue_leave(x,r,false);
            auto best=queue(z,d-1,host);
            if (r.weight()==2) {
                Board w=queue_leave(x,r,true);
                if (z!=w) {
                    auto other=queue(w,d-1,host);
                    if (other.mean<best.mean) best=other;
                }
            }
            if (best.h>=h) throw std::logic_error("invalid queue child");
            for (int t=1;t<h;++t) out.values[t]+=best.values[t-1]*r.weight();
        }
        for (int t=1;t<h;++t) out.values[t]/=36;
        out.finish(h);
        slot={x,d,out};
        return out;
    }
    template<class Host>
    Side refined(Board x,int d,Host& host) {
        Side b;
        b.profile=atlas.source.get(x);
        if (!b.profile) {
            Curve c=restricted(x,host);
            if (d>0) c.lower=queue(x,d,host).values;
            b.generated.set(x,c,internal::capacity()(x));
        }
        return b;
    }
public:
    explicit Service(const std::vector<std::unique_ptr<internal::ProfileData>>& banks,
                     size_t slots)
        :atlas(banks),memo(std::max<size_t>(1,std::min<size_t>(slots,32768))),
         projections(std::max<size_t>(1,std::min<size_t>(slots/8,4096))) {}
    void clear() {
        for (auto& s:memo) s.x=0;
        for (auto& s:projections) s.key=0;
    }
    Band fast(Board x,Board y,const internal::Curves& cx,const internal::Curves& cy,
              int policies) const {
        const auto a=quick(atlas,x,cx),b=quick(atlas,y,cy);
        return pf::evaluate(a.view(),b.view(),true,policies);
    }
    template<class Host>
    Band next(Board x,Board y,int stage,Host& host) {
        constexpr int depths[]={0,0,0,1,2,4,8,16,H};
        if (stage<2 || stage>8) throw std::logic_error("entry stage");
        auto a=refined(x,depths[stage],host);
        auto b=refined(y,depths[stage],host);
        return pf::evaluate(a.view(),b.view(),true,host.limits.policies);
    }
};
} // namespace race::entry
