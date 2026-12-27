#pragma once

// Fractional posterior allocation over adjacent deadline pairs.
// All input coefficients are certified nonnegative lower bounds. The
// callback unpacks a 16-bit coefficient to an unsigned Q48 integer.
#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>

namespace reference::fractional {
using Num = std::uint64_t;
using Score = __uint128_t;
constexpr int mixtures = 7;
constexpr int max_power(int n) { return n > 1 ? 1 + max_power(n/2) : 0; }

// q[k]/p[k]=2^(3-k). The primitive allocation for overlap h used with
// regret k consumes A=2^max(h-k,0), B=2^max(k-h,0) units at the two
// deadlines. The overlap multiplier r=A*q[h]/q[k]=B*p[h]/p[k] is a
// power of two at most eight. Spends and gain still divide by capacity.
constexpr int exponent(int h,int k) {
    return std::max(h-k,0) + std::max(3-h,0) - std::max(3-k,0);
}

struct Edge {
    Num overlap[2][mixtures]{};
    Num regret[2][mixtures]{};
    bool present = false;

    template<class Left, class Right>
    void set(int depth, Left left, Right right) {
        for (int d=0;d<depth;++d) {
            bool any_left=false, any_right=false;
            for (int i=0;i<mixtures;++i) {
                overlap[d][i]=left(d,i);
                regret[d][i]=right(d,i);
                any_left |= overlap[d][i]!=0;
                any_right |= regret[d][i]!=0;
            }
            present |= any_left && any_right;
        }
    }
};

template<int K> struct Packing {
    static_assert(K>=1 && K<=64 && (K&(K-1))==0);
    static constexpr int H=max_power(K);
    using Row = std::array<Score,K+1>;
    Row future{};

    // Scan from the last pair to the first. For the current pair let
    // v[i][j] allow i spare units at t and j at t+1. Either leave this
    // pair empty or take one primitive item and solve the residual.
    void push(const Edge &e) {
        if (!e.present) {
            future.fill(future[K]);
            return;
        }
        Score weight[2*H+1]{};
        for (int h=0;h<mixtures;++h) {
            if (!e.overlap[0][h] && !e.overlap[1][h]) continue;
            for (int k=std::max(0,h-H);k<=std::min(mixtures-1,h+H);++k) {
                Score value=Score(e.overlap[0][h])*e.regret[0][k]
                           +Score(e.overlap[1][h])*e.regret[1][k];
                auto &best=weight[H+k-h];
                best=std::max(best,value<<exponent(h,k));
            }
        }
        Row v[K+1];
        v[0]=future;
        for (int i=1;i<=K;++i) {
            v[i][0]=future[0];
            for (int j=1;j<=K;++j) {
                Score best=std::max(future[j],weight[H]+v[i-1][j-1]);
                for (int m=1;m<=H;++m) {
                    if ((1<<m)<=i) best=std::max(best,weight[H-m]+v[i-(1<<m)][j-1]);
                    if ((1<<m)<=j) best=std::max(best,weight[H+m]+v[i-1][j-(1<<m)]);
                }
                v[i][j]=best;
            }
        }
        for (int i=0;i<=K;++i) future[i]=v[i][K];
    }
    Score bonus() const { return future[K]/K; }
};

// x,y are signal archive views with support [e,h] and cells at(t).
// The caller checks the archive and policy binding before entry. On a
// valid view each unpacked number is below 2^52 and h<=255. Even 64
// copies of each edge fit the 128-bit accumulator, including factor r.
template<int K,class View,class Unpack>
inline Score bonus(View x,View y,bool first,int depth,Unpack unpack) {
    if (depth<0 || depth>2) throw std::invalid_argument("invalid signal depth");
    if (!depth || !x.h || !y.h) return 0;
    Packing<K> pack;
    int begin=std::max(y.e,x.e-int(first)),end=std::min(y.h,x.h-int(first));
    for (int t=end-1;t>=begin;--t) {
        const auto &a=x.at(t+first), &b=y.at(t);
        Edge edge;
        edge.set(depth,[&](int d,int i) {return unpack(a.l[d+first][i]);},
                       [&](int d,int i) {return unpack(b.r[d][i]);});
        pack.push(edge);
    }
    return pack.bonus();
}
}  // namespace reference::fractional
