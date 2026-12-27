// Universal order with k own rolls before the opponent can first win.
// The search is sufficient. A decline carries no information about truth.
#pragma once
#include "edge.hpp"
#include "events.hpp"

namespace race_theory {
class ReleaseOrder {
public:
    // For k>=1, Strict has margin >=36^(-2k) if the pre-roll
    // opponent's actual earliest is k. With the opponent on roll and
    // actual earliest k+1 the margin is at least 36^(-2k-1).
    enum Status : int { Unknown=-1, Weak=0, Strict=1 };
    struct Stats {
        std::size_t calls=0,cuts=0,masks=0,edges=0,plateaus=0,reused=0;
    } stats;
private:
    struct Label { Layout child; Mask slots; int g; };
    struct Menu {
        Mask forced=0;
        std::vector<Label> live;
    };
    struct Pair {
        Layout x,y;
        bool operator==(Pair b) const { return x==b.x && y==b.y; }
    };
    struct Mix {
        std::size_t operator()(Pair p) const {
            return Hash{}(p.x)+0x9e3779b97f4a7c15ULL*Hash{}(p.y);
        }
    };
    std::unordered_map<Layout,Menu,Hash> menus;
    std::unordered_map<Pair,Status,Mix> orders;
    std::size_t limit;
    Earliest::Check check;
    Moves legal;
    void poll() const { if (check) check(); }
    static Layout tag(Layout x,int k) { return x|(Layout(k)<<96); }

    const Menu *compile(Layout x,int k) {
        auto id=tag(x,k);
        if (auto p=menus.find(id);p!=menus.end()) return &p->second;
        if (size()>=limit) return nullptr;
        poll();
        Menu result;
        auto &v=result.live;
        for (int r=0;r<21;++r) {
            auto bit=Mask(1)<<r;
            std::size_t before=v.size();
            for (auto z:legal.generate(x,rolls[r],[this]{poll();})) {
                int g=timing(z).guaranteed();
                if (g<=k) {
                    result.forced|=bit;
                    v.resize(before);
                    break;
                }
                v.push_back({z,bit,g});
            }
        }
        std::sort(v.begin(),v.end(),[](auto a,auto b) { return a.child<b.child; });
        std::size_t n=0;
        for (auto item:v) {
            if (n && v[n-1].child==item.child) v[n-1].slots|=item.slots;
            else v[n++]=item;
        }
        v.resize(n);
        std::sort(v.begin(),v.end(),[](auto a,auto b) {
            if (a.g!=b.g) return a.g<b.g;
            if (a.slots!=b.slots) return a.slots>b.slots;
            return a.child<b.child;
        });
        return &menus.emplace(id,std::move(result)).first->second;
    }

    // Visit only unions of left triggers. Each new trigger must add
    // at least one currently unclaimed right roll. A budget exit is a
    // decline. all_rolls cannot be a violated cut.
    bool sufficient(const Menu &a,const Menu &b,const std::vector<Mask> &triggers,Mask &bad) {
        constexpr std::size_t frontier=256;
        std::array<Mask,frontier> queue;
        std::size_t n=1;
        queue[0]=a.forced;
        bad=all_rolls;
        for (std::size_t i=0;i<n;++i) {
            ++stats.masks;
            if (!(i&31)) poll();
            auto m=queue[i];
            if (m==all_rolls) continue;
            Mask hit=b.forced;
            for (std::size_t j=0;j<triggers.size();++j)
                if (!(triggers[j]&~m)) hit|=b.live[j].slots;
            if (mass(hit)>mass(m)) {bad=m;return false;}
            for (std::size_t j=0;j<triggers.size();++j) {
                if (!(b.live[j].slots&~hit)) continue;
                Mask next=m|triggers[j];
                auto end=queue.begin()+n;
                if (std::find(queue.begin(),end,next)!=end) continue;
                if (n==frontier) return false;
                queue[n++]=next;
            }
        }
        return true;
    }
    bool compare(const Menu &a,const Menu &b,int k,Edge &edge) {
        std::vector<Mask> triggers(b.live.size(),a.forced);
        for (std::size_t j=0;j<b.live.size();++j)
            for (const auto &left:a.live) if (left.child==b.live[j].child)
                triggers[j]|=left.slots;
        for (;;) {
            Mask bad;
            if (sufficient(a,b,triggers,bad)) return true;
            if (bad==all_rolls) return false;
            ++stats.cuts;
            Mask fixed=b.forced;
            bool changed=false;
            for (std::size_t j=0;j<b.live.size();++j) {
                const auto &right=b.live[j];
                if ((triggers[j]&~bad) || !(right.slots&~fixed)) continue;
                // Try a common roll first. A failed link never makes
                // a trigger stronger.
                for (int same=1;same>=0 && !(triggers[j]&~bad);--same) {
                    for (const auto &left:a.live) {
                        if (left.g>right.g) break;
                        Mask extra=left.slots&~bad;
                        if (!extra || int(bool(extra&right.slots))!=same) continue;
                        if (prove(left.child,right.child,k,edge)!=Unknown) {
                            triggers[j]|=left.slots;
                            changed=true;
                            break;
                        }
                    }
                }
                if (!(triggers[j]&~bad)) {
                    fixed|=right.slots;
                    if (mass(fixed)>mass(bad)) return false;
                }
            }
            if (!changed) return false;
        }
    }
    Status search(Layout x,Layout y,int k,int g,Edge &edge) {
        if (k>=1 && g==k+1) {
            // Both guarantees are k+1 here. The opponent has at most
            // one relevant finish time under a safe left strategy.
            auto a=edge.survival(x),b=edge.survival(y);
            if (a && b && a->safe<=b->least) {
                ++stats.edges;
                return a->safe<b->least?Strict:Weak;
            }
        }
        int next=std::max(0,k-1);
        auto a=compile(x,next),b=compile(y,next);
        if (!a || !b || mass(a->forced)<mass(b->forced)) return Unknown;
        if (!compare(*a,*b,next,edge)) return Unknown;
        if (k>0 && mass(a->forced)>mass(b->forced)) {
            ++stats.plateaus;
            return Strict;
        }
        return Weak;
    }
public:
    explicit ReleaseOrder(std::size_t states=8192,Earliest::Check budget={})
        :limit(states),check(std::move(budget)) {}
    std::size_t size() const { return menus.size()+orders.size(); }
    Status prove(Layout x,Layout y,int k,Edge &edge) {
        ++stats.calls;
        if (k<0 || k>15) throw std::invalid_argument("release must be 0..15");
        if (x==y) return Weak;
        int gx=timing(x).guaranteed(),gy=timing(y).guaranteed();
        if (gx<=k) return k>0 && gy>k?Strict:Weak;
        if (gx>gy || gy>k+5) return Unknown;
        auto id=Pair{tag(x,k),y};
        if (auto p=orders.find(id);p!=orders.end()) {++stats.reused;return p->second;}
        if (size()>=limit) return Unknown;
        poll();
        Status out=search(x,y,k,gy,edge);
        if (size()<limit) orders.emplace(id,out);
        return out;
    }
};
} // namespace race_theory
