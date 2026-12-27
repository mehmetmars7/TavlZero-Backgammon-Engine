#include "race/solver.hpp"
#include "benchmark.hpp"
#include <iostream>
#include <sstream>
#include "fork_batch.inc"

using namespace race;
namespace {
constexpr const char* help=R"(race best X Y A B
race value X Y
race compare X Y [A B] LEAVE_A LEAVE_B
race batch   # one query per line, or clear
race suite PLAN     # input output open|all details|- budget_us guard_us wall|cpu
race bench INPUT.tsv [--warmup N] [--skip N] [--count N] [--clear-each]
                     [--details FILE | --open-details FILE]

X,Y are comma-separated checker distances in 1..23. For an empty leave use off.
The player on roll is X. A and B are the two dice. All bounds are fractions.
Options apply to the whole process, including batch.
  --budget-ms N      wall-clock target (integer milliseconds, default 100)
  --cpu-clock        use thread CPU time for this budget and local window
  --nodes N          deterministic expansion limit, disables default clock
  --exact            solve all values exactly, disables default clock
  --pathwise         enable causal earliest-finish rules
  --simulation       extend --pathwise by roll matching and joint deadline laws
  --commitment       use the 3,408-layout fixed policy and complete tie test
  --no-short         disable special short response functions
  --short-limit N    try extended exact response through g=N (3..6, default 4)
  --guard-us N       reserve time before target to assemble the result
  --fork-batch FD    Linux batch controller socket for fresh workers
  --no-refine        stop after quick bounds, unless --exact is present
  --table PATH       pinned supplied three.rac or six.prt, repeatable
  --trusted-table PATH SHA256  add verified RDP1, RQS1, RDE1, REO1, RMX1, RPO1 or RIR1, repeatable
  --profiles PATH SHA256   add verified RCP1/2, RCI1/2 or RAB1/2 profiles
  --signals PATH SHA256    information bounds for the first profile
  --signal-depth N   RSG1/2 correction depth 0..2 (default 2)
  --signal-pack K    split adjacent deadlines into K=1,2,4,8 units
  --clocks PATH SHA256     RHC1 or RHA1 disclosure on first RCP2
  --packets PATH SHA256    RPK2 or RPG1 disclosure on first RCP2
  --decision PATH SHA256   RHL1 or RLT1 complete winning sets
  --splits PATH SHA256     RSC1 decisions for layouts on seven and eight
  --frontier PATH SHA256   RFP1 to RFP4 rules when minimum guarantee meets earliest finish
  --boundary PATH SHA256   RED1 exact single-deadline data
  --boundary-states N      earliest-time cache per request (default 4096)
  --pool             pool all matching profile banks for root scores
  --staged-pool      combine only unresolved root contenders after the first pass
  --entry N          home-entry bounds for missing profiles, 1 fast,
                     2 track resources, 3..8 queue depths 1,2,4,8,16,118
  --decode-mib N     budget for eagerly unpacked profile rows (default 384)
  --policies N       number of policies to use (1 through 7)
  --reply-screen     screen reply menus jointly across root contenders
  --no-filter        evaluate every label with the full portfolio
  --adaptive         compare the leading pair first, then extend selective search
  --closure          use all chains of comparison inequalities
  --coupling N       0 scalar, 1 same roll, 2 greedy, 3 optimal transport,
                     4 shared witnesses, 5 both turns (default 4)
  --selector-cap N   maximum complete selector variants per component
  --pair-mib N       working cache for coupled comparisons (default 64)
  --depth N          max joint refinement layers
  --reply-depth N    up to 1..4 extra plies on prioritized common replies
  --no-share         disable menu sharing for the first extra reply ply
  --packet-utility   retain RPK2 information gains in commitment subtrees
  --policy-depth N   max one-sided terminal-utility layers
  --release          try opponent-independent release proofs
  --window-depth N   finite overlap proof with 0..24 refinement plies
  --window-us N      optional time cap within the overall limit
  --search-tables    use numeric tables at leaves of scalar and signed searches
  --lookup-first     return a fully certified table choice before profile search
  --no-tree          skip final exact DFS, unless --exact is present
  --all-scores       continue optional refinement after finding an optimum
  --slots N          bounded exact memo slots (default 262144)
  --menu-mib N       move cache target in MiB (default 64)
)";
uint64_t num(std::string_view s) {
    uint64_t u=0;
    auto [p,ec]=std::from_chars(s.begin(),s.end(),u);
    if (ec!=std::errc{} || p!=s.end()) throw std::invalid_argument("expected a nonnegative integer");
    return u;
}
std::string query(Solver& solver, const Limits& limits, const std::vector<std::string>& words) {
    if (words.size()==1 && words[0]=="clear") {
        solver.clear(); return "{\"cleared\":true}";
    }
    if (words.size()<3) throw std::invalid_argument("missing query arguments");
    const Board x=parse(words[1]), y=parse(words[2]);
    auto d=[&]() { return Roll{integer(words[3]),integer(words[4])}; };
    if (words[0]=="value" && words.size()==3)
        return json(solver.pre_roll_value(x,y,limits));
    if (words[0]=="best" && words.size()==5)
        return json(solver.best_move(x,y,d(),limits));
    if (words[0]=="compare") {
        if (words.size()==7)
            return json(solver.compare_moves(x,y,d(),parse(words[5]),parse(words[6]),limits));
        if (words.size()==5)
            return json(solver.compare_moves(x,y,parse(words[3]),parse(words[4]),limits));
    }
    throw std::invalid_argument("unknown query or wrong number of arguments");
}
} // namespace
int main(int argc,char** argv) {
    try {
        Limits l;
        Config c;
        bool clock=false;
        int control=-1;
        bench::Options bench_options;
        std::vector<std::pair<std::string,std::string>> tables,profiles;
        std::string clock_path,clock_hash;
        std::string frontier_path,frontier_hash;
        std::string signal_path,signal_hash,boundary_path,boundary_hash,split_path,split_hash,packet_path,packet_hash,decision_path,decision_hash;
        std::vector<std::string> words;
        for (int i=1; i<argc; ++i) {
            std::string w=argv[i];
            auto arg=[&]() -> std::string {
                if (++i==argc) throw std::invalid_argument("missing argument to "+w);
                return argv[i];
            };
            if (w=="--help" || w=="-h") { std::cout << help; return 0; }
            if (w=="--budget-ms") {
                auto n=num(arg());
                if (n>uint64_t(INT64_MAX/1000)) throw std::invalid_argument("excessive budget");
                l.budget_us=n*1000; clock=true;
            } else if (w=="--nodes") l.nodes=num(arg());
            else if (w=="--exact") l.exact=true;
            else if (w=="--cpu-clock") l.cpu_clock=true;
            else if (w=="--pathwise") l.pathwise=true;
            else if (w=="--simulation") l.simulation=true;
            else if (w=="--commitment") l.commitment=true;
            else if (w=="--no-short") l.use_short=false;
            else if (w=="--short-limit") l.short_limit=integer(arg());
            else if (w=="--guard-us") l.guard_us=integer(arg());
            else if (w=="--fork-batch") {
                control=integer(arg());
                if (control<3) throw std::invalid_argument("invalid batch socket");
            }
            else if (w=="--no-refine") l.refine=false;
            else if (w=="--skip") bench_options.skip=integer(arg());
            else if (w=="--warmup") bench_options.warmup=integer(arg());
            else if (w=="--count") bench_options.count=integer(arg());
            else if (w=="--details" || w=="--open-details") {
                if (!bench_options.details.empty()) throw std::invalid_argument("duplicate output path");
                bench_options.details=arg();
                bench_options.open_only=(w=="--open-details");
            }
            else if (w=="--clear-each") bench_options.clear=true;
            else if (w=="--reply-screen") l.reply_screen=true;
            else if (w=="--no-filter") l.screen=false;
            else if (w=="--no-share") l.share_turn=false;
            else if (w=="--packet-utility") l.packet_utility=true;
            else if (w=="--adaptive") l.adaptive=true;
            else if (w=="--closure") l.closure=true;
            else if (w=="--coupling") l.coupling=integer(arg());
            else if (w=="--selector-cap") l.selector_cap=integer(arg());
            else if (w=="--pair-mib") c.pair_mib=num(arg());
            else if (w=="--depth") l.depth=integer(arg());
            else if (w=="--signals") { signal_path=arg();signal_hash=arg(); }
            else if (w=="--clocks") { clock_path=arg();clock_hash=arg(); }
            else if (w=="--packets") { packet_path=arg();packet_hash=arg(); }
            else if (w=="--decision") { decision_path=arg();decision_hash=arg(); }
            else if (w=="--splits") { split_path=arg();split_hash=arg(); }
            else if (w=="--frontier") { frontier_path=arg();frontier_hash=arg(); }
            else if (w=="--boundary") { boundary_path=arg();boundary_hash=arg(); }
            else if (w=="--boundary-states") c.boundary_states=num(arg());
            else if (w=="--signal-pack") l.signal_pack=integer(arg());
            else if (w=="--signal-depth") l.signal_depth=integer(arg());
            else if (w=="--pool") l.pool=true;
            else if (w=="--staged-pool") l.pool=l.staged_pool=true;
            else if (w=="--entry") l.entry=integer(arg());
            else if (w=="--decode-mib") c.decode_mib=num(arg());
            else if (w=="--policies") l.policies=integer(arg());
            else if (w=="--policy-depth") l.policy_depth=integer(arg());
            else if (w=="--release") l.window_depth=-1;
            else if (w=="--window-depth") {
                l.window_depth=integer(arg());
                if (l.window_depth<0) throw std::invalid_argument("negative window depth");
            }
            else if (w=="--window-us") l.window_us=integer(arg());
            else if (w=="--reply-depth") l.reply_depth=integer(arg());
            else if (w=="--search-tables") l.search_tables=true;
            else if (w=="--lookup-first") l.lookup_first=true;
            else if (w=="--no-tree") l.tree=false;
            else if (w=="--all-scores") l.all_scores=true;
            else if (w=="--profiles") {
                auto path=arg();
                profiles.emplace_back(path,arg());
            }
            else if (w=="--table") tables.emplace_back(arg(),"");
            else if (w=="--trusted-table") {
                auto path=arg();
                tables.emplace_back(path,arg());
            } else if (w=="--slots") c.exact_slots=num(arg());
            else if (w=="--menu-mib") c.menu_mib=num(arg());
            else if (w.substr(0,2)=="--") throw std::invalid_argument("unknown option "+w);
            else words.push_back(w);
        }
        if (!clock && (l.exact || l.nodes<UINT64_MAX)) l.budget_us=-1;
        if (words.empty()) { std::cout << help; return 2; }
        if (control!=-1 && words[0]!="batch")
            throw std::invalid_argument("fork socket requires batch mode");
        auto setup=bench::Clock::now();
        Solver solver(c);
        for (auto& [path,hash]:tables) solver.load_table(path,hash);
        for (auto& [path,hash]:profiles) solver.load_profiles(path,hash);
        if (!signal_path.empty()) solver.load_signals(signal_path,signal_hash);
        if (!clock_path.empty()) solver.load_clocks(clock_path,clock_hash);
        if (!packet_path.empty()) solver.load_packets(packet_path,packet_hash);
        if (!decision_path.empty()) solver.load_decision(decision_path,decision_hash);
        if (!split_path.empty()) solver.load_splits(split_path,split_hash);
        if (!frontier_path.empty()) solver.load_frontier(frontier_path,frontier_hash);
        if (!boundary_path.empty()) solver.load_boundary(boundary_path,boundary_hash);
        if (l.entry) solver.prepare_entry();
        if (words[0]=="bench") {
            if (words.size()!=2) throw std::invalid_argument("expected a TSV input path");
            bench::run(solver,words[1],l,bench_options,bench::ns(setup));
        } else if (words[0]=="suite") {
            if (words.size()!=2) throw std::invalid_argument("expected one plan file");
            bench::suite(solver,words[1],l,bench_options,bench::ns(setup));
        } else if (words[0]=="batch") {
            if (words.size()!=1) throw std::invalid_argument("extra batch arguments");
            if (control!=-1 && !fork_batch(control)) return 0;
            for (std::string line; std::getline(std::cin,line);) {
                std::istringstream input(line);
                words.clear();
                for (std::string w; input>>w;) words.push_back(w);
                try { std::cout << query(solver,l,words) << std::endl; }
                catch (const std::invalid_argument& e) { std::cout << json_error(e.what()) << std::endl; }
            }
        } else std::cout << query(solver,l,words) << '\n';
    } catch (const std::invalid_argument& e) {
        std::cout << json_error(e.what()) << '\n';
        return 2;
    } catch (const std::exception& e) {
        std::cerr << "race failed: " << e.what() << '\n';
        return 1;
    }
}
