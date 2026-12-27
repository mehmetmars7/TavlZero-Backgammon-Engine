#pragma once
#include "profiles.hpp"

namespace race::internal {

// All banks describe the same physical layout. Every deadline upper
// remains valid jointly, so take their pointwise minimum. Keep each
// feasible CDF intact: the best policy can depend on the opposing
// distribution but cannot depend on an unseen finishing time.
struct Pool {
    std::vector<profile::View> supply;
    std::array<profile::Num,profile::max_turns> upper;
    int e=0,h=profile::max_turns;

    Pool(Board x,const std::vector<std::unique_ptr<ProfileData>>& banks) {
        supply.reserve(banks.size());
        for (const auto& bank:banks) if (auto a=bank->get(x)) {
            supply.push_back(*a);
            e=std::max(e,a->e);
            h=std::min(h,a->h);
        }
        if (supply.empty() || h<e) throw std::logic_error("missing or incompatible profile supports");
        // A profile's h can be later than its final upper increment.
        // Beginning at max(e), ending at min(h) is always sufficient.
        for (int t=e;t<h;++t) {
            auto v=profile::unit;
            for (auto a:supply) v=std::min(v,a.get(0,t));
            upper[t-e]=v;
        }
    }
    profile::Score against(const Pool& other,int shift,int policies) const {
        const profile::View rival{nullptr,other.e,other.h,0,other.upper.data()};
        profile::Score v=0;
        for (auto a:supply)
            v=std::max(v,profile::guarantee(a,rival,shift,policies));
        return v;
    }
    profile::Band evaluate(const Pool& other,int policies) const {
        const auto lo=against(other,0,policies);
        const auto hi=profile::one-other.against(*this,1,policies);
        if (hi<lo) throw std::logic_error("inconsistent pooled profile bounds");
        return {lo,hi};
    }
};
} // namespace race::internal
