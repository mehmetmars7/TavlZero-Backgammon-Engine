#pragma once
#include "domain.hpp"
#include <cstring>

namespace race::decision {
using Word=uint64_t;
inline int width(unsigned maximum) {
    return maximum?32-__builtin_clz(maximum):0;
}
inline size_t words(size_t n,int bits) { return (n*bits+63)/64; }
inline void encode(Word* row,size_t col,int bits,Word value) {
    if (!bits) return;
    size_t pos=col*bits;
    unsigned shift=pos%64;
    row[pos/64]|=value<<shift;
    if (bits+shift>64) row[pos/64+1]|=value>>(64-shift);
}
inline unsigned decode(const Word* row,size_t col,int bits) {
    if (!bits) return 0;
    size_t pos=col*bits;
    unsigned shift=pos%64;
    Word w=row[pos/64]>>shift;
    if (bits+shift>64) w|=row[pos/64+1]<<(64-shift);
    return unsigned(w&((Word(1)<<bits)-1));
}
inline Word key(unsigned lift,unsigned secondary) {
    return (Word(lift)<<32)|(Word(secondary)+1);
}
} // namespace race::decision
