#pragma once
// First pass over an own-roll menu. Only eliminate when this *weaker*
// one-policy band cannot matter to any roll containing the same leave.
// Every survivor is then evaluated on the full precision portfolio.
#include "profile.hpp"

namespace race::profile {
struct alignas(64) Screening {
    static constexpr int turns=32;
    static constexpr uint32_t scale=1u<<31;
    static constexpr int shift=17; // convert Q48 to Q31
    uint32_t fast[turns],slow[turns];

    // F(t-1) rounded up and G1(t-1) rounded down. Include the empty
    // board with both curves identically one.
    explicit Screening(View z) {
        for (int t=0;t<turns;++t) {
            fast[t]=uint32_t((z.get(0,t)+(1u<<shift)-1)>>shift);
            slow[t]=uint32_t(z.get(1,t)>>shift);
        }
    }
    struct Deltas;
    Band post(const Deltas& b) const;
};

struct alignas(64) Screening::Deltas {
    uint32_t fast[turns],slow[turns];
    uint64_t remaining;
    explicit Deltas(View v) {
        uint32_t a=0,b=0;
        for (int t=1;t<=turns;++t) {
            // The optimistic target puts every remaining finish at turn
            // 32. The pessimistic target puts it after the last deadline.
            uint32_t f=t==turns?scale:uint32_t((v.get(0,t)+(1u<<shift)-1)>>shift);
            uint32_t g=uint32_t(v.get(1,t)>>shift);
            fast[t-1]=f-a; slow[t-1]=g-b;
            a=f; b=g;
        }
        remaining=uint64_t(scale-b)*scale;
    }
};

inline Band Screening::post(const Deltas& b) const {
    uint64_t lo=0,hi=b.remaining;
    for (int t=0;t<turns;++t) {
        lo+=uint64_t(b.fast[t])*slow[t];
        hi+=uint64_t(b.slow[t])*fast[t];
    }
    return {Score(lo)<<34,Score(hi)<<34};
}
} // namespace race::profile
