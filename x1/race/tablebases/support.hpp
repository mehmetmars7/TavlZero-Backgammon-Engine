#pragma once
// RAB1 die-source supports, independent of the home layout.
#include "race/abstract.hpp"
#include <bitset>

namespace race::abstract {
struct Supports {
    using Masks=std::bitset<128>;
    struct Cell {
        uint8_t possible=0;
        std::vector<uint8_t> covers;
    };
    std::array<std::array<std::vector<Cell>,16>,7> d;
    explicit Supports(int m) {
        for (int face=1;face<=6;++face) {
            std::vector<Masks> prior(1);
            prior[0][0]=true;
            for (int k=1;k<=m;++k) {
                std::vector<Masks> have(17*k+1);
                for (int i=k-1;i<=17*(k-1);++i) {
                    for (int mask=0;mask<128;++mask) if (prior[i][mask]) {
                        for (int j=1;j<=17;++j)
                            have[i+j][mask|(1<<(std::min(j,face+1)-1))]=true;
                    }
                }
                auto& v=d[face][k];
                v.resize(17*k+1);
                for (int i=k;i<=17*k;++i) {
                    auto& cell=v[i];
                    std::vector<int> list;
                    for (int mask=1;mask<128;++mask) if (have[i][mask]) {
                        cell.possible|=mask;
                        list.push_back(mask);
                    }
                    for (int a=1;a<=cell.possible;++a) if (!(a&~cell.possible)) {
                        bool keep=true;
                        for (auto b:cell.covers) if ((a&b)==b) { keep=false;break; }
                        if (keep) for (auto b:list) if (!(a&b)) { keep=false;break; }
                        if (keep) cell.covers.push_back(a);
                    }
                    if (cell.covers.empty()) throw std::logic_error("uncovered shape");
                }
                prior.swap(have);
            }
        }
    }
    const Cell& get(int face,int k,int D) const { return d[face][k][D]; }
    // A residue mask is guaranteed to contain an outside checker
    // exactly when all lifts cannot fit on the other residues.
    static Cell lifted(Board home,int q) {
        Cell result;
        int cap[7]{},total=0;
        for (int i=1;i<=6;++i) {
            cap[i]=count(home,i)*(i==6 ? 2 : 3);
            if (cap[i]) result.possible|=uint8_t(1<<(i-1));
            total+=cap[i];
        }
        if (q<=0 || q>total) throw std::logic_error("impossible number of lifts");
        for (unsigned m=1;m<=result.possible;++m) if (!(m&~result.possible)) {
            int left=total,smallest=total;
            for (unsigned mask=m;mask;mask&=mask-1) {
                const auto cost=cap[__builtin_ctz(mask)+1];
                smallest=std::min(smallest,cost);
                left-=cost;
            }
            if (left<q && left+smallest>=q) result.covers.push_back(m);
        }
        if (result.covers.empty()) throw std::logic_error("missing lift cover");
        return result;
    }
};
} // namespace race::abstract
