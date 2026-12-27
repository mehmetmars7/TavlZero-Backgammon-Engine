#pragma once
#include "race/coupling.hpp"
#include "race/filter.hpp"
#include "search.hpp"

namespace race::internal {

// Two-turn common-reply and cross-roll certificate. Scalar cuts are on
// the same grid used by Search. Only completed alternatives and signed
// edges are exported, even if a timeout interrupts a comparison.
template<class Host> class Paired {
    using Mask=coupling::Mask;
    using Mode=coupling::Mode;
    using Vector=coupling::Vector;
    Host& env;
    Search<Host>& search;
    const Mode mode;
    const bool outer;
    const unsigned cap;
    coupling::Counters counters;
    coupling::Box box;

    // A label represents a layout wherever it occurs. Store it just once
    // and give the 21 roll classes indices into the common list.
    struct Label {
        Board key;
        View view;
        Mask mask;
    };
    struct Menu {
        Board key=0;
        View view;
        std::array<std::vector<int>,21> ids;
        std::unordered_map<Board,int,BoardHash> index;
        std::vector<Label> labels;
        std::vector<pf::Num> buffer;
        Mask mask(Board z) const {
            auto it=index.find(z);
            return it==index.end()?0:labels[it->second].mask;
        }
    };
    struct OwnRoll {
        Vector lower{},upper{}; // extrema of Q on the 21 own roll menus
        std::vector<Score> high;
    };
    struct Reply {
        Band value;            // V(z,v)
        std::unique_ptr<OwnRoll> own;
    };
    struct Candidate {
        size_t id;
        Menu mover;
        std::vector<Reply> replies;
        Band score;            // Q(z,y)
    };
    Menu opponent;
    std::vector<Candidate> contenders;
    // One set of inexpensive CDFs per own label for the current mover.
    std::vector<pf::Screening> filter;
    std::vector<Band> quick;
    size_t bytes=0;

    void initialize(Menu& h,Board x) {
        h.key=x; h.view=search.row(x);
        auto m=env.moves(x);
        for (int r=0;r<21;++r) {
            env.check();
            auto& ids=h.ids[r];
            const auto& leaves=m->list[r];
            ids.reserve(leaves.size());
            for (Board z:leaves) {
                auto [it,inserted]=h.index.emplace(z,int(h.labels.size()));
                int id=it->second;
                if (inserted) h.labels.push_back({z,z?search.row(z):View{},0});
                h.labels[id].mask|=coupling::bit(r);
                ids.push_back(id);
            }
        }
        bytes+=sizeof(Menu)+h.labels.size()*256;
        size_t cells=0;
        for (const auto& l:h.labels) if (!l.view.raw) cells+=l.view.cells();
        if (cells && bytes+sizeof(pf::Num)*cells<(env.config.pair_mib<<20)) {
            h.buffer.resize(cells);
            size_t i=0;
            for (auto& l:h.labels) if (!l.view.raw && l.view.cells()) {
                if ((i&255)==0) env.check();
                l.view.decode(h.buffer.data()+i);
                l.view.raw=h.buffer.data()+i;
                i+=l.view.cells();
            }
            bytes+=sizeof(pf::Num)*cells;
        }
    }

    void expand(const Menu& x,const Label& v,Reply& entry,bool details=true) {
        if (!v.key || entry.value.exact() || entry.own) return;
        if (details) {
            env.visit();
            ++env.stats.scalar_nodes;
        }
        const size_t n=x.labels.size();
        OwnRoll out;
        if (details) out.high.reserve(n);
        if (env.limits.screen) {
            if (filter.empty()) {
                filter.reserve(n);
                for (auto& z:x.labels) filter.emplace_back(z.view);
                quick.resize(n);
            }
            pf::Screening::Deltas target(v.view);
            env.stats.screened+=n;
            for (size_t k=0;k<n;++k) {
                if (!(k&127)) env.check();
                quick[k]=filter[k].post(target);
                const auto q=quick[k].lo;
                for (Mask m=x.labels[k].mask;m;m&=m-1) {
                    int r=coupling::first(m);
                    out.lower[r]=std::max(out.lower[r],q);
                }
            }
        }
        for (size_t k=0;k<n;++k) {
            if (!(k&63)) env.check();
            const auto& z=x.labels[k];
            if (env.limits.screen) {
                Mask m=z.mask;
                while (m && quick[k].hi<out.lower[coupling::first(m)]) m&=m-1;
                if (!m) {
                    ++env.stats.screened_out;
                    if (details) out.high.push_back(quick[k].hi);
                    continue;
                }
            }
            Band q=search.base(v.key,z.key,v.view,z.view).flip();
            if (env.limits.screen && (quick[k].lo>q.lo || quick[k].hi<q.hi))
                throw std::logic_error("nonconservative fast cut");
            if (details) out.high.push_back(q.hi);
            for (Mask m=z.mask;m;m&=m-1) {
                int r=coupling::first(m);
                out.lower[r]=std::max(out.lower[r],q.lo);
                out.upper[r]=std::max(out.upper[r],q.hi);
            }
        }
        Score lo=0,hi=0;
        for (int r=0;r<21;++r) {
            lo+=rolls[r].weight()*out.lower[r];
            hi+=rolls[r].weight()*out.upper[r];
        }
        entry.value.tighten({floor36(lo),ceil36(hi)});
        // Under memory pressure retain the scalar interval alone. This can
        // weaken the signed lower bound, never fabricate a missing link.
        if (details && bytes<(env.config.pair_mib<<20)) {
            bytes+=sizeof(OwnRoll)+n*sizeof(Score);
            entry.own=std::make_unique<OwnRoll>(std::move(out));
        }
    }

    void build(Candidate& a,Board z) {
        env.visit();
        ++env.stats.scalar_nodes;
        initialize(a.mover,z);
        filter.clear();
        auto& h=a.mover;
        a.replies.reserve(opponent.labels.size());
        bytes+=opponent.labels.size()*sizeof(Reply);
        int count=0;
        for (const auto& v:opponent.labels) {
            if (!(count++&63)) env.check();
            a.replies.push_back({search.base(z,v.key,h.view,v.view),nullptr});
        }
        Score low=0,high=0;
        for (int r=0;r<21;++r) {
            Score lo=pf::one,hi=pf::one;
            const auto& ids=opponent.ids[r];
            for (int k:ids) hi=std::min(hi,a.replies[k].value.hi);
            for (int k:ids) {
                auto& b=a.replies[k];
                if (b.value.lo<=hi) {
                    expand(h,opponent.labels[k],b);
                    hi=std::min(hi,b.value.hi);
                }
                lo=std::min(lo,b.value.lo);
            }
            low+=rolls[r].weight()*lo;
            high+=rolls[r].weight()*hi;
        }
        a.score={floor36(low),ceil36(high)};
    }

    // Lower bound V(z,v)-V(w,v) from the two own-roll menus.
    Score pre(const Menu& a,const Menu& b,const Reply& i,const Reply& j) {
        const Score scalar=i.value.lo-j.value.hi;
        if (!i.own || !j.own || i.value.exact() || j.value.exact()) return scalar;
        const auto& x=*i.own;
        const auto& y=*j.own;
        env.check();
        if (mode==Mode::identity) {
            Score sum=0;
            for (int r=0;r<21;++r) {
                Score d=pf::one;
                for (int k:b.ids[r]) if (y.high[k]>=y.lower[r]) {
                    Score h=x.lower[r]-y.high[k];
                    if (h<0 && (a.mask(b.labels[k].key)&coupling::bit(r))) h=0;
                    d=std::min(d,h);
                }
                sum+=rolls[r].weight()*d;
            }
            return std::max(scalar,floor36(sum));
        }
        box.reset(x.lower,y.upper);
        for (int s=0;s<21;++s)
            for (int k:b.ids[s]) if (y.high[k]>=y.lower[s])
                box.add(s,y.high[k],a.mask(b.labels[k].key));
        Score d=box.solve(mode,cap,counters,[&]{env.check();});
        return std::max(scalar,floor36(d));
    }

    struct Link {
        Score low_a,high_b,lower,high_a;
    };
    Link connect(const Menu& a,const Menu& b,const Reply& i,const Reply& j) {
        const Score d=pre(a,b,i,j);
        const Score low_a=std::max(i.value.lo,j.value.lo+d);
        const Score high_b=std::min(j.value.hi,i.value.hi-d);
        if (low_a>i.value.hi || high_b<j.value.lo)
            throw std::logic_error("invalid reply link");
        return {low_a,high_b,d,i.value.hi};
    }
    std::vector<Link> links(const Candidate& a,const Candidate& b) {
        env.visit();
        ++env.stats.pair_nodes;
        std::vector<Link> link;
        link.reserve(a.replies.size());
        for (size_t k=0;k<a.replies.size();++k)
            link.push_back(connect(a.mover,b.mover,a.replies[k],b.replies[k]));
        return link;
    }

    Score aggregate(const std::vector<Link>& link) {
        Vector lower,upper;
        for (int r=0;r<21;++r) {
            lower[r]=upper[r]=-pf::one;
            for (int k:opponent.ids[r]) {
                lower[r]=std::max(lower[r],-link[k].high_b);
                upper[r]=std::max(upper[r],-link[k].low_a);
            }
        }
        if (!outer) {
            Score sum=0;
            for (int r=0;r<21;++r) {
                Score d=pf::one;
                const Score limit=lower_a(link,r);
                for (int k:opponent.ids[r]) if (-link[k].low_a>=limit) {
                    d=std::min(d,std::max(lower[r]+link[k].low_a,link[k].lower));
                }
                sum+=rolls[r].weight()*d;
            }
            return floor36(sum);
        }
        // min A - min B = max(-B) - max(-A). A's minimizing witness
        // occupies a whole column. The shared v links its cost across
        // every B roll on which that reply is legal.
        box.reset(lower,upper);
        for (int s=0;s<21;++s) {
            Score limit=lower_a(link,s);
            for (int k:opponent.ids[s]) if (-link[k].low_a>=limit)
                box.add(s,-link[k].low_a,opponent.labels[k].mask,link[k].lower);
        }
        return floor36(box.solve(mode,cap,counters,[&]{env.check();}));
    }

    Score lower_a(const std::vector<Link>& link,int r) const {
        Score u=-pf::one;
        for (int k:opponent.ids[r]) u=std::max(u,-link[k].high_a);
        return u;
    }

    Score post(const Candidate& a,const Candidate& b) {
        return aggregate(links(a,b));
    }

    // At a selected common opponent reply v, replace V(v,u) with a
    // deeper scalar enclosure for each still viable response u. Scores
    // screened by the old floor cannot become maximal when it increases.
    Reply deepen(const Menu& x,const Label& v,const Reply& original,int depth,
                 Menu* shared) {
        Reply out{original.value,nullptr};
        if (out.value.exact() || !v.key) return out;
        const size_t n=x.labels.size();
        auto detail=std::make_unique<OwnRoll>();
        if (original.own) {
            detail->lower=original.own->lower;
            detail->high=original.own->high;
        } else {
            detail->high.reserve(n);
            for (size_t k=0;k<n;k++) {
                if (!(k&31)) env.check();
                const auto& z=x.labels[k];
                Band t=search.base(v.key,z.key,v.view,z.view).flip();
                detail->high.push_back(t.hi);
                for (Mask m=z.mask;m;m&=m-1) {
                    int r=coupling::first(m);
                    detail->lower[r]=std::max(detail->lower[r],t.lo);
                }
            }
        }
        for (size_t k=0;k<n;k++) {
            if (!(k&31)) env.check();
            const auto& z=x.labels[k];
            Mask active=z.mask;
            while (active && detail->high[k]<detail->lower[coupling::first(active)])
                active&=active-1;
            if (!active) continue;
            const auto t=(shared ? search.shared_turn(v.key,z.key,v.view,z.view,[&](Band& b) {
                Reply next{b,nullptr};
                expand(*shared,z,next,false);
                b=next.value;
            }) : search.value(v.key,z.key,depth)).flip();
            detail->high[k]=t.hi;
            for (Mask m=z.mask;m;m&=m-1) {
                int r=coupling::first(m);
                detail->lower[r]=std::max(detail->lower[r],t.lo);
                detail->upper[r]=std::max(detail->upper[r],t.hi);
            }
        }
        Score lo=0,hi=0;
        for (int r=0;r<21;r++) {
            lo+=rolls[r].weight()*detail->lower[r];
            hi+=rolls[r].weight()*detail->upper[r];
        }
        out.value.tighten({floor36(lo),ceil36(hi)});
        out.own=std::move(detail);
        return out;
    }

    // Potential of a single reply under either orientation. A reply
    // whose lower endpoint already exceeds another reply's upper
    // endpoint cannot realize that minimum. The remaining uncertainty
    // is weighted by all roll slots sharing the reply. This ordering
    // affects work only and is never used to certify the result.
    std::vector<int> priority(const std::vector<Link>& ab,const std::vector<Link>& ba) {
        std::vector<Score> weight(ab.size());
        for (int r=0;r<21;++r) {
            const auto& ids=opponent.ids[r];
            Score a=pf::one,b=pf::one;
            for (int i:ids) {
                a=std::min(a,ba[i].high_b);
                b=std::min(b,ab[i].high_b);
            }
            for (int i:ids) {
                Score span=std::max<Score>(0,a-ab[i].low_a)+std::max<Score>(0,b-ba[i].low_a);
                weight[i]+=rolls[r].weight()*span;
            }
        }
        std::vector<int> order;
        for (size_t i=0;i<ab.size();i++)
            if (weight[i] && opponent.labels[i].key) order.push_back(int(i));
        std::stable_sort(order.begin(),order.end(),[&](int i,int j){return weight[i]>weight[j];});
        return order;
    }

    // Publish only a complete, independently replayable edge. Replacing
    // an older edge by a larger lower bound preserves its consequences.
    bool publish(Result& b,size_t i,size_t j,const std::vector<Link>& cuts,
                 const std::vector<int>& levels) {
        const auto lower=to_grid(aggregate(cuts));
        if (lower<=b.actions[i].win.lo-b.actions[j].win.hi) return false;
        for (auto& old:b.advantages) if (old.a==i && old.b==j && lower<=old.lower) return false;
        Advantage edge{i,j,lower,"coupling",env.limits.coupling,cap};
        for (size_t k=0;k<levels.size();k++) if (levels[k])
            edge.replies.emplace_back(opponent.labels[k].key,levels[k]);
        for (auto& old:b.advantages) if (old.a==i && old.b==j && old.method=="coupling") {
            old=std::move(edge);
            return true;
        }
        b.advantages.push_back(std::move(edge));
        return true;
    }

    void duel(Result& b,const Candidate& a,const Candidate& w) {
        auto ab=links(a,w),ba=links(w,a);
        std::vector<int> levels(ab.size());
        // Extend only the last duel. With several live challengers, give
        // each its normal first pass before spending any more on one pair.
        int depth=env.limits.reply_depth;
        if (env.limits.adaptive && std::count_if(b.actions.begin(),b.actions.end(),
                [](const auto& x){return x.survivor;})==2)
            depth=std::max(depth,3);
        for (int d=1;d<=depth;d++) {
            const auto queue=priority(ab,ba);
            if (queue.empty()) return;
            for (int k:queue) {
                env.check();
                const auto& v=opponent.labels[k];
                // At d=1 every remaining child on *both* sides shares
                // v's roll menus. Prepare and screen their labels once.
                const auto saved=bytes;
                std::optional<Menu> ready;
                if (d==1 && env.limits.screen && env.limits.share_turn) {
                    initialize(ready.emplace(),v.key);
                    filter.clear();
                }
                Menu* shared=ready ? &*ready : nullptr;
                Reply x=deepen(a.mover,v,a.replies[k],d,shared);
                Reply y=deepen(w.mover,v,w.replies[k],d,shared);
                bytes=saved;
                ab[k]=connect(a.mover,w.mover,x,y);
                ba[k]=connect(w.mover,a.mover,y,x);
                levels[k]=d;
                ++env.stats.refinements;
                bool changed=publish(b,a.id,w.id,ab,levels);
                changed|=publish(b,w.id,a.id,ba,levels);
                if (changed) {
                    env.decide(b);
                    if (b.proved() || !b.actions[a.id].survivor || !b.actions[w.id].survivor)
                        return;
                }
            }
        }
    }

    void refine(Result& b,const std::vector<const Candidate*>& active) {
        std::vector<std::pair<size_t,size_t>> done;
        for (;;) {
            env.check();
            const Candidate* a=nullptr;
            for (auto u:active) if (u->id==b.chosen) a=u;
            if (!a || !b.actions[a->id].survivor) return;
            const Candidate* other=nullptr;
            Int most=0;
            for (auto v:active) if (v!=a && b.actions[v->id].survivor) {
                std::pair<size_t,size_t> pair=std::minmax(a->id,v->id);
                if (std::find(done.begin(),done.end(),pair)!=done.end()) continue;
                Int risk=b.actions[v->id].win.hi-b.actions[a->id].win.lo;
                for (const auto& edge:b.advantages) if (edge.a==a->id && edge.b==v->id)
                    if (risk> -edge.lower) risk= -edge.lower;
                if (risk>most) {most=risk;other=v;}
            }
            if (!other) return;
            done.push_back(std::minmax(a->id,other->id));
            duel(b,*a,*other);
            if (b.proved()) return;
        }
    }

public:
    Paired(Host& h,Search<Host>& s):env(h),search(s),
        mode(Mode(std::min(h.limits.coupling,4))),outer(h.limits.coupling==5),
        cap(h.limits.selector_cap) {}
    ~Paired() {
        env.stats.assignments+=counters.assignments;
        env.stats.branched+=counters.branches;
        env.stats.truncated+=counters.truncated;
        env.stats.crossed+=counters.coupled;
    }
    // V(y,z) after one more roll. As in deepen(), exchange the seats:
    // y chooses among its menus, z now supplies the target clock.
    // This shares the labels, fast filter and decoded rows across all z.
    Band first(Board y,Board z) {
        if (!y || !z) return search.base(y,z);
        const auto target=search.row(z);
        return search.shared_turn(y,z,search.row(y),target,[&](Band& band) {
            if (!opponent.key) initialize(opponent,y);
            Reply next{band,nullptr};
            expand(opponent,Label{z,target,0},next,false);
            band=next.value;
        });
    }
    void run(Result& b) {
        if (!opponent.key) initialize(opponent,b.y);
        const bool early=env.limits.adaptive && !env.limits.all_scores;
        std::vector<size_t> order;
        for (size_t i=0;i<b.actions.size();++i) order.push_back(i);
        if (early) std::stable_sort(order.begin(),order.end(),[&](size_t i,size_t j) {
            if (i==b.chosen || j==b.chosen) return i==b.chosen && i!=j;
            return b.actions[i].win.hi>b.actions[j].win.hi;
        });
        for (size_t i:order) {
            auto& a=b.actions[i];
            if (!a.profile || a.win.exact() || (!env.limits.all_scores && !a.survivor)) continue;
            env.check();
            if (bytes>=(env.config.pair_mib<<20)) {
                a.win.intersect(to_grid(search.value(b.y,a.move.leave,2).flip()));
            } else {
                auto& z=contenders.emplace_back();
                z.id=i;
                build(z,a.move.leave);
                a.win.intersect(to_grid(z.score));
            }
            a.scalar_depth=2;
            // A deadline may fall in the middle of the root menu. Publish
            // the two signed cuts as soon as both candidate trees exist.
            if (early && contenders.size()==2 && contenders.back().id==i) {
                auto& x=contenders.front();
                auto& y=contenders.back();
                publish(b,x.id,y.id,links(x,y),{});
                publish(b,y.id,x.id,links(y,x),{});
                env.decide(b);
                if (b.proved()) return;
            }
        }
        env.decide(b);
        if (b.proved() && !env.limits.all_scores) return;
        // Lead with the current minimax-regret candidate. Keep all prior
        // eliminations through scalar intervals or an explicit signed edge.
        auto candidates=[&]() {
            std::vector<const Candidate*> active;
            for (auto& z:contenders) if (env.limits.all_scores || b.actions[z.id].survivor)
                active.push_back(&z);
            std::stable_sort(active.begin(),active.end(),[&](auto a,auto c) {
                const auto& x=b.actions[a->id]; const auto& y=b.actions[c->id];
                return x.regret<y.regret || (x.regret==y.regret && x.win.lo>y.win.lo);
            });
            return active;
        }();
        for (auto* a:candidates) {
            if (!env.limits.all_scores && !b.actions[a->id].survivor) continue;
            for (auto* w:candidates) if (a!=w) {
                if (!env.limits.all_scores && !b.actions[w->id].survivor) continue;
                if (early && (a==&contenders[0] || a==&contenders[1])
                          && (w==&contenders[0] || w==&contenders[1])) continue;
                const auto d=to_grid(post(*a,*w));
                if (d>b.actions[a->id].win.lo-b.actions[w->id].win.hi)
                    b.advantages.push_back({a->id,w->id,d,"coupling",env.limits.coupling,cap});
            }
            env.decide(b);
            if (b.proved() && !env.limits.all_scores) return;
        }
        if (env.limits.reply_depth && bytes<(env.config.pair_mib<<20) && !b.proved())
            refine(b,candidates);
    }
};
} // namespace race::internal
