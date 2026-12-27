#include "race/solver.hpp"
#include "race/moves.hpp"
#include "capacity.hpp"
#include "causal.hpp"
#include "closure.hpp"
#include "../reference/commitment_ties.hpp"
#include "packets.hpp"
#include "clocks.hpp"
#include "policy.hpp"
#include "paired.hpp"
#include "pool.hpp"
#include "frontier.hpp"
#include "deadline2.hpp"
#include "entry.hpp"
#include "../research/theory/edge_archive.hpp"
#include "../research/theory/split_archive.hpp"
#include "../reference/fractional.hpp"
#include "../research/theory/signal_archive.hpp"
#include "../research/theory/short_solver.hpp"
#include "../research/theory/window_picker.hpp"
#ifdef RACE_MEDIUM
#include "medium_data.hpp"
#endif

#include <chrono>
#include <ctime>
#include <sys/resource.h>

namespace race {
using namespace internal;
using Clock = std::chrono::steady_clock;
using Micros = std::chrono::microseconds;
const Int& denominator() {
    static const Int d = pow36(125);
    return d;
}
std::string fraction(const Int& n) {
    if (!n) return "0/1";
    if (n==denominator()) return "1/1";
    Int g;
    mpz_gcd(g.get_mpz_t(), n.get_mpz_t(), denominator().get_mpz_t());
    return Int(n/g).get_str() + '/' + Int(denominator()/g).get_str();
}
void Interval::intersect(const Interval& v) {
    if (v.lo>lo) lo=v.lo;
    if (v.hi<hi) hi=v.hi;
    if (hi<lo) throw std::logic_error("incompatible rigorous intervals");
}
const char* name(Status s) {
    switch (s) {
#define STATUS(v) case Status::v: return #v
    STATUS(FORCED); STATUS(PROVEN_UNIQUE); STATUS(PROVEN_OPTIMAL);
    STATUS(PROVEN_TIE); STATUS(BOUNDED_APPROXIMATION); STATUS(UNRESOLVED);
    STATUS(INVALID_POSITION);
#undef STATUS
    }
    throw std::logic_error("unknown solver status");
}
bool Result::proved() const {
    return status==Status::FORCED || status==Status::PROVEN_UNIQUE ||
           status==Status::PROVEN_TIE || status==Status::PROVEN_OPTIMAL;
}

namespace {
struct Stopped {};
struct Exact {
    PairKey key{};
    Int value;
};
struct Menu {
    Board board;
    std::array<std::vector<Board>,21> list;
    size_t bytes = 0;
};
struct Deadlines {
    Board board = 0;
    int t1 = 1296, t2 = 1296;
};

// A single bounded-memory cache. A conflicting write may evict a proof
// but never reuses it under another key. Hold active menus on the stack.
struct Menus {
    std::vector<std::shared_ptr<Menu>> v;
    size_t total = 0, next = 0, limit;
    explicit Menus(Config c):v(c.menu_slots),limit(c.menu_mib<<20) {}
    void put(size_t i, const std::shared_ptr<Menu>& m) {
        if (m->bytes>limit || v.empty()) return;
        if (v[i]) total-=v[i]->bytes;
        v[i]=m;
        total+=m->bytes;
        while (total>limit) {
            auto& old=v[next];
            if (old) { total-=old->bytes; old.reset(); }
            if (++next==v.size()) next=0;
        }
    }
    void clear() {
        for (auto& p:v) p.reset();
        total=0; next=0;
    }
};
} // anonymous

struct Solver::Impl {
    Config config;
    std::vector<Exact> cache;
    std::vector<Deadlines> small;
    Menus menus;
    std::unique_ptr<race_theory::ShortSolver> responses;
    std::vector<std::unique_ptr<Table>> tables;
    std::vector<std::unique_ptr<ProfileData>> profiles;
    ProfileCache profile_cache{0};
    std::unique_ptr<entry::Service> entry_bounds;
    std::unique_ptr<SignalArchive> signals;
    std::unique_ptr<PacketArchive> packets;
    std::unique_ptr<ClockArchive> clocks;
    std::unique_ptr<EdgeArchive> boundaries;
    std::unique_ptr<SplitArchive> splits;
    std::unique_ptr<FrontierArchive> frontier;
    std::unique_ptr<MenuPolicy> decisions;
    std::unique_ptr<race_theory::Edge> edge;
    Clock::time_point start;
    int64_t started_cpu=0;
    static int64_t cpu_now() {
        timespec t{};
        if (clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t))
            throw std::runtime_error("thread CPU clock unavailable");
        return int64_t(t.tv_sec)*1000000+t.tv_nsec/1000;
    }
    Limits limits;
    Stats stats;
    bool entry_used=false;
    bool used_short = false, extended = false, used_tree = false, rounded = false;

    explicit Impl(Config c):config(c),cache(c.exact_slots),
        small(std::max(size_t(1),c.menu_slots)),menus(c) { (void)capacity(); }

    void clear() {
        for (auto& e:cache) e.key={0,0};
        for (auto& e:small) e={};
        responses.reset();
        edge.reset();
        menus.clear();
        profile_cache.clear();
        if (entry_bounds) entry_bounds->clear();
    }
    void begin(const Limits& l) {
        start=Clock::now();
        if (l.cpu_clock) started_cpu=cpu_now();
        if (l.packet_utility && (!packets || !packets->can_shift()))
            throw std::invalid_argument("packet utility requires an RPK2 file");
        if (l.reply_depth<0 || l.reply_depth>4 || (l.reply_depth && (l.depth<2 || !l.coupling)))
            throw std::invalid_argument("selective replies require depth >=2, coupling and 0..4 plies");
        if (l.window_depth< -2 || l.window_depth>24 || l.window_us<0)
            throw std::invalid_argument("invalid overlap budget");
        if (l.guard_us<0 || l.short_limit<3 || l.short_limit>6 || l.depth<0 || l.depth>125 || l.policy_depth<0 || l.policy_depth>118 ||
            l.policies<1 || l.policies>pf::max_bank || l.coupling<0 || l.coupling>5 ||
            !l.selector_cap || l.selector_cap>1000000u)
            throw std::invalid_argument("unsupported refinement depth or policy count");
        if (l.signal_depth<0 || l.signal_depth>2)
            throw std::invalid_argument("use signal depth 0..2");
        if (l.entry<0 || l.entry>8 || (l.entry && !entry_bounds))
            throw std::invalid_argument("call prepare_entry and use stages 1..8");
        if (l.signal_pack!=1 && l.signal_pack!=2 && l.signal_pack!=4 && l.signal_pack!=8)
            throw std::invalid_argument("use signal pack 1, 2, 4 or 8");
        edge.reset();
        limits=l;
        if (tables.empty()) limits.search_tables=false;
        if (!signals) limits.signal_depth=0;
        if (!limits.signal_depth) limits.signal_pack=1;
        entry_used=false;
        stats={};
        used_short=extended=used_tree=rounded=false;
    }
    int64_t elapsed() const {
        return limits.cpu_clock ? cpu_now()-started_cpu : wall();
    }
    int64_t wall() const {
        return std::chrono::duration_cast<Micros>(Clock::now()-start).count();
    }
    void check() {
        if (limits.budget_us>=0 && elapsed()>=limits.budget_us-limits.guard_us) {
            stats.stop="clock"; throw Stopped{};
        }
    }
    void visit() {
        check();
        if (stats.nodes>=limits.nodes) {
            stats.stop="nodes"; throw Stopped{};
        }
        ++stats.nodes;
    }
    Stats end() {
        rusage u{};
        if (getrusage(RUSAGE_SELF,&u)==0) stats.peak_rss_kib=u.ru_maxrss;
        if (limits.cpu_clock) stats.cpu_us=elapsed();
        stats.us=wall();
        const auto consumed=limits.cpu_clock ? stats.cpu_us : stats.us;
        stats.overrun=limits.budget_us>=0 && consumed>limits.budget_us;
        return stats;
    }
    std::shared_ptr<Menu> moves(Board x) {
        const size_t i=menus.v.empty() ? 0 : BoardHash{}(x)%menus.v.size();
        if (!menus.v.empty() && menus.v[i] && menus.v[i]->board==x)
            return menus.v[i];
        ++stats.menus;
        auto m=std::make_shared<Menu>();
        m->board=x;
        m->bytes=sizeof(Menu);
        for (int r=0; r<21; ++r) {
            check();
            m->list[r]=canonical::leaves(x,rolls[r]);
            m->bytes+=sizeof(Board)*m->list[r].capacity();
        }
        menus.put(i,m);
        return m;
    }

    Deadlines two(Board x) {
        if (!x) return {};
        auto& entry=small[BoardHash{}(x)%small.size()];
        if (entry.board==x) return entry;
        const auto d=duration(x);
        if (d.earliest()>2) return entry={x,0,0};
        const int a=36*finish_one(x);
        if (d.guaranteed()<=2) return entry={x,a,1296};
        visit();
        auto m=moves(x);
        int b=0;
        for (int r=0; r<21; ++r) {
            int best=0;
            for (Board z:m->list[r]) best=std::max(best,finish_one(z));
            b+=rolls[r].weight()*best;
        }
        return entry={x,a,b};
    }

    // For g(x) <= 3 a policy realizes all of F_x, and y can realize
    // F_y(1), F_y(2) together. For g(y) <= 3 retain x's per-roll choice.
    std::optional<Int> short_value(Board x, Board y) {
        constexpr long k=1296;
        const bool first=duration(x).guaranteed()<=3;
        if (!first && duration(y).guaranteed()>3) return {};
        visit();
        used_short=true;
        Deadlines a=two(first ? x:y);
        auto loss=[&](Board b) -> long {
            Deadlines d=two(b);
            return long(a.t2-a.t1)*d.t1 + (k-a.t2)*d.t2;
        };
        static const Int u=denominator()/(k*k*36);
        if (first) return u*(36*(k*k-loss(y)));
        auto m=moves(x);
        long s=0;
        for (int r=0; r<21; ++r) {
            long best=0;
            for (Board z:m->list[r]) {
                if (!z) { best=k*k; break; } // x goes off before y moves
                best=std::max(best,loss(z));
            }
            s+=rolls[r].weight()*best;
        }
        return u*s;
    }

    Exact* slot(Board x, Board y) {
        if (cache.empty()) return nullptr;
        const size_t start=PairHash{}({x,y})%cache.size();
        // Linear probing avoids eviction storms in small subgames.
        // Every probe checks the complete key. No deletion holes.
        size_t k=start;
        for (size_t n=0; n<std::min(size_t(24),cache.size()); ++n) {
            auto& e=cache[k];
            if (!e.key.x || e.key==PairKey{x,y}) return &e;
            if (++k==cache.size()) k=0;
        }
        return &cache[start];
    }
    Int save(Board x, Board y, const Int& v) {
        if (auto* e=slot(x,y)) {
            e->key={x,y}; e->value=v;
        }
        return v;
    }

    // If the certainty test returned neither 0 nor 1, repeated 6-6
    // for one side against repeated 1-2 for the other has positive
    // probability and forces a win. Opponents cannot prevent it.
    static void interior(Board x,Board y,Interval& v,bool both=false) {
        if (v.exact()) return;
        auto witness=[](int e,bool first) {
            static const std::vector<Int> u=[](){
                std::vector<Int> u(31);
                for (int k=1;k<=30;++k) u[k]=pow36(125-k);
                return u;
            }();
            return Int(u.at(2*e-first)<<(e-first));
        };
        if (both || !v.lo) v.lo=std::max(v.lo,witness(timing(x).earliest,true));
        if (both || v.hi==denominator()) {
            Int upper=denominator()-witness(timing(y).earliest,false);
            if (upper<v.hi) v.hi=std::move(upper);
        }
        if (v.lo>v.hi) throw std::logic_error("impossible interior interval");
    }

    // Only callers with a full proof populate the exact cache.
    std::optional<Interval> known(Board x, Board y, bool allow_rounded) {
        ++stats.evaluations;
        if (!y) return Interval::point(0);
        if (!x) return Interval::point(denominator());
        if (auto* e=slot(x,y); e && e->key==PairKey{x,y}) {
            ++stats.hits;
            return Interval::point(e->value);
        }
        if (auto c=certain(x,y)) return Interval::point(*c ? denominator() : Int(0));
        if (limits.pathwise || limits.simulation) if (auto v=causal::exact(x,y,limits.simulation)) {
            ++stats.pathwise_hits;
            return Interval::point(*v);
        }
        std::optional<Interval> out;
        for (const auto& t:tables) if (t->exact() || allow_rounded) {
            if (auto b=t->get(x,y)) {
                ++stats.table_hits;
                if (b->exact()) return b;
                rounded=true;
                if (out) out->intersect(*b);
                else out=b;
            }
        }
        return out;
    }

    Int solve(Board x, Board y) {
        if (auto v=known(x,y,false)) return v->lo;
        if (limits.use_short)
            if (auto v=short_value(x,y)) return save(x,y,*v);
        visit();
        used_tree=true;
        auto m=moves(x);
        Int result=0;
        for (int r=0; r<21; ++r) {
            check();
            Int lowest=denominator();
            for (Board z:m->list[r]) {
                if (!z) { lowest=0; break; }
                if (auto* e=slot(y,z); e && e->key==PairKey{y,z}) {
                    ++stats.hits;
                    ++stats.evaluations;
                    if (e->value<lowest) lowest=e->value;
                } else {
                    auto child=solve(y,z);
                    if (child<lowest) lowest=std::move(child);
                }
                if (!lowest) break;
            }
            mpz_addmul_ui(result.get_mpz_t(),lowest.get_mpz_t(),rolls[r].weight());
        }
        if (!mpz_divisible_ui_p(result.get_mpz_t(),36))
            throw std::logic_error("game exceeds 36^125 grid");
        mpz_divexact_ui(result.get_mpz_t(),result.get_mpz_t(),36);
        result=denominator()-result;
        return save(x,y,result);
    }

    // Given the side x rolling now, intersect V(x,y) with either
    // the single overlapping deadline or the reverse-seat version.
    int boundary(Board x,Board y,Interval& win) {
        if (!boundaries || !x || !y || win.exact()) return 0;
        const auto a=duration(x),b=duration(y);
        const bool post=b.earliest()==a.guaranteed()-1;
        if (!post && a.earliest()!=b.guaranteed()) return 0;
        if (!edge) {
            // A class-wide RAB1/2 upper bound has abstraction error and
            // cannot be used to recover an integer deadline numerator.
            auto hint=[this](Board u,int t)->std::optional<uint64_t> {
                for (const auto& p:profiles) if (!p->aggregate)
                    if (auto v=p->get(u)) return v->get(0,t);
                return {};
            };
            auto tail=[this](Board u) {return boundaries->lookup(u);};
            auto budget=[this](){ visit(); ++stats.boundary_checks; };
            edge=std::make_unique<race_theory::Edge>(config.boundary_states,budget,hint,tail);
        }
        auto v=post ? edge->evaluate(y,x,false) : edge->evaluate(x,y,true);
        if (!v) { ++stats.boundary_limits; return 0; }
        Int scale=pow36(125-v->exponent);
        auto numerator=[&](Board arg) {
            Int value;
            mpz_import(value.get_mpz_t(),1,1,sizeof(arg),0,0,&arg);
            value*=scale;
            return value;
        };
        Interval cut{numerator(v->lo),numerator(v->hi)};
        win.intersect(post?cut.flipped():cut);
        ++stats.boundary_hits;
        return post?1:2;
    }

    // An adaptive deadline comparison returns only verified winners and
    // a directed sign. Unsuccessful attempts leave prior evidence intact.
    void overlap(Result& b) {
        if (limits.window_depth< -1 || !limits.refine || b.proved() || limits.exact) return;
        const auto t=duration(b.y);
        int earliest=16,latest=0;
        for (const auto& a:b.actions) {
            const auto c=duration(a.move.leave);
            earliest=std::min(earliest,c.earliest());
            latest=std::max(latest,c.guaranteed());
        }
        using Picker=race_theory::WindowPicker;
        const bool release=limits.window_depth<0;
        const bool forward=t.guaranteed()<=Picker::horizon+1 && t.guaranteed()-earliest<=Picker::max_width;
        const bool reverse=latest<=Picker::horizon && latest+1-t.earliest()<=Picker::max_width;
        if (!reverse && (release || !forward)) return;
        check();
        const int64_t start_us=elapsed();
        struct LocalStop {};
        auto poll=[&]() {
            visit();
            if (limits.window_us && elapsed()-start_us>=limits.window_us) throw LocalStop{};
        };
        auto head=[this](Board u,int d)->std::optional<uint64_t> {
            for (const auto& p:profiles) if (!p->aggregate)
                if (auto v=p->get(u)) return v->get(0,d);
            return {};
        };
        race_theory::Edge::TailHint tail;
        if (boundaries) tail=[this](Board u) {return boundaries->lookup(u);};
        auto helper=std::make_unique<Picker>(config.boundary_states,poll,head,tail);
        std::optional<Picker::Decision> answer;
        try {
            answer=release ? helper->pick_release(b.x,b.y,b.dice.a,b.dice.b) :
                helper->pick(b.x,b.y,b.dice.a,b.dice.b,limits.window_depth);
        } catch (const LocalStop&) {return;}
        if (!answer || answer->winners.empty()) return;
        WindowProof proof;
        proof.complete=answer->exact_set;
        proof.depth=limits.window_depth;
        proof.exponent=answer->exponent;
        mpz_import(proof.numerator.get_mpz_t(),1,1,sizeof(answer->gap),0,0,&answer->gap);
        const bool strict=proof.complete && answer->winners.size()==1;
        if (proof.exponent<0 || proof.exponent>35 || strict!=answer->strict ||
            bool(answer->gap)!=strict) throw std::logic_error("invalid overlap result");
        std::vector<bool> win(b.actions.size());
        for (Board z:answer->winners) {
            size_t i=0;
            while (i<b.actions.size() && b.actions[i].move.leave!=z) ++i;
            if (i==b.actions.size() || win[i]) throw std::logic_error("invalid overlap winner");
            win[i]=true;
            proof.winners.push_back(i);
        }
        // Distinct exact values differ by at least one unit of 36^-125.
        Int margin=proof.complete ? 1 : 0;
        if (strict) margin=proof.numerator*pow36(125-proof.exponent);
        const auto leader=proof.winners.front();
        for (size_t j=0;j<win.size();j++) if (j!=leader) {
            b.advantages.push_back({leader,j,win[j]?Int(0):margin,"overlap"});
            if (win[j]) b.advantages.push_back({j,leader,0,"overlap"});
        }
        b.window=std::move(proof);
        decide(b);
    }

    // Extended finite formula is optional at a root. Use the caller's
    // budget, including interrupted searches. Only complete values are saved.
    void short_response(Board x, Board y, Interval& win) {
        if (win.exact() || !limits.use_short || limits.short_limit<=3 ||
            std::min(duration(x).guaranteed(),duration(y).guaranteed())>limits.short_limit) return;
        check();
        if (!responses) {
            responses=std::make_unique<race_theory::ShortSolver>(
                std::min<size_t>(config.exact_slots,65536));
            responses->check=[this]() { check(); };
        }
        auto update=[&](){
            stats.nodes+=responses->expanded;
            stats.hits+=responses->hits;
        };
        std::optional<mpq_class> score;
        try {
            score=responses->pre(x,y,limits.nodes-stats.nodes);
        } catch (Stopped&) { update(); throw; }
        update();
        if (!score) {
            stats.stop="nodes";
            throw Stopped{};
        }
        auto d=score->get_den();
        if (!mpz_divisible_p(denominator().get_mpz_t(),d.get_mpz_t()))
            throw std::logic_error("invalid extended denominator");
        extended=true;
        Int numerator=(denominator()/d)*score->get_num();
        win.intersect(Interval::point(save(x,y,numerator)));
    }

    // A complete winning set separates all other actions strictly on
    // the 36^125 grid. A partial set certifies weak edges only.
    void decision_edges(Result& b) {
        if (!decisions || b.actions.size()<2) return;
        auto selected=decisions->winners(b.x,b.y,int(b.actions.size()),
            [&](int i) {return b.actions[i].move.leave;});
        if (selected.empty()) return;
        std::vector<bool> member(b.actions.size());
        for (int i:selected) member[i]=true;
        const size_t winner=selected.front();
        for (size_t j=0;j<b.actions.size();++j) if (j!=winner) {
            b.advantages.push_back({winner,j,member[j]?0:1,"decision-table"});
            if (member[j]) b.advantages.push_back({j,winner,0,"decision-table"});
        }
    }
    void split_edges(Result& b) {
        if (!splits || b.actions.size()<2) return;
        auto pick=splits->pick(b.x,b.y,b.dice);
        if (!pick) return;
        std::vector<bool> selected(b.actions.size());
        for (Board z:pick->winners) {
            auto it=std::find_if(b.actions.begin(),b.actions.end(),
                [z](const Action& a) { return a.move.leave==z; });
            if (it==b.actions.end()) throw std::logic_error("illegal split winner");
            selected[it-b.actions.begin()]=true;
        }
        for (size_t i=0;i<b.actions.size();++i) if (selected[i])
            for (size_t j=0;j<b.actions.size();++j) if (j!=i)
                b.advantages.push_back({i,j,(pick->exact_set && !selected[j])?1:0,"split-policy"});
    }

    bool second_edges(Result& b) {
        size_t slow=b.actions.size();
        for (size_t i=0;i<b.actions.size();++i) {
            Board v=b.actions[i].move.leave;
            if (duration(v).guaranteed()==2 && finish_one(v)==5) continue;
            if (slow!=b.actions.size()) return false;
            slow=i;
        }
        if (slow==b.actions.size()) return false;
        int pick=second_clock::better(b.actions[slow].move.leave,b.y);
        if (!pick) return false;
        size_t lead=pick>0?slow:(slow==0?1:0);
        for (size_t i=0;i<b.actions.size();++i) if (i!=lead) {
            bool tied=pick<0 && i!=slow;
            b.advantages.push_back({lead,i,tied?0:1,"response-bit"});
            if (tied) b.advantages.push_back({i,lead,0,"response-bit"});
        }
        decide(b);
        return true;
    }
    void frontier_edges(Result& b) {
        if (!frontier || b.actions.size()<2 || b.status==Status::PROVEN_UNIQUE ||
            b.ties.size()+1==b.actions.size() || men(b.x)>frontier->men_limit()) return;
        const auto clock=duration(b.y);
        if (clock.guaranteed()==1) return;
        const int d=clock.earliest();
        int least=126;
        for (const auto& a:b.actions)
            least=std::min(least,duration(a.move.leave).guaranteed());
        if (least!=d) return;
        if (d==2 && second_edges(b)) return;
        if (d>=3) {
            auto leave=[&](size_t j) {return b.actions[j].move.leave;};
            std::vector<size_t> best;
            if (d==3)
                best=frontier->third.winners(b.x,b.dice,b.y,b.actions.size(),leave);
            else try {
                best=frontier->later.winners(b.x,b.dice,b.y,b.actions.size(),leave,
                        config.boundary_states,[this](){visit();++stats.boundary_checks;});
            } catch (const Stopped&) {return;}
            if (!best.empty()) {
                ++stats.table_hits;
                const auto first=best.front();
                const char* name=d==3?"response-class":"response-program";
                for (size_t i=0;i<b.actions.size();++i) if (i!=first) {
                    bool tie=std::find(best.begin(),best.end(),i)!=best.end();
                    b.advantages.push_back({first,i,tie?0:1,name});
                    if (tie) b.advantages.push_back({i,first,0,name});
                }
                decide(b);
                return;
            }
        }
        using Range=FrontierArchive::Range;
        std::vector<Range> bounds;
        bounds.reserve(b.actions.size());
        size_t leader=0;
        for (const auto& a:b.actions) {
            auto v=frontier->get(a.move.leave,d);
            if (!v) return;
            ++stats.table_hits;
            if (v->upper && (bounds.empty() || !bounds[leader].upper ||
                v->upper<bounds[leader].upper || (v->upper==bounds[leader].upper &&
                v->lower<bounds[leader].lower))) leader=bounds.size();
            bounds.push_back(*v);
        }
        const auto top=bounds[leader];
        if (!top.upper) throw std::logic_error("missing minimum guarantee");
        bool changed=false;
        for (size_t j=0;j<bounds.size();++j) if (j!=leader) {
            const auto v=bounds[j];
            if (top.upper>v.lower) continue;
            b.advantages.push_back({leader,j,top.upper<v.lower?1:0,"deadline-rank"});
            if (v.upper && v.upper==top.lower)
                b.advantages.push_back({j,leader,0,"deadline-rank"});
            changed=true;
        }
        if (changed) decide(b);
    }

    void commitment_edges(Result& b) {
        if (!limits.commitment || b.actions.size()<2 ||
            b.status==Status::PROVEN_UNIQUE || b.ties.size()+1==b.actions.size()) return;
        auto z=reference::commitment::pick(b.x,b.y,b.dice.a,b.dice.b);
        if (!z) return;
        auto it=std::find_if(b.actions.begin(),b.actions.end(),
                             [&](const Action& a){return a.move.leave==*z;});
        if (it==b.actions.end()) throw std::logic_error("illegal commitment witness");
        auto winner=size_t(it-b.actions.begin());
        // Encode the complete set as a star. Strict losses are at least
        // one grid unit by the duration bound. A second weak edge proves
        // equality without a quadratic list of pairwise ties.
        for (size_t i=0;i<b.actions.size();++i) if (i!=winner) {
            auto tied=reference::commitment::eligible(b.x,b.y,b.dice.a,b.dice.b,b.actions[i].move.leave);
            if (!tied) throw std::logic_error("missing commitment class");
            b.advantages.push_back({winner,i,*tied?0:1,"commitment"});
            if (*tied) b.advantages.push_back({i,winner,0,"commitment"});
        }
        decide(b);
    }
    void medium_edges(Result& b) {
#ifdef RACE_MEDIUM
        if (!limits.use_short || limits.short_limit<4 || b.actions.size()<2 || b.proved()) return;
        auto z=race_theory::medium_policy.pick(b.x,b.y,b.dice.a,b.dice.b);
        if (!z) return;
        size_t winner=b.actions.size();
        for (size_t i=0;i<b.actions.size();++i)
            if (b.actions[i].move.leave==*z) winner=i;
        if (winner==b.actions.size()) throw std::logic_error("illegal medium witness");
        for (size_t i=0;i<b.actions.size();++i) if (i!=winner)
            b.advantages.push_back({winner,i,0,"medium-policy"});
        decide(b);
#else
        (void)b;
#endif
    }

    // Complete all cheap root bounds first. Limit checks below only
    // interrupt optional refinements.
    void improve(Board x, Board y, Interval& win, bool tree) {
        if (win.exact()) return;
        if (tree) win.intersect(Interval::point(solve(x,y)));
        else if (limits.use_short) {
            if (auto v=short_value(x,y)) win.intersect(Interval::point(save(x,y,*v)));
        }
    }
    std::string label(bool exact) const {
        if (used_tree && exact) return "exact-dp";
        if (stats.scalar_nodes || stats.policy_nodes) return "profile-search";
        if (stats.boundary_hits) return "single-deadline";
        if (extended) return "short-response";
        if (used_short) return "three-turn";
        if (entry_used) return "entry";
        if (stats.clock_pairs) return "clocks";
        if (stats.packet_pairs) return "packets";
        if (stats.signal_pairs) return "signals";
        if (stats.pathwise_hits) return limits.simulation ? "joint-deadlines" : "pathwise";
        if (stats.table_hits) return rounded ? "rounded-table" : "exact-table";
        if (stats.profile_hits) return "profiles";
        if (stats.hits && exact) return "memo";
        return exact ? "terminal-or-timing" : "capacity";
    }
    std::optional<View> profile(Board x) {
        if (profiles.empty()) return {};
        auto& row=profile_cache.rows[BoardHash{}(x)%profile_cache.rows.size()];
        if (row.key!=x || !x) {
            row.key=x;
            row.view.reset();
            for (const auto& data:profiles) {
                if (auto v=data->get(x)) {
                    row.view=*v;
                    break;
                }
            }
        }
        stats.profile_hits+=bool(row.view);
        return row.view;
    }
    Score bonus(size_t x,size_t y,bool first) const {
        const auto depth=limits.signal_depth;
        if (limits.signal_pack==1) return signals->bonus(x,y,first,depth);
        auto a=signals->view(x),b=signals->view(y);
        using reference::fractional::bonus;
        switch (limits.signal_pack) {
            case 2: return bonus<2>(a,b,first,depth,signal_data::unpack);
            case 4: return bonus<4>(a,b,first,depth,signal_data::unpack);
            case 8: return bonus<8>(a,b,first,depth,signal_data::unpack);
        }
        throw std::logic_error("unknown posterior capacity");
    }
    Band correct(Board x,Board y,View a,View b,Band v) {
        if ((!limits.signal_depth && !packets && !clocks) || v.exact()) return v;
        // The first bank owns every hit within its family. Its F and
        // policy 1 are cryptographically bound to the supplied sidecar.
        const auto& source=*profiles.front();
        if (!source.family.has(x) || !source.family.has(y)) return v;
        const auto i=(*source.rank)(x),j=(*source.rank)(y);
        const Band original=v;
        if (limits.signal_depth) {
            ++stats.signal_pairs;
            const auto bonus_x=bonus(i,j,true);
            const auto bonus_y=bonus(j,i,false);
            // RSG2 uses a common lower overlap for the whole bank.
            // RSG1 uses the larger overlaps of policy one only.
            const auto lo=signals->common() ? v.lo+bonus_x :
                (bonus_x ? pf::guarantee(a,b,0,1)+bonus_x : v.lo);
            const auto hi=signals->common() ? v.hi-bonus_y :
                (bonus_y ? pf::one-pf::guarantee(b,a,1,1)-bonus_y : v.hi);
            stats.signal_gains+=lo>v.lo || hi<v.hi;
            v.tighten({lo,hi});
        }
        // The two disclosures bound the same loss. Never add bonuses.
        if (packets) {
            ++stats.packet_pairs;
            auto lo=original.lo+packets->bonus(i,j,true);
            auto hi=original.hi-packets->bonus(j,i,false);
            stats.packet_gains+=lo>v.lo || hi<v.hi;
            v.tighten({lo,hi});
        }
        if (clocks) {
            ++stats.clock_pairs;
            // These corrections depend on the specific X policy.
            // Combine complete guarantees, never individual bonuses.
            auto alt=clocks->evaluate(i,j,a,b,true,limits.policies);
            stats.clock_gains+=alt.lo>v.lo || alt.hi<v.hi;
            v.tighten(alt);
        }
        return v;
    }
    Score shifted_gain(Board x,Board y,int k) {
        const auto& f=*profiles.front();
        if (!f.family.has(x) || !f.family.has(y)) return 0;
        ++stats.packet_pairs;
        Score gain=packets->shifted((*f.rank)(x),(*f.rank)(y),k);
        stats.packet_gains+=gain>0;
        return gain;
    }
    Band combine_profiles(Board x,Board y,std::optional<Pool>& left) {
        if (!left) {
            left.emplace(x,profiles);
            stats.profile_hits+=left->supply.size();
        }
        Pool right(y,profiles);
        stats.profile_hits+=right.supply.size();
        return left->evaluate(right,limits.policies);
    }
    bool root_profile(Board x, Board y, std::optional<Interval>& v,
                      std::optional<Pool>* reuse=nullptr,bool defer=false) {
        if (profiles.empty() || (v && v->exact())) return false;
        const auto a=profile(x),b=profile(y);
        if (!a || !b) return false;
        auto base=Search<Impl>(*this).base(x,y,*a,*b);
        if (!defer && limits.pool && profiles.size()>1 && !base.exact()) {
            std::optional<Pool> local;
            base.tighten(combine_profiles(x,y,reuse?*reuse:local));
        }
        auto interval=to_grid(base);
        if (v) v->intersect(interval);
        else v=std::move(interval);
        // Any individual bank could have attained a zero endpoint
        // before the exact 66 vs 12 event bound. Retain that evidence
        // even if pooling already moved the endpoint into (0,1).
        if (!defer && limits.pool && profiles.size()>1) interior(x,y,*v,true);
        return true;
    }
    void entry_stages(Result& b) {
        if (!entry_used || !limits.refine || limits.exact) return;
        for (int stage=2;stage<=limits.entry;++stage) {
            if (b.proved() && !limits.all_scores) return;
            for (auto& a:b.actions) {
                if (!a.entry_stage || a.win.exact() || (!limits.all_scores && !a.survivor)) continue;
                check();
                auto v=entry_bounds->next(b.y,a.move.leave,stage,*this);
                a.win.intersect(to_grid(v.flip()));
                a.entry_stage=stage;
            }
            decide(b);
        }
    }
    void profile_stages(Result& b) {
        if (!b.policies || !limits.refine || (b.proved() && !limits.all_scores)) return;
        // Entry projections are also reported with a policy count, even
        // when no complete pair belongs to a closed database.
        if (std::none_of(b.actions.begin(),b.actions.end(),[](const Action& a){return a.profile;})) return;
        Search<Impl> search(*this);
        std::optional<Paired<Impl>> front;
        if (limits.reply_screen && limits.screen && limits.depth) front.emplace(*this,search);
        const bool extend=limits.adaptive && limits.depth==2 && limits.coupling;
        const int max_depth=extend ? 3 : limits.depth;
        for (int d=1;d<=std::max(limits.policy_depth,max_depth);++d) {
            if (d==2 && d<=limits.depth && limits.coupling && limits.refine) {
                if (front) front->run(b);
                else Paired<Impl>(*this,search).run(b);
                if (b.proved() && !limits.all_scores) return;
            } else if (d<=max_depth) {
                for (auto& a:b.actions) {
                    if (!a.profile || a.win.exact() || (!limits.all_scores && !a.survivor)) continue;
                    check();
                    Band v=(front && d==1) ? front->first(b.y,a.move.leave)
                                            : search.value(b.y,a.move.leave,d);
                    a.win.intersect(to_grid(v.flip()));
                    a.scalar_depth=d;
                }
                decide(b);
                if (b.proved() && !limits.all_scores) return;
            }
            if (d<=limits.policy_depth) {
                for (auto& a:b.actions) {
                    if (!a.profile || a.win.exact() || (!limits.all_scores && !a.survivor)) continue;
                    check();
                    auto own=search.utility(a.move.leave,b.y,1,d);
                    a.win.intersect({to_grid(own.lo),denominator()});
                    a.own_depth=d;
                    // One opposing turn gives the same upper inequality
                    // as the first layer of the y commitment program.
                    if (d>1 || !a.scalar_depth) {
                        auto opp=search.utility(b.y,a.move.leave,0,d);
                        a.win.intersect({0,to_grid(pf::one-opp.lo)});
                        a.other_depth=d;
                    }
                }
                decide(b);
                if (b.proved() && !limits.all_scores) return;
            }
        }
    }

    Value value(Board x, Board y, const Limits& l) {
        begin(l);
        validate(x,y);
        Value v;
        auto w=known(x,y,true);
        const bool prof=root_profile(x,y,w);
        if (w) v.win=*w;
        else {
            auto cx=capacity()(x),cy=capacity()(y);
            v.win=coarse(cx,cy);
            if (limits.entry) {
                v.win.intersect(to_grid(entry_bounds->fast(x,y,cx,cy,l.policies)));
                entry_used=true;
            }
        }
        interior(x,y,v.win);
        try {
            boundary(x,y,v.win);
            improve(x,y,v.win,false);
            if (l.exact || l.refine) short_response(x,y,v.win);
            if (entry_used && l.refine && !l.exact)
                for (int d=2;d<=l.entry && !v.win.exact();++d) {
                    check();
                    v.win.intersect(to_grid(entry_bounds->next(x,y,d,*this)));
                }
            if (prof && limits.refine && !limits.exact) {
                Search<Impl> search(*this);
                for (int d=1;d<=std::max(limits.depth,limits.policy_depth) && !v.win.exact();++d) {
                    if (d<=limits.depth) v.win.intersect(to_grid(search.value(x,y,d)));
                    if (d<=limits.policy_depth) {
                        v.win.intersect({to_grid(search.utility(x,y,0,d).lo),denominator()});
                        v.win.intersect({0,to_grid(pf::one-search.utility(y,x,1,d).lo)});
                    }
                }
            }
            if (limits.exact || (limits.refine && limits.tree)) improve(x,y,v.win,true);
        } catch (Stopped&) {}
        v.method=label(v.win.exact());
        v.stats=end();
        return v;
    }

    void order_edges(Result& b) {
        for (const auto& t:tables) if (t->ranked()) {
            const int sum=pips(b.actions.front().move.leave);
            const bool cross=std::any_of(b.actions.begin(),b.actions.end(),
                [&](const Action& a){return pips(a.move.leave)!=sum;});
            std::vector<std::pair<order::Entry,size_t>> row;
            for (size_t j=0; j<b.actions.size(); ++j)
                if (auto v=t->rank(b.y,b.actions[j].move.leave,cross))
                    row.emplace_back(*v,j);
            if (row.size()<2) continue;
            const auto [best,i]=*std::min_element(row.begin(),row.end(),
                [](const auto& a,const auto& b){return a.first.rank<b.first.rank;});
            const Int grid=t->grid();
            for (auto [u,j]:row) if (i!=j) {
                // A smaller V(y,z) is better for the mover. Sorted centers
                // differ by at least radius+1 grid units on strict separation.
                if (t->exact_order()) {
                    if (u.rank>best.rank)
                        b.advantages.push_back({i,j,1,"exact-order"});
                    else {
                        b.advantages.push_back({i,j,0,"exact-order"});
                        b.advantages.push_back({j,i,0,"exact-order"});
                    }
                } else if (u.rank>best.last)
                    b.advantages.push_back({i,j,grid,"order-strict"});
                else {
                    b.advantages.push_back({i,j,-grid*best.radius,"order-near"});
                    b.advantages.push_back({j,i,-grid*(2*best.radius),"order-near"});
                }
            }
        }
    }

    // Propagate signed difference constraints and intersect every direct
    // comparison with the scalar intervals. A strict loss of a discarded
    // action is proof of its elimination, never a reason to omit its bound.
    void directed(Result& b) {
        const size_t n=b.actions.size();
        std::vector<std::vector<const Advantage*>> arcs(n);
        for (const auto& e:b.advantages) {
            if (e.a==e.b || e.a>=n || e.b>=n)
                throw std::logic_error("invalid comparison indices");
            arcs[e.a].push_back(&e);
        }
        for (size_t step=0; step<n; ++step) {
            bool changed=false;
            for (const auto& e:b.advantages) {
                auto& a=b.actions[e.a].win;
                auto& c=b.actions[e.b].win;
                if (a.lo<c.lo+e.lower) { a.lo=c.lo+e.lower; changed=true; }
                if (c.hi>a.hi-e.lower) { c.hi=a.hi-e.lower; changed=true; }
                if (a.lo>a.hi || c.lo>c.hi)
                    throw std::logic_error("inconsistent comparison bounds");
            }
            if (!changed) break;
            if (step+1==n) throw std::logic_error("positive advantage cycle");
        }
        if (b.closure) return close_risks(b);
        std::vector<size_t> ix(n),stamp(n,n);
        std::iota(ix.begin(),ix.end(),0);
        std::sort(ix.begin(),ix.end(),[&](size_t i,size_t j){
            return b.actions[i].win.hi>b.actions[j].win.hi;
        });
        std::vector<Int> term(n);
        Int maximum=0;
        for (const auto& a:b.actions) maximum=std::max(maximum,a.win.lo);
        for (auto& a:b.actions) a.survivor=a.win.hi>=maximum;
        size_t pick=0;
        bool strict=false;
        for (size_t i=0; i<n; ++i) {
            auto& a=b.actions[i];
            Int loss=-denominator();
            stamp[i]=i;
            for (auto* e:arcs[i]) {
                const size_t j=e->b;
                if (stamp[j]!=i) {
                    stamp[j]=i;
                    term[j]=b.actions[j].win.hi-a.win.lo;
                }
                if (term[j]>-e->lower) term[j]=-e->lower;
                if (e->lower>0) b.actions[j].survivor=false;
            }
            for (auto* e:arcs[i]) loss=std::max(loss,term[e->b]);
            for (size_t j:ix) if (stamp[j]!=i) {
                if (loss<b.actions[j].win.hi-a.win.lo) loss=b.actions[j].win.hi-a.win.lo;
                break;
            }
            a.regret=loss>0 ? loss : Int(0);
            const auto& u=b.actions[pick];
            if (!i || a.regret<u.regret || (a.regret==u.regret &&
                (a.win.lo>u.win.lo || (a.win.lo==u.win.lo && a.win.hi>u.win.hi)))) {
                pick=i;
                strict=loss<0;
            }
        }
        // For the common optimum M, (M-v_i) <= (M-v_j)-d_ij.
        // Transfer a certificate across exact ties and proof chains.
        for (size_t k=1;k<n;++k) {
            bool changed=false;
            for (const auto& e:b.advantages) {
                auto& a=b.actions[e.a];
                auto& c=b.actions[e.b];
                if (a.regret>c.regret-e.lower) {
                    a.regret=c.regret-e.lower;
                    if (a.regret<0) throw std::logic_error("inconsistent signed loss");
                    changed=true;
                }
            }
            if (!changed) break;
        }
        for (size_t i=0;i<n;++i) {
            const auto& a=b.actions[i];
            const auto& u=b.actions[pick];
            if (a.regret<u.regret || (a.regret==u.regret &&
                (a.win.lo>u.win.lo || (a.win.lo==u.win.lo && a.win.hi>u.win.hi)))) {
                pick=i;
                strict=false;
            }
        }
        b.chosen=pick;
        b.win=b.pick().win;
        b.regret=b.pick().regret;
        b.ties.clear();
        if (strict) b.status=Status::PROVEN_UNIQUE;
        else if (!b.regret) {
            for (size_t j=0;j<n;++j) if (j!=pick && !b.actions[j].regret)
                b.ties.push_back(b.actions[j].move.leave);
            b.status=b.ties.empty() ? Status::PROVEN_OPTIMAL : Status::PROVEN_TIE;
        } else b.status=b.regret==denominator() ? Status::UNRESOLVED :
                                                Status::BOUNDED_APPROXIMATION;
    }

    // Maintain the two largest upper endpoints, so excluding one's own
    // interval never requires a quadratic scan, even on large doubles.
    void decide(Result& b) {
        if (!b.advantages.empty()) return directed(b);
        const size_t n=b.actions.size();
        const Int* hi=nullptr;
        const Int* next=nullptr;
        Int maximum=0;
        for (const auto& a:b.actions) {
            if (!hi || *hi<a.win.hi) { next=hi; hi=&a.win.hi; }
            else if (!next || *next<a.win.hi) next=&a.win.hi;
            if (a.win.lo>maximum) maximum=a.win.lo;
        }
        size_t pick=0;
        b.ties.clear();
        for (size_t i=0; i<n; ++i) {
            auto& a=b.actions[i];
            const auto* other=(&a.win.hi==hi) ? next : hi;
            a.regret=other && *other>a.win.lo ? Int(*other-a.win.lo) : Int(0);
            a.survivor=a.win.hi>=maximum;
            const auto& u=b.actions[pick];
            if (a.regret<u.regret || (a.regret==u.regret &&
                (a.win.lo>u.win.lo || (a.win.lo==u.win.lo && a.win.hi>u.win.hi)))) pick=i;
        }
        b.chosen=pick;
        const auto& winner=b.pick();
        b.win=winner.win; b.regret=winner.regret;
        const auto* other=(&winner.win.hi==hi) ? next : hi;
        if (!other) b.status=Status::FORCED;
        else if (winner.win.lo>*other) b.status=Status::PROVEN_UNIQUE;
        else if (b.regret==0) {
            for (const auto& a:b.actions) if (&a!=&winner && a.regret==0)
                b.ties.push_back(a.move.leave);
            b.status=b.ties.empty() ? Status::PROVEN_OPTIMAL : Status::PROVEN_TIE;
        } else b.status=b.regret==denominator() ? Status::UNRESOLVED :
                                                Status::BOUNDED_APPROXIMATION;
    }
    Result best(Board x, Board y, Roll dice, const Limits& l) {
        begin(l);
        validate(x,y);
        Result b;
        b.x=x; b.y=y; b.dice=dice; b.closure=l.closure;
        const auto legal=canonical::plays(x,dice);
        b.actions.reserve(legal.size());
        // A complete numerical projection, possibly with separate rank
        // evidence, can close the entire menu. Avoid even touching large
        // policy banks in that case. On any miss discard the trial before
        // preparing the normal proof. Work counters cover both passes.
        if (l.lookup_first && !l.exact && !l.all_scores && !tables.empty()) {
            for (const auto& p:legal) {
                auto v=known(y,p.leave,true);
                if (!v) break;
                interior(y,p.leave,*v);
                b.actions.push_back({p,v->flipped()});
            }
            if (b.actions.size()==legal.size()) {
                order_edges(b);
                decide(b);
                if (b.proved()) {
                    b.method=b.advantages.empty() ? label(b.win.exact()) :
                        b.advantages.front().method=="exact-order" ? "exact-order" : "interval-order";
                    b.stats=end();
                    return b;
                }
            }
            b.actions.clear();
            b.advantages.clear();
        }
        std::optional<Curves> source;
        std::optional<Pool> opponent;
        const bool defer=l.pool && l.staged_pool && !l.exact && !l.all_scores &&
                         profiles.size()>1;
        for (const auto& p:legal) {
            auto it=known(y,p.leave,true);
            bool prof=root_profile(y,p.leave,it,&opponent,defer);
            const bool use_entry=limits.entry && !it;
            if (!it) {
                if (!source) source=capacity()(y);
                auto right=capacity()(p.leave);
                it=coarse(*source,right);
                if (use_entry) {
                    entry_used=true;
                    it->intersect(to_grid(entry_bounds->fast(y,p.leave,*source,right,l.policies)));
                }
            }
            interior(y,p.leave,*it);
            b.actions.push_back({p,it->flipped()});
            b.actions.back().profile=prof;
            b.actions.back().primary_only=defer && prof;
            if (use_entry) b.actions.back().entry_stage=1;
            if (prof || use_entry) b.policies=limits.policies;
        }
        if (b.policies) {
            b.pool=!defer && l.pool && profiles.size()>1;
            b.packets=bool(packets);
            b.clocks=bool(clocks);
            b.packet_utility=limits.packet_utility;
            b.search_tables=limits.search_tables;
            b.signal_depth=limits.signal_depth;
            b.signal_pack=limits.signal_pack;
        }
        order_edges(b);
        split_edges(b);
        decision_edges(b);
        if ((l.pathwise || l.simulation) && causal::policy(b,l.simulation)) ++stats.pathwise_hits;
        decide(b);
        frontier_edges(b);
        commitment_edges(b);
        medium_edges(b);
        auto stage=[&](bool tree) {
            for (auto& a:b.actions) {
                if (a.win.exact() || (!l.exact && tree && !a.survivor)) continue;
                check();
                auto v=a.win.flipped();
                improve(y,a.move.leave,v,tree);
                a.win=v.flipped();
            }
        };
        try {
            // Revisit only contenders lacking a complete static verdict.
            // Skipping an intersection cannot make a bound stronger. At
            // any interruption each action still has its first-pass proof.
            if (defer && b.policies && !b.proved()) {
                for (auto& a:b.actions) if (a.profile && a.survivor && !a.win.exact()) {
                    check();
                    auto v=a.win.flipped();
                    v.intersect(to_grid(combine_profiles(y,a.move.leave,opponent)));
                    interior(y,a.move.leave,v,true);
                    a.win=v.flipped();
                    a.primary_only=false;
                    b.pool=true;
                }
                decide(b);
            }
            overlap(b);
            if (boundaries && (!b.proved() || l.all_scores || l.exact)) {
                for (auto& a:b.actions) {
                    if (a.win.exact() || (!l.all_scores && !l.exact && !a.survivor)) continue;
                    auto v=a.win.flipped();
                    a.boundary=boundary(y,a.move.leave,v);
                    a.win=v.flipped();
                }
                decide(b);
            }
            if (l.use_short) { stage(false); decide(b); }
            if (l.use_short && l.short_limit>3 &&
                (l.exact || (l.refine && (l.all_scores || !b.proved())))) {
                for (auto& a:b.actions) {
                    if (a.win.exact() || (!a.survivor && !l.exact && !l.all_scores)) continue;
                    auto v=a.win.flipped();
                    short_response(y,a.move.leave,v);
                    a.win=v.flipped();
                }
                decide(b);
            }
            entry_stages(b);
            if (!l.exact) profile_stages(b);
            if (l.exact || (!b.proved() && l.refine && l.tree)) stage(true);
        } catch (Stopped&) {}
        decide(b);
        if (b.advantages.empty()) b.method=label(b.win.exact());
        else if (b.window) b.method=b.window->depth<0 ? "release" : "overlap";
        else if (stats.pair_nodes) b.method="coupling";
        else if (b.advantages.back().method=="pathwise" ||
                 b.advantages.back().method=="simulation" ||
                 b.advantages.back().method=="commitment" ||
                 b.advantages.back().method=="deadline-rank" ||
                 b.advantages.back().method=="response-bit" ||
                 b.advantages.back().method=="response-class" ||
                 b.advantages.back().method=="response-program" ||
                 b.advantages.back().method=="medium-policy" ||
                 b.advantages.back().method=="decision-table" ||
                 b.advantages.back().method=="split-policy") b.method=b.advantages.back().method;
        else b.method=b.advantages.front().method=="exact-order" ? "exact-order" : "interval-order";
        b.stats=end();
        return b;
    }
};

Solver::Solver(Config c): engine(std::make_unique<Impl>(c)) {}
Solver::~Solver() = default;
Solver::Solver(Solver&&) noexcept = default;
Solver& Solver::operator=(Solver&&) noexcept = default;
void Solver::load_table(const std::string& path, const std::string& digest) {
    engine->tables.push_back(std::make_unique<Table>(path,digest));
    engine->profile_cache.clear();
}
void Solver::load_profiles(const std::string& path,const std::string& digest) {
    if (engine->entry_bounds) throw std::invalid_argument("load profiles before prepare_entry");
    auto data=std::make_unique<ProfileData>(path,digest,true);
    size_t budget=engine->config.decode_mib<<20;
    for (const auto& t:engine->profiles) budget-=t->expanded.size()*sizeof(profile::Num);
    data->decode(budget);
    engine->profiles.push_back(std::move(data));
    engine->profile_cache=ProfileCache(engine->config.profile_slots);
}
void Solver::load_clocks(const std::string& path,const std::string& digest) {
    if (engine->profiles.empty() || engine->profiles.front()->aggregate)
        throw std::invalid_argument("load a matching ordinary profile first");
    engine->clocks=std::make_unique<ClockArchive>(path,digest,*engine->profiles.front());
    engine->profile_cache.clear();
}
void Solver::load_packets(const std::string& path,const std::string& digest) {
    if (engine->profiles.empty() || engine->profiles.front()->aggregate)
        throw std::invalid_argument("load a matching ordinary profile first");
    engine->packets=std::make_unique<PacketArchive>(path,digest,*engine->profiles.front());
    engine->profile_cache.clear();
}
void Solver::load_signals(const std::string& path,const std::string& digest) {
    if (engine->profiles.empty() || engine->profiles.front()->aggregate)
        throw std::invalid_argument("load a matching ordinary profile first");
    engine->signals=std::make_unique<SignalArchive>(path,digest,*engine->profiles.front());
    engine->profile_cache.clear();
}
void Solver::load_decision(const std::string& path,const std::string& digest) {
    engine->decisions=std::make_unique<MenuPolicy>(path,digest,
        engine->profiles.empty()?nullptr:engine->profiles.front().get());
}
void Solver::load_splits(const std::string& path,const std::string& digest) {
    engine->splits=std::make_unique<SplitArchive>(path,digest);
}
void Solver::load_frontier(const std::string& path,const std::string& digest) {
    engine->frontier=std::make_unique<FrontierArchive>(path,digest);
}
void Solver::load_boundary(const std::string& path,const std::string& digest) {
    engine->boundaries=std::make_unique<EdgeArchive>(path,digest);
    engine->edge.reset();
}
void Solver::prepare_entry() {
    if (!engine->entry_bounds)
        engine->entry_bounds=std::make_unique<entry::Service>(engine->profiles,engine->config.profile_slots);
}
void Solver::clear() { engine->clear(); }
Result Solver::best_move(Board x, Board y, Roll d, const Limits& l) {
    return engine->best(x,y,d,l);
}
Value Solver::pre_roll_value(Board x, Board y, const Limits& l) {
    return engine->value(x,y,l);
}
Comparison Solver::compare_moves(Board x, Board y, Roll d, Board a, Board b, const Limits& l) {
    auto result=best_move(x,y,d,l);
    auto find=[&](Board z) {
        for (const auto& u:result.actions) if (u.move.leave==z) return u.win;
        throw std::invalid_argument("illegal candidate leave for supplied dice");
    };
    auto p=find(a),q=find(b);
    Interval diff{p.lo-q.hi,p.hi-q.lo};
    // Each regret limit also applies against this particular rival.
    bool a_best=false,b_best=false;
    for (const auto& u:result.actions) {
        if (u.move.leave==a) a_best=u.regret==0;
        if (u.move.leave==b) b_best=u.regret==0;
        if (u.move.leave==a && diff.lo < -u.regret) diff.lo=-u.regret;
        if (u.move.leave==b && diff.hi > u.regret) diff.hi=u.regret;
    }
    for (const auto& e:result.advantages) {
        Board u=result.actions[e.a].move.leave, v=result.actions[e.b].move.leave;
        // Any proven optimum is as good as the tail of a proof edge,
        // even if another tied winner was selected for the star.
        if ((u==a || a_best) && v==b && diff.lo<e.lower) diff.lo=e.lower;
        if ((u==b || b_best) && v==a && diff.hi>-e.lower) diff.hi=-e.lower;
    }
    if (l.closure && !result.advantages.empty() && a!=b) {
        auto index=[&](Board z) {
            size_t i=0;
            while (result.actions.at(i).move.leave!=z) ++i;
            return i;
        };
        auto i=index(a),j=index(b);
        Closure c(result);
        diff.intersect({c.lower_difference(i,j),-c.lower_difference(j,i)});
    }
    for (const auto& t:engine->tables) if (t->ranked() && a && b && a!=b) {
        const bool cross=pips(a)!=pips(b);
        auto r=t->rank(y,a,cross), s=t->rank(y,b,cross);
        if (!r || !s) continue;
        const bool negate=r->rank>s->rank;
        if (negate) std::swap(r,s);
        Interval v{-denominator(),denominator()};
        if (t->exact_order()) {
            if (r->rank==s->rank) v=Interval::point(0);
            else v.lo=1;
        } else if (s->rank>r->last) v.lo=t->grid();
        else { v.lo=-t->grid()*r->radius; v.hi=-2*v.lo; }
        diff.intersect(negate ? Interval{-v.hi,-v.lo} : v);
    }
    if (diff.lo>diff.hi) throw std::logic_error("inconsistent advantage");
    if (a==b) diff=Interval::point(0);
    return {a,b,diff,engine->end()};
}
Comparison Solver::compare_moves(Board x, Board y, Board a, Board b, const Limits& l) {
    validate(x,y);
    for (auto r:rolls) {
        auto v=canonical::leaves(x,r);
        if (std::binary_search(v.begin(),v.end(),a) && std::binary_search(v.begin(),v.end(),b))
            return compare_moves(x,y,r,a,b,l);
    }
    throw std::invalid_argument("the leaves do not share a legal roll");
}
} // namespace race
