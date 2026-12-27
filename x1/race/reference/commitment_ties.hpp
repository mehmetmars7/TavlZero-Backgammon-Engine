// Complete optimality classifications within the point-four policy domain.
// The caller must supply legal leaves.
#pragma once
#include "commitment_book.hpp"

namespace reference::commitment {
namespace detail {
inline constexpr std::uint32_t classes[] = {
#include "commitment_classes.inc"
};
static_assert(sizeof(classes)==3876*4);

inline constexpr auto combinations = [] {
    std::array<std::array<std::uint16_t,5>,20> c{};
    c[0][0]=1;
    for (unsigned n=1;n<c.size();++n) {
        c[n][0]=1;
        for (unsigned k=1;k<=4;++k)
            c[n][k]=std::uint16_t(c[n-1][k]+c[n-1][k-1]);
    }
    return c;
}();

// Count all smaller nibble boards, processing the high digits first.
inline std::uint32_t classify(__uint128_t board) {
    if (board>=65536) return 0;
    unsigned n=15,rank=0;
    for (int p=4;p>0;--p) {
        unsigned c=(unsigned(board)>>(4*p-4)) & 15;
        if (c>n) return 0;
        rank+=combinations[n+p][p]-combinations[n-c+p][p];
        n-=c;
    }
    return classes[rank];
}
} // namespace detail

// True is optimal, false is strictly worse, empty is outside the book.
inline std::optional<bool> eligible(__uint128_t mover,__uint128_t opponent,
                                    int a,int b,__uint128_t candidate) {
    auto best=pick(mover,opponent,a,b);
    if (!best) return {};
    auto selected=detail::classify(*best), rival=detail::classify(candidate);
    if (!selected || !rival) return {};
    int blocks=0,pips=0,n=0;
    for (int i=0;opponent;++i,opponent>>=4) {
        const int m=int(opponent&15);
        blocks+=m*(i/6+1);
        pips+=m*(i+1);
        n+=m;
    }
    const int e=(blocks+3)/4;
    const int z=int(selected&31),v=int(rival&31);
    if (z<e || v<e) return v<e;
    if (n<=2 && pips<=3) return true;
    if (z!=v) return false;
    if (z==e) return (selected>>17)==(rival>>17);
    return ((selected>>5)&4095)==((rival>>5)&4095);
}
} // namespace reference::commitment
