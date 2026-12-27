#pragma once
#include "profile.hpp"
#include <stdexcept>

namespace race::decision {
using Byte=uint8_t;
using Packet=std::vector<Byte>;
constexpr unsigned widths[]={0,1,2,4,8,16,24,32};
inline unsigned words_in_map(unsigned n) {return (n+255)/256;}
inline void assert_format(bool ok) {
    if (!ok) throw std::invalid_argument("invalid exception row");
}
// Empty row means all zeros. Otherwise a 4-byte descriptor per 256 layout
// IDs points to sorted offsets or a bitmap and a packed positive level.
inline Packet compress(const std::vector<unsigned>& levels) {
    const unsigned n=unsigned(levels.size());
    Packet out(4*words_in_map(n));
    bool positive=false;
    for (unsigned i=0;i<n;i+=256) {
        unsigned count=0,maximum=0;
        for (unsigned j=i;j<std::min(n,i+256);++j) {
            auto l=levels[j];
            count+=l!=0;
            maximum=std::max(maximum,l);
        }
        if (!count) continue;
        positive=true;
        unsigned k=0;
        while ((uint64_t(1)<<widths[k])<maximum) ++k;
        unsigned w=widths[k];
        const unsigned at=out.size(),len=std::min(31u,count);
        assert_format(at<1u<<24);
        const uint32_t header=(k<<29)|(len<<24)|at;
        std::memcpy(out.data()+4*(i/256),&header,4);
        const unsigned start=at+(len<31 ? len:32);
        out.resize(start+(count*w+7)/8);
        unsigned seen=0;
        for (unsigned j=i;j<std::min(i+256,n);++j) if (levels[j]) {
            if (len<31) out[at+seen]=Byte(j-i);
            else out[at+(j-i)/8]|=Byte(1u<<(j%8));
            const unsigned m=levels[j]-1;
            for (unsigned b=0;b<w;++b)
                if ((m>>b)&1) out[start+(seen*w+b)/8]|=Byte(1u<<((seen*w+b)%8));
            ++seen;
        }
    }
    return positive?out:Packet{};
}
inline unsigned exception(const Byte* row,size_t bytes,unsigned col) {
    if (!bytes) return 0;
    const unsigned bucket=col/256,z=col%256;
    uint32_t word;
    assert_format(4*bucket+4<=bytes);
    std::memcpy(&word,row+4*bucket,4);
    if (!word) return 0;
    const unsigned at=word&0xffffff,w=widths[word>>29],n=(word>>24)&31;
    unsigned index=0,pos=at;
    if (n<31) {
        assert_format(at+n<=bytes);
        while (index<n && row[at+index]<z) ++index;
        if (index==n || row[at+index]!=z) return 0;
        pos+=n;
    } else {
        assert_format(at+32<=bytes);
        uint64_t map[4];
        std::memcpy(map,row+at,32);
        const uint64_t mask=uint64_t(1)<<(z%64);
        if (!(map[z/64]&mask)) return 0;
        for (unsigned i=0;i<z/64;++i) index+=__builtin_popcountll(map[i]);
        index+=__builtin_popcountll(map[z/64]&(mask-1));
        pos+=32;
    }
    if (!w) return 1;
    pos+=index*w/8;
    const unsigned bytes_read=(w+7)/8;
    assert_format(pos+bytes_read<=bytes);
    uint32_t v=0;
    std::memcpy(&v,row+pos,bytes_read);
    return 1+unsigned((v>>((index*w)%8))&((uint64_t(1)<<w)-1));
}

struct Priority {
    profile::Band v;
    unsigned level=0;
    profile::Score middle() const {return v.lo+v.hi;}
    bool beats(const Priority& b) const {
        return level> b.level || (!level && !b.level && middle()<b.middle());
    }
    bool tied(const Priority& b) const {
        return level==b.level && (level || middle()==b.middle());
    }
};
} // namespace race::decision
