#pragma once
#include "timing.hpp"
#include "race/solver.hpp"

namespace race::internal {

// A uniformly bounded fallback for the entire 23-point domain. All sums
// are over nonnegative quantities, rounded outwards in the indicated
// direction. Even the largest CDF dot product fits signed int64_t.
using Prob = uint32_t;
constexpr int bits = 31;
constexpr Prob scale = Prob(1) << bits;
constexpr int turns = 118;
using Curve = std::array<Prob,turns+1>;
struct Curves { Curve f{}, g{}; };
struct Resource {
    std::array<std::vector<Curve>,6> above,below;

    // T[p,t] = probability of rolling at least p units in t turns.
    // Truncate in p only, never in probability.
    static void build(std::vector<Curve>& out, int k, bool up) {
        out.resize(346 + (up ? 0 : 70));
        out[0].fill(scale);
        int weights[25]{};
        auto units = [=](int d) { return (d + (up ? k-1 : 0))/k; };
        for (Roll r : rolls)
            weights[units(r.a) + (r.uses()-1)*units(r.b)] += r.weight();
        for (int t=1; t<=turns; ++t) {
            for (int p=1; p<int(out.size()); ++p) {
                uint64_t s = up ? 35 : 0;
                for (int d=0; d<=24; ++d) if (weights[d])
                    s += uint64_t(weights[d]) * out[std::max(0,p-d)][t-1];
                out[p][t]=Prob(s/36);
            }
        }
    }
    Resource() {
        for (int k=1; k<=6; ++k) {
            build(above[k-1],k,true);
            build(below[k-1],k,false);
        }
    }
    Curves operator()(Board x) const {
        Curves c;
        c.f.fill(scale);
        const auto h = duration(x);
        const int e = h.earliest(), g = h.guaranteed();
        if (!x) {
            c.g.fill(scale);
            return c;
        }
        std::fill_n(c.f.begin(),e,0);
        std::fill(c.g.begin()+g,c.g.end(),scale);
        for (int k=1; k<=6; ++k) {
            int needed = 0;
            for (Board y=x; y; y-=unit(top(y))) needed += (top(y)+k-1)/k;
            const Curve& high = above[k-1][needed];
            // Each die that does not bear off reduces needed by at least
            // floor(d/k). A die that bears off reduces it by at least one.
            // If still live, at most n-1 off dice could have lost units.
            const Curve& low = below[k-1][needed + (h.men-1)*(6/k-1)];
            for (int t=e; t<g; ++t) {
                c.f[t]=std::min(c.f[t],high[t]);
                c.g[t]=std::max(c.g[t],low[t]);
            }
        }
        if (e==1 && g>1) {
            const uint64_t a = uint64_t(finish_one(x))*scale;
            c.f[1]=Prob((a+35)/36);
            // The strategy attaining g can always take an immediate win.
            for (int t=1; t<g && c.g[t]<a/36; ++t) c.g[t]=Prob(a/36);
        }
        return c;
    }
};
inline const Resource& capacity() {
    static const Resource r;
    return r;
}

inline Interval coarse(const Curves& x, const Curves& y) {
    uint64_t lo=0, hi=0;
    for (int t=1; t<=turns; ++t) {
        lo += uint64_t(y.f[t]-y.f[t-1])*x.g[t];
        hi += uint64_t(y.g[t]-y.g[t-1])*x.f[t];
        if (y.g[t]==scale) break;
    }
    if (lo>hi || hi>uint64_t(scale)*scale)
        throw std::logic_error("invalid capacity curves");
    static const Int step=denominator()>>(2*bits);
    return {step*lo,step*hi};
}
} // namespace race::internal
