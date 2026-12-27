// One universally optimal known-roll play without traversing either tree.
#pragma once
#include <array>
#include <cstdint>
#include <optional>

namespace reference::commitment {
namespace detail {
// Row header = guarantee in top nibble, mover's packed layout in low
// three nibbles. The 21 children are ordered by high die then low die.
inline constexpr std::uint16_t actions[][22] = {
#include "commitment_data.inc"
};
static_assert(sizeof(actions) == 644 * 22 * 2);
inline constexpr auto index = [] {
    std::array<std::uint16_t,4096> map{};
    for (unsigned i=0; i<644; ++i) map[actions[i][0] & 4095] = std::uint16_t(i+1);
    return map;
}();
// Point-four rows use a separate clock word. Keys are strictly ascending.
inline constexpr std::uint16_t extended[][23] = {
#include "commitment_four.inc"
};
static_assert(sizeof(extended) == 2764 * 23 * 2);
}  // namespace detail

// Nibble boards count checkers from point one in the low four bits.
// The empty optional means unsupported, while a present zero wins now.
// This proves a best action and need not enumerate the tied alternatives.
inline std::optional<__uint128_t> pick(__uint128_t mover, __uint128_t opponent, int a, int b) {
    if (mover>=65536 || !opponent || a<1 || a>6 || b<1 || b>6) return {};
    const std::uint16_t *row;
    int k;
    if (mover<4096) {
        const auto id=detail::index[unsigned(mover)];
        if (!id) return {};
        row=detail::actions[id-1];
        k=row[0]>>12;
    } else {
        unsigned l=0, r=2764;
        while (l<r) {
            const unsigned mid=(l+r)/2;
            if (detail::extended[mid][0]<mover) l=mid+1;
            else r=mid;
        }
        if (l==2764 || detail::extended[l][0]!=mover) return {};
        row=detail::extended[l]+1;
        k=row[0];
    }
    const int high=mover>=4096 ? 4 : mover>=256 ? 3 : mover>=16 ? 2 : 1;
    if (opponent >> (4*(24-high))) return {};
    int blocks=0, n=0;
    for (int i=0; opponent; ++i, opponent>>=4) {
        const int count=int(opponent & 15);
        blocks+=count*(1+i/6);
        n+=count;
    }
    if (n>15 || (blocks+3)/4+2 < k) return {};
    const int larger=a>b ? a : b, smaller=a>b ? b : a;
    return row[larger*(larger-1)/2+smaller];
}
}  // namespace reference::commitment
