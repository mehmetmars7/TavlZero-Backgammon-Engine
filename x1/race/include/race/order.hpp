#pragma once
// RIR1 encodes the interval order within one on-roll row. Words are little-endian.
#include "domain.hpp"
#include <cstring>
#include <numeric>

namespace race::order {
using Word = uint64_t;
struct Entry {
    Word lower, upper; // bracketing center samples in original grid units
    unsigned rank, last, radius; // last overlapping rank on the right
};

struct Format {
    static constexpr unsigned period = 16; // 1024 events per checkpoint
    unsigned n, width, stride;
    size_t ranks, events, prefix, samples, words;
    explicit Format(unsigned count, unsigned step=128):n(count),width(1),stride(step) {
        if (!n || !step || step>1u<<24 || n>(1u<<24))
            throw std::invalid_argument("invalid RIR1 geometry");
        while ((1u<<width)<n) ++width;
        // Offsets measured in uint64 words. Word 0 holds a common
        // rigorous radius, in units of half a grid step.
        ranks=1;
        events=ranks+(size_t(n)*width+63)/64;
        prefix=events+(2*n+63)/64;
        samples=prefix+(prefix-events+period-1)/period;
        words=samples+1+(n-1+stride-1)/stride;  // include last rank exactly
    }
    size_t bytes() const { return words*sizeof(Word); }
    static Word read(const unsigned char* row, size_t i) {
        Word v;
        std::memcpy(&v,row+sizeof(Word)*i,sizeof(Word));
        return v;
    }
    unsigned rank_of(const unsigned char* row, unsigned id) const {
        if (id>=n) throw std::out_of_range("invalid column");
        const size_t at=size_t(id)*width;
        const unsigned sh=at%64;
        const size_t w=ranks+at/64;
        Word r=read(row,w)>>sh;
        if (sh+width>64) r|=read(row,w+1)<<(64-sh);
        r &= (Word(1)<<width)-1;
        if (r>=n) throw std::runtime_error("invalid stored rank");
        return unsigned(r);
    }
    // Select the r-th one in the interleaved endpoint stream. A zero
    // opens an interval, a one closes it. Open first on equality.
    unsigned right(const unsigned char* row, unsigned r) const {
        size_t a=0,b=samples-prefix;
        while (a+1<b) {
            const size_t mid=(a+b)/2;
            if (read(row,prefix+mid)<=r) a=mid;
            else b=mid;
        }
        Word passed=read(row,prefix+a);
        if (passed>r) throw std::runtime_error("bad select index");
        unsigned k=r-passed;
        const size_t first=events+a*period;
        for (size_t j=first; j<std::min(prefix,first+period); ++j) {
            Word m=read(row,j);
            const unsigned pop=__builtin_popcountll(m);
            if (k>=pop) { k-=pop; continue; }
            while (k>0) { m &= m-1; --k; }
            const unsigned pos=unsigned((j-events)*64)+__builtin_ctzll(m);
            // r closed events before pos, so pos-r open events.
            const unsigned index=pos-r-1;
            if (index<r || index>=n) throw std::runtime_error("invalid overlap index");
            return index;
        }
        throw std::runtime_error("missing right endpoint");
    }
    Entry decode(const unsigned char* row, unsigned column) const {
        const unsigned rank=rank_of(row,column);
        const size_t low=rank==n-1 ? words-1 : samples+rank/stride;
        const size_t high=samples+(rank+stride-1)/stride;
        const Word radius=read(row,0);
        if (!radius || radius>235) throw std::runtime_error("invalid interval radius");
        return {read(row,low),read(row,high),rank,right(row,rank),unsigned(radius)};
    }

    void encode(const Word* values, unsigned radius, Word* out,
                std::vector<std::pair<Word,unsigned>>& temp) const {
        std::fill_n(out,words,0);
        out[0]=radius;
        temp.resize(n);
        for (unsigned j=0; j<n; ++j) temp[j]={values[j],j};
        std::sort(temp.begin(),temp.end());
        unsigned open=0;
        for (unsigned r=0; r<n; ++r) {
            auto [v,j]=temp[r];
            const size_t at=size_t(j)*width;
            const unsigned sh=at%64;
            const size_t word=ranks+at/64;
            out[word]|=Word(r)<<sh;
            if (sh+width>64) out[word+1]|=Word(r)>>(64-sh);
            while (open<n && temp[open].first<=v+radius) ++open;
            const unsigned pos=open+r;
            out[events+pos/64]|=Word(1)<<(pos%64);
            if (r%stride==0) out[samples+r/stride]=v;
        }
        out[words-1]=temp.back().first;
        unsigned closed=0;
        for (size_t i=events; i<prefix; ++i) {
            if ((i-events)%period==0) out[prefix+(i-events)/period]=closed;
            closed+=__builtin_popcountll(out[i]);
        }
        if (closed!=n) throw std::logic_error("lost endpoints");
    }
};

// E*[i] is an upper bound, rounded up on a Q24 grid, for the
// maximum expected legal duration of board i. This scalar DP also
// covers a player's adaptation to the opponent's independent dice.
inline std::vector<unsigned> radii(const Index& idx) {
    constexpr Word scale=Word(1)<<24;
    Steps graph(idx);
    Generator gen(graph);
    std::vector<Word> e(idx.size());
    std::vector<unsigned> r(idx.size());
    for (int i=1; i<idx.size(); ++i) {
        Word a=0;
        for (Roll roll:rolls) {
            Word best=0;
            for (int z:gen.moves(i,roll)) best=std::max(best,e[z]);
            a+=roll.weight()*best;
        }
        e[i]=scale+(a+35)/36;
        r[i]=unsigned((2*e[i]-1)/scale); // ceil(2E*-1)
        if (r[i]>unsigned(2*timing(idx.v[i].key).latest-1))
            throw std::logic_error("duration sanity check");
    }
    return r;
}
} // namespace race::order
