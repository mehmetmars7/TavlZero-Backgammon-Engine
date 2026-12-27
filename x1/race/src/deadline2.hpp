#pragma once
#include "timing.hpp"

namespace race::internal::second_clock {
constexpr std::array<std::array<int,9>,18> blocks() {
    // counts[h][r] includes off and allows up to r blocks.
    std::array<std::array<int,9>,18> counts{};
    for (int b=0;b<=8;++b) counts[0][b]=1;
    for (int h=1;h<=17;++h) for (int b=0;b<=8;++b) {
        int cost=(h+5)/6;
        counts[h][b]=counts[h-1][b]+(b>=cost?counts[h][b-cost]:0);
    }
    return counts;
}
inline constexpr auto sizes=blocks();
inline constexpr uint8_t response[]={
#include "response_bit.inc"
};
static_assert(sizes[17][8]-sizes[17][4]==20292 && sizeof(response)==2537);

// Y has earliest finish 2 and highest point <=17. Rank the 20,292
// descending tuples in ordinary lexical order with prefixes first.
inline int ordinal(Board y) {
    int index=0,spent=0;
    for (int h=top(y);h;h=top(y)) {
        if (h>17 || spent>=8) throw std::logic_error("response-bit board");
        index+=sizes[h-1][8-spent]-(spent>4?0:sizes[h-1][4-spent]);
        spent+=(h+5)/6;
        y-=unit(h);
    }
    if (spent<5 || spent>8 || index>=20292) throw std::logic_error("response-bit index");
    return index;
}

// Compare a leave with a two-turn guarantee and 5 winning initial
// rolls against one of the three slower leaves. Return +1 if the
// slower leave is strictly better, -1 if strictly worse, 0 to abstain.
inline int better(Board slow,Board y) {
    if (top(y)>18 || duration(y).earliest()!=2) return 0;
    if (slow==unit(4)+unit(3) || slow==unit(5)+unit(2)) return 1;
    if (slow!=2*unit(4) || top(y)>17) return 0;
    const int i=ordinal(y);
    return ((response[i/8]>>(i%8))&1)?1:-1;
}
} // namespace race::internal::second_clock
