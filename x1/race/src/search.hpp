#pragma once
#include "profiles.hpp"

namespace race::internal {
namespace pf=race::profile;
using pf::Band;
using pf::Score;
using pf::View;

inline Score floor36(Score s) { return (s-(s<0?35:0))/36; }
inline Score ceil36(Score s) { return (s+(s>0?35:0))/36; }

struct MemoBand {
    Board x=0,y=0;
    Band value;
    unsigned kind=0;
};

// Full keys are always compared. A hit must have precisely the requested
// depth and portfolio size, so a replay of the recorded depth suffices.
// Interrupted parents never publish an entry.
struct ProfileCache {
    std::vector<MemoBand> table;
    struct Row {
        Board key=0;
        std::optional<View> view;
    };
    std::vector<Row> rows;
    explicit ProfileCache(size_t n):table(n),rows(std::max(size_t(1),n/2)) {}
    void clear() {
        for (auto& x:table) x.kind=0;
        for (auto& x:rows) x.key=0;
    }
    MemoBand* slot(Board x,Board y,unsigned kind) {
        if (table.empty()) return nullptr;
        const uint64_t h=PairHash{}({x,y})^(kind*0x9e3779b97f4a7c15ull);
        return &table[h%table.size()];
    }
};

struct Cut {
    Board z=0;
    Band v;
};

template<class Host> class Search {
    Host& env;
    int policies;

    unsigned key(int depth,int shift,int policies) const {
        // Signal corrections change the adaptive game bound only, not
        // the fixed terminal utility. Keep either cache use unambiguous.
        if (shift<0) policies+=env.limits.signal_depth*8+32*__builtin_ctz(env.limits.signal_pack);
        const unsigned tables=(shift<0 && env.limits.search_tables) ? 0x80000000u : 0;
        const unsigned delayed=(shift>=0 && env.limits.packet_utility) ? 0x40000000u : 0;
        return delayed|tables|unsigned((policies<<24)|((shift+1)<<12)|(depth+1));
    }

    Band store(MemoBand* slot,Board x,Board y,unsigned k,Band v) {
        if (slot) *slot={x,y,v,k};
        return v;
    }

public:
    explicit Search(Host& h):env(h),policies(h.limits.policies) {}
    View row(Board x) {
        const auto v=env.profile(x);
        if (!v) throw std::logic_error("profile family is not closed");
        return *v;
    }

    // Base scores use the same 2^96 scale as the integer dot products.
    Band base(Board x,Board y,View a,View b) {
        if (!y) return {0,0};
        if (!x) return {pf::one,pf::one};
        const auto k=key(0,-1,policies);
        auto* s=env.profile_cache.slot(x,y,k);
        if (s && s->kind==k && s->x==x && s->y==y) {
            ++env.stats.hits;
            return s->value;
        }
        ++env.stats.evaluations;
        Band v=env.correct(x,y,a,b,pf::evaluate(a,b,true,policies));
        if (env.limits.search_tables && !v.exact()) {
            for (const auto& t:env.tables) if (const auto q=t->band(x,y)) {
                ++env.stats.table_hits;
                v.tighten(*q);
                if (v.exact()) break;
            }
        }
        return store(s,x,y,k,v);
    }
    Band base(Board x,Board y) {
        if (!y) return {0,0};
        if (!x) return {pf::one,pf::one};
        return base(x,y,row(x),row(y));
    }

    // Same key and value as value(x,y,1). The caller may reuse a
    // prepared x menu across y's. The supplied step tightens the base
    // interval with one whole Bellman turn, or throws on interruption.
    template<class Step>
    Band shared_turn(Board x,Board y,View a,View b,Step step) {
        if (!x || !y) return base(x,y,a,b);
        const auto k=key(1,-1,policies);
        auto* s=env.profile_cache.slot(x,y,k);
        if (s && s->kind==k && s->x==x && s->y==y) {
            ++env.stats.hits;
            return s->value;
        }
        env.visit();
        ++env.stats.scalar_nodes;
        Band v=base(x,y,a,b);
        if (!v.exact()) step(v);
        return store(s,x,y,k,v);
    }

    // The scalar Bellman operator is inclusion monotone. Recurse only
    // where the base lower bound can beat the best known upper bound.
    Band value(Board x,Board y,int depth) {
        if (!x || !y || !depth) return base(x,y);
        const auto k=key(depth,-1,policies);
        auto* s=env.profile_cache.slot(x,y,k);
        if (s && s->kind==k && s->x==x && s->y==y) {
            ++env.stats.hits;
            return s->value;
        }
        env.visit();
        ++env.stats.scalar_nodes;
        const View a=row(x),b=row(y);
        Band v=base(x,y,a,b);
        if (v.exact()) return v;
        auto m=env.moves(x);
        Score low=0,high=0;
        std::vector<Cut> cuts;
        for (int r=0;r<21;++r) {
            env.check();
            auto& opts=m->list[r];
            if (!opts.front()) continue; // Q=1 for an immediate own win
            Score lo=pf::one,hi=pf::one;
            cuts.clear();
            int count=0;
            for (Board z:opts) {
                const auto c=base(y,z,b,row(z));
                lo=std::min(lo,c.lo);
                hi=std::min(hi,c.hi);
                if (depth>1 && c.lo<=hi) cuts.push_back({z,c});
                if (!hi) break;
                if (++count%32==0) env.check();
            }
            if (depth>1 && lo<hi) {
                lo=hi;
                for (auto& c:cuts) {
                    if (c.v.lo>=hi) continue;
                    if (!c.v.exact()) c.v=value(y,c.z,depth-1);
                    hi=std::min(hi,c.v.hi);
                    lo=std::min(lo,c.v.lo);
                }
            }
            low+=rolls[r].weight()*lo;
            high+=rolls[r].weight()*hi;
        }
        v.tighten({pf::one-ceil36(high),pf::one-floor36(low)});
        return store(s,x,y,k,v);
    }

    // Best commitment against the deadline weights of a fixed y.
    // 'shift' is 1-first + elapsed own turns. In the terminal state
    // the utility is 1-F_y(shift-1). A partially explored tree always
    // terminates in one whole feasible policy or an exact terminal.
    Band utility(Board x,Board y,int shift,int depth) {
        const auto k=key(depth,shift,policies);
        auto* s=env.profile_cache.slot(x,y,k);
        if (s && s->kind==k && s->x==x && s->y==y) {
            ++env.stats.hits;
            return s->value;
        }
        const View b=row(y);
        if (!x) {
            const Score u=Score(pf::unit-b.get(0,shift-1))*pf::unit;
            return {u,u};
        }
        const View a=row(x);
        if (shift+a.e>b.h) return {0,0};
        if (shift+a.h<=b.e) return {pf::one,pf::one};
        ++env.stats.evaluations;
        Band v;
        v.lo=pf::guarantee(a,b,shift,policies);
        if (env.limits.packet_utility) {
            // The full-disclosure optimum need not bound a corrected
            // guarantee. Use the game against a fixed opposing policy
            // as the optimistic ceiling, with the elapsed offset.
            v.lo+=env.shifted_gain(x,y,shift);
            v.hi=pf::one-pf::guarantee(b,a,1-shift,policies);
        } else {
            Score ideal=0;
            pf::Num prev=0;
            for (int t=b.e;t<=b.h;++t) {
                const auto q=b.get(0,t);
                ideal+=Score(q-prev)*a.get(0,t-shift);
                prev=q;
            }
            v.hi=ideal;
        }
        if (v.lo>v.hi) throw std::logic_error("infeasible policy cut");
        if (depth==0 || v.exact()) return store(s,x,y,k,v);
        env.visit();
        ++env.stats.policy_nodes;
        const auto m=env.moves(x);
        Score low=0,high=0;
        for (int r=0;r<21;++r) {
            env.check();
            Score l=0,h=0;
            int count=0;
            for (Board z:m->list[r]) {
                if (++count%32==0) env.check();
                if (depth>1 && l>0) {
                    auto prior=utility(z,y,shift+1,0);
                    if (prior.hi<=l) continue;
                }
                auto c=utility(z,y,shift+1,depth-1);
                l=std::max(l,c.lo);
                h=std::max(h,c.hi);
                if (l==pf::one) break;
            }
            low+=rolls[r].weight()*l;
            high+=rolls[r].weight()*h;
        }
        // A child certificate may disclose more than the parent. Keep
        // the independent option of stopping *here* and using the
        // current packet. high bounds the expand branch only.
        const Score child=ceil36(high);
        v.tighten({floor36(low),env.limits.packet_utility ? std::max(v.lo,child) : child});
        return store(s,x,y,k,v);
    }
};
} // namespace race::internal
