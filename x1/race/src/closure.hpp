#pragma once
#include "race/solver.hpp"
#include <numeric>

namespace race::internal {
// All action intervals must already be closed under the edges. Starting at
// the vector of upper endpoints, clamp a chosen score to its minimum and
// propagate again. The result is the largest feasible vector with that
// fixed score. No simplex or rational division is needed.
class Closure {
    const Result& game;
    using Index=size_t;
    const Index n;
    std::vector<Index> order, pending, wave, stamp, queued;
    std::vector<std::vector<const Advantage*>> arcs;
    std::vector<Int> cap;
    Int alternative;
public:
    explicit Closure(const Result& g):game(g),n(g.actions.size()),order(n),
            stamp(n,n),queued(n,n),arcs(n),cap(n) {
        for (const auto& e:game.advantages) {
            if (e.a>=n || e.b>=n || e.a==e.b)
                throw std::logic_error("invalid closure edge");
            arcs[e.a].push_back(&e);
        }
        std::iota(order.begin(),order.end(),0);
        std::sort(order.begin(),order.end(),[&](Index i,Index j){
            return g.actions[i].win.hi>g.actions[j].win.hi;
        });
    }
    // Repeated starts are permitted, stamps are reset by walking the cells
    // actually touched. 'reached' is also useful for finding the best rival.
    std::vector<Index> reached;
    void clamp(Index i) {
        for (auto j:reached) stamp[j]=n;
        reached.clear();
        reached.push_back(i);
        const auto& a=game.actions[i];
        stamp[i]=i;
        cap[i]=a.win.lo;
        if (a.win.lo==a.win.hi || arcs[i].empty()) return;
        pending.clear();
        pending.push_back(i);
        for (Index k=0; !pending.empty(); ++k) {
            if (k>=n) throw std::logic_error("impossible closure cycle");
            wave.clear();
            for (auto z:pending) for (auto* e:arcs[z]) {
                auto j=e->b;
                const auto& u=game.actions[j].win;
                const auto& old=stamp[j]==i ? cap[j] : u.hi;
                alternative=cap[z]-e->lower;
                if (alternative>=old) continue;
                if (alternative<u.lo) throw std::logic_error("inconsistent closure bounds");
                if (stamp[j]!=i) {
                    stamp[j]=i;
                    reached.push_back(j);
                }
                swap(cap[j],alternative);
                if (queued[j]!=k) {
                    queued[j]=k;
                    wave.push_back(j);
                }
            }
            for (Index j:wave) queued[j]=n;
            pending.swap(wave);
        }
    }
    const Int& upper(Index i,Index j) const {
        return stamp[j]==i ? cap[j] : game.actions[j].win.hi;
    }
    Int risk(Index i,Result& b) {
        clamp(i);
        const auto& low=game.actions[i].win.lo;
        Int other=-denominator();
        for (Index j:reached) if (i!=j) {
            if (cap[j]<low) b.actions[j].survivor=false;
            if (cap[j]>other) other=cap[j];
        }
        for (Index j:order) if (stamp[j]!=i) {
            if (b.actions[j].win.hi>other) other=b.actions[j].win.hi;
            break;
        }
        return other-low;
    }
    Int lower_difference(Index i,Index j) {
        clamp(i);
        return game.actions[i].win.lo-upper(i,j);
    }
};

inline void close_risks(Result& b) {
    Closure graph(b);
    Int best_lower=0;
    for (const auto& a:b.actions) best_lower=std::max(best_lower,a.win.lo);
    for (auto& a:b.actions) a.survivor=a.win.hi>=best_lower;
    size_t pick=0;
    bool strict=false;
    for (size_t i=0;i<b.actions.size();i++) {
        Int worst=graph.risk(i,b);
        auto& a=b.actions[i];
        a.regret=worst>0 ? worst : Int(0);
        const auto& u=b.actions[pick];
        if (!i || a.regret<u.regret || (a.regret==u.regret &&
            (a.win.lo>u.win.lo || (a.win.lo==u.win.lo && a.win.hi>u.win.hi)))) {
            pick=i;
            strict=worst<0;
        }
    }
    b.chosen=pick;
    b.win=b.pick().win;
    b.regret=b.pick().regret;
    b.ties.clear();
    if (strict) b.status=Status::PROVEN_UNIQUE;
    else if (!b.regret) {
        for (size_t j=0;j<b.actions.size();j++) if (j!=pick && !b.actions[j].regret)
            b.ties.push_back(b.actions[j].move.leave);
        b.status=b.ties.empty() ? Status::PROVEN_OPTIMAL : Status::PROVEN_TIE;
    } else b.status=b.regret==denominator() ? Status::UNRESOLVED :
                                             Status::BOUNDED_APPROXIMATION;
}
} // namespace race::internal
