#pragma once

// Pure races only. Each side is written in its own coordinates.
// Four bits per point, so no carry is possible on a legal checker move.
// The encoding follows Beyond/board.hpp in Pure-Race-Beyond-Six.zip.
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace race {

using Board = __uint128_t;
using Wide = __int128_t;
constexpr Board unit(int d) { return Board{1} << (4 * (d - 1)); }
constexpr int count(Board x, int d) { return (x >> (4 * (d - 1))) & 15; }
inline int top(Board x) {
    if (x >> 64) return 32 - __builtin_clzll(uint64_t(x >> 64)) / 4;
    return x ? 16 - __builtin_clzll(uint64_t(x)) / 4 : 0;
}
inline int men(Board x) {
    int n = 0;
    for (; x; x >>= 4) n += x & 15;
    return n;
}
inline int pips(Board x) {
    int p = 0;
    for (int d = 1; x; ++d, x >>= 4) p += d * (x & 15);
    return p;
}
inline int outside(Board x) { return men(x >> 24); }

struct BoardHash {
    size_t operator()(Board x) const {
        uint64_t h = uint64_t(x) ^ (uint64_t(x >> 64) * 0x9e3779b97f4a7c15ULL);
        h ^= h >> 30;
        h *= 0xbf58476d1ce4e5b9ULL;
        h ^= h >> 27;
        h *= 0x94d049bb133111ebULL;
        return h ^ (h >> 31);
    }
};

struct Roll {
    int a, b;
    constexpr int uses() const { return a == b ? 4 : 2; }
    constexpr int weight() const { return a == b ? 1 : 2; }
    constexpr int cost() const { return a + b * (uses() - 1); }
    constexpr int index() const {
        const int i = std::min(a, b) - 1;
        return i * (13 - i) / 2 + std::max(a, b) - i - 1;
    }
    void validate() const {
        if (std::min(a, b) < 1 || std::max(a, b) > 6)
            throw std::invalid_argument("each die must be in 1..6");
    }
};

inline constexpr auto rolls = [] {
    std::array<Roll, 21> result{};
    int r = 0;
    for (int a = 1; a <= 6; ++a)
        for (int b = a; b <= 6; ++b) result[r++] = {a, b};
    return result;
}();

inline void validate(Board x, Board y) {
    if (!x || !y || men(x) > 15 || men(y) > 15)
        throw std::invalid_argument("each live layout needs 1..15 checkers");
    if (top(x) + top(y) > 24)
        throw std::invalid_argument("contact, bar or distance outside the pure race");
}
inline Board board(const std::vector<int>& layout) {
    if (layout.size() > 15) throw std::invalid_argument("at most 15 checkers");
    Board x = 0;
    for (int d : layout) {
        if (d < 1 || d > 23) throw std::invalid_argument("distances must be in 1..23");
        x += unit(d);
    }
    return x;
}
inline int integer(std::string_view s) {
    int a = 0;
    auto [end, ec] = std::from_chars(s.begin(), s.end(), a);
    if (s.empty() || ec != std::errc() || end != s.end())
        throw std::invalid_argument("expected a decimal integer");
    return a;
}
inline Board parse(std::string_view s) {
    if (s == "off") return 0;
    Board x = 0;
    int n = 0;
    while (true) {
        const auto end = s.find(',');
        const int d = integer(s.substr(0, end));
        if (d < 1 || d > 23 || ++n > 15)
            throw std::invalid_argument("expected up to 15 distances in 1..23");
        x += unit(d);
        if (end == s.npos) return x;
        s.remove_prefix(end + 1);
    }
}
inline std::string show(Board x) {
    if (!x) return "off";
    std::string s;
    for (; x; x -= unit(top(x))) {
        if (!s.empty()) s += ',';
        s += std::to_string(top(x));
    }
    return s;
}

struct Timing {
    int earliest, latest;
};
inline Timing timing(Board x) {
    int p = 0, n = 0, six = 0, c = 0;
    for (int d = 1; x; ++d, x >>= 4) {
        const int k = x & 15;
        p += d * k;
        n += k;
        six += (d + 5) / 6 * k;
        c += (d - 1) / 2 * k;
    }
    // See the sharp duration proof in Maths-and-Game-Theory-of-Backgammon/Races/Duration.md.
    return {(six + 3) / 4, std::min((2 * p + n + 4) / 6, (p + n + c + 3) / 4)};
}
inline int horizon(Board x, Board y) {
    return x && y ? std::min(2 * timing(x).latest - 1, 2 * timing(y).latest) : 0;
}

struct Step { uint8_t from = 0, to = 0, die = 0; };
struct Play {
    Board leave = 0;
    std::array<Step, 4> path{};
    int used = 0;
};

// Every face is playable on any live separated board. The only truncated
// paths finish the game. The empty board is then their sole resulting layout.
template<class F>
inline void each_step(Board x, int die, F&& f) {
    const int h = top(x);
    if (h < die) {
        if (h) f(x - unit(h), Step{uint8_t(h), 0, uint8_t(die)});
        return;
    }
    const int lowest = die + (h > 6);
    for (int d = h; d >= lowest; --d) {
        if (!count(x, d)) continue;
        const int dest = d - die;
        f(x - unit(d) + (dest ? unit(dest) : 0),
          Step{uint8_t(d), uint8_t(dest), uint8_t(die)});
    }
}

namespace detail {
// At intermediate steps we can deduplicate within an order, since
// identical boards have exactly the same remaining dice. At the end keep
// the longest path, then greatest pips rolled (high die if only one used).
inline void sort_distinct(std::vector<Play>& a) {
    std::sort(a.begin(), a.end(), [](const Play& a, const Play& b) {
        if (a.leave != b.leave) return a.leave < b.leave;
        if (a.used != b.used) return a.used > b.used;
        for (int i = 0; i < a.used; ++i) {
            if (a.path[i].die != b.path[i].die) return a.path[i].die > b.path[i].die;
            if (a.path[i].from != b.path[i].from) return a.path[i].from > b.path[i].from;
        }
        return false;
    });
    a.erase(std::unique(a.begin(), a.end(), [](const Play& a, const Play& b) {
        return a.leave == b.leave;
    }), a.end());
}
} // namespace detail

inline std::vector<Play> legal_plays(Board x, Roll roll) {
    roll.validate();
    if (!x || top(x) > 23 || men(x) > 15) throw std::invalid_argument("invalid live layout");
    std::vector<Play> all, cur, nxt;
    for (int i = 0; i < roll.weight(); ++i) {
        cur.assign(1, Play{x});
        for (int k = 0; k < roll.uses(); ++k) {
            nxt.clear();
            const int die = (k == 0) != (i != 0) ? roll.a : roll.b;
            for (const auto& p : cur) {
                if (!p.leave) { nxt.push_back(p); continue; }
                each_step(p.leave, die, [&](Board child, Step step) {
                    auto q = p;
                    q.leave = child;
                    q.path[q.used++] = step;
                    nxt.push_back(q);
                });
            }
            cur.swap(nxt);
            if (k == 1 && roll.uses() == 4) detail::sort_distinct(cur);
        }
        all.insert(all.end(), cur.begin(), cur.end());
    }
    detail::sort_distinct(all);
    return all;
}

// Fast search path, no witnesses needed inside a node.
inline std::vector<Board> leaves(Board x, Roll roll) {
    std::vector<Board> all, cur, nxt;
    for (int i = 0; i < roll.weight(); ++i) {
        cur.assign(1, x);
        for (int k = 0; k < roll.uses(); ++k) {
            nxt.clear();
            const int die = (k == 0) != (i != 0) ? roll.a : roll.b;
            for (Board v : cur) {
                if (!v) nxt.push_back(0);
                else each_step(v, die, [&](Board child, Step) { nxt.push_back(child); });
            }
            cur.swap(nxt);
            if (k == 1 && roll.uses() == 4) {
                std::sort(cur.begin(), cur.end());
                cur.erase(std::unique(cur.begin(), cur.end()), cur.end());
            }
        }
        all.insert(all.end(), cur.begin(), cur.end());
    }
    std::sort(all.begin(), all.end());
    all.erase(std::unique(all.begin(), all.end()), all.end());
    return all;
}
} // namespace race
