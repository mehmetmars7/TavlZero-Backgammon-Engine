// Direct win bounds for separated races from the pure-race tables, no search.
//
// Bounds are integers over 2^56 for the player who rolls next, rounded outwards.
// One new race costs a few microseconds. Not safe to call from two threads.
// The pure-race solver is compiled into this file unchanged.
#include "src/solver.cpp"
#include "bg_engine.h"
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

namespace {
constexpr int64_t ONE = int64_t(1) << 56;
struct Bounds { int64_t lo, hi; };
struct Key {
    race::Board a, b;                       // next roller first, own coordinates
    bool operator==(const Key& k) const { return a == k.a && b == k.b; }
};
struct Hash {
    size_t operator()(const Key& k) const {
        race::BoardHash h;
        return h(k.a) * 0x9e3779b97f4a7c15ULL ^ h(k.b);
    }
};

std::unique_ptr<race::Solver> solver;
race::Limits limits;
std::unordered_map<Key, Bounds, Hash> cache;
std::string failure;

Key key(const BoardState& s) {
    race::Board w = 0, b = 0;
    for (int i = 0; i < 24; ++i) {
        const int n = s.points[i];
        if (n > 0) w += race::unit(i + 1) * n;
        else if (n < 0) b += race::unit(24 - i) * -n;
    }
    w += race::unit(25) * s.bar[0];
    b += race::unit(25) * s.bar[1];
    return s.turn ? Key{b, w} : Key{w, b};
}

Bounds lookup(const Key& k) {
    auto [it, fresh] = cache.try_emplace(k);
    if (fresh) {
        try {
            const auto v = solver->pre_roll_value(k.a, k.b, limits).win;
            race::Int lo = v.lo, hi = v.hi;
            lo <<= 56;
            hi <<= 56;
            mpz_fdiv_q(lo.get_mpz_t(), lo.get_mpz_t(), race::denominator().get_mpz_t());
            mpz_cdiv_q(hi.get_mpz_t(), hi.get_mpz_t(), race::denominator().get_mpz_t());
            it->second = {lo.get_si(), hi.get_si()};
        } catch (...) { cache.erase(it); throw; }
    }
    return it->second;
}
}

extern "C" {
const char* race_error() { return failure.c_str(); }

// File names and SHA-256 digests alternate in both lists.
int race_open(const char* const* tables, int nt, const char* const* profiles, int np) {
    try {
        cache.clear();
        race::Config c;
        c.decode_mib = 0;
        solver = std::make_unique<race::Solver>(c);
        for (int i = 0; i < nt; ++i) solver->load_table(tables[2 * i], tables[2 * i + 1]);
        for (int i = 0; i < np; ++i) solver->load_profiles(profiles[2 * i], profiles[2 * i + 1]);
        limits = race::Limits{};
        limits.budget_us = -1;
        limits.refine = limits.tree = false;
        limits.depth = limits.coupling = limits.policy_depth = limits.reply_depth = 0;
        limits.lookup_first = limits.search_tables = true;
        return 0;
    } catch (const std::exception& e) { failure = e.what(); solver.reset(); return 1; }
}

// Boards still in contact get the whole range.
int race_bounds(const BoardState* rows, int n, int64_t* out) {
    try {
        if (!solver) throw std::runtime_error("no race tables are open");
        if (cache.size() > 2000000) cache.clear();
        for (int i = 0; i < n; ++i) {
            const auto& s = rows[i];
            const Key k = key(s);
            Bounds v{0, ONE};
            if (s.off[s.turn] == 15) v = {ONE, ONE};
            else if (s.off[1 - s.turn] == 15) v = {0, 0};
            else if (race::top(k.a) + race::top(k.b) <= 24) v = lookup(k);
            out[2 * i] = v.lo;
            out[2 * i + 1] = v.hi;
        }
        return 0;
    } catch (const std::exception& e) { failure = e.what(); return 1; }
}
}
