// Recover exact deadline numerators from authenticated outward-rounded RCP
// words where a deterministic error bound fixes their integer value.
// Inputs use the decoded 2^48 grid. See Maths-and-Game-Theory-of-Backgammon/Races/Tails.md.
#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <stdexcept>

namespace race_theory {
struct Dequant {
    using Count=std::uint64_t;
    using Wide=__uint128_t;
    static constexpr Count unit=Count(1)<<48, D=Count(1)<<26;
    static constexpr Count denominator(int t) {
        Count n=1;
        while (t-->0) n*=36;
        return n;
    }
    // For F, or the complement of any feasible lower G. When earliest
    // is true, t must be the actual earliest finish of the board.
    static std::optional<Count> upper(Count q,int t,bool earliest=false) {
        if (q>unit || t<0) throw std::invalid_argument("invalid rounded deadline");
        if (t>9) return {};
        const Count den=denominator(t);
        const Wide scaled=Wide(q)*den;
        const Count whole=Count(scaled>>48);
        if (t<=4) return whole;
        const Count m=std::min(q,unit-q);
        int shift=m?std::max(0,63-__builtin_clzll(m)-26):0;
        const Count local=Count(1)<<shift;
        const Count grid=earliest?7:5*(t-1);
        const Count top=5*D*local+5*(t-1)*m+D*grid;
        const Count bot=5*(D-(q>unit/2?t-1:0));
        const Count rem=Count(scaled)&(unit-1);
        if (Wide(top)*den<Wide(bot)*(unit+rem)) return whole;
        return {};
    }
    static std::optional<Count> lower(Count q,int t,bool earliest=false) {
        if (q>unit) throw std::invalid_argument("invalid rounded deadline");
        auto complement=upper(unit-q,t,earliest);
        if (complement) return denominator(t)-*complement;
        return {};
    }
};
} // namespace race_theory
