#pragma once
// Collapse an entire suffix of an unfinished turn once. The reduction
// of any set of leaves is a deadline envelope plus the least-cost leaf
// for each stationary policy. The operation is associative and idempotent.
#include "compact.hpp"
#include <memory>

namespace race::staged {
using namespace profile;
constexpr int slots=18;
constexpr int pending(int face,int number) {return 3*(face-1)+number-1;}

template<class Costs> class Suffixes {
    const compact::Index& index;
    const std::vector<View>& curves;
    const Costs& costs;
    const int n;
    struct Layer {
        std::unique_ptr<Code[]> body;
        size_t capacity=0;
        int first=0, end=0, width=0;
    };
    std::array<Layer,7> ring;

    bool better(unsigned i,unsigned j,int k) const {
        if (i==j) return false;
        const Score d=costs[i].a[k]-costs[j].a[k];
        return d<0 || (!d && i<j);
    }
    // First n slots are argmins. Following slots are Q48 curve codes
    // for deadlines starting at zero. Absent tail entries equal one.
    void include(Code* target,int w,const Code* suffix,int size) const {
        bool fresh=target[0]==UINT32_MAX;
        if (fresh) std::copy_n(suffix,n+size,target);
        else {
            for (int j=0;j<n;j++)
                if (better(suffix[j],target[j],j)) target[j]=suffix[j];
            for (int j=n;j<n+size;j++) target[j]=std::max(target[j],suffix[j]);
        }
        std::fill(target+n+size,target+n+w,UINT32_MAX);
    }
    void include_leaf(Code* target,int w,int k) const {
        const auto& v=curves[k];
        if (target[0]==UINT32_MAX) {
            std::fill_n(target,n,k);
            std::fill_n(target+n,v.e,0);
            std::copy_n(v.data,v.h-v.e,target+n+v.e);
        } else {
            for (int j=0;j<n;j++)
                if (better(k,target[j],j)) target[j]=k;
            for (int j=v.e;j<v.h;j++) target[n+j]=std::max(target[n+j],v.data[j-v.e]);
        }
        std::fill(target+n+v.h,target+n+w,UINT32_MAX);
    }
public:
    size_t peak=0;
    Suffixes(const compact::Index& lookup,const std::vector<View>& v,const Costs& c,int bank)
        : index(lookup),curves(v),costs(c),n(bank) {
        if (n<1 || n>5) throw std::invalid_argument("stationary suffix bank must have 1..5 policies");
    }
    void prepare(int p) {
        Layer& layer=ring[p%7];
        layer.first=index.first[p];
        layer.end=index.first[p+1];
        layer.width=(2*p+index.lookup.f.n+4)/6;
        if (layer.width>max_turns) throw std::logic_error("unrepresentable deadline");
        const auto need=size_t(layer.end-layer.first)*(layer.width+n)*slots;
        if (need>layer.capacity) {
            layer.body.reset();
            layer.body.reset(new Code[need]);
            layer.capacity=need;
        }
        size_t total=0;
        for (auto& l:ring) total+=l.capacity;
        peak=std::max(peak,total);
    }

    template<class Submit>
    uint64_t build(int i,Submit submit) const {
        const int p=index.v[i].pip;
        const auto& layer=ring[p%7];
        const int w=layer.width;
        auto* base=layer.body.get()+size_t(i-layer.first)*(w+n)*slots;
        Code full[21][max_bank+max_turns];
        for (int j=0;j<slots;j++) base[j*(w+n)]=UINT32_MAX;
        for (auto& a:full) a[0]=UINT32_MAX;
        auto joint=[&](int d,int b)->Code* {
            const int lo=std::min(d,b),hi=std::max(d,b);
            return full[(hi-1)*hi/2+lo-1];
        };
        uint64_t steps=0;
        for (int d=1;d<=6;d++) {
            auto* single=base+pending(d,1)*(w+n);
            each_step(index.v[i].key,d,[&](Board z,Step) {
                ++steps;
                const int k=index.position[index.lookup(z)];
                if (k<0 || k>=i || index.v[k].key!=z || curves[k].h>w)
                    throw std::logic_error("invalid suffix child");
                include_leaf(single,w,k);
                if (!k) {
                    for (int b=1;b<=6;b++) include_leaf(joint(d,b),w,k);
                    for (int l=1;l<=2;l++) include_leaf(single+l*(w+n),w,k);
                    return;
                }
                const int q=index.v[k].pip;
                const auto& child=ring[q%7];
                const int u=child.width;
                if (p-q<1 || p-q>6 || k<child.first || k>=child.end || u>w)
                    throw std::logic_error("missed suffix layer");
                auto* src=child.body.get()+size_t(k-child.first)*(u+n)*slots;
                for (int b=1;b<=6;b++)
                    include(joint(d,b),w,src+pending(b,b==d?3:1)*(u+n),u);
                for (int l=1;l<=2;l++)
                    include(single+l*(w+n),w,src+pending(d,l)*(u+n),u);
            });
            if (single[0]==UINT32_MAX) throw std::logic_error("missing suffix");
        }
        for (auto r:rolls) {
            auto* a=joint(r.a,r.b);
            if (a[0]==UINT32_MAX) throw std::logic_error("empty staged roll");
            submit(r,a,a+n);
        }
        return steps;
    }
};
} // namespace race::staged
