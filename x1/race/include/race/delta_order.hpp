#pragma once
// A row may be a raw RPO1 reference, or one layer of lossless residuals.
// The only lookup dependency is a raw row. No approximate comparison.
#include "pip_order.hpp"

namespace race::order {
struct DeltaFormat {
    using Byte=unsigned char;
    static constexpr Word mask=(Word(1)<<43)-1;
    const PipFormat& source;
    const size_t n,slots,groups,header;
    const Byte* data;
    explicit DeltaFormat(const PipFormat& pip,const Byte* bytes=nullptr)
        :source(pip),n(pip.local.size()-1),slots(n+pip.through_five),
         groups((slots+63)/64),header((groups+1)/2),data(bytes) {}

    static unsigned field(const Byte* row,size_t words,size_t start,unsigned bits,unsigned i) {
        if (!bits) return 0;
        size_t k=start+size_t(bits)*i/64;
        unsigned shift=bits*i%64;
        if (k+(shift+bits>64)>=words) throw std::runtime_error("delta field past end of row");
        Word value=Format::read(row,k)>>shift;
        if (shift+bits>64) value|=Format::read(row,k+1)<<(64-shift);
        return unsigned(value)&((1u<<bits)-1);
    }
    static int delta(const Byte* row,size_t words,size_t j) {
        uint32_t code;
        std::memcpy(&code,row+4*(j/64),4);
        const unsigned w=(code>>5)&31, low=code&31, off=code>>10, i=j%64;
        if (w>22 || low>w || off>words) throw std::runtime_error("bad delta code");
        unsigned v=field(row,words,off,low,i);
        if (w!=low) {
            if (off+low>=words) throw std::runtime_error("missing exception mask");
            Word flags=Format::read(row,off+low);
            if ((flags>>i)&1) {
                unsigned index=__builtin_popcountll(flags&((Word(1)<<i)-1));
                v|=field(row,words,off+low+1,w-low,index)<<low;
            }
        }
        return int(v>>1) ^ -int(v&1);
    }
    void check(size_t length) const {
        if (length%8 || length/8<n+1 || (Format::read(data,0)&mask)!=n+1 ||
            Format::read(data,n)!=length/8)
            throw std::invalid_argument("invalid RDO1 directory");
        for (size_t i=0;i<n;++i) {
            Word entry=Format::read(data,i),ref=entry>>43;
            size_t start=entry&mask,end=Format::read(data,i+1)&mask;
            if (end<start || end>length/8 || ref>n ||
                (ref ? end-start<header || (Format::read(data,ref-1)>>43)!=0 :
                       end-start!=source.words()))
                throw std::invalid_argument("invalid RDO1 reference or row size");
        }
    }
    unsigned rank(size_t i,int id,bool cross) const {
        const auto& slot=(cross?source.low:source.local).at(id);
        if (!slot.limit || i>=n || !id) throw std::logic_error("invalid RDO1 address");
        Word entry=Format::read(data,i),ref=entry>>43;
        size_t start=entry&mask;
        if (!ref) return slot.get(data+8*start);
        size_t anchor=Format::read(data,ref-1);
        int value=slot.get(data+8*anchor);
        size_t j=cross ? n+(slot.offset-source.pip_bits)/std::max(1u,slot.bits) : size_t(id-1);
        value+=delta(data+8*start,(Format::read(data,i+1)&mask)-start,j);
        if (unsigned(value)>=slot.limit) throw std::runtime_error("bad RDO1 rank");
        return unsigned(value);
    }
};
} // namespace race::order
