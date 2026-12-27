// Exact integer response functions for short finishes. The coordinatewise
// envelope is also a one-sided upper bound outside its exactness domain.
// The fixed-width products below never exceed 36^7.
#pragma once
#include "profiles.hpp"
#include <map>
#include <set>
#include <tuple>

namespace race_theory::short_race {
using Score = std::int64_t;
constexpr Score unit2 = 1296;
constexpr Score unit3 = 46656;
constexpr Score unit5 = unit2 * unit3;
constexpr Score unit6 = 36 * unit5;
constexpr Score unit7 = 36 * unit6;
using Pair = std::pair<int, int>;  // cumulative counts for turns 1,2, both over 36^2
using Menu = std::vector<Pair>;
using Histogram = std::map<Menu, int>;

inline Pair descriptor(const Profile &p) {
    return {36*int(p.count(1).get_ui()), int(p.count(2).get_ui())};
}
inline Menu frontier(Menu m) {
    // Delete repeats and coordinatewise inferior pairs.
    std::sort(m.rbegin(), m.rend());
    Menu keep;
    for (auto opt : m)
        if (keep.empty() || opt.second > keep.back().second) keep.push_back(opt);
    return keep;
}

// Menu histogram over the 36 ordered rolls. Winning rolls have no entry.
// 'exact' means all frontier pairs can actually finish in at most 3 turns
// under a policy jointly optimizing the two displayed deadlines.
struct Signature {
    Histogram menus;
    bool exact = true;
    int immediate = 0;

    Signature() = default;
    Signature(const Profiles &p, Id x) {
        for (int r = 0; r < 21; ++r) {
            const auto &m = p.graph.row[x].leaves[r];
            if (!m.front()) {
                immediate += rolls[r].weight;
                continue;
            }
            Menu raw;
            for (Id z : m) raw.push_back(descriptor(p.tab[z]));
            Menu f = frontier(std::move(raw));
            for (Pair opt : f) {
                bool good = false;
                for (Id z : m) {
                    const auto &u = p.tab[z];
                    if (u.g() <= 3 && u.simultaneous() && opt == descriptor(u)) {
                        good = true;
                        break;
                    }
                }
                if (!good) exact = false;
            }
            menus[std::move(f)] += rolls[r].weight;
        }
    }
    bool choice() const {
        for (const auto &[menu, w] : menus) if (menu.size() > 1) return true;
        return false;
    }
};

// H_y evaluated without dividing by the survival probability. Exact after
// a live three-turn leave, optimistic about any slower leave described by x.
// This computes the loss, so a smaller score is better for the owner of x.
inline Score loss3(Pair x, const Signature &y) {
    auto [a, b] = x;
    Score total = y.immediate * unit2 * unit2;
    for (const auto &[m, w] : y.menus) {
        Score best = 0;
        for (auto [c, d] : m)
            best = std::max(best, (b-a)*Score(c) + (unit2-b)*d);
        total += w * best;
    }
    return total;  // denominator 36^5
}

inline Score pre4(const Signature &x, const Signature &y) {
    Score total = unit6;
    for (const auto &[m, w] : x.menus) {
        Score best = unit5;
        for (auto p : m) best = std::min(best, loss3(p, y));
        total -= w * best;
    }
    return total;  // denominator 36^6
}

// The only non-affine contributions come from rolls whose maximizing
// replies for the first two deadlines conflict. Keeping those separately
// avoids a product of the two menu counts on ordinary positions.
struct Response {
    struct Single { int a, b, weight; };
    struct Choice { int a, b, weight; Menu options; };
    int immediate;
    int second = 0, third = 0;   // formal increments, both over 36^3
    std::vector<Single> single;
    std::vector<Choice> choice;

    explicit Response(const Signature &s) : immediate(s.immediate) {
        single.reserve(s.menus.size());
        for (const auto &[m,w] : s.menus) {
            // The frontier has strictly decreasing first coordinates and
            // strictly increasing second coordinates.
            int a = m.front().first, b = m.back().second;
            second += w*a;
            third += w*(b-a);
            if (m.size() == 1) single.push_back({a,b,w});
            else choice.push_back({a,b,w,m});
        }
    }
    std::size_t dynamic_bytes() const {
        std::size_t n = single.capacity()*sizeof(Single) + choice.capacity()*sizeof(Choice);
        for (const auto &c : choice) n += c.options.capacity()*sizeof(Pair);
        return n;
    }
    Score conflict(int a, int b) const {
        Score sum = 0;
        for (const auto &m : choice) {
            Score best = unit2 * unit2;
            for (auto [p,q] : m.options)
                best = std::min(best, Score(b-a)*(m.a-p) + (unit2-b)*(m.b-q));
            sum += m.weight * best;
        }
        return sum;
    }
    Score loss(Pair x) const {
        auto [a,b] = x;
        return immediate*unit2*unit2 + (unit2-a)*second + (unit2-b)*third - conflict(a,b);
    }
    Score against(const Response &y) const {
        Score pending = (36-immediate)*unit2;
        Score value = unit6 - pending*y.immediate*unit2
            - (pending-second)*y.second - (pending-second-third)*y.third;
        if (!y.choice.empty())
            for (auto t : single) value += t.weight * y.conflict(t.a,t.b);
        for (const auto &m : choice) {
            Score best = -unit5;
            for (auto [a,b] : m.options)
                best = std::max(best, y.conflict(a,b)
                    - Score(m.a-a)*y.second - Score(m.b-b)*y.third);
            value += m.weight * best;
        }
        return value;
    }
};

// Compact cache for many x against the same y. Only the two earliest
// deadlines on y's legal leaves are needed. A zero marker denotes off.
struct Bank {
    struct Term { std::size_t menu; int weight; };
    std::vector<std::vector<Term>> signatures;
    std::vector<std::vector<std::size_t>> menus;
    std::vector<Pair> pairs;
    std::map<Pair, std::size_t> pid;
    std::map<Menu, std::size_t> mid;
    std::vector<Score> losses, minimum;

    void add(const Signature &s) {
        auto &terms = signatures.emplace_back();
        for (const auto &[m, w] : s.menus) {
            auto [it, fresh] = mid.emplace(m, menus.size());
            if (fresh) {
                auto &ids = menus.emplace_back();
                for (Pair p : m) {
                    auto [j, new_pair] = pid.emplace(p, pairs.size());
                    if (new_pair) pairs.push_back(p);
                    ids.push_back(j->second);
                }
            }
            terms.push_back({it->second, w});
        }
    }
    void evaluate(const Signature &y) {
        losses.resize(pairs.size());
        minimum.assign(menus.size(), unit5);
        for (std::size_t i = 0; i < pairs.size(); ++i) losses[i] = loss3(pairs[i], y);
        for (std::size_t j = 0; j < menus.size(); ++j)
            for (auto p : menus[j]) minimum[j] = std::min(minimum[j], losses[p]);
    }
    Score score(std::size_t i) const {
        Score total = unit6;
        for (auto t : signatures[i]) total -= t.weight * minimum[t.menu];
        return total;
    }
};

// Post-move value from cached pre4 scores against all possible replies.
// The 36^6 denominator makes off a literal zero for an immediate opposing win.
template<class Row> inline Score post4(const race_theory::Row &y, const Row &pre) {
    Score total = 0;
    for (int r = 0; r < 21; ++r) {
        Score low = unit6;
        for (Id v : y.leaves[r]) low = std::min(low, Score(pre[v]));
        total += rolls[r].weight * low;
    }
    return total;  // denominator 36^7
}

}  // namespace race_theory::short_race
