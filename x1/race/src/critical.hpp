#pragma once
// Exact one-sided evaluation of the remaining equality-of-clocks game.
// The compiler's universal X choices are checked by tests/check_critical.cpp.
#include "race/moves.hpp"
#include "timing.hpp"
#include <array>
#include <functional>
#include <map>
#include <sstream>
#include <unordered_map>

namespace race::internal::critical {
using Count=uint64_t;
using Score128=__uint128_t;
constexpr Count clock_scale(int d) {return d?36*clock_scale(d-1):1;}
inline Board key(Board x,Roll r) {
    return (x<<6)+8*std::min(r.a,r.b)+std::max(r.a,r.b);
}
inline void demand(bool success) {
    if (!success) throw std::invalid_argument("invalid frontier response program");
}

struct Gate {
    int d=0,n=0;
    Count u=0,w=0,a=0,b=0;
    std::array<int,3> child{};
    std::array<Count,3> scale{};
};

struct Root {
    int d=0;
    uint32_t risk=0,safe=0;
    Count a=0,b=0,c=0,scale=0;
    int id=0;
};

struct Answer {
    Count early=0,secondary=0;
    Score128 risk=0,safe=0;
    uint32_t winners=0;
    size_t states=0;
};

struct Program {
    std::array<Gate,74> gates{};
    std::map<Board,Root> roots;
    void read(std::istream& input) {
        std::string tag;
        int n,m;
        demand(bool(input>>tag>>n>>m) && tag=="RFG1" && n==73 && m==259);
        for (int i=1;i<=n;++i) {
            int j;
            auto& g=gates[i];
            demand(bool(input>>tag>>j>>g.d>>g.u>>g.w>>g.n) && tag=="G" && i==j);
            demand(g.d>=2 && g.d<=10 && g.n>=0 && g.n<=3);
            Score128 a=Score128(g.u)+g.w,b=g.w;
            for (int k=0;k<g.n;++k) {
                demand(bool(input>>g.child[k]>>g.scale[k]));
                demand(g.child[k]>=1 && g.child[k]<i && g.scale[k]);
                const auto& p=gates[g.child[k]];
                demand(p.d+1==g.d);
                a+=Score128(p.a)*g.scale[k];
                b+=Score128(p.b)*g.scale[k];
            }
            demand(b && b<=a && a<=clock_scale(g.d));
            g.a=Count(a);
            g.b=Count(b);
        }
        for (int j=0;j<m;++j) {
            std::string layout;
            Roll r;
            Root z;
            demand(bool(input>>tag>>layout>>r.a>>r.b>>z.d>>z.risk>>z.safe
                              >>z.a>>z.b>>z.c>>z.scale>>z.id) && tag=="K");
            Board x=parse(layout);
            demand(top(x)>=4 && top(x)<=17 && r.a>=1 && r.a<=r.b && r.b<=6);
            demand(z.id>0 && z.id<=n && z.d>=5 && z.d<=10 && z.risk && z.safe &&
                   !(z.risk&(z.risk-1)) && !(z.risk&z.safe));
            const auto& g=gates[z.id];
            demand(g.d==z.d && z.a==Score128(z.scale)*g.a && z.b==Score128(z.scale)*g.b &&
                   z.b && z.a<z.c && z.c<=clock_scale(z.d));
            demand(roots.emplace(key(x,r),z).second);
        }
        demand(!(input>>tag) && input.eof());
    }
    const Root* lookup(Board x,Roll r) const {
        auto it=roots.find(key(x,r));
        return it==roots.end()?nullptr:&it->second;
    }
};

struct Capped {};
class Evaluator {
    // Each active gate belongs to exactly one clock. Only the ancestor
    // cone of the requested root enters the recursion, at most three
    // response numbers on any one clock.
    struct Partial {
        int count=0;
        std::array<int,3> id{};
    };
    struct Features {
        Count u=0,w=0;
        std::array<Score128,3> f{};
    };
    const Program& source;
    const Root& root;
    size_t limit,used=0;
    std::function<void()> visit;
    std::array<Partial,11> stages{};
    std::array<int,74> position{};
    std::unordered_map<Board,Features,BoardHash> values;
    std::unordered_map<Board,Count,BoardHash> deadlines;
    void include(int i) {
        if (position[i]>=0) return;
        const auto& g=source.gates[i];
        auto& a=stages[g.d];
        demand(a.count<3);
        position[i]=a.count;
        a.id[a.count++]=i;
        for (int j=0;j<g.n;++j) include(g.child[j]);
    }
    void charge() {
        if (used>=limit) throw Capped{};
        if (visit) visit();
        ++used;
    }
    Count early(Board y,int t) {
        if (t==1) return finish_one(y);
        if (auto it=values.find(y);it!=values.end()) return it->second.u;
        if (auto it=deadlines.find(y);it!=deadlines.end()) return it->second;
        charge();
        Count sum=0;
        int slack=4*t-duration(y).sixes;
        for (auto r:rolls) {
            if (r.a!=r.b && slack<2) continue;
            Count best=0;
            for (Board v:canonical::leaves(y,r))
                if (duration(v).earliest()==t-1)
                    best=std::max(best,early(v,t-1));
            sum+=r.weight()*best;
        }
        if (!sum) throw std::logic_error("empty earliest deadline");
        deadlines.emplace(y,sum);
        return sum;
    }
    Features solve(Board y,int d) {
        if (!y) {
            demand(!d);
            return {1,36,{}};
        }
        if (auto it=values.find(y);it!=values.end()) return it->second;
        charge();
        Features result;
        auto& use=stages[d];
        for (Roll r:rolls) {
            Features best;
            for (Board v:canonical::leaves(y,r)) {
                const int t=duration(v).earliest();
                Features p;
                if (t==d) {
                    p.w=early(v,d);
                    for (int j=0;j<use.count;++j) {
                        auto& g=source.gates[use.id[j]];
                        best.f[j]=std::max(best.f[j],Score128(g.b)*p.w);
                    }
                } else {
                    if (t+1!=d) throw std::logic_error("unexpected block change");
                    p=solve(v,t);
                    for (int j=0;j<use.count;++j) {
                        const auto& g=source.gates[use.id[j]];
                        Score128 amount=Score128(36)*g.u*p.u+Score128(g.w)*p.w;
                        for (int k=0;k<g.n;++k)
                            amount+=g.scale[k]*p.f[position[g.child[k]]];
                        best.f[j]=std::max(best.f[j],amount);
                    }
                }
                if (p.u>best.u || (p.u==best.u && p.w>best.w))
                    best.u=p.u,best.w=p.w;
            }
            result.u+=r.weight()*best.u;
            result.w+=r.weight()*best.w;
            for (int j=0;j<use.count;++j) result.f[j]+=r.weight()*best.f[j];
        }
        if (result.u==0 || 36*result.u>result.w || result.w>clock_scale(d+1))
            throw std::logic_error("invalid earliest response");
        values.emplace(y,result);
        return result;
    }
public:
    Evaluator(const Program& p,const Root& z,size_t budget,std::function<void()> poll={}):
            source(p),root(z),limit(budget),visit(std::move(poll)) {
        position.fill(-1);
        include(z.id);
    }
    Answer compute(Board y) {
        demand(duration(y).earliest()==root.d);
        auto z=solve(y,root.d);
        Score128 safe=Score128(36)*root.c*z.u;
        Score128 risk=root.scale*z.f[position[root.id]];
        uint32_t mask=(safe<=risk?root.safe:0)|(risk<=safe?root.risk:0);
        return {z.u,z.w,risk,safe,mask,used};
    }
};
} // namespace race::internal::critical
