#pragma once
#include "race/solver.hpp"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <sys/resource.h>

namespace race::bench {
using Clock=std::chrono::steady_clock;
using Point=Clock::time_point;
inline int64_t ns(Point start) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
}
inline int64_t cpu() {
    timespec t;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)) throw std::runtime_error("CPU clock unavailable");
    return int64_t(t.tv_sec)*1000000000+t.tv_nsec;
}
// Conservative compact probabilities. Numerators have denominator 2^60.
// The separate exact flag refers to solver knowledge before reporting.
inline uint64_t report(const Int& v,bool upper) {
    static const Int step=denominator()>>60;
    Int n;
    if (upper) mpz_cdiv_q(n.get_mpz_t(),v.get_mpz_t(),step.get_mpz_t());
    else mpz_fdiv_q(n.get_mpz_t(),v.get_mpz_t(),step.get_mpz_t());
    return n.get_ui();
}
struct Request { std::string id; Board x,y; Roll r; };
struct Options {
    int skip=0, count=0, warmup=0;
    bool clear=false,open_only=false;
    std::string details;
};

inline void run(Solver& solver,const std::string& path,const Limits& limits,
                const Options& opt,int64_t setup_ns,std::ostream& out=std::cout) {
    std::ifstream f(path);
    if (!f || opt.skip<0 || opt.count<0 || opt.warmup<0)
        throw std::invalid_argument("check benchmark arguments and input path");
    std::vector<Request> requests;
    int skipped=0;
    for (std::string line;std::getline(f,line);) {
        if (line.empty() || line[0]=='#' || line.rfind("id\t",0)==0) continue;
        if (skipped++<opt.skip) continue;
        std::istringstream row(line);
        std::string x,y;
        Request q;
        if (!(row>>q.id>>x>>y>>q.r.a>>q.r.b)) throw std::invalid_argument("expected id x y d1 d2");
        q.x=parse(x); q.y=parse(y);
        requests.push_back(q);
        if (opt.count && int(requests.size())==opt.count) break;
    }
    if (requests.empty() || f.bad()) throw std::invalid_argument("empty or unreadable benchmark");
    std::ofstream details;
    if (!opt.details.empty()) {
        std::ifstream before(opt.details);
        if (before.good()) throw std::invalid_argument("choose a new details file");
        details.exceptions(std::ios::badbit|std::ios::failbit);
        details.open(opt.details);
    }
    const auto warm=Clock::now();
    for (int i=0;i<opt.warmup;++i) {
        const auto& q=requests[i%requests.size()];
        solver.best_move(q.x,q.y,q.r,limits);
    }
    const auto warm_ns=ns(warm);
    uint64_t measured=0,cost=0,n=0,solved=0;
    out << "id\tstatus\tleave\tlo60\thi60\tregret60\texact\tlegal\tchosen\tties\tsurvivors"
              << "\tmethod\tstop\twall_ns\tcpu_ns\tover\tnodes\thits\ttable\tprofiles\tmenus\tevals"
              << "\tscalar\tpolicy\tpair\trss_kib\tassignments\tbranched\ttruncated\tcrossed\tscreened\tscreened_out\tentry_nodes\tsignal_pairs\tsignal_gains\tboundary_hits\tboundary_checks\tboundary_limits\tpacket_pairs\tpacket_gains\trefinements\tclock_pairs\tclock_gains\n";
    auto start=Clock::now();
    for (const auto& q:requests) {
        if (opt.clear) solver.clear();
        const auto c=cpu();
        const auto w=Clock::now();
        Result b=solver.best_move(q.x,q.y,q.r,limits);
        const auto wall=ns(w),used=cpu()-c;
        const auto& s=b.stats;
        measured+=wall; cost+=used;
        solved+=b.proved(); ++n;
        out << q.id << '\t' << name(b.status) << '\t' << show(b.pick().move.leave)
                  << '\t' << report(b.win.lo,false) << '\t' << report(b.win.hi,true)
                  << '\t' << report(b.regret,true) << '\t' << b.win.exact()
                  << '\t' << b.actions.size() << '\t' << b.chosen << '\t' << b.ties.size() << '\t';
        bool prev=false;
        for (size_t i=0;i<b.actions.size();++i) if (b.actions[i].survivor) {
            if (prev) out << ',';
            prev=true;
            out << i;
        }
        const auto charged=limits.cpu_clock ? used : wall;
        bool over=limits.budget_us>=0 && charged/1000.0>limits.budget_us;
        out << '\t' << b.method << '\t' << (s.stop.empty()?"-":s.stop)
                  << '\t' << wall << '\t' << used << '\t' << over << '\t' << s.nodes
                  << '\t' << s.hits << '\t' << s.table_hits << '\t' << s.profile_hits
                  << '\t' << s.menus << '\t' << s.evaluations << '\t' << s.scalar_nodes
                  << '\t' << s.policy_nodes << '\t' << s.pair_nodes << '\t' << s.peak_rss_kib
                  << '\t' << s.assignments << '\t' << s.branched << '\t' << s.truncated
                  << '\t' << s.crossed << '\t' << s.screened
                  << '\t' << s.screened_out << '\t' << s.entry_nodes
                  << '\t' << s.signal_pairs << '\t' << s.signal_gains << '\t' << s.boundary_hits
                  << '\t' << s.boundary_checks << '\t' << s.boundary_limits
                  << '\t' << s.packet_pairs << '\t' << s.packet_gains << '\t' << s.refinements
                  << '\t' << s.clock_pairs << '\t' << s.clock_gains << '\n';
        if (details.is_open() && (!opt.open_only || !b.proved())) details << json(b) << '\n';
    }
    if (details.is_open()) details.close();
    out.flush();
    if (!out) throw std::runtime_error("writing benchmark failed");
    auto elapsed=ns(start);
    rusage u{};
    getrusage(RUSAGE_SELF,&u);
    std::cerr << "{\"queries\":" << n << ",\"proved\":" << solved << ",\"setup_ns\":" << setup_ns
              << ",\"warmup_ns\":" << warm_ns << ",\"calls_ns\":" << measured
              << ",\"cpu_ns\":" << cost << ",\"loop_ns\":" << elapsed
              << ",\"rss_kib\":" << u.ru_maxrss << "}\n";
}

// Reuse verified and possibly very large read-only data across repeated
// measurements, with an empty solver cache before each pass. Setup is
// charged to pass one. The process high-water RSS is cumulative.
inline void suite(Solver& solver,const std::string& plan,const Limits& defaults,
                  const Options& opt,int64_t setup_ns) {
    if (!opt.details.empty()) throw std::invalid_argument("set details paths in the plan");
    std::ifstream f(plan);
    if (!f) throw std::invalid_argument("cannot open suite plan");
    size_t jobs=0;
    for (std::string line;std::getline(f,line);) {
        if (line.empty() || line[0]=='#') continue;
        std::istringstream input(line);
        std::string path,dest,kind,clock,extra;
        auto job=opt;
        auto l=defaults;
        if (!(input>>path>>dest>>kind>>job.details>>l.budget_us>>l.guard_us>>clock)
                || (clock!="cpu" && clock!="wall") || (kind!="open" && kind!="all")
                || l.budget_us< -1 || l.guard_us<0)
            throw std::invalid_argument("expected: input output open|all details|- budget_us guard_us wall|cpu");
        l.cpu_clock=clock=="cpu";
        if (input>>std::ws && input.peek()!=std::char_traits<char>::eof()) {
            if (!(input>>l.depth>>l.policy_depth>>l.coupling>>l.reply_depth
                      >>l.window_depth>>l.window_us) || (input>>extra))
                throw std::invalid_argument("expected: depth policy_depth coupling reply_depth window_depth window_us");
        }
        if (job.details=="-") job.details.clear();
        job.open_only=kind=="open";
        if (std::filesystem::exists(dest) || (!job.details.empty() &&
           (job.details==dest || std::filesystem::exists(job.details))))
            throw std::invalid_argument("choose new output paths for suite");
        solver.clear();
        std::ofstream out;
        out.exceptions(std::ios::badbit|std::ios::failbit);
        out.open(dest);
        run(solver,path,l,job,jobs++ ? 0 : setup_ns,out);
        out.close();
    }
    if (f.bad() || !jobs) throw std::invalid_argument("empty or unreadable plan");
}
} // namespace race::bench
