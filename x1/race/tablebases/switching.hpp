#pragma once
// Policy improvement against six shifted clocks on a common DAG. The
// clocks select feasible strategies. They never enter a query's bounds.
#include "race/profile.hpp"

namespace race::switching {
using namespace race::profile;
constexpr std::array<Num,18> weights={
    2681326976,94889183872,709809948672,3843207716864,
    13324396003328,33182896095232,59926840344576,73573206065152,
    65339074281472,26387545128960,4654386692096,414064935424,
    21285403592,679942314,13480346,160660,1117,3
};
constexpr std::array<int,6> leads={-4,-2,-1,1,2,4};
constexpr int spread=6;
static_assert([](){ Num q=0;for(auto w:weights) q+=w;return q; }()==profile::unit);

struct Clock {
    // High bits are Q48 expected utility, low bits name the witness.
    uint64_t best[2*spread+1]{};
    int offset=0;
    static uint64_t score(View child,int k) {
        Score sums[8]{};
        for (int t=4;t<=21;++t) {
            const int d=t-k;
            if (d<child.e) continue;
            const Score w=weights[t-4];
            for (int j=1;j<=7;++j) sums[j]+=w*child.get(j,d);
        }
        int pick=1;
        for (int j=2;j<=7;++j)
            if ((sums[j]>>48)>(sums[pick]>>48)) pick=j;
        return (uint64_t(sums[pick]>>48)<<3)|pick;
    }
    static int start(Score mean) {
        return 11-int((mean+profile::unit/2)>>48);
    }
    void prepare(View x,Score mean) {
        offset=start(mean)-spread;
        Num expanded[(max_turns+1)*8];
        x.decode(expanded);
        x.raw=expanded;
        for (int j=0;j<=2*spread;++j) best[j]=score(x,offset+j);
    }
    uint64_t lookup(View child,int k) const {
        int d=k-offset;
        if (d<0 || d>2*spread) return score(child,k);
        return best[d];
    }
};

struct Menu {
    int at[22]{};
    std::vector<int> moves;
    void add(int r,const std::vector<int>& children) {
        if (!r) moves.clear();
        moves.insert(moves.end(),children.begin(),children.end());
        at[r+1]=int(moves.size());
    }
};
template<class Mean>
void improve(int x,const Menu& m,const std::vector<View>& v,
             std::vector<Clock>& clocks,Mean mean) {
    const View a=v[x];
    const int first=Clock::start(mean(x))+1;
    Num sum[6][max_turns+1];
    for (int i=0;i<6;++i) std::fill(sum[i]+a.e,sum[i]+a.h,0);
    for (int r=0;r<21;++r) {
        int winner[6]{};
        uint64_t witness[6]{};
        for (int q=m.at[r];q<m.at[r+1];++q) {
            const int z=m.moves[q];
            const auto& c=clocks[z];
            for (int i=0;i<6;++i) {
                const auto s=c.lookup(v[z],first+leads[i]);
                int b=winner[i];
                if (!witness[i] || (s>>3)>(witness[i]>>3) ||
                    ((s>>3)==(witness[i]>>3) &&
                        (mean(z)<mean(b) || (mean(z)==mean(b) && z<b)))) {
                    witness[i]=s;
                    winner[i]=z;
                }
            }
        }
        for (int i=0;i<6;++i) {
            const View child=v[winner[i]];
            if (!witness[i] || child.h>=a.h) throw std::logic_error("switching witness");
            const int j=witness[i]&7;
            for (int t=a.e;t<a.h;++t) sum[i][t]+=rolls[r].weight()*child.get(j,t-1);
        }
    }
    for (int i=0;i<6;++i) {
        Code* dest=const_cast<Code*>(a.data)+(i+2)*a.width();
        Num last=0;
        for (int t=a.e;t<a.h;++t) {
            auto q=pack(sum[i][t]/36,false);
            auto p=unpack(q);
            if (p<last || p>a.get(0,t)) throw std::logic_error("switching CDF");
            last=p;
            dest[t-a.e]=q;
        }
    }
    clocks[x].prepare(a,mean(x));
}
} // namespace race::switching
