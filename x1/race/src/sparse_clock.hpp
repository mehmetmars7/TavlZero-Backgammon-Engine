#pragma once
// RFP4 extension. The labels are exact for the declared domain only.
// A missing rank inside the domain represents the all-risk label.
// A missing group / out-of-domain layout must use the one-sided program.
#include "critical.hpp"
#include "race/domain.hpp"
#include <algorithm>
#include <vector>

namespace race::internal::later_clock {
class Sparse {
    using Mask=uint32_t;
    struct Hit {
        uint32_t rank;
        unsigned label;
    };
    struct Group {
        std::map<Board,std::vector<Mask>> masks;
        std::vector<Hit> hits;
    };
    int height=0,depth=0;
    std::array<Group,11> group;
    static constexpr auto choose=[]() {
        std::array<std::array<uint32_t,16>,34> c{};
        for (int n=0;n<=33;++n)
            for (int i=0;i<=15;++i) c[n][i]=uint32_t(Family::choose(n,i));
        return c;
    }();
    static uint32_t rank(Board y) {
        uint32_t n=0;
        for (int i=15;y;--i) {
            int h=top(y);
            if (!i || h>18) throw std::logic_error("sparse clock capacity");
            n+=choose[h+i-1][i];
            y-=unit(h);
        }
        return n;
    }
    // Inverse on layouts with implicit zeros at the end. It also
    // validates the earliest clock of every non-default record.
    int earliest(uint32_t n) const {
        int h=height,sixes=0;
        for (int i=15;i && n;--i) {
            while (h>0 && choose[h+i-1][i]>n) --h;
            critical::demand(h>0);
            n-=choose[h+i-1][i];
            sixes+=(h+5)/6;
        }
        critical::demand(!n);
        return (sixes+3)/4;
    }
public:
    void load(const uint8_t* data,size_t length,const critical::Program& program) {
        using critical::demand;
        auto take=[&](size_t n){
            demand(n<=length);
            Board v=0;
            for (size_t i=0;i<n;++i) v|=Board(*data++)<<(8*i);
            length-=n;
            return v;
        };
        auto varint=[&](){
            uint64_t v=0;
            for (int i=0;i<6;++i) {
                unsigned b=unsigned(take(1));
                v|=uint64_t(b&127)<<(i*7);
                if (b<128) {
                    demand(!i || b);
                    return v;
                }
            }
            throw std::invalid_argument("invalid RFL1 integer");
        };
        demand(take(4)==0x314c4652);
        height=int(take(1));
        depth=int(take(1));
        demand(10<=height && height<=18 && 5<=depth && depth<=10 &&
               depth<=(15*((height+5)/6)+3)/4);
        for (int d=5;d<=depth;++d) {
            auto& g=group[d];
            size_t menus=size_t(take(1)),labels=size_t(take(1)),count=size_t(take(4));
            auto population=choose[height+15][15];
            demand(labels && menus && count<population && labels<=1+count &&
                   (labels>1 || !count));
            size_t expected=0;
            for (auto& entry:program.roots) expected+=entry.second.d==d;
            demand(expected==menus);
            for (size_t j=0;j<menus;++j) {
                Board k=take(10);
                auto it=program.roots.find(k);
                demand(it!=program.roots.end() && it->second.d==d && !g.masks.count(k));
                auto& row=g.masks[k];
                auto& root=it->second;
                for (size_t l=0;l<labels;++l) {
                    Mask mask=Mask(take(4));
                    demand(mask==root.risk || (l && (mask==root.safe || mask==(root.safe|root.risk))));
                    row.push_back(mask);
                }
            }
            // A canonical integer needs at least one byte. Never reserve
            // memory on the basis of an unchecked frame length.
            demand(count<=length);
            g.hits.reserve(count);
            uint64_t n=0;
            std::vector<bool> used(labels);
            used[0]=true;
            for (size_t j=0;j<count;++j) {
                uint64_t v=varint();
                unsigned l=v%labels;
                demand(l && v>=labels);
                n+=v/labels;
                demand(n<population && earliest(uint32_t(n))==d);
                g.hits.push_back({uint32_t(n),l});
                used[l]=true;
            }
            demand(std::all_of(used.begin(),used.end(),[](bool v){return v;}));
        }
        demand(!length);
    }

    Mask lookup(Board k,Board y,int d) const {
        if (d<5 || d>depth || top(y)>height) return 0;
        const auto& g=group[d];
        auto it=g.masks.find(k);
        if (it==g.masks.end()) return 0;
        auto n=rank(y);
        auto p=std::lower_bound(g.hits.begin(),g.hits.end(),n,
                               [](const Hit& a,uint32_t b){return a.rank<b;});
        return it->second[p!=g.hits.end() && p->rank==n?p->label:0];
    }
};
} // namespace race::internal::later_clock
