#pragma once
// Canonical full turns. A path is emitted once per distinct legal leave.
//
#include <type_traits>
#include "board.hpp"

namespace race::canonical {
namespace detail {
template<class Item> struct Builder {
    std::vector<Item> out;
    Play path;

    inline void step(int i,int s,int d) {
        if constexpr (std::is_same_v<Item,Play>)
            path.path[i]={uint8_t(s),uint8_t(std::max(0,s-d)),uint8_t(d)};
    }
    inline void emit(Board x,int k) {
        if constexpr (std::is_same_v<Item,Play>) {
            path.used=k;
            path.leave=x;
            out.push_back(path);
        } else out.push_back(x);
    }
    static Board moved(Board x,int s,int d) {
        return x-unit(s)+(s>d ? unit(s-d) : 0);
    }
    // All remaining moves bear off the highest man, or the outcome
    // is independent of order. Greedy gives a legal representative.
    void forced(Board x,int d,int e,int n) {
        int used=0;
        while (used<n && x) {
            const int s=top(x);
            step(used++,s,d);
            x=moved(x,s,d);
            d=e;
        }
        emit(x,used);
    }
    template<int k> void full(Board x,int cap,int d) {
        const int min_src=d+(x>=unit(7));
        Board choices=x&(unit(cap+1)-1)&~(unit(min_src)-1);
        while (choices) {
            const int s=top(choices);
            step(k,s,d);
            Board y=moved(x,s,d);
            if constexpr (k<3) full<k+1>(y,s,d);
            else emit(y,4);
            choices&=unit(s)-1;
        }
    }
    void doubles(Board x,int d) {
        int budget=0;
        for (Board b=x;b;) {
            int s=top(b);
            if (s<d) break;
            budget+=(s/d)*count(b,s);
            if (budget>4) {
                full<0>(x,top(x),d);
                return;
            }
            b&=unit(s)-1;
        }
        forced(x,d,d,4);
    }
    template<bool larger_first> void order(Board x,int d,int e) {
        const int h=top(x);
        // A legal source is any full step (including exact bearoffs
        // when home), or the furthest man for an oversized die.
        Board first=h<d ? unit(h) : x&~(unit(d+(h>6))-1);
        while (first) {
            const int s=top(first);
            first&=unit(s)-1;
            const Board y=moved(x,s,d);
            if (!y) continue; // one man, high die alone, use both instead
            const int m=top(y);
            Board second=m<e ? unit(m) : y&~(unit(e+(m>6))-1);
            second&=unit(s+1)-1;
            // Equal sources: larger face first. A chain taking both
            // dice on one man: smaller face first. See the uniqueness proof.
            if constexpr (larger_first) {
                if (s>d) second&=~(15*unit(s-d));
            } else second&=unit(s)-1;
            step(0,s,d);
            while (second) {
                const int t=top(second);
                second&=unit(t)-1;
                step(1,t,e);
                emit(moved(y,t,e),2);
            }
        }
    }
    std::vector<Item> generate(Board x,Roll r) {
        const int a=std::min(r.a,r.b),b=std::max(r.a,r.b);
        if (a==b) doubles(x,a);
        else if (top(x)<=a) forced(x,b,a,2);
        else {
            out.reserve(12);
            order<true>(x,b,a);
            order<false>(x,a,b);
            if constexpr (std::is_same_v<Item,Play>)
                std::sort(out.begin(),out.end(),[](const Play& l,const Play& r){return l.leave<r.leave;});
            else std::sort(out.begin(),out.end());
        }
        if (out.empty()) throw std::logic_error("missing legal turn");
        return std::move(out);
    }
};
} // namespace detail

inline std::vector<Play> plays(Board x,Roll r) {
    r.validate();
    if (!x || top(x)>23 || men(x)>15) throw std::invalid_argument("invalid live layout");
    return detail::Builder<Play>().generate(x,r);
}
// Internal hot path with a validated nonempty layout and a roll from race::rolls.
inline std::vector<Board> leaves(Board x,Roll r) {
    return detail::Builder<Board>().generate(x,r);
}
} // namespace race::canonical
