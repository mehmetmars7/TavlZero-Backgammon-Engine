#pragma once
#include "switching.hpp"
#include "race/domain.hpp"
#include <iostream>

namespace race::switching {
// Recover the complete Markov strategy from an audited RCP2 bank.
// Callback receives child row and continuation policy for each roll.
template<class Callback>
void recover(const Index& ids,const Moves& game,const std::vector<View>& v,Callback send) {
    namespace pf=profile;
    constexpr int P=7;
    const size_t n=ids.size();
    std::vector<switching::Clock> clocks(n);
    std::vector<Score> cost(n);
    uint64_t common=0,early=0;
    for (int i=0;i<ids.size();++i) {
        cost[i]=pf::cost(v[i],1);
        clocks[i].prepare(v[i],cost[i]);
        if (!i) continue;
        int chosen[P][21],policy[P][21];
        const int offset=switching::Clock::start(cost[i])+1;
        const auto &m=game.rows[i];
        for (int r=0;r<21;++r) {
            int z0=game.kids[m.at[r]];
            chosen[0][r]=z0; policy[0][r]=1;
            uint64_t scores[P]{};
            for (int j=1;j<P;++j) chosen[j][r]=z0;
            for (uint32_t h=m.at[r];h<m.at[r+1];++h) {
                int z=game.kids[h];
                auto better=[z,&cost](int w) {
                    return cost[z]<cost[w] || (cost[z]==cost[w] && z<w);
                };
                if (better(chosen[0][r])) chosen[0][r]=z;
                for (int j=1;j<P;++j) {
                    auto s=clocks[z].lookup(v[z],offset+switching::leads[j-1]);
                    if (!scores[j] || (s>>3)>(scores[j]>>3) ||
                        ((s>>3)==(scores[j]>>3) && better(chosen[j][r]))) {
                        scores[j]=s;
                        chosen[j][r]=z;
                        policy[j][r]=int(s&7);
                    }
                }
            }
        }
        send(i,chosen,policy);
        for (int r=0;r<21;r++) {
            bool same=true;
            for (int j=1;j<P;++j) same&=chosen[j][r]==chosen[0][r];
            common+=same;
            early+=!chosen[0][r];
        }
        // A child is usable for the lower guarantee only under the
        // particular clock and continuation actually encoded.
        Num sums[P][pf::max_turns+1]{};
        for (int j=0;j<P;++j) {
            for (int r=0;r<21;++r) {
                const int z=chosen[j][r],k=policy[j][r];
                if (z>=i || k<1 || k>P) throw std::logic_error("policy witness");
                for (int t=v[i].e;t<v[i].h;++t)
                    sums[j][t]+=rolls[r].weight()*v[z].get(k,t-1);
            }
            for (int t=v[i].e;t<v[i].h;++t)
                if (pf::pack(sums[j][t]/36,false)!=v[i].code(j+1,t))
                    throw std::logic_error("wrong selected policy");
        }
    }
    std::cout<<"witnesses "<<(n-1)*21*P<<" common_rolls "<<common<<" off_rolls "<<early<<std::endl;
}
} // namespace race::switching
