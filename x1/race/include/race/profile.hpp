#pragma once
// One-sided RCP1 deadline upper and feasible-policy lower curves. The
// stored integers always round in the safe direction, including in tails.
#include "shape.hpp"
#include <cstring>
#if defined(__AVX512IFMA__) && !defined(RACE_SCALAR)
#include <immintrin.h>
#endif

namespace race::profile {
using Num=uint64_t;
using Code=uint32_t;
using Score=__int128_t;
constexpr Num unit=Num(1)<<48;
constexpr Score one=Score(unit)*unit;
constexpr int max_turns=118;
constexpr int max_bank=7;
constexpr int precision=26;
constexpr Code half_code=Code(22)<<precision;

// Keep all 48 fractional bits close to 0 and 1. Elsewhere use an
// unsigned exponent and 27 significant bits, including the leading bit.
inline Code pack_low(Num v, bool up) {
    if (v<(Num(1)<<(precision+1))) return Code(v);
    const int shift=63-__builtin_clzll(v)-precision;
    const Num pad=up ? (Num(1)<<shift)-1 : 0;
    return Code(((v+pad)>>shift)+(Num(shift)<<precision));
}
inline Code pack(Num v, bool up) {
    if (v>unit) throw std::logic_error("probability overflow");
    return v<=unit/2 ? pack_low(v,up) : ~pack_low(unit-v,!up);
}
inline Num unpack_low(Code v) {
    const unsigned e=v>>precision;
    if (e<2) return v;
    return Num(v-((e-1)<<precision))<<(e-1);
}
inline Num unpack(Code v) {
    return (v>>31) ? unit-unpack_low(~v) : unpack_low(v);
}

// Rank by outside count, multiset of outside distances, multiset at home.
// Padded zeroes represent existing bearoffs unless the count is fixed.
// A descending length-r suffix beginning with value x has C(x+r-1,r)
// smaller prefixes in the zero-based multiset order.
struct Ranking {
    Geometry f;
    uint64_t start[16]{},block[16]{};
    static constexpr auto binom=[](){
        std::array<std::array<uint64_t,16>,40> c{};
        for (int i=0;i<40;++i) for (int j=0;j<=15;++j) c[i][j]=Family::choose(i,j);
        return c;
    }();
    explicit Ranking(Geometry family):f(family) {
        f.validate();
        block[0]=binom[f.n+std::min(6,f.distance)][f.n];
        uint64_t pos=block[0];
        if (f.distance>6) for (int k=1;k<=std::min(f.n,f.max_out);++k) {
            start[k]=pos;
            block[k]=binom[(f.initial?5:6)+f.n-k][f.n-k];
            pos+=block[k]*binom[f.distance-7+k][k];
        }
        if (!f.ideal && pos!=f.size()) throw std::logic_error("inconsistent multiset geometry");
    }
    // Requires f.has(x).
    uint64_t operator()(Board x) const {
        int k=outside(x);
        uint64_t high=0,low=0;
        uint64_t base=start[k];
        if (f.ideal && k) {
            base=f.ideal->start.at(shape(x));
            x-=shape(x);
        } else for (int j=k;j>0;--j) {
            int m=top(x);
            high+=binom[m-7+j-1][j];
            x-=race::unit(m);
        }
        const int exclude=k && f.initial;
        for (int j=f.n-k;x;--j) {
            int m=top(x);
            low+=binom[m-exclude+j-1][j];
            x-=race::unit(m);
        }
        return base+high*block[k]+low;
    }
};

// A view borrows its data for the lifetime of the associated archive or
// a held query node. Row zero is F. Rows 1..n are individual policies.
struct View {
    const Code* data=nullptr;
    int e=0,h=0,n=0;
    // Optional eager expansion of the same words for frequently visited rows.
    const Num* raw=nullptr;
    bool live() const { return h!=0; }
    int width() const { return h-e; }
    Code code(int which,int t) const {
        if (t<e) return 0;
        if (t>=h) return ~Code(0);
        return data[which*width()+t-e];
    }
    Num get(int which,int t) const {
        if (t<e) return 0;
        if (t>=h) return unit;
        const int d=t-e;
        return raw ? raw[(n+1)*d+which] : unpack(data[which*width()+d]);
    }
    size_t cells() const { return size_t(n+1)*width(); }
    void decode(Num* target) const {
        for (int t=0;t<width();++t)
            for (int j=0;j<=n;++j)
                target[t*(n+1)+j]=unpack(data[j*width()+t]);
    }
    uint64_t record(uint64_t at) const {
        if (at>=(uint64_t(1)<<48)) throw std::length_error("offset overflow");
        return (uint64_t(h)<<56)|(uint64_t(e)<<48)|at;
    }
    static View read(uint64_t id,const Code* p,size_t words,int n) {
        int h=id>>56,e=(id>>48)&255;
        size_t at=id&((uint64_t(1)<<48)-1);
        if (e>h || h>max_turns || n<1 || n>max_bank || at>words ||
            size_t(h-e)*(1+n)>words-at)
            throw std::runtime_error("bad RCP1 row");
        return {p+at,e,h,n};
    }
};

struct Band {
    Score lo=0,hi=one;
    Band flip() const { return {one-hi,one-lo}; }
    bool exact() const { return lo==hi; }
    void tighten(Band v) {
        lo=std::max(lo,v.lo);
        hi=std::min(hi,v.hi);
        if (hi<lo) throw std::logic_error("contradictory profile bounds");
    }
};

// Both sides live. The shifts are t for a first-player tie win and
// t-1 for a post-move score. A later offset also handles a partially
// played, committed one-sided policy against a fixed opponent curve.
// Same integer products as the general path. Expanded storage is by
// deadline so that one vector contains F and all seven feasible policies.
inline Score expanded(View x,View y,int shift,int k,int* witness) {
    const int a=std::max(y.e,x.e+shift), b=std::min(y.h+1,x.h+shift);
    if (a>b || !x.width() || !y.width()) throw std::logic_error("expanded support");
    Score scores[max_bank+1]{};
    const int stride=x.n+1;
    const Num* g=x.raw+stride*(a-shift-x.e);
    Num last=y.get(0,a-1);
#if defined(__AVX512IFMA__) && !defined(RACE_SCALAR)
    if (stride==8 && k>1) {
        __m512i lo=_mm512_setzero_si512(),hi=_mm512_setzero_si512();
        for (int t=a;t<b;++t,g+=8) {
            const Num p=y.get(0,t);
            const __m512i w=_mm512_set1_epi64(p-last);
            const __m512i v=_mm512_loadu_si512(g);
            // Both factors are <= 2^48. Each half of each product
            // contributes <2^52, at most 119 times per lane.
            lo=_mm512_madd52lo_epu64(lo,w,v);
            hi=_mm512_madd52hi_epu64(hi,w,v);
            last=p;
        }
        Num left[8],right[8];
        _mm512_storeu_si512(left,lo);
        _mm512_storeu_si512(right,hi);
        for (int j=1;j<=k;++j) scores[j]=(Score(right[j])<<52)+left[j];
    } else
#endif
    {
        for (int t=a;t<b;++t,g+=stride) {
            const Num p=y.get(0,t);
            const Num delta=p-last;
            for (int j=1;j<=k;++j) scores[j]+=Score(delta)*g[j];
            last=p;
        }
    }
    int winner=1;
    for (int j=2;j<=k;++j) if (scores[j]>scores[winner]) winner=j;
    if (witness) *witness=winner;
    return scores[winner]+Score(unit-last)*unit;
}
inline Score guarantee(View x,View y,int shift,int policies=max_bank,int* witness=nullptr) {
    const int k=std::min(x.n,policies);
    if (x.h+shift<=y.e || x.e+shift>y.h) {
        if (witness) *witness=1;
        return x.h+shift<=y.e ? one : 0;
    }
    if (x.raw && y.raw && x.width() && y.width()) return expanded(x,y,shift,k,witness);
    Score scores[max_bank]{};
    const int stop=std::min(y.h,x.h+shift);
    Num prev=0;
    for (int t=y.e;t<=stop;++t) {
        const Num up=y.get(0,t);
        if (t-shift>=x.e && up!=prev) {
            const Num delta=up-prev;
            const int time=t-shift;
            for (int j=0;j<k;++j) scores[j]+=Score(delta)*x.get(j+1,time);
        }
        prev=up;
        if (up==unit) break;
    }
    int best=0;
    for (int j=1;j<k;++j) if (scores[j]>scores[best]) best=j;
    if (witness) *witness=best+1;
    return scores[best]+Score(unit-prev)*unit;
}
inline Band evaluate(View x,View y,bool first=true,int policies=max_bank) {
    if (!y.live()) return {0,0};
    if (!x.live()) return {one,one};
    const auto l=guarantee(x,y,!first,policies);
    const auto h=one-guarantee(y,x,first,policies);
    if (l<0 || h>one || l>h) throw std::logic_error("invalid policy bounds");
    return {l,h};
}
inline Score ideal(View x,View y,bool first=true) {
    if (!y.live()) return 0;
    if (!x.live()) return one;
    Num prev=0;
    Score score=0;
    for (int t=y.e;t<=y.h;++t) {
        const Num up=y.get(0,t);
        score+=Score(up-prev)*x.get(0,t-!first);
        prev=up;
        if (up==unit) break;
    }
    return score;
}

inline int power(int policy,int turn) {
    if (policy==1) return 0;
    // These exponents reproduce the supplied five-policy objectives
    // up to turn 60. Saturating afterward still defines legal policies.
    int a=std::min(60,turn);
    if (policy==3 || policy==5) a=60-a;
    if (policy>=4) a/=2;
    return a;
}
inline Score cost(View x,int j) {
    Score sum=0;
    for (int t=0;t<x.h;++t) sum+=Score(unit-x.get(j,t))<<power(j,t);
    return sum;
}
inline bool lex_better(View a,View b,int j) {
    const int start=std::min(a.e,b.e),stop=std::max(a.h,b.h);
    for (int k=0;k<stop-start;++k) {
        int t=j==6 ? start+k : stop-1-k;
        Num x=a.get(j,t),y=b.get(j,t);
        if (x!=y) return x>y;
    }
    return false;
}
} // namespace race::profile
