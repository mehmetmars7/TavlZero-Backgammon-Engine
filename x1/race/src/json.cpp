#include "race/solver.hpp"
#include <sstream>

namespace race {
namespace {
using Out=std::ostringstream;
const char* flag(bool b) { return b ? "true" : "false"; }
std::string quoted(const std::string& s) {
    std::string t="\"";
    for (unsigned char c:s) {
        if (c=='\\' || c=='"') t+='\\';
        t+=(c<32 || c>=127) ? '?' : char(c);
    }
    return t+'"';
}
std::string layout(Board x) { return x ? '['+show(x)+']' : "[]"; }
void play(Out& s, const Play& p) {
    s << "\"leave\":" << layout(p.leave) << ",\"play\":[";
    for (int i=0; i<p.used; ++i) {
        const auto d=p.path[i];
        if (i) s << ',';
        s << '[' << int(d.from) << ',' << int(d.to) << ',' << int(d.die) << ']';
    }
    s << ']';
}
void bounds(Out& s, const Interval& x) {
    auto lo=fraction(x.lo);
    s << "\"lo\":\"" << lo << "\",\"hi\":\"" << (x.exact() ? lo : fraction(x.hi))
      << "\",\"exact\":" << flag(x.exact());
}
void measured(Out& s, const Stats& u) {
    s << ",\"us\":" << u.us << ",\"peak_rss_kib\":" << u.peak_rss_kib
      << ",\"clock\":\"" << (u.cpu_us<0 ? "wall" : "cpu") << "\""
      << ",\"cpu_us\":" << (u.cpu_us<0 ? "null" : std::to_string(u.cpu_us))
      << ",\"overrun\":" << flag(u.overrun) << ",\"stop\":" << quoted(u.stop)
      << ",\"nodes\":" << u.nodes << ",\"hits\":" << u.hits
      << ",\"pathwise_hits\":" << u.pathwise_hits
      << ",\"table_hits\":" << u.table_hits << ",\"menus\":" << u.menus
      << ",\"evaluations\":" << u.evaluations
      << ",\"profile_hits\":" << u.profile_hits << ",\"policy_nodes\":" << u.policy_nodes
      << ",\"scalar_nodes\":" << u.scalar_nodes << ",\"pair_nodes\":" << u.pair_nodes
      << ",\"refinements\":" << u.refinements
      << ",\"assignments\":" << u.assignments << ",\"branched\":" << u.branched
      << ",\"truncated\":" << u.truncated << ",\"crossed\":" << u.crossed
      << ",\"clock_pairs\":" << u.clock_pairs << ",\"clock_gains\":" << u.clock_gains
      << ",\"packet_pairs\":" << u.packet_pairs << ",\"packet_gains\":" << u.packet_gains
      << ",\"signal_pairs\":" << u.signal_pairs << ",\"signal_gains\":" << u.signal_gains
      << ",\"entry_nodes\":" << u.entry_nodes
      << ",\"boundary_hits\":" << u.boundary_hits << ",\"boundary_checks\":" << u.boundary_checks
      << ",\"boundary_limits\":" << u.boundary_limits
      << ",\"screened\":" << u.screened << ",\"screened_out\":" << u.screened_out;
}
} // anonymous namespace

std::string json(const Result& b) {
    Out s;
    s << "{\"x\":" << layout(b.x) << ",\"y\":" << layout(b.y)
      << ",\"dice\":[" << b.dice.a << ',' << b.dice.b << "],";
    play(s,b.pick().move);
    s << ",\"status\":\"" << name(b.status) << "\",\"proved\":" << flag(b.proved())
      << ",\"unique\":" << (b.status==Status::FORCED || b.status==Status::PROVEN_UNIQUE ?
          "true" : b.status==Status::PROVEN_TIE ? "false" : "null") << ",\"ties\":[";
    for (size_t i=0; i<b.ties.size(); ++i) {
        if (i) s << ',';
        s << layout(b.ties[i]);
    }
    s << "],\"regret\":\"" << fraction(b.regret) << "\",";
    bounds(s,b.win);
    s << ",\"method\":" << quoted(b.method);
    measured(s,b.stats);
    if (b.window) {
        const auto& v=*b.window;
        s << ",\"window\":{\"complete\":" << flag(v.complete) << ",\"depth\":" << v.depth
          << ",\"numerator\":" << v.numerator << ",\"exponent\":" << v.exponent << ",\"winners\":[";
        for (size_t i=0;i<v.winners.size();++i) {
            if (i) s << ',';
            s << v.winners[i];
        }
        s << "]}";
    }
    if (b.closure) s << ",\"closure\":true";
    if (b.search_tables) s << ",\"search_tables\":true";
    if (b.pool) s << ",\"pool\":true";
    if (b.clocks) s << ",\"clocks\":true";
    if (b.packets) s << ",\"packets\":true";
    if (b.packet_utility) s << ",\"packet_utility\":true";
    if (b.signal_depth) s << ",\"signal_depth\":" << b.signal_depth;
    if (b.signal_pack>1) s << ",\"signal_pack\":" << b.signal_pack;
    if (b.policies) s << ",\"policies\":" << b.policies;
    s << ",\"actions\":[";
    for (size_t i=0; i<b.actions.size(); ++i) {
        const auto& a=b.actions[i];
        if (i) s << ',';
        s << '{';
        play(s,a.move);
        s << ',';
        bounds(s,a.win);
        if (a.boundary) s << ",\"boundary\":" << quoted(a.boundary==1?"post":"pre");
        if (a.entry_stage) s << ",\"entry_stage\":" << a.entry_stage;
        if (a.profile) s << ",\"profile\":true,\"scalar_depth\":" << a.scalar_depth
            << ",\"own_depth\":" << a.own_depth << ",\"other_depth\":" << a.other_depth;
        if (b.pool && a.primary_only) s << ",\"primary_only\":true";
        s << ",\"survivor\":" << flag(a.survivor)
          << ",\"regret\":\"" << fraction(a.regret) << "\"}";
    }
    s << ']';
    if (!b.advantages.empty()) {
        s << ",\"advantages\":[";
        for (size_t i=0;i<b.advantages.size();++i) {
            const auto& e=b.advantages[i];
            if (i) s << ',';
            s << "{\"a\":" << e.a << ",\"b\":" << e.b
              << ",\"lo\":\"" << fraction(e.lower) << "\",\"method\":" << quoted(e.method);
            if (e.mode) s << ",\"mode\":" << e.mode << ",\"cap\":" << e.cap;
            if (!e.replies.empty()) {
                s << ",\"replies\":[";
                for (size_t j=0;j<e.replies.size();j++) {
                    if (j) s << ',';
                    const auto& r=e.replies[j];
                    s << '[' << layout(r.first) << ',' << r.second << ']';
                }
                s << ']';
            }
            s << '}';
        }
        s << ']';
    }
    s << '}';
    return s.str();
}
std::string json(const Value& v) {
    Out s;
    s << '{';
    bounds(s,v.win);
    s << ",\"method\":" << quoted(v.method);
    measured(s,v.stats);
    s << '}';
    return s.str();
}
std::string json(const Comparison& c) {
    Out s;
    s << "{\"a\":" << layout(c.a) << ",\"b\":" << layout(c.b) << ',';
    bounds(s,c.advantage);
    measured(s,c.stats);
    s << '}';
    return s.str();
}
std::string json_error(const std::string& m) {
    return "{\"status\":\"INVALID_POSITION\",\"error\":"+quoted(m)+"}";
}
} // namespace race
