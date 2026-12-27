#pragma once
// RPO1 holds exact *local* weak orders only. For legal choices use
// the equal-pip group when possible, otherwise the through-five group.
#include "order.hpp"

namespace race::order {
struct PipFormat {
    struct Slot {
        size_t offset=0;
        unsigned bits=0,limit=0;
        unsigned get(const unsigned char* row) const {
            if (!limit) throw std::logic_error("comparison outside pip group");
            if (!bits) return 0;
            const unsigned shift=offset%64;
            Word v=Format::read(row,offset/64)>>shift;
            if (shift+bits>64) v|=Format::read(row,offset/64+1)<<(64-shift);
            const auto result=unsigned(v&((Word(1)<<bits)-1));
            if (result>=limit) throw std::runtime_error("invalid pip rank");
            return result;
        }
        void put(Word* row,unsigned val) const {
            if (val>=limit) throw std::logic_error("rank does not fit");
            if (!bits) return;
            const unsigned shift=offset%64;
            row[offset/64]|=Word(val)<<shift;
            if (shift+bits>64) row[offset/64+1]|=Word(val)>>(64-shift);
        }
    };
    static unsigned bits(unsigned n) { return n<2 ? 0 : 32-__builtin_clz(n-1); }
    std::vector<Slot> local,low;
    size_t pip_bits=0,total=0;
    unsigned through_five=0;
    explicit PipFormat(const Index& x) : local(x.size()),low(x.size()) {
        for (int i=1;i<x.size();++i) {
            const unsigned width=x.width(x.v[i].pip);
            local[i]={pip_bits,bits(width),width};
            pip_bits+=bits(width);
            through_five+=top(x.v[i].key)<=5;
        }
        total=pip_bits;
        for (int i=1;i<x.size();++i) if (top(x.v[i].key)<=5) {
            low[i]={total,bits(through_five),through_five};
            total+=bits(through_five);
        }
    }
    size_t words() const {return std::max<size_t>(1,(total+63)/64);}
    size_t bytes() const {return words()*sizeof(Word);}
    unsigned rank(const unsigned char* row,int id,bool differing_pips) const {
        return (differing_pips?low:local).at(id).get(row);
    }
};
} // namespace race::order
