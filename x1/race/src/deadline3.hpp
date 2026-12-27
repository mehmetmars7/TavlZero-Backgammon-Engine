#pragma once
#include "timing.hpp"
#include <optional>

namespace race::internal::third_clock {
constexpr auto counts() {
    std::array<std::array<int,13>,19> a{};
    for (int j=0;j<=12;++j) a[0][j]=1;
    for (int h=1;h<=18;++h) for (int j=0;j<=12;++j) {
        int k=(h+5)/6;
        a[h][j]=a[h-1][j]+(j>=k?a[h][j-k]:0);
    }
    return a;
}
inline constexpr auto sizes=counts();
inline constexpr int population=sizes[18][12]-sizes[18][8];
static_assert(population==443458);
inline int ordinal(Board y) {
    int i=0,spent=0;
    for (int h=top(y);h;h=top(y)) {
        if (h>18 || spent>=12) throw std::invalid_argument("three-turn board");
        i+=sizes[h-1][12-spent]-(spent>8?0:sizes[h-1][8-spent]);
        spent+=(h+5)/6;
        y-=unit(h);
    }
    if (spent<9 || spent>12 || i>=population) throw std::logic_error("three-turn index");
    return i;
}

// A compact extension to RFP1, covering all 49 declined three-turn
// menus. A 16-bit mask encodes the entire winning set, in order of
// increasing encoded leave. Opposing layouts share just ten signatures.
class Archive {
    static constexpr int packed=(population+3)/4;
    struct Entry {uint64_t code;std::array<uint16_t,10> masks;};
    std::vector<Entry> rows;
    std::vector<uint8_t> common;
    std::vector<uint32_t> extra;
public:
    void load(const uint8_t* p,size_t length) {
        constexpr int front=49*28+packed;
        if (length!=front+378*3) throw std::invalid_argument("wrong response archive length");
        auto take=[&](int n) {
            uint64_t v=0;
            for (int i=0;i<n;++i) v|=uint64_t(*p++)<<(8*i);
            return v;
        };
        rows.resize(49);
        uint64_t prior=0;
        for (Entry& e:rows) {
            e.code=take(8);
            int a=(e.code>>3)&7,b=e.code&7;
            if (e.code<=prior || a<1 || a>b || b>6 || !(e.code>>6) ||
                e.code>>46 || men(e.code>>6)>15)
                throw std::invalid_argument("invalid three-turn menu");
            prior=e.code;
            for (auto& mask:e.masks) {
                mask=uint16_t(take(2));
                if (!mask) throw std::invalid_argument("empty winner mask");
            }
        }
        common.assign(p,p+packed);
        p+=packed;
        if (common.back()>>4) throw std::invalid_argument("response padding");
        for (int i=0;i<378;++i) {
            uint32_t code=uint32_t(take(3));
            int j=code>>4,id=code&15;
            if (j>=population || (i && (extra.back()>>4)>=uint32_t(j)) ||
                (id<7 && !(id&1)) || id>=10 || ((common[j/4]>>(2*(j%4)))&3))
                throw std::invalid_argument("invalid response exception");
            extra.push_back(code);
        }
    }
    int signature(Board y) const {
        if (common.empty()) throw std::logic_error("missing third-clock archive");
        uint32_t i=ordinal(y);
        int c=(common[i/4]>>(2*(i%4)))&3;
        if (c) return c*2;
        auto it=std::lower_bound(extra.begin(),extra.end(),16*i);
        return it!=extra.end() && (*it>>4)==i?int(*it&15):0;
    }
    const std::array<uint16_t,10>* find(Board x,Roll r) const {
        if (rows.empty() || top(x)>10) return nullptr;
        uint64_t code=(uint64_t(x)<<6)|(8*std::min(r.a,r.b)+std::max(r.a,r.b));
        auto it=std::lower_bound(rows.begin(),rows.end(),code,
            [](const Entry& e,uint64_t v) {return e.code<v;});
        return it==rows.end() || it->code!=code?nullptr:&it->masks;
    }
    template<class Get>
    std::vector<size_t> winners(Board x,Roll r,Board y,size_t n,Get leave) const {
        auto masks=find(x,r);
        if (!masks || top(y)>18 || duration(y).earliest()!=3) return {};
        auto mask=masks->at(signature(y));
        if (!n || n>16 || mask>>n) throw std::logic_error("three-turn mask capacity");
        std::vector<size_t> order(n),out;
        for (size_t j=0;j<n;++j) order[j]=j;
        std::sort(order.begin(),order.end(),[&](size_t i,size_t j){return leave(i)<leave(j);});
        for (size_t j=0;j<n;++j) if (mask&(1<<j)) out.push_back(order[j]);
        return out;
    }
};
} // namespace race::internal::third_clock
