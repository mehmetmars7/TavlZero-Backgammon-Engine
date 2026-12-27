#pragma once
#include "race/board.hpp"
#include "../research/theory/finish.hpp"
#include <optional>

namespace race {
inline race_theory::Timing duration(Board x) {
    race_theory::Timing t;
    for (int d = 1; x; x >>= 4, ++d) if (x & 15) t.add(d, x & 15);
    return t;
}

inline std::optional<bool> certain(Board x, Board y) {
    if (!y) return false;
    if (!x) return true;
    const auto a = duration(x), b = duration(y);
    if (a.guaranteed() <= b.earliest()) return true;
    if (b.guaranteed() < a.earliest()) return false;
    return {};
}

// Number of ordered rolls which can remove all live checkers in one turn.
// A use of a repeated die d consumes exactly one unit of sum ceil(point/d).
// With two men and two unequal dice we must be able to match the larger
// checker to the larger die and the smaller to the smaller die.
inline int finish_one(Board x) {
    if (!x) return 36;
    int n = men(x);
    if (n > 4) return 0;
    int m = top(x), s = top(x - unit(m)), result = 0;
    for (int b = 1; b <= 6; ++b) {
        int need = 0;
        for (auto y = x; y; y -= unit(top(y))) need += (top(y)+b-1)/b;
        result += (need <= 4);
        if (n <= 2) for (int a = 1; a < b; ++a)
            result += 2 * (n == 1 ? m <= a+b : (m <= b && s <= a));
    }
    return result;
}
} // namespace race
