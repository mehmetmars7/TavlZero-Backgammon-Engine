#pragma once
#include "order.hpp"

namespace race::order {
// REO1 stores exact weak orders. Equal rationals use the rank of their
// first occurrence. No closeness test, quantization or probability knot
// can create equality. Ranks are otherwise in increasing V order.
struct ExactFormat {
    static constexpr int bits=56;
    static constexpr Word unit=Word(1)<<bits;
    Format geometry;
    unsigned n, stride;
    size_t samples,words;
    explicit ExactFormat(unsigned count,unsigned step=128)
        :geometry(count,step),n(count),stride(step),samples(geometry.events),
         words(samples+geometry.words-geometry.samples) {}
    size_t bytes() const { return words*sizeof(Word); }
    void put(Word* row, unsigned column, unsigned rank) const {
        const size_t at=size_t(column)*geometry.width;
        const unsigned sh=at%64;
        const size_t i=geometry.ranks+at/64;
        row[i]|=Word(rank)<<sh;
        if (sh+geometry.width>64) row[i+1]|=Word(rank)>>(64-sh);
    }
    Entry decode(const unsigned char* row,unsigned column) const {
        const unsigned r=geometry.rank_of(row,column);
        const size_t a=r==n-1 ? words-1 : samples+r/stride;
        const size_t b=samples+(r+stride-1)/stride;
        const auto lo=Format::read(row,a),hi=Format::read(row,b);
        if (lo>hi || hi>unit) throw std::runtime_error("invalid order samples");
        return {lo,std::min(unit,hi+1),r,r,0};
    }
};
} // namespace race::order
