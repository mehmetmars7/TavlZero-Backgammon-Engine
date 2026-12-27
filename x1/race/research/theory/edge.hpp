// Product or certified interval at the single overlapping finish deadline.
// See Maths-and-Game-Theory-of-Backgammon/Races/Tails.md. Inputs to Edge must be valid separated races. The caller
// owns the engine and may reuse its caches, serially and non-reentrantly.
#pragma once
#include "earliest.hpp"
#include <optional>

namespace race_theory {
class Edge {
public:
    using Wide=__uint128_t;
    using Check=Earliest::Check;
    struct Band {
        Wide lo,hi;
        int exponent;      // denominator 36^exponent
    };
    struct Decision {
        Layout leave;
        bool strict;       // false means weakly maximizing, ties possible
    };
    struct Survival {
        Wide least,safe;   // denominators 36^(g-1)
    };
    using TailHint=std::function<std::optional<Survival>(Layout)>;
private:
    struct TailLimit {};
    class Failures {
        struct Child { Layout z; int g; };
        struct Frame {
            Moves menu;
            std::vector<Child> visits;
        };
        std::array<Frame,16> stack;
        std::unordered_map<Layout,Survival,Hash> memo;
        Check check;
        std::size_t capacity;
        static Wide total(int k) {
            Wide value=1;
            while (k-->0) value*=36;
            return value;
        }
        // k is a remaining deadline. For g=k+1 compute both unrestricted
        // failures and failures under the extra constraint to finish at
        // k+1. For g>k+1 only the unrestricted result will be used.
        Survival visit(Layout y,int k,int g) {
            if (g<=k) return {0,0};
            if (!k) return {1,1};
            auto key=y+(Layout(k)<<96);
            if (auto it=memo.find(key);it!=memo.end()) return it->second;
            if (check) check();
            if (memo.size()>=capacity) throw TailLimit();
            auto &fr=stack[k];
            Survival sum{0,0};
            const Wide all=total(k-1),minimum=Wide(1)<<(k-1);
            for (auto dice:rolls) {
                fr.visits.clear();
                const auto &menu=fr.menu.generate(y,dice,[this]{ if (check) check(); });
                for (Layout z:menu) {
                    auto t=timing(z);
                    int d=t.guaranteed();
                    if (d<k) { fr.visits.clear(); break; }
                    fr.visits.push_back({z,d});
                }
                if (fr.visits.empty()) continue;
                bool fast=false;
                Survival best{all,all};
                for (auto c:fr.visits) if (c.g==k) {
                    fast=true;
                    auto below=visit(c.z,k-1,c.g);
                    best.least=std::min(best.least,below.least);
                    best.safe=std::min(best.safe,below.safe);
                    if (best.safe==minimum) break;
                }
                if (g==k+1 && !fast) throw std::logic_error("missing safe reply");
                if (best.least>minimum) {
                    for (auto c:fr.visits) if (c.g>k) {
                        auto below=visit(c.z,k-1,c.g);
                        best.least=std::min(best.least,below.least);
                        if (best.least==minimum) break;
                    }
                }
                sum.least+=best.least*dice.weight;
                sum.safe+=(g==k+1?best.safe:best.least)*dice.weight;
            }
            if (sum.least<(minimum<<1) || sum.safe<sum.least || sum.safe>36*all)
                throw std::logic_error("tail bounds");
            if (memo.size()>=capacity) throw TailLimit();
            memo.emplace(key,sum);
            return sum;
        }
    public:
        Failures(std::size_t capacity,Check budget)
            : check(std::move(budget)),capacity(capacity) {}
        Survival solve(Layout y,int g) {
            if (g<1 || g>16) throw std::invalid_argument("tail requires 1 <= g <= 16");
            return visit(y,g-1,g);
        }
        std::size_t size() const { return memo.size(); }
    };
    Check check;
    Earliest start;
    Failures end;
    TailHint hint;
    Survival finish(Layout y,int g) {
        if (hint) if (auto r=hint(y)) return *r;
        return end.solve(y,g);
    }
    std::optional<Decision> choose(Layout x,Layout y,int a,int b) {
        const int g=timing(y).guaranteed();
        Moves legal;
        const auto &moves=legal.generate(x,{a,b,1},[this]{ if (check) check(); });
        if (moves.size()==1) return Decision{moves.front(),true};
        if (!moves.front()) return Decision{0,false};
        int active=0;
        Layout possible=0;
        for (auto z:moves) {
            int e=timing(z).earliest();
            if (e<g-1) return {};
            if (e==g-1) { ++active; possible=z; }
        }
        if (!active) return Decision{moves.front(),false};
        if (active==1) return Decision{possible,true};
        Layout winner=0;
        Earliest::Count best=0,runner=0;
        for (auto z:moves) if (timing(z).earliest()==g-1) {
            auto n=start.count(z);
            if (n>best) { runner=best; best=n; winner=z; }
            else runner=std::max(runner,n);
        }
        // Exact finite check in points.cpp for every home layout.
        if (highest(y)<=6) return Decision{winner,best>runner};
        auto [least,safe]=finish(y,g);
        if (best*least<runner*safe) return {};
        return Decision{winner,best*least>runner*safe};
    }
public:
    explicit Edge(std::size_t max_states=100'000,Check budget={},
                  Earliest::Hint source={},TailHint tail={})
        : check(std::move(budget)),start(max_states,check,std::move(source)),
          end(max_states,check),hint(std::move(tail)) {}
    std::size_t starts() const { return start.states(); }
    std::size_t tails() const { return end.size(); }
    std::optional<Survival> survival(Layout y) {
        try {
            if (check) check();
            return finish(y,timing(y).guaranteed());
        } catch (const TailLimit &) { return {}; }
    }
    std::optional<Band> evaluate(Layout x,Layout y,bool first) {
        if (check) check();
        if (!x && !y) throw std::invalid_argument("double terminal");
        if (!x) return Band{1,1,0};
        if (!y) return Band{0,0,0};
        const int e=timing(x).earliest(), g=timing(y).guaranteed();
        if (e>g-1+first) return Band{0,0,0};
        if (e<g-1+first) return {};
        try {
            auto [least,safe]=finish(y,g);
            auto n=start.count(x);
            return Band{n*least,n*safe,e+g-1};
        } catch (const TailLimit &) { return {}; }
          catch (const Earliest::Limit &) { return {}; }
    }
    std::optional<Decision> pick(Layout x,Layout y,int a,int b) {
        if (!x || !y || a<1 || a>6 || b<1 || b>6)
            throw std::invalid_argument("invalid edge decision");
        try {
            return choose(x,y,a,b);
        } catch (const TailLimit &) { return {}; }
          catch (const Earliest::Limit &) { return {}; }
    }
};
} // namespace race_theory
