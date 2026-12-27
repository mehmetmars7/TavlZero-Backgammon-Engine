#pragma once
#include "profiles.hpp"
#include "race/hidden.hpp"

namespace race::internal {
class ClockArchive {
    File file;
    size_t count=0,types=0;
    bool affine=false;
    const hidden::Code *group=nullptr,*data=nullptr;
    // A 16-bit class ID precedes these 32-bit values. The data start
    // need not be 4-byte aligned if the profile count is odd.
    int32_t term(size_t i) const {
        int32_t v;
        std::memcpy(&v,data+2*i,sizeof(v));
        return v;
    }
    profile::Score bound(size_t i,size_t j,profile::View x,profile::View y,
                         bool first,int n) const {
        using namespace profile;
        if (n<1 || n>hidden::P || !x.live() || !y.live() || x.n!=hidden::P || y.n!=hidden::P)
            throw std::logic_error("affine clock input");
        Score best=profile::guarantee(x,y,!first,n);
        for (int k=1;k<=n;k++) {
            const size_t index=4*(j*types+group[i*hidden::P+k-1])+2*first;
            for (int a=0;a<2;a++) {
                Score v=Score(term(index+a))*(Score(1)<<66);
                Num prev=0;
                for (int t=0;t<=y.h;t++) {
                    // Use increments of the quantized anchor. This
                    // is an increasing curve in either orientation.
                    Num up=y.get(a,t);
                    Num here=(up+(a?0:(Num(1)<<18)-1))>>18;
                    v+=Score(here-prev)*x.get(k,t-!first)*(Num(1)<<18);
                    prev=here;
                }
                best=std::max(best,v);
            }
        }
        if (best>one) throw std::logic_error("invalid affine clock bound");
        return best;
    }
public:
    std::string digest;
    ClockArchive(const std::string& path,const std::string& hash,const ProfileData& p)
        :file(path),digest(file.hash()) {
        if (digest!=hash) throw std::invalid_argument("clock digest mismatch");
        size_t start=0;
        std::istringstream in(file.line(start));
        std::string tag,binding,extra;
        int mean,var,t,method;
        if (!(in>>tag>>count>>types>>mean>>var>>t>>method>>binding) || (in>>extra) ||
            (tag!="RHC1" && tag!="RHA1") || start%64 || count!=p.count || binding!=p.digest ||
            std::memcmp(p.file.raw,"RCP2",4) || p.n!=hidden::P || types<2 ||
            types>65535 || mean<1 || mean>1024 || var<0 || var>1024 ||
            t<1 || t>48 || method<0 || method>1)
            throw std::invalid_argument("clock and profile archives do not match");
        affine=(tag=="RHA1");
        file.check_length(start,(hidden::P+types*(affine?8:2))*sizeof(hidden::Code),count);
        group=reinterpret_cast<const hidden::Code*>(file.raw+start);
        data=group+count*hidden::P;
        for (size_t i=0;i<count*hidden::P;i++)
            if (group[i]>=types || (!group[i])!=(i<hidden::P))
                throw std::invalid_argument("clock group index");
        if (affine) {
            for (size_t j=0;j<count*types*4;j++) {
                auto v=term(j);
                if (v>1<<30 || v<-(1<<30) || (!(j&1) && v<0) ||
                    (v && (j<types*4 || (j/4)%types==0)))
                    throw std::invalid_argument("affine clock term");
            }
            return;
        }
        for (size_t j=0;j<count*types*2;j++)
            if (data[j]>39936 || (data[j] && (j<types*2 || (j/2)%types==0)))
                throw std::invalid_argument("clock correction range");
    }
    profile::Score guarantee(size_t i,size_t j,profile::View x,profile::View y,
                             bool first,int policies=hidden::P) const {
        if (!i || !j || i>=count || j>=count) throw std::out_of_range("clock ranks");
        if (affine) return bound(i,j,x,y,first,policies);
        return hidden::corrected(x,y,first,policies,group+i*hidden::P,data+j*types*2);
    }
    profile::Band evaluate(size_t i,size_t j,profile::View x,profile::View y,
                           bool first,int policies=hidden::P) const {
        auto a=guarantee(i,j,x,y,first,policies);
        auto b=guarantee(j,i,y,x,!first,policies);
        if (a+b>profile::one) throw std::logic_error("contradictory clocks");
        return {a,profile::one-b};
    }
};
} // namespace race::internal
