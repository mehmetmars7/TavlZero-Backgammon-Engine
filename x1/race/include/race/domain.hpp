#pragma once

#include "board.hpp"
#include <limits>
#include <unordered_map>

namespace race {

// Downward-closed families. In 'initial' mode an outside layout must
// still have all N men. No off before the final outside man comes home.
// In ordinary mode earlier bearoffs are allowed on the input.
struct Family {
    int n = 15;
    int distance = 8;
    int max_out = 15;
    bool initial = true;

    void validate() const {
        if (n < 1 || n > 15 || distance < 1 || distance > 23 ||
            max_out < 0 || max_out > 15)
            throw std::invalid_argument("invalid family");
    }
    bool has(Board b) const {
        return top(b) <= distance && men(b) <= n && outside(b) <= max_out &&
               (!initial || top(b) <= 6 || men(b) == n);
    }
    static constexpr uint64_t choose(int a, int b) {
        if (b < 0 || b > a) return 0;
        uint64_t c = 1;
        for (int i = 1; i <= std::min(b, a - b); ++i) c = c * (a + 1 - i) / i;
        return c;
    }
    // Count includes the absorbing layout.
    uint64_t size() const {
        validate();
        if (distance <= 6) return choose(distance + n, n);
        uint64_t s = choose(6 + n, n);
        for (int k = 1; k <= std::min(n, max_out); ++k) {
            const int h = initial ? 5 : 6;
            s += choose(distance - 7 + k, k) * choose(h + n - k, h);
        }
        return s;
    }
    template<class F>
    void each(F&& f) const {
        validate();
        auto rec = [&](auto&& self, int d, int left, int out, int p, Board key) -> void {
            if (!d || !left) {
                if (!initial || !out || !left) f(key, p);
                return;
            }
            const int cap = d > 6 ? std::min(left, max_out - out) : left;
            const int first = (d == 1 && initial && out) ? left : 0;
            for (int k = first; k <= cap; ++k)
                self(self, d - 1, left - k, out + (d > 6 ? k : 0), p + d*k,
                     key + k*unit(d));
        };
        rec(rec, distance, n, 0, 0, 0);
    }
};

struct Layout {
    Board key;
    int pip;
};

inline bool by_pips(const Layout& a, const Layout& b) {
    return a.pip < b.pip || (a.pip == b.pip && a.key < b.key);
}
struct Index {
    std::vector<Layout> v;
    std::unordered_map<Board,int,BoardHash> id;
    std::vector<int> first;
    int maxp = 0;
    int size() const { return int(v.size()); }
    int width(int p) const { return p < 0 || p > maxp ? 0 : first[p+1] - first[p]; }

    explicit Index(Family f, size_t limit = 5'000'000) {
        const size_t expected = f.size();
        if (expected > std::min(limit, size_t(std::numeric_limits<int>::max())))
            throw std::length_error("family exceeds layout budget");
        v.reserve(expected);
        f.each([&](Board key, int p) { v.push_back({key, p}); });
        if (v.size() != expected) throw std::logic_error("bad enumeration size");
        build();
    }
    explicit Index(std::vector<Layout> selected): v(std::move(selected)) { build(); }

    void build() {
        std::sort(v.begin(), v.end(), by_pips);
        if (v.empty() || v[0].key || v.size() > size_t(std::numeric_limits<int>::max()))
            throw std::invalid_argument("expected a closed domain with the empty layout");
        maxp = v.back().pip;
        first.assign(maxp + 2, size());
        id.reserve(size());
        for (int i = size() - 1; i >= 0; --i) {
            if (!id.emplace(v[i].key, i).second) throw std::logic_error("duplicate layout");
            first[v[i].pip] = i;
        }
        for (int p = maxp; p >= 0; --p) first[p] = std::min(first[p], first[p+1]);
    }
};

// Compact single-die graph. All intermediate layouts stay in the family.
// Store unique final IDs in a thread-local work area using generation marks.
struct Steps {
    struct Row { uint32_t at[7]; };
    std::vector<Row> rows;
    std::vector<int> kids;
    explicit Steps(const Index& index): rows(index.size()) {
        kids.reserve(index.size() * size_t(16));
        for (int i = 0; i < index.size(); ++i) {
            for (int a = 1; a <= 6; ++a) {
                rows[i].at[a-1] = kids.size();
                if (i == 0) kids.push_back(0);
                else each_step(index.v[i].key, a, [&](Board child, Step) {
                    int j = index.id.at(child);
                    if (j >= i) throw std::logic_error("non-decreasing step");
                    kids.push_back(j);
                });
                if (rows[i].at[a-1] == kids.size() || kids.size() > UINT32_MAX)
                    throw std::length_error("empty or overflowing die list");
            }
            rows[i].at[6] = kids.size();
        }
    }
};
struct Generator {
    const Steps& g;
    std::vector<uint32_t> seen;
    uint32_t stamp = 0;
    std::vector<int> a, b, out;
    explicit Generator(const Steps& graph): g(graph), seen(g.rows.size()) {}
    void reset() {
        if (++stamp == 0) {
            std::fill(seen.begin(), seen.end(), 0);
            ++stamp;
        }
    }
    void step(int i, int die, std::vector<int>& dest) {
        auto& row = g.rows[i];
        for (uint32_t k = row.at[die-1]; k < row.at[die]; ++k) {
            const int z = g.kids[k];
            if (seen[z] != stamp) { seen[z] = stamp; dest.push_back(z); }
        }
    }
    const std::vector<int>& moves(int i, Roll r) {
        out.clear();
        if (r.a != r.b) {
            reset();
            auto two = [&](int x, int y) {
                const auto& row = g.rows[i];
                for (uint32_t k = row.at[x-1]; k < row.at[x]; ++k)
                    step(g.kids[k], y, out);
            };
            two(r.a, r.b);
            two(r.b, r.a);
        } else {
            a.assign(1, i);
            for (int k = 1; k <= 4; ++k) {
                b.clear();
                reset();
                for (int j : a) step(j, r.a, b);
                a.swap(b);
            }
            a.swap(out);
        }
        return out;
    }
};

struct Moves {
    struct Row { uint32_t at[22]; };
    std::vector<Row> rows;
    std::vector<int> kids;
    std::vector<uint32_t> uses;  // incoming pip differences 1..24
    explicit Moves(const Index& index): rows(index.size()), uses(index.size()) {
        Steps steps(index);
        Generator gen(steps);
        kids.reserve(index.size() * size_t(256));
        for (int i = 1; i < index.size(); ++i) {
            for (int r = 0; r < 21; ++r) {
                rows[i].at[r] = kids.size();
                const auto& opts = gen.moves(i, rolls[r]);
                for (int j : opts) {
                    int diff = index.v[i].pip - index.v[j].pip;
                    if (diff < 1 || diff > 24) throw std::logic_error("invalid pip reduction");
                    uses[j] |= 1u << diff;
                    kids.push_back(j);
                }
                if (kids.size() > UINT32_MAX || opts.empty())
                    throw std::length_error("empty or overflowing roll list");
            }
            rows[i].at[21] = kids.size();
        }
    }
};
} // namespace race
