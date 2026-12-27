// Lean one-sided enumerator for reproducible research sweeps. Counts use one
// nibble per point. A legal leaf is
// retained once. No scores are used for move generation.
#pragma once

#include "finish.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <numeric>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace race_theory {
using Layout = __uint128_t;
using Id = std::uint32_t;

constexpr Layout point(int p) { return Layout(1) << (4 * (p - 1)); }
inline int highest(Layout x) {
    if (auto v = std::uint64_t(x >> 64)) return 32 - __builtin_clzll(v) / 4;
    return x ? 16 - __builtin_clzll(std::uint64_t(x)) / 4 : 0;
}
inline Layout layout(std::initializer_list<int> pts) {
    Layout x = 0;
    if (pts.size() > 15) throw std::invalid_argument("overfull layout");
    for (int p : pts) {
        if (p < 1 || p > 23) throw std::invalid_argument("bad point");
        x += point(p);
    }
    return x;
}
inline std::string show(Layout x) {
    if (!x) return "off";
    std::string text;
    while (x) {
        int p = highest(x);
        if (!text.empty()) text += ',';
        text += std::to_string(p);
        x -= point(p);
    }
    return text;
}
inline Timing timing(Layout x) {
    Timing t;
    while (x) {
        int p = highest(x);
        int n = int(x / point(p));
        t.add(p, n);
        x -= n * point(p);
    }
    return t;
}
struct Hash {
    std::size_t operator()(Layout x) const {
        std::uint64_t k = std::uint64_t(x) + 0x9e3779b97f4a7c15ULL * std::uint64_t(x >> 64);
        k ^= k >> 30;
        k *= 0xbf58476d1ce4e5b9ULL;
        k ^= k >> 27;
        return k;
    }
};
struct Roll { int a, b, weight; };
inline constexpr std::array<Roll, 21> rolls = [] {
    std::array<Roll, 21> r{};
    int i = 0;
    for (int a = 1; a <= 6; ++a)
        for (int b = a; b <= 6; ++b) r[i++] = {a, b, a == b ? 1 : 2};
    return r;
}();

template<class Emit> inline void step(Layout x, int die, Emit emit) {
    if (!x) {
        emit(Layout(0));
        return;
    }
    int high = highest(x);
    if (high < die) {
        emit(x - point(high));
        return;
    }
    for (int p = die + (high > 6); p <= high; ++p)
        if (x & (15 * point(p)))
            emit(x - point(p) + (p > die ? point(p - die) : 0));
}

template<class T> inline void deduplicate(std::vector<T> &values) {
    std::sort(values.begin(), values.end());
    values.erase(std::unique(values.begin(), values.end()), values.end());
}

// A premature finish has the same empty leaf as the compulsory longer play.
// The only way to win on one die is with a single checker, so when one order
// finishes on its first die, the reverse order always finishes by its second.
struct Moves {
    std::vector<Layout> before, after;
    const std::vector<Layout> &operator()(Layout x, Roll r) {
        return generate(x,r,[]{});
    }
    template<class Check>
    const std::vector<Layout> &generate(Layout x, Roll r, Check check) {
        check();
        after.clear();
        auto append = [&](Layout z) { after.push_back(z); };
        if (r.a == r.b) {
            after.push_back(x);
            for (int i = 0; i < 4; ++i) {
                before.swap(after);
                after.clear();
                for (std::size_t j=0; j<before.size(); ++j) {
                    if (j && !(j%32)) check();
                    step(before[j], r.a, append);
                }
                deduplicate(after);
            }
        } else {
            step(x, r.a, [&](Layout u) { step(u, r.b, append); });
            step(x, r.b, [&](Layout u) { step(u, r.a, append); });
            deduplicate(after);
        }
        return after;
    }
};

// All limits are upper bounds, except that 'full_outside' requires exactly
// 15 men as long as any are outside. A closed truncation by pip or block
// count is useful for short-deadline calculations.
struct Domain {
    int men = 15, distance = 23, pips = 345, blocks = 60;
    bool full_outside = false;

    void generate(std::vector<Layout> &dst, int d, int n, int p, int b, Layout x) const {
        if (!d || !n || !p || !b) {
            if (!full_outside || !n || highest(x) <= 6) dst.push_back(x);
            return;
        }
        int u = (d + 5) / 6;
        int top = std::min({n, p / d, b / u});
        for (int k = 0; k <= top; ++k)
            generate(dst, d - 1, n - k, p - d * k, b - u * k, x + k * point(d));
    }
    std::vector<Layout> enumerate() const {
        if (men < 1 || men > 15 || distance < 1 || distance > 23 ||
            pips < 1 || blocks < 1 || (full_outside && men != 15))
            throw std::invalid_argument("invalid layout domain");
        std::vector<Layout> result;
        generate(result, distance, men, pips, blocks, 0);
        return result;
    }
};

struct Index {
    std::vector<Layout> board;
    std::vector<Timing> time;
    std::unordered_map<Layout, Id, Hash> id;
    explicit Index(const Domain &domain) : Index(domain.enumerate()) {}
    explicit Index(std::vector<Layout> &&keys) : board(std::move(keys)) {
        if (board.empty() || board.front()) throw std::invalid_argument("missing empty layout");
        if (board.size() >= UINT32_MAX) throw std::length_error("layout ID limit");
        id.reserve(board.size());
        time.reserve(board.size());
        for (Id i = 0; i < board.size(); ++i) {
            if (i && board[i] <= board[i-1]) throw std::logic_error("bad layout ordering");
            id.emplace(board[i], i);
            time.push_back(timing(board[i]));
        }
    }
    Id find(Layout x) const { return id.at(x); }
    Id find(std::initializer_list<int> x) const { return find(layout(x)); }
    std::size_t size() const { return board.size(); }
};

struct Row {
    std::array<std::vector<Id>, 21> leaves;
};

// For small and medium domains. An ID decreases strictly on every transition.
// This sweep verifies three timing recurrences on every enumerated layout.
struct Graph : Index {
    std::vector<Row> row;
    std::uint64_t edges = 0, rolls_with_choice = 0;
    explicit Graph(const Domain &domain) : Graph(domain.enumerate()) {}
    explicit Graph(std::vector<Layout> &&keys) : Index(std::move(keys)), row(size()) {
        Moves legal;
        for (Id i = 1; i < size(); ++i) {
            int g = 0, h = 0, e = 1000;
            for (int r = 0; r < 21; ++r) {
                auto &out = row[i].leaves[r];
                const auto &m = legal(board[i], rolls[r]);
                if (m.empty()) throw std::logic_error("empty legal set");
                out.reserve(m.size());
                int deadline = 1000;
                for (Layout x : m) {
                    Id j = find(x);
                    if (j >= i) throw std::logic_error("graph is not acyclic");
                    out.push_back(j);
                    const Timing &t = time[j];
                    e = std::min(e, 1 + t.earliest());
                    h = std::max(h, 1 + t.latest());
                    deadline = std::min(deadline, 1 + t.guaranteed());
                }
                edges += out.size();
                rolls_with_choice += (m.size() > 1) * rolls[r].weight;
                g = std::max(g, deadline);
                if (r == 1 && deadline != time[i].guaranteed())
                    throw std::logic_error("1-2 guarantee failure on " + show(board[i]));
            }
            if (e != time[i].earliest() || g != time[i].guaranteed() || h != time[i].latest())
                throw std::logic_error("timing recurrence failure on " + show(board[i]));
        }
    }
};
}  // namespace race_theory
