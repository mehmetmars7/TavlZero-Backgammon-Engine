// Sparse finite-deadline decisions on arbitrary separated boards. No
// archive is required. The caller owns one serial, non-reentrant instance.
#pragma once
#include "edge.hpp"
#include "lex_window.hpp"
#include "release.hpp"

namespace race_theory {
class WindowPicker {
public:
    using Word=std::uint64_t;
    using Wide=__uint128_t;
    using Check=Earliest::Check;
    static constexpr int max_width=5,horizon=12;
    struct Decision {
        std::vector<Layout> winners; // proved maximizers, sorted by layout key
        bool strict=false,exact_set=false;
        Wide gap=0;                 // certified lower margin over 36^exponent
        int exponent=0;
    };
private:
    using Lex=LexWindow<max_width>;
    using Vector=Lex::Vector;
    using Witness=Lex::Witness;
    using Data=Lex::Data;
    using Band=Lex::Band;
    struct Limit {};
    struct Pair {
        Layout x,y;
        bool operator==(Pair q) const { return x==q.x && y==q.y; }
    };
    struct Mix {
        std::size_t operator()(Pair p) const {
            return Hash{}(p.x)+0x9e3779b97f4a7c15ULL*Hash{}(p.y);
        }
    };
    struct Record { Band band; int depth; };
    struct Visit { Layout z; Band band; bool allowed; };
    struct Frame { Moves legal; std::vector<Visit> pending; };

    std::size_t limit;
    Check check;
    Earliest begin;
    Edge end;
    ReleaseOrder delayed;
    std::unordered_map<Layout,Data,Hash> solo;
    std::unordered_map<Pair,Record,Mix> paired;
    std::array<Moves,horizon+1> single;
    std::array<Frame,2*horizon+2> stack;
    Data zero;
    std::array<Data,horizon+1> full;
    std::array<std::array<Data,horizon+1>,max_width+1> terminal;
    int width=0;

    void poll() const { if (check) check(); }
    void room() const {
        if (solo.size()+paired.size()>=limit) throw Limit{};
    }
    static Word scale(int d) { return Dequant::denominator(d); }
    static Wide denominator(int d,bool first) {
        return Wide(scale(d))*scale(d-int(first));
    }
    Layout tagged(Layout x,int d,bool first=false) const {
        return x|(Layout(d)<<96)|(Layout(width)<<100)|(Layout(first)<<103);
    }
    // Coordinates use deadlines d-width+1,..,d. The safe witness is
    // required only where g<=d+1. With a single variable coordinate we
    // can sometimes avoid all descendant vector work.
    bool scalar(Data &v,Layout x,Timing t,int d) {
        int e=t.earliest(),g=t.guaranteed(),early=d-width+1;
        Word norm=scale(d);
        if (e==d) {
            Vector a{};
            if (g==d+1) {
                auto s=end.survival(x);
                if (!s) throw Limit{};
                a[width-1]=Word(norm-s->least);
                v.free.choices.fill(a);
                a[width-1]=Word(norm-s->safe);
                v.safe.choices.fill(a);
            } else {
                a[width-1]=g==d?norm:begin.count(x);
                v=Data::same(a);
            }
            return true;
        }
        if (g==early+1) {
            auto s=end.survival(x);
            if (!s) throw Limit{};
            // If free and safe coincide, the earliest optimum can be
            // combined with probability one at every later deadline.
            if (s->least==s->safe || width==1) {
                Word factor=scale(width-1);
                Vector a{};
                std::fill_n(a.begin(),width,norm);
                a[0]=norm-Word(s->least)*factor;
                v.free.choices.fill(a);
                a[0]=norm-Word(s->safe)*factor;
                v.safe.choices.fill(a);
                return true;
            }
        }
        return false;
    }
    const Data &solve(Layout x,Timing t,int d) {
        if (!x) return terminal[width][d];
        if (t.earliest()>d) return zero;
        if (t.guaranteed()<=d-width+1) return full[d];
        Layout key=tagged(x,d);
        auto pos=solo.find(key);
        if (pos!=solo.end()) return pos->second;
        poll();
        room();
        Data value;
        if (!scalar(value,x,t,d)) {
            bool restricted=t.guaranteed()<=d+1 && t.latest()>d+1;
            for (auto dice:rolls) {
                Witness free,safe;
                bool seen=!restricted;
                auto &menu=single[d].generate(x,dice,[this]{poll();});
                for (auto z:menu) {
                    auto tz=timing(z);
                    bool allowed=restricted && tz.guaranteed()<=d;
                    seen|=allowed;
                    if (tz.earliest()>=d) continue;
                    if (tz.guaranteed()<=d-width) {
                        free=safe=full[d-1].free;
                        break;
                    }
                    const auto &child=solve(z,tz,d-1);
                    free.improve(child.free,width);
                    if (allowed) safe.improve(child.safe,width);
                }
                if (!seen) throw std::logic_error("no safe window move");
                value.free.add(free,dice.weight,width);
                if (restricted) value.safe.add(safe,dice.weight,width);
            }
            if (t.latest()<=d+1) value.safe=value.free;
        }
        value.free.check(scale(d),width);
        if (t.guaranteed()<=d+1) value.safe.check(scale(d),width);
        room();
        return solo.emplace(key,value).first->second;
    }
    Band raw(Layout x,Layout y,int d,bool first) {
        auto key=Pair{tagged(x,d,first),y};
        if (auto pos=paired.find(key);pos!=paired.end()) return pos->second.band;
        if (!x) {
            auto one=denominator(d,first);
            return {one,one};
        }
        int k=d-int(first);
        auto a=timing(x),b=timing(y);
        if (!y || a.earliest()>d || b.guaranteed()<=a.earliest()-int(first)) return {0,0};
        auto &u=solve(x,a,d).free;
        auto &v=solve(y,b,k);
        auto &safe=v.policy(b.guaranteed()<=k+1);
        auto xi=u.ideal(),yi=v.free.ideal();
        Band r{0,~Wide(0)};
        for (int i=0;i<width;++i) {
            r.lo=std::max(r.lo,Lex::payoff(u.choices[i],yi,scale(k),width));
            r.hi=std::min(r.hi,Lex::payoff(xi,safe.choices[i],scale(k),width));
        }
        if (r.lo>r.hi || r.hi>denominator(d,first))
            throw std::logic_error("invalid deadline interval");
        return r;
    }
    Band refine(Layout x,Layout y,int d,bool first,int depth,Band prior) {
        if (prior.lo==prior.hi || depth==0) return prior;
        auto key=Pair{tagged(x,d,first),y};
        if (auto pos=paired.find(key);pos!=paired.end()) {
            prior=pos->second.band;
            if (pos->second.depth>=depth || prior.lo==prior.hi) return prior;
        } else room();
        poll();
        if (!d || !x || !y) throw std::logic_error("unresolved terminal window");
        int next=d-int(first);
        auto one=denominator(next,!first);
        auto &frame=stack[2*d+!first];
        bool restricted=!first && timing(y).guaranteed()<=d+1;
        Band total{};
        for (auto dice:rolls) {
            Band roll=first?Band{0,0}:Band{one,one};
            bool seen=false;
            frame.pending.clear();
            auto &moves=frame.legal.generate(first?x:y,dice,[this]{poll();});
            for (auto z:moves) {
                bool allowed=!restricted || timing(z).guaranteed()<=d;
                seen|=allowed;
                auto child=raw(first?z:x,first?y:z,next,!first);
                if (first) roll.lo=std::max(roll.lo,child.lo);
                else if (allowed) roll.hi=std::min(roll.hi,child.hi);
                if (depth==1 || child.lo==child.hi) {
                    if (first) roll.hi=std::max(roll.hi,child.hi);
                    else roll.lo=std::min(roll.lo,child.lo);
                } else frame.pending.push_back({z,child,allowed});
                if (first?roll.lo==one:!roll.hi) break;
            }
            if (!seen) throw std::logic_error("infeasible refined window");
            auto &list=frame.pending;
            if (list.size()>1) std::sort(list.begin(),list.end(),[first](auto &a,auto &b) {
                return first?a.band.lo>b.band.lo:a.band.hi<b.band.hi;
            });
            for (auto v:list) {
                if (first?v.band.hi<=roll.lo:v.band.lo>=roll.hi) continue;
                auto c=refine(first?v.z:x,first?y:v.z,next,!first,depth-1,v.band);
                if (first) {
                    roll.lo=std::max(roll.lo,c.lo);
                    roll.hi=std::max(roll.hi,c.hi);
                } else {
                    roll.lo=std::min(roll.lo,c.lo);
                    if (v.allowed) roll.hi=std::min(roll.hi,c.hi);
                }
            }
            // Every omitted upper endpoint is at most the incumbent
            // lower at X; at Y every omitted lower is at least its upper.
            if (first) roll.hi=std::max(roll.hi,roll.lo);
            else roll.lo=std::min(roll.lo,roll.hi);
            total.lo+=roll.lo*dice.weight;
            total.hi+=roll.hi*dice.weight;
        }
        total.lo=std::max(total.lo,prior.lo);
        total.hi=std::min(total.hi,prior.hi);
        if (total.lo>total.hi) throw std::logic_error("crossed deadline refinement");
        if (paired.find(key)==paired.end()) room();
        paired.insert_or_assign(key,Record{total,depth});
        return total;
    }
    static Decision classify(const std::vector<Layout> &moves,const std::vector<Band> &score,
                             int exponent) {
        Wide best=0,high=0,runner=0;
        for (auto b:score) {
            best=std::max(best,b.lo);
            if (b.hi>high) { runner=high; high=b.hi; }
            else runner=std::max(runner,b.hi);
        }
        Decision result;
        result.exponent=exponent;
        std::size_t possible=0;
        for (std::size_t i=0;i<score.size();++i) {
            auto b=score[i];
            possible+=b.hi>=best;
            Wide rival=b.hi==high?runner:high;
            if (b.lo>=rival) {
                result.winners.push_back(moves[i]);
                result.gap=b.lo-rival;
            }
        }
        result.exact_set=result.winners.size()==possible;
        result.strict=result.exact_set && result.winners.size()==1;
        return result;
    }
    // With Y earliest e and all leaves guaranteed by d, every Y
    // cumulative ideal U_j is at least 36^-e. A rival w allows Y to
    // force max_j U_j S_w(j), where S_w uses the unconstrained fastest
    // CDF. Committing z to finish masses p_j holds Y to sum_j U_j p_j.
    // The ratio of the two is at most sum_j p_j/S_w(j). An outward
    // rounding proves this inequality before any search from Y.
    std::optional<Decision> release(const std::vector<Layout> &moves,int e,int d) {
        if (d-e+1!=width) throw std::logic_error("reverse window dimension");
        const Word norm=scale(d-1),unit=scale(horizon);
        std::vector<const Data *> data;
        for (auto z:moves) data.push_back(&solve(z,timing(z),d-1));
        auto prove=[&](std::size_t i,std::size_t j) -> std::optional<Wide> {
            auto opponent=data[j]->free.ideal();
            if (opponent[0]>=norm) throw std::logic_error("unexpected certain reply");
            Wide best=Wide(unit)+1;
            for (int r=0;r<width;++r) {
                const auto &v=data[i]->safe.choices[r];
                Wide ratio=0;
                for (int k=0;k<width;++k) {
                    Word mass=(k+1<width?v[k+1]:norm)-v[k];
                    Word survival=norm-opponent[k];
                    if (!mass) continue;
                    if (mass>survival) {ratio=Wide(unit)+1;break;}
                    ratio+=(Wide(mass)*unit+survival-1)/survival;
                    if (ratio>=best) break;
                }
                best=std::min(best,ratio);
            }
            if (best>=unit && e>=4 && width>1) {
                auto proof=delayed.prove(moves[i],moves[j],e-1,end);
                if (proof==ReleaseOrder::Strict)
                    return Wide(unit)*scale(d-e);
                if (proof==ReleaseOrder::Weak) return Wide(0);
            }
            if (best>unit) return {};
            return (unit-best)*(norm-opponent[0]);
        };
        std::vector<std::size_t> order(moves.size());
        std::iota(order.begin(),order.end(),0);
        std::sort(order.begin(),order.end(),[&](auto a,auto b) {
            return data[a]->free.ideal()>data[b]->free.ideal();
        });
        for (auto i:order) {
            poll();
            Decision candidate{{moves[i]},true,true,~Wide(0),e+d-1+horizon};
            bool ok=true;
            for (auto j:order) if (i!=j) {
                auto gap=prove(i,j);
                if (!gap) {ok=false;break;}
                candidate.gap=std::min(candidate.gap,*gap);
                if (!*gap) {
                    candidate.strict=false;
                    if (prove(j,i)) candidate.winners.push_back(moves[j]);
                    else candidate.exact_set=false;
                }
            }
            if (ok) {
                std::sort(candidate.winners.begin(),candidate.winners.end());
                return candidate;
            }
        }
        return {};
    }
    std::optional<Decision> choose(Layout x,Layout y,int a,int b,int depth,bool release_only) {
        Moves gen;
        const auto &moves=gen.generate(x,{a,b,1},[this]{poll();});
        if (moves.size()==1) return Decision{{moves.front()},true,true,0,0};
        int min_e=16,max_g=0;
        auto other=timing(y);
        Decision certain;
        for (auto z:moves) {
            auto t=timing(z);
            if (t.guaranteed()<other.earliest()) certain.winners.push_back(z);
            min_e=std::min(min_e,t.earliest());
            max_g=std::max(max_g,t.guaranteed());
        }
        if (!certain.winners.empty()) {
            certain.exact_set=true;
            certain.strict=certain.winners.size()==1;
            if (certain.strict) {
                // All 66 for Y and repeated 12 for X lose for each rival.
                certain.gap=1;
                certain.exponent=2*other.earliest()-1;
            }
            return certain;
        }
        if (other.guaranteed()<=min_e) return Decision{moves,false,true,0,0};
        int forward=other.guaranteed()-min_e,reverse=max_g+1-other.earliest();
        int f=other.guaranteed()-1,r=max_g;
        bool first=release_only || f>horizon ||
            (r<=horizon && (reverse<forward || (reverse==forward && r<=f)));
        int d=first?r:f;
        width=first?reverse:forward;
        if (width>max_width || d>horizon) return {};
        if (width<1 || d<width-1+int(first)) throw std::logic_error("bad decision window");
        std::optional<Decision> fallback;
        if (first) {
            fallback=release(moves,other.earliest(),d);
            if (release_only || (fallback && (fallback->exact_set || other.earliest()>=4)))
                return fallback;
        }
        Wide one=denominator(d,first);
        auto flip=[=](Band v) { return first?Band{one-v.hi,one-v.lo}:v; };
        std::vector<Band> score;
        score.reserve(moves.size());
        for (auto z:moves) score.push_back(flip(raw(first?y:z,first?z:y,d,first)));
        for (int layer=0;;++layer) {
            auto out=classify(moves,score,2*d-int(first));
            if (out.exact_set || layer==depth) {
                if (out.winners.empty()) return fallback;
                return out;
            }
            Wide best=0;
            for (auto q:score) best=std::max(best,q.lo);
            for (std::size_t i=0;i<moves.size();++i)
                if (score[i].hi>=best && score[i].lo<score[i].hi) {
                    auto z=moves[i];
                    auto v=refine(first?y:z,first?z:y,d,first,layer+1,flip(score[i]));
                    score[i]=flip(v);
                    best=std::max(best,score[i].lo);
                }
        }
    }
public:
    // The local maps together, the earliest solver, and the survival
    // solver each use at most max_states records. Release uses at most
    // min(max_states,release_states) menus plus comparisons. Cancellation exceptions
    // other than local exhaustion propagate to the caller.
    explicit WindowPicker(std::size_t max_states=100000,Check budget={},
                          Earliest::Hint head={},Edge::TailHint tail={},
                          std::size_t release_states=4096)
        :limit(max_states),check(std::move(budget)),begin(limit,check,std::move(head)),
         end(limit,check,{},std::move(tail)),delayed(std::min(release_states,limit),check) {
        for (int d=0;d<=horizon;++d) {
            Vector v;
            v.fill(scale(d));
            full[d]=Data::same(v);
            for (int k=1;k<=max_width;++k) {
                if (k>=d+2) v[k-d-2]=0;
                terminal[k][d]=Data::same(v);
            }
        }
    }
    std::size_t starts() const { return begin.states(); }
    std::size_t tails() const { return end.tails(); }
    std::size_t singles() const { return solo.size(); }
    std::size_t pairs() const { return paired.size(); }
    std::size_t orders() const { return delayed.size(); }
    std::size_t states() const { return singles()+pairs()+starts()+tails()+orders(); }
private:
    std::optional<Decision> attempt(Layout x,Layout y,int a,int b,int depth,bool release_only) {
        if (!x || !y || highest(x)+highest(y)>24 || timing(x).men>15 || timing(y).men>15 ||
            a<1 || a>6 || b<1 || b>6 || depth<0)
            throw std::invalid_argument("invalid window decision");
        try { return choose(x,y,a,b,std::min(depth,2*horizon),release_only); }
        catch (const Limit &) { return {}; }
        catch (const Earliest::Limit &) { return {}; }
    }
public:
    // No move generation is performed for y in the release-only path.
    std::optional<Decision> pick_release(Layout x,Layout y,int a,int b) {
        return attempt(x,y,a,b,0,true);
    }
    std::optional<Decision> pick(Layout x,Layout y,int a,int b,int depth=0) {
        return attempt(x,y,a,b,depth,false);
    }
};
} // namespace race_theory
