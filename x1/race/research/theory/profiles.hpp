// Exact deadlines and a simultaneous-policy test using contiguous support.
// All probabilities have integer numerators over powers of 36. No width is
// inferred from a rounded value. See Maths-and-Game-Theory-of-Backgammon/Races/Profiles.md.
#pragma once

#include "layouts.hpp"
#include <gmpxx.h>

namespace race_theory {
using Number = mpz_class;

inline const Number &pow36(int t) {
    static const auto values = [] {
        std::array<Number, 250> p;
        p[0] = 1;
        for (std::size_t t = 1; t < p.size(); ++t) p[t] = 36 * p[t - 1];
        return p;
    }();
    return values.at(t);
}

struct Profile {
    // R[i] is the largest j for which the deadlines i..j are simultaneously
    // attainable. The sentinel is above every legal own-side horizon.
    using End = std::uint8_t;
    static constexpr End infinity = 126;
    std::vector<Number> f;     // F(t) * 36^t, t = 0,..,g-1
    std::vector<End> right;    // only the same prefix needs explicit storage
    int g() const { return int(f.size()); }
    const Number &count(int t) const { return t < g() ? f.at(t) : pow36(t); }
    End end(int i) const { return i < g() ? right.at(i) : infinity; }
    bool supports(int i, int j) const { return j <= end(i); }
    bool simultaneous() const { return end(0) == infinity; }
};

struct Profiles {
    const Graph &graph;
    std::vector<Profile> tab;
    explicit Profiles(const Graph &g) : graph(g), tab(g.size()) {
        std::array<const Number *, Profile::infinity> top{};
        std::array<Profile::End, Profile::infinity> best{};
        for (Id x = 1; x < g.size(); ++x) {
            auto &a = tab[x];
            int n = g.time[x].guaranteed();
            a.f.resize(n);
            a.right.assign(n, Profile::infinity);
            for (int r = 0; r < 21; ++r) {
                auto &children = g.row[x].leaves[r];
                for (int t = 0; t < n; ++t)
                    top[t] = &tab[children.front()].count(t);
                for (Id z : children) {
                    const auto &u = tab[z];
                    int len = std::min(n, u.g());
                    for (int t = 0; t < len; ++t)
                        if (u.f[t] > *top[t]) top[t] = &u.f[t];
                    for (int t = len; t < n; ++t) top[t] = &pow36(t);
                }
                if (*top[n-1] != pow36(n-1))
                    throw std::logic_error("unattained guaranteed deadline");
                for (int t = 0; t + 1 < n; ++t)
                    a.f[t+1] += rolls[r].weight * *top[t];

                // Descend through the shifted deadlines. A first-roll move
                // covering t must be a maximiser there. Its first subsequent
                // miss limits its run, as does the child's own policy.
                std::fill_n(best.begin(), n, 0);
                for (Id z : children) {
                    const auto &u = tab[z];
                    int run = Profile::infinity;
                    for (int t = n - 1; t >= 0; --t) {
                        if (u.count(t) != *top[t]) {
                            run = t - 1;
                            continue;
                        }
                        int last = std::min(run, int(u.end(t)));
                        int endpoint = last == Profile::infinity ? last : last + 1;
                        if (endpoint > best[t]) best[t] = Profile::End(endpoint);
                    }
                }
                for (int t = 0; t < n; ++t) {
                    if (best[t] < t + 1) throw std::logic_error("invalid deadline end");
                    if (t + 1 < n) a.right[t+1] = std::min(a.right[t+1], best[t]);
                }
            }
            if (n > 1) a.right[0] = a.right[1];  // F(0) is constant
            for (int t = 1; t <= n; ++t) {
                Number change = a.count(t) - 36 * a.count(t-1);
                if ((t < g.time[x].earliest() ? change != 0 : change <= 0)
                    || a.end(t) < a.end(t-1) || a.count(t-1) >= pow36(t-1))
                    throw std::logic_error("deadline invariant failed on " + show(g.board[x]));
            }
        }
    }
    // Called on live boards. first=true denotes pre-roll V(x,y), false Q(x,y).
    bool exact(Id x, Id y, bool first) const {
        return tab[x].supports(graph.time[y].earliest() - 1 + first, tab[y].g() - 1 + first)
            && tab[y].supports(graph.time[x].earliest() - first, tab[x].g() - first);
    }
    // Recover a policy witness for one roll. Intersecting the child's target
    // with [0,g] suffices unless the start itself exceeds g, when guaranteeing
    // at g is a valid earlier alternative.
    Id witness(Id x, int r, int start, int stop) const {
        if (!x || start < 0 || stop < start || !tab[x].supports(start, stop))
            throw std::invalid_argument("invalid witness request");
        if (stop == 0) return graph.row[x].leaves.at(r).front();
        int i = std::max(1, std::min(start, tab[x].g())) - 1;
        int j = std::min(stop, tab[x].g()) - 1;
        const auto &m = graph.row[x].leaves.at(r);
        for (Id z : m) if (tab[z].supports(i, j)) {
            bool ok = true;
            for (int t = i; ok && t <= j; ++t)
                for (Id u : m) if (tab[u].count(t) > tab[z].count(t)) {
                    ok = false;
                    break;
                }
            if (ok) return z;
        }
        throw std::logic_error("missing policy witness");
    }

    // B_e(F_x,F_y) as a reduced fraction. In an undecided case this is a
    // formal score. Assert exact() first if using this as a win probability.
    mpq_class baseline(Id x, Id y, bool first) const {
        if (!y) return 0;
        if (!x) return 1;
        const auto &a = tab[x], &b = tab[y];
        Number total(0);
        for (int t = 1; t <= b.g(); ++t)
            total = 1296 * total + (b.count(t) - 36 * b.count(t-1)) * a.count(t-1+first);
        mpq_class result(total, pow36(2*b.g()-1+first));
        result.canonicalize();
        return result;
    }
};
}  // namespace race_theory
