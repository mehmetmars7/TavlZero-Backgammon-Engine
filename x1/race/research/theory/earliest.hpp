// Exact numerator for winning on the earliest possible own turn.
// The denominator 36^e is implicit. See Maths-and-Game-Theory-of-Backgammon/Races/Tails.md for bounds and proof.
#pragma once
#include "layouts.hpp"
#include "dequant.hpp"
#include <functional>

namespace race_theory {
struct Earliest {
    struct Limit : std::length_error { Limit() : std::length_error("earliest cache budget") {} };
    using Count=std::uint64_t;
    using Check=std::function<void()>;
    // Return a decoded RCP deadline upper bound at the requested turn.
    using Hint=std::function<std::optional<Count>(Layout,int)>;
    static constexpr Count power(int n,int e) {
        Count v=1;
        while (e-->0) v*=n;
        return v;
    }
    static constexpr Count bound(int e,int slack) {
        return power(6,e)+(slack>=2 && e?30*e*power(6,e-1):0);
    }
    static int blocks(Layout x) {
        int b=0;
        while (x) {
            int d=highest(x),n=int(x/point(d));
            b+=n*((d+5)/6);
            x-=n*point(d);
        }
        return b;
    }

private:
    // The high bits of a transient key count remaining wasted die moves.
    // Every board has distances at most 23 and fits in 92 low bits.
    static constexpr int shift=96;
    static constexpr Layout mask=(Layout(1)<<shift)-1;
    static constexpr Layout slack_unit=Layout(1)<<shift;
    static void advance(std::vector<Layout> &out,Layout node,int die) {
        Layout x=node&mask;
        int hi=highest(x);
        if (!x) {
            if (node>=slack_unit) out.push_back(node-slack_unit);
            return;
        }
        if (hi<die) {
            out.push_back(node-point(hi));
            return;
        }
        for (int d=die+(hi>6);d<=hi;++d) if (x&(15*point(d))) {
            bool miss=(d-1)%6>=die;
            if (miss && node<slack_unit) continue;
            out.push_back(node-point(d)+(d>die?point(d-die):0)-(miss?slack_unit:0));
        }
    }
    struct Frame {
        std::vector<Layout> left,right;
        const std::vector<Layout> &next(Layout x,Roll r,int slack,const Check &check) {
            left.clear();
            right.clear();
            if (r.a!=r.b) {
                if (slack<2) return right;
                auto both=[&](int a,int b) {
                    left.clear();
                    advance(left,x+Layout(slack-2)*slack_unit,a);
                    for (auto z:left) advance(right,z,b);
                };
                both(r.a,r.b);
                both(r.b,r.a);
                deduplicate(right);
            } else {
                right.push_back(x+Layout(slack)*slack_unit);
                for (int k=0;k<4;++k) {
                    left.swap(right);
                    right.clear();
                    for (std::size_t j=0;j<left.size();++j) {
                        if (check && j && !(j%64)) check();
                        advance(right,left[j],r.a);
                    }
                    if (right.empty()) break;
                    deduplicate(right);
                }
            }
            return right;
        }
    };
    std::array<Frame,16> stack;
    std::unordered_map<Layout,Count,Hash> memo;
    Check check;
    std::size_t capacity;
    Hint hint;
    std::uint64_t links=0;
    Count visit(Layout x,int e,int slack) {
        if (!x) return 1;
        if (auto it=memo.find(x);it!=memo.end()) return it->second;
        if (check) check();
        if (hint) if (auto q=hint(x,e)) {
            auto n=Dequant::upper(*q,e,true);
            if (n) {
                if (!*n || *n>bound(e,slack)) throw std::logic_error("invalid RCP earliest");
                return *n;
            }
        }
        if (memo.size()>=capacity) throw Limit();
        Count total=0;
        auto &frame=stack[e];
        for (auto r:rolls) {
            if (slack<2 && r.a!=r.b) continue;
            const auto &m=frame.next(x,r,slack,check);
            links+=m.size();
            Count best=0;
            for (Layout node:m) {
                auto z=node&mask;
                int spare=int(node>>shift);
                if ((z==0)!=(e==1)) throw std::logic_error("earliest depth");
                best=std::max(best,visit(z,e-1,spare));
            }
            total+=best*r.weight;
        }
        if (!total || total>bound(e,slack)) throw std::logic_error("earliest count");
        if (memo.size()>=capacity) throw Limit();
        memo.emplace(x,total);
        return total;
    }
public:
    explicit Earliest(std::size_t max_states=1'000'000,Check budget={},Hint source={})
        : check(std::move(budget)),capacity(max_states),hint(std::move(source)) {}
    Count count(Layout x) {
        auto meta=timing(x);
        if (meta.men>15 || highest(x)>23) throw std::invalid_argument("invalid board");
        return visit(x,meta.earliest(),4*meta.earliest()-meta.sixes);
    }
    std::size_t states() const { return memo.size(); }
    std::uint64_t edges() const { return links; }
    // Return all tied maximizers of F_z(t) when every leave e_z >= t.
    // The caller is responsible for the opposing deadline certificate.
    std::vector<Layout> best(Layout x,Roll dice,int t) {
        if (!x || dice.a<1 || dice.a>6 || dice.b<1 || dice.b>6 || t<0)
            throw std::invalid_argument("invalid earliest move");
        Moves gen;
        if (check) check();
        const auto &m=gen.generate(x,dice,[this]{if (check) check();});
        Count top=0;
        std::vector<Layout> chosen;
        for (auto z:m) {
            int e=timing(z).earliest();
            if (e<t) throw std::invalid_argument("earlier child needs a wider search");
            Count n=e==t?count(z):0;
            if (n>top) {chosen.clear();top=n;}
            if (n==top) chosen.push_back(z);
        }
        return chosen;
    }
};
} // namespace race_theory
