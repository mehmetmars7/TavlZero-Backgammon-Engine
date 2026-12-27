#pragma once
// A closed set of outside multisets. Each admitted multiset carries a
// complete home suffix. Dropping a seven means that it entered the home.
#include "domain.hpp"
#include <memory>
#include <unordered_set>

namespace race::profile {

constexpr Board shape(Board x) { return x & ~(unit(7)-1); }

struct Ideal {
    std::vector<Board> list;
    std::unordered_map<Board,uint64_t,BoardHash> start;
    uint64_t layouts;

    static void check(const Family& f,Board x) {
        if (!x || x!=shape(x) || top(x)>f.distance || men(x)>std::min(f.max_out,f.n))
            throw std::invalid_argument("invalid outside shape");
    }
    template<class F>
    static void lower(Board x,F&& use) {
        for (int j=7;j<=top(x);++j) if (count(x,j)) {
            const auto y=x-unit(j)+(j>7 ? unit(j-1) : 0);
            if (y) use(y);
        }
    }
    static uint64_t suffix(const Family& f,Board x) {
        const int h=x && f.initial ? 5 : 6;
        return Family::choose(f.n-men(x)+h,h);
    }
    // Start with any finite set of upper bounds, including incomparable
    // ones. Abort as soon as even the partial closure exceeds the budget.
    static std::vector<Board> close(const Family& f,const std::vector<Board>& roots,
                                    uint64_t limit) {
        f.validate();
        std::unordered_set<Board,BoardHash> seen;
        std::vector<Board> todo;
        uint64_t count=suffix(f,0);
        auto add=[&](Board x) {
            check(f,x);
            if (seen.insert(x).second) {
                todo.push_back(x);
                count+=suffix(f,x);
                if (count>limit) throw std::length_error("outside ideal exceeds layout limit");
            }
        };
        for (auto x:roots) add(x);
        for (size_t i=0;i<todo.size();++i) lower(todo[i],add);
        std::sort(todo.begin(),todo.end());
        return todo;
    }
    explicit Ideal(const Family& f,std::vector<Board> elements)
        : list(std::move(elements)),layouts(suffix(f,0)) {
        f.validate();
        if (list.empty()) throw std::invalid_argument("expected at least one outside shape");
        start.reserve(list.size());
        Board prev=0;
        for (Board x:list) {
            check(f,x);
            if (x<=prev) throw std::invalid_argument("expected distinct, increasing outside shapes");
            // Every required predecessor is numerically smaller.
            lower(x,[&](Board y){
                if (start.find(y)==start.end())
                    throw std::invalid_argument("missing predecessor in outside ideal");
            });
            start.emplace(x,layouts);
            layouts+=suffix(f,x);
            prev=x;
        }
    }
};

// This extra indexing convention is used only for profile archives.
// Plain Family geometries keep their original enumeration and bytes.
struct Geometry: Family {
    std::shared_ptr<const Ideal> ideal;
    Geometry(Family base={}):Family(base) {}
    Geometry(int n,int distance,int max_out,bool initial):Geometry(Family{n,distance,max_out,initial}) {}
    bool has(Board x) const {
        return Family::has(x) && (!ideal || !shape(x) || ideal->start.count(shape(x)));
    }
    uint64_t size() const { return ideal ? ideal->layouts : Family::size(); }
    template<class F>
    void each(F&& use) const {
        if (!ideal) return Family::each(use);
        Family{n,6,0,false}.each(use);
        for (Board x:ideal->list) {
            const auto base=pips(x);
            auto home=[&](auto&& self,int d,int left,Board b,int p)->void {
                if (!d || !left) {
                    use(b,p);
                    return;
                }
                const int first=(initial && d==1) ? left : 0;
                for (int k=first;k<=left;k++)
                    self(self,d-1,left-k,b+k*unit(d),p+d*k);
            };
            home(home,6,n-men(x),x,base);
        }
    }
};
} // namespace race::profile
