#pragma once
#include <algorithm>
#include <cstdint>
#include <stdexcept>

namespace race::mass {
using Unit=uint32_t;
constexpr int count=8;
constexpr Unit scale=1u<<26;
struct Kernel {int n;Unit w[5];};
constexpr Kernel shapes[count]={
    {5,{1,4,6,4,1}}, {4,{1,3,3,1}}, {3,{1,2,1}}, {3,{1,1,1}},
    {2,{1,2}}, {2,{2,1}}, {2,{1,1}}, {3,{1,0,1}}
};

// Every positive weight constrains the multiplier, including the
// leading weight in (2,1). Check the entire debit before subtracting.
inline Unit withdraw(Unit* slots,Kernel q) {
    Unit a=scale;
    for (int i=0;i<q.n;i++) if (q.w[i]) a=std::min(a,slots[i]/q.w[i]);
    if (!a) return 0;
    for (int i=0;i<q.n;i++)
        if (uint64_t(a)*q.w[i]>slots[i]) throw std::logic_error("packet overdraw");
    for (int i=0;i<q.n;i++) slots[i]-=a*q.w[i];
    return a;
}
inline void extract(Unit* slots,int times,Unit* dest) {
    uint64_t start=0,paid=0,end=0;
    for (int t=0;t<times;t++) start+=slots[t];
    if (start>scale) throw std::logic_error("invalid packet budget");
    std::fill_n(dest,times*count,0);
    for (int k=0;k<count;k++) {
        const Kernel q=shapes[k];
        Unit size=0;
        for (int i=0;i<q.n;i++) size+=q.w[i];
        for (int t=0;t+q.n<=times;t++) {
            auto a=withdraw(slots+t,q);
            dest[t*count+k]=a;
            paid+=uint64_t(a)*size;
        }
    }
    for (int t=0;t<times;t++) end+=slots[t];
    if (paid+end!=start) throw std::logic_error("packet mass not conserved");
}
} // namespace race::mass
