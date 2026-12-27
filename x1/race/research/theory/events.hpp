// Threshold-event tests for two random menus of options. See Maths-and-Game-Theory-of-Backgammon/Races/Events.md.
// All masks refer to the 21 unordered dice types. Their capacities sum to 36.
#pragma once
#include "layouts.hpp"
#include <cmath>
#include <limits>

namespace race_theory {
using Mask = std::uint32_t;
constexpr Mask all_rolls = (Mask(1) << 21) - 1;
constexpr Mask unequal_rolls = [] {
    Mask m = 0;
    for (int r = 0; r < 21; ++r) m |= Mask(rolls[r].weight == 2) << r;
    return m;
}();
inline int mass(Mask m) {
    return __builtin_popcount(m) + __builtin_popcount(m & unequal_rolls);
}
struct Trigger { Mask left, right; };

struct Events {
    // 'forced' contains rolls hit by mandatory left values. Selecting a
    // right value hits its right rolls and forces all its left rolls.
    std::vector<Trigger> tags;
    // In sign-only mode a negative search records an actually violated
    // mask here. all_rolls cannot be violated and denotes no witness.
    Mask failure=all_rolls;
    std::uint64_t calls = 0, visited = 0, stopped = 0;

    void simplify() {
        // If the same prize can be gained by a subset of required rolls,
        // the costlier trigger is unnecessary for that prize.
        std::sort(tags.begin(), tags.end(), [](auto a, auto b) { return a.left < b.left; });
        std::size_t n = 0;
        for (auto t : tags) {
            if (n && tags[n-1].left == t.left) tags[n-1].right |= t.right;
            else tags[n++] = t;
        }
        std::size_t keep = 0;
        for (std::size_t i = 0; i < n; ++i) {
            auto t = tags[i];
            for (std::size_t j = 0; j < keep && t.right; ++j)
                if (!(tags[j].left & ~t.left)) t.right &= ~tags[j].right;
            if (t.right) tags[keep++] = t;
        }
        tags.resize(keep);
    }

    // Return min_M mass(M)-mass({right rolls whose trigger is a subset
    // of M}) for M containing 'forced'. If just_sign is set, a negative
    // result need only witness failure. On a budget stop return a safe
    // lower bound. Each call finishes before its caller can recurse.
    // 'floor' may only be raised using a separately proved lower bound.
    int minimum(Mask forced, bool just_sign = false, std::size_t limit = (1 << 21),
                int floor = -36) {
        static thread_local std::vector<std::uint32_t> stamp(1 << 21);
        static thread_local std::uint32_t generation = 0;
        static thread_local std::vector<Mask> todo;
        if (!++generation) {
            std::fill(stamp.begin(), stamp.end(), 0);
            ++generation;
        }
        ++calls;
        failure=all_rolls;
        Mask possible = 0;
        for (auto t : tags) possible |= t.right;
        int upper = mass(possible);
        int trivial = std::max(floor, mass(forced) - upper);
        if (just_sign && trivial >= 0) return trivial;
        int best = 36;
        todo.clear();
        todo.push_back(forced);
        stamp[forced] = generation;
        for (std::size_t i = 0; i < todo.size(); ++i) {
            if (i >= limit) {
                ++stopped;
                return trivial;
            }
            ++visited;
            Mask m = todo[i];
            int cost = mass(m);
            if (cost - upper >= (just_sign ? 0 : best)) continue;
            Mask hit = 0;
            for (auto t : tags) if (!(t.left & ~m)) hit |= t.right;
            best = std::min(best, cost - mass(hit));
            if (best < trivial) throw std::logic_error("threshold floor violated");
            if (just_sign && best < 0) { failure=m;return best; }
            if (best == trivial) return best;
            for (auto t : tags) if (t.right & ~hit) {
                Mask next = m | t.left;
                if (stamp[next] != generation) {
                    stamp[next] = generation;
                    todo.push_back(next);
                }
            }
        }
        return best;
    }
};

// Build incidence masks. Values that occur in more than one roll are
// represented once. Terminal off is simply option zero, known to dominate.
using Incidence = std::vector<std::pair<Id, Mask>>;
inline Incidence incidence(const Row &row) {
    Incidence raw;
    for (int r = 0; r < 21; ++r)
        for (Id i : row.leaves[r]) raw.emplace_back(i, Mask(1) << r);
    std::sort(raw.begin(), raw.end());
    std::size_t n = 0;
    for (auto [i,m] : raw) {
        if (n && raw[n-1].first == i) raw[n-1].second |= m;
        else raw[n++] = {i, m};
    }
    raw.resize(n);
    return raw;
}

template<class Dominates>
inline bool event_dominance(Events &work, const Incidence &a, const Incidence &b, Dominates dom) {
    Mask forced = a.empty() || a[0].first ? 0 : a[0].second;
    // A proof callback may recurse using the same Events workspace.
    std::vector<Trigger> tags;
    tags.reserve(b.size());
    for (auto [j, right] : b) {
        Mask left = forced;
        for (auto [i, rolls] : a)
            if ((rolls & ~left) && dom(i,j)) left |= rolls;
        if (mass(left) < mass(right)) return false;
        tags.push_back({left, right});
    }
    work.tags = std::move(tags);
    work.simplify();
    return work.minimum(forced, true) >= 0;
}
}  // namespace race_theory
