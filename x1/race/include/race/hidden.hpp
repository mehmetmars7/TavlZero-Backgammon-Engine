#pragma once
#include "profile.hpp"

namespace race::hidden {
// Downward quantization on the nonnegative Q48 grid. Eleven significant
// bits after decoding, with the entire bottom interval stored exactly.
using Code=uint16_t;
using profile::Num;
using profile::Score;
constexpr Num S=profile::unit, error=Num(1)<<21;
constexpr int P=7;
inline Code encode(Num v) {
    if (v>S) throw std::logic_error("correction exceeds one");
    if (v<2048) return Code(v);
    int b=53-__builtin_clzll(v);
    return Code((v>>b)+(b<<10));
}
inline Num decode(Code c) {
    int b=c>>10;
    if (b<=1) return c;
    if (b>39 || c>39936) throw std::logic_error("correction exponent");
    return Num(1024+(c&1023))<<(b-1);
}

// Compute all seven guarantees, to allow a distinct posterior group
// per policy. File rows are in profile rank order, with group 0 = off.
inline Score corrected(profile::View x,profile::View y,bool first,int n,
                       const Code* group,const Code* correction) {
    if (!x.live() || !y.live() || x.n!=P || y.n!=P || n<1 || n>P)
        throw std::logic_error("bad corrected profile pair");
    Score g[P]{};
    Num prior=0;
    for (int t=y.e;t<=y.h;t++) {
        Num v=y.get(0,t);
        if (v>prior)
            for (int j=0;j<n;++j) g[j]+=Score(v-prior)*x.get(j+1,t-!first);
        prior=v;
    }
    Score best=0;
    for (int j=0;j<n;j++) {
        const Num gain=decode(correction[2*group[j]+first]);
        best=std::max(best,g[j]+Score(gain)*S);
    }
    if (best>profile::one) throw std::logic_error("correction overflow");
    return best;
}
} // namespace race::hidden
