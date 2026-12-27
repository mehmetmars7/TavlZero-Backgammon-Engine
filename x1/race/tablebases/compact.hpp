#pragma once
// Combinatorial address -> pip-sorted identifier and a rolling graph of
// individual legal moves. Full turns use the canonical sources in Maths-and-Game-Theory-of-Backgammon/Races/Moves.md.
#include "race/profile.hpp"
#include <numeric>

namespace race::compact {

struct Index {
    profile::Ranking lookup;
    std::vector<Layout> v;
    std::vector<int> first, position;
    int maxp;
    int size() const { return int(v.size()); }

    explicit Index(profile::Geometry f) : lookup(f),v(checked(f)),first(f.distance*f.n+2),
                              position(v.size(),-1),maxp(0) {
        f.each([&](Board,int p){ ++first[p+1];maxp=std::max(maxp,p); });
        std::partial_sum(first.begin(),first.end(),first.begin());
        auto write=first;
        f.each([&](Board b,int p) {
            int id=write[p]++;
            if (id>first[p] && v[id-1].key>=b) throw std::logic_error("unstable board order");
            v[id]={b,p};
            int& dst=position.at(lookup(b));
            if (dst!=-1) throw std::logic_error("noninjective rank");
            dst=id;
        });
        if (size()!=first.back() || v[0].key) throw std::logic_error("layout count mismatch");
    }
    static size_t checked(profile::Geometry f) {
        auto n=f.size();
        if (n>(1u<<27)) throw std::length_error("compact ID overflow");
        return n;
    }
};

using Label=uint32_t;
inline int id(Label code) {return int(code&0x7ffffff);}
inline int point(Label code) {return int(code>>27);}
struct Record {
    const Label* start;
    uint8_t end[7],heavy;
};

// Each full turn can access at most three already consumed dice before
// its last one-step lookup. Each costs at most six pips. Hence only the
// current and previous eighteen layers of one-die lists are needed.
class Window {
    std::array<std::vector<Label>,19> ring;
    const Index& index;
public:
    std::vector<Record> rows;
    size_t peak=0,total=0;
    explicit Window(const Index& i): index(i),rows(index.size()) {}
    void prepare(int pip) {
        size_t need=0;
        auto& storage=ring[pip%ring.size()];
        for (int i=index.first[pip];i<index.first[pip+1];++i) {
            auto& row=rows[i];
            const Board x=index.v[i].key;
            const int h=top(x);
            // Nonzero source points above a threshold form the whole fan,
            // except for an oversize bearoff with its one forced source.
            unsigned mask=0;
            for (Board b=x;b;b&=unit(top(b))-1) mask|=1u<<top(b);
            row.end[0]=0;
            for (int d=1;d<=6;++d) {
                const int choices=h<d ? 1 : __builtin_popcount(mask>>(d+(h>6)));
                row.end[d]=uint8_t(row.end[d-1]+choices);
            }
            need+=row.end[6];
        }
        if (storage.size()<need) {
            // Replace the expired layer, never reallocate referenced storage.
            std::vector<Label> chunk(need);
            storage.swap(chunk);
        }
        total+=need;
        size_t live=0;
        for (const auto& buf:ring) live+=buf.size();
        peak=std::max(live,peak);
        auto* cursor=storage.data();
        for (int i=index.first[pip];i<index.first[pip+1];++i) {
            rows[i].start=cursor;
            cursor+=rows[i].end[6];
        }
    }
    // Every worker owns its current board record. A live single step
    // always changes pip count, so no worker reads a peer's record.
    void fill(int i) {
        const Board b=index.v[i].key;
        auto& row=rows[i];
        auto* p=const_cast<Label*>(row.start);
        row.heavy=0;
        for (int d=1;d<=6;d++) {
            int capacity=0;
            for (Board y=b;y;) {
                const int s=top(y);
                if (s<d) break;
                capacity+=(s/d)*count(y,s);
                if (capacity>4) {row.heavy|=1u<<d;break;}
                y&=unit(s)-1;
            }
            each_step(b,d,[&](Board z,Step a) {
                int k=index.position[index.lookup(z)];
                if (k<0 || k>=i || index.v[k].key!=z) throw std::logic_error("bad single step");
                *p++=(Label(a.from)<<27)|Label(k);
            });
            if (p!=row.start+row.end[d]) throw std::logic_error("bad source count");
        }
    }
};

class Turns {
    const Window& g;
    std::vector<int> leaves;
    int greedy(int i,int d) const {
        if (!i) return 0;
        const auto& row=g.rows[i];
        return id(row.start[row.end[d-1]]);
    }
    template<int left>
    inline void doubles(int i,int d,int cap) {
        const auto& row=g.rows[i];
        for (int j=row.end[d-1];j<row.end[d];++j) {
            auto step=row.start[j];
            if (point(step)>cap) continue;
            if constexpr (left==1) leaves.push_back(id(step));
            else doubles<left-1>(id(step),d,point(step));
        }
    }
    template<bool high>
    inline void mixed(int i,int d,int e) {
        const auto& row=g.rows[i];
        for (int j=row.end[d-1];j<row.end[d];j++) {
            auto step=row.start[j];
            int s=point(step);
            int k=id(step);
            if (!k) continue;
            const auto& r=g.rows[k];
            for (int m=r.end[e-1];m<r.end[e];m++) {
                auto last=r.start[m];
                int t=point(last);
                if constexpr (high) {
                    if (t>s || t==s-d) continue;
                } else if (t>=s) continue;
                leaves.push_back(id(last));
            }
        }
    }
public:
    explicit Turns(const Window& g):g(g) {}
    const std::vector<int>& moves(int i,Roll roll) {
        const auto [a,b]=roll; // race::rolls is in ascending order
        const auto& row=g.rows[i];
        leaves.clear();
        if (a==b) {
            if ((row.heavy>>a)&1) doubles<4>(i,a,23);
            else {
                for (int j=0;j<4;++j) i=greedy(i,a);
                leaves.push_back(i);
            }
        } else if (point(row.start[0])<=a) {
            leaves.push_back(greedy(greedy(i,b),a));
        } else {
            mixed<true>(i,b,a);
            mixed<false>(i,a,b);
        }
        if (leaves.empty()) throw std::logic_error("empty compact menu");
        return leaves;
    }
};
} // namespace race::compact
