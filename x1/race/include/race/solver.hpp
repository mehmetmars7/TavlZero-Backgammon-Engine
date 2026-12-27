#pragma once
#include "board.hpp"
#include <gmpxx.h>
#include <limits>
#include <memory>
#include <optional>

namespace race {

// Every endpoint is a numerator over denominator(). The common grid 36^125
// includes the dyadic enclosures used by the fast paths. See the proof note.
using Int = mpz_class;
const Int& denominator();
std::string fraction(const Int& numerator);
struct Interval {
    Int lo = 0;
    Int hi = denominator();
    bool exact() const { return lo == hi; }
    static Interval point(const Int& v) { return {v,v}; }
    Interval flipped() const { return {denominator()-hi,denominator()-lo}; }
    void intersect(const Interval& v);
};
enum class Status {
    FORCED, PROVEN_UNIQUE, PROVEN_OPTIMAL, PROVEN_TIE,
    BOUNDED_APPROXIMATION, UNRESOLVED, INVALID_POSITION
};
const char* name(Status status);

struct Config {
    size_t exact_slots = 262144;
    size_t menu_slots = 16384;
    size_t menu_mib = 64;
    size_t profile_slots = 65536;
    size_t decode_mib = 384;
    size_t pair_mib = 64;
    size_t boundary_states = 4096;
};
struct Limits {
    // A negative budget disables the clock. The mandatory root enumeration
    // and result assembly always complete, with any overrun reported.
    int64_t budget_us = 100000;
    int64_t guard_us = 0; // reserve before target for mandatory work
    bool cpu_clock = false; // use thread CPU time for budgets, still report wall times
    uint64_t nodes = std::numeric_limits<uint64_t>::max();
    bool exact = false;
    bool use_short = true;
    bool adaptive = false; // prioritize the closest pair and spend slack on deeper replies
    bool closure = false; // sharp regret, survival and differences from all paths
    bool simulation = false; // matched policies and joint deadline products
    bool commitment = false; // one certified action for a fixed two-deadline law
    bool pathwise = false; // causal earliest-finish certificates
    bool pool = false;    // combine independent profile banks at the root
    bool staged_pool = false; // first prove what the preferred profiles can settle alone
    int entry = 0;         // 1 fast projection, 2 resources, 3..8 queue depth
    int signal_depth = 2; // correction layers with a signal archive
    int signal_pack = 1;  // posterior allocation units, 1, 2, 4 or 8
    int short_limit = 4; // largest root g for extended exact response
    bool refine = true;
    int policies = 7;       // available feasible policies, 1..7
    int coupling = 4;       // 0 scalar, 1 common, 2 greedy, 3 OT, 4 joint, 5 both
    unsigned selector_cap = 24;
    int reply_depth = 0; // additional plies at individually selected shared replies
    int depth = 2;          // joint refinement layers, 0..125
    bool packet_utility = false; // delayed disclosure in commitment subtrees
    int policy_depth = 1;   // layers of specific terminal utility, 0..118
    bool all_scores = false;
    bool lookup_first = false; // allow complete decisions before any profile reads
    int window_depth = -2; // -2 disabled, -1 release only, 0..24 two-sided
    int64_t window_us = 0; // optional local time allowance, subject to main limits
    bool tree = true;
    bool search_tables = false; // intersect adaptive search leaves with numeric tables
    bool screen = true;
    bool reply_screen = false; // share and screen the first opposing menu
    bool share_turn = true;  // reuse the same one-turn filter across rival leaves
    static Limits unlimited() {
        Limits v;
        v.budget_us = -1;
        v.exact = true;
        return v;
    }
};
struct Stats {
    uint64_t nodes = 0, hits = 0, table_hits = 0, menus = 0, evaluations = 0;
    uint64_t profile_hits = 0, policy_nodes = 0, scalar_nodes = 0, pair_nodes = 0;
    uint64_t refinements = 0, pathwise_hits = 0;
    uint64_t assignments = 0, branched = 0, truncated = 0, crossed = 0;
    uint64_t screened = 0, screened_out = 0, entry_nodes = 0;
    uint64_t signal_pairs=0,signal_gains=0,packet_pairs=0,packet_gains=0;
    uint64_t clock_pairs=0,clock_gains=0;
    uint64_t boundary_hits=0,boundary_checks=0,boundary_limits=0;
    int64_t us = 0, cpu_us = -1, peak_rss_kib = 0;
    bool overrun = false;
    std::string stop;
};
struct Action {
    Play move;
    Interval win;
    Int regret = denominator();
    bool survivor = true;
    int scalar_depth = 0, own_depth = 0, other_depth = 0;
    bool profile = false;
    bool primary_only = false; // override a pooled result on this action
    int entry_stage = 0;
    int boundary = 0; // 1 for a post-roll product, 2 for its pre-roll complement
};
struct Advantage {
    size_t a, b; // action indices
    Int lower;   // Q(a,y) - Q(b,y) >= lower / denominator()
    std::string method;
    int mode = 0;
    unsigned cap = 0;
    std::vector<std::pair<Board,int>> replies{}; // V(v,u) depth for all u on selected v
};
struct WindowProof {
    std::vector<size_t> winners; // indices into actions
    bool complete = false;
    int depth = 0, exponent = 0;
    Int numerator = 0;
};
struct Result {
    std::optional<WindowProof> window;
    Board x = 0, y = 0;
    Roll dice{};
    std::vector<Action> actions;
    std::vector<Advantage> advantages;
    size_t chosen = 0;
    int policies = 0,signal_depth = 0,signal_pack=1;
    bool closure=false,pool=false,packets=false,clocks=false,search_tables=false,packet_utility=false;
    Status status = Status::INVALID_POSITION;
    Interval win;
    Int regret = denominator();
    std::vector<Board> ties;
    std::string method;
    Stats stats;
    const Action& pick() const { return actions.at(chosen); }
    bool proved() const;
};
struct Value {
    Interval win;
    std::string method;
    Stats stats;
};
struct Comparison {
    Board a,b;
    Interval advantage; // Signed Q(a,y) - Q(b,y)
    Stats stats;
};

class Solver {
    struct Impl;
    std::unique_ptr<Impl> engine;
public:
    explicit Solver(Config config = {});
    ~Solver();
    Solver(Solver&&) noexcept;
    Solver& operator=(Solver&&) noexcept;
    Solver(const Solver&) = delete;
    Solver& operator=(const Solver&) = delete;
    // The two supplied compact tables have pinned hashes. Generated
    // artifacts need an explicit trusted digest from a checked build.
    void load_table(const std::string& path, const std::string& sha256 = "");
    void load_profiles(const std::string& path, const std::string& sha256);
    void load_clocks(const std::string& path, const std::string& sha256);
    void load_packets(const std::string& path, const std::string& sha256);
    void load_signals(const std::string& path, const std::string& sha256);
    void load_decision(const std::string& path, const std::string& sha256);
    void load_splits(const std::string& path, const std::string& sha256);
    void load_frontier(const std::string& path, const std::string& sha256);
    void load_boundary(const std::string& path, const std::string& sha256);
    void prepare_entry(); // after loading a complete home profile bank
    void clear();
    Result best_move(Board x, Board y, Roll dice, const Limits& limits = {});
    Value pre_roll_value(Board x, Board y, const Limits& limits = {});
    Comparison compare_moves(Board x, Board y, Roll dice, Board a, Board b,
                             const Limits& limits = {});
    Comparison compare_moves(Board x, Board y, Board a, Board b, const Limits& limits = {});
};

std::string json(const Result& result);
std::string json(const Value& value);
std::string json(const Comparison& comparison);
std::string json_error(const std::string& message);
} // namespace race
