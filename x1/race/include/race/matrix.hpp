#pragma once
// RMX1 stores a signed integer dot product and a separately certified
// residual on small tiles. The reader never uses floating point.
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <vector>

namespace race::matrix {
constexpr int header_size=128;
constexpr int group=16;
constexpr int rank_limit=64;
constexpr int descriptor_size=16;
using Digit=int32_t;
using Cell=uint64_t;
inline size_t align(size_t bytes) { return (bytes+7)&~size_t(7); }
inline size_t raw_width(int bits) { return (bits+8)/8; }
inline size_t byte_count(size_t nx,size_t ny,int bits,int k) {
    return !k ? raw_width(bits)*nx*ny : 4*k*(nx+ny)+nx*((ny+group-1)/group);
}
inline size_t index(int m,int p,int q) { return size_t(p-1)*m+q-1; }
inline uint64_t radius(unsigned c,Cell one) {
    return c<8 ? c : c<255 ? uint64_t(8+c%8)<<((c>>3)-1) : one;
}
inline unsigned code(Cell r) {
    if (r<8) return unsigned(r);
    int s=60-__builtin_clzll(r);
    return unsigned(std::min<Cell>(255,(8*s)+((r+((Cell(1)<<s)-1))>>s)));
}
struct Descriptor {
    uint64_t offset=0;
    unsigned rank=0, shift=0;
    bool flipped=false;
    void load(const unsigned char* d) {
        std::memcpy(&offset,d,8);
        rank=d[8]; shift=d[9]; flipped=d[10]!=0;
        if (d[10]>1 || rank>rank_limit || rank%8 || shift>30 ||
            (!rank && (shift || flipped)))
            throw std::invalid_argument("invalid RMX1 descriptor");
    }
    void save(unsigned char* d) const {
        std::memcpy(d,&offset,8);
        d[8]=rank; d[9]=shift; d[10]=flipped;
    }
};
// The multiplier precondition is checked once for each loaded tile. Every
// partial accumulation (in any order) then has absolute value < 2^62.
inline int64_t dot(const Digit* a,const Digit* b,unsigned k) {
    int64_t s=0;
    for (unsigned i=0;i<k;i++) s+=int64_t(a[i])*b[i];
    return s;
}
inline Cell prediction(int64_t s,unsigned shift,Cell one,bool flip) {
    Cell c=s<=0 ? 0 : std::min(one,(uint64_t(s)+((Cell(1)<<shift)>>1))>>shift);
    return flip ? one-c : c;
}
inline bool valid(const Digit* a,const Digit* b,int nx,int ny,int rank) {
    std::vector<Cell> x(rank),y(rank);
    for (int i=0;i<nx;i++) for (int k=0;k<rank;k++)
        x[k]=std::max(x[k],Cell(std::abs(int64_t(a[size_t(i)*rank+k]))));
    for (int i=0;i<ny;i++) for (int k=0;k<rank;k++)
        y[k]=std::max(y[k],Cell(std::abs(int64_t(b[size_t(i)*rank+k]))));
    __uint128_t total=0;
    for (int k=0;k<rank;k++) total+=x[k]*y[k];
    return total<(Cell(1)<<62);
}
struct Band { Cell lo,hi; };

// Caller has authenticated the file, validated the block dimensions and
// offsets and proved the correspondence between ranks and layout keys.
inline Band interval(const unsigned char* bytes,const Descriptor& v,
                     int bits,int nx,int ny,int i,int j) {
    const auto* data=bytes+v.offset;
    if (!v.rank) {
        const size_t width=raw_width(bits);
        Cell value=0;
        std::memcpy(&value,data+(size_t(j)*nx+i)*width,width);
        return {value,value};
    }
    const Cell one=Cell(1)<<bits;
    const auto* a=reinterpret_cast<const Digit*>(data);
    const auto* b=a+size_t(nx)*v.rank;
    const auto* errors=reinterpret_cast<const unsigned char*>(b+size_t(ny)*v.rank);
    const auto c=prediction(dot(a+size_t(i)*v.rank,b+size_t(j)*v.rank,v.rank),
                            v.shift,one,v.flipped);
    const Cell r=radius(errors[size_t(j/group)*nx+i],one);
    return {c>r?c-r:0,std::min(one,c+r)};
}
} // namespace race::matrix
