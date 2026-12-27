// Exact timing limits for standard separated one-point backgammon.
// Each instance describes one side. Omit checkers already borne off.
// See Maths-and-Game-Theory-of-Backgammon/Races/Guaranteed-finish.md for the proof of guaranteed(), including the entry term.
#pragma once

#include <algorithm>

namespace race_theory {
struct Timing {
    int pips = 0;
    int men = 0;
    int sixes = 0;
    int twos = 0;
    int outside_pairs = 0;
    int odd_sources = 0;
    int extra = 0;

    // The caller validates 1 <= point <= 23 and 0 <= total count <= 15.
    constexpr void add(int point, int count = 1) {
        pips += point * count;
        men += count;
        sixes += ((point + 5) / 6) * count;
        twos += ((point + 1) / 2) * count;
        outside_pairs += (std::max(0, point - 6) / 2) * count;
        odd_sources += (point >= 3 && (point & 1)) * count;
        extra += ((point - 1) / 2) * count;
    }
    constexpr int earliest() const { return (sixes + 3) / 4; }
    constexpr int entry_penalty() const {
        return std::max(0, outside_pairs - odd_sources + 1) / 3;
    }
    constexpr int guaranteed() const {
        return std::max((pips + 2) / 3, (twos + entry_penalty() + 1) / 2);
    }
    constexpr int latest() const {
        return std::min((2 * pips + men + 4) / 6, (pips + men + extra + 3) / 4);
    }
    template<class Layout> static constexpr Timing from(const Layout &layout) {
        Timing t;
        for (int point : layout) t.add(point);
        return t;
    }
};

enum class Outcome { Lose, Uncertain, Win };

// Both sides must be live. first means the left side is on roll.
// Uncertain means the mathematical probability lies strictly between 0 and 1.
inline constexpr Outcome certainty(const Timing &left, const Timing &right, bool first) {
    if (left.guaranteed() < right.earliest() + first) return Outcome::Win;
    if (right.guaranteed() < left.earliest() + !first) return Outcome::Lose;
    return Outcome::Uncertain;
}
}  // namespace race_theory
