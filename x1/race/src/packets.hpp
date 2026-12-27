#pragma once
#include "profiles.hpp"
#if defined(__AVX512BW__) && !defined(RACE_SCALAR)
#include <immintrin.h>
#endif

namespace race::internal {
class PacketArchive {
    File file;
    size_t count=0,stride=0;
    const uint16_t *p=nullptr,*h=nullptr;
    int width=0,depth=0;
    bool progressive=false;
    static uint64_t dot(const uint16_t* a,const uint16_t* b,int n) {
        // Both coefficients have at most 15 bits. Sign-free paired
        // multiply-adds are exact and the final sum fits in 38 bits.
        uint64_t total=0;
        int i=0;
#if defined(__AVX512BW__) && !defined(RACE_SCALAR)
        __m512i acc=_mm512_setzero_si512();
        for (;i+32<=n;i+=32) {
            __m512i terms=_mm512_madd_epi16(_mm512_loadu_si512(a+i),_mm512_loadu_si512(b+i));
            acc=_mm512_add_epi64(acc,_mm512_and_si512(terms,_mm512_set1_epi64(0xffffffff)));
            acc=_mm512_add_epi64(acc,_mm512_srli_epi64(terms,32));
        }
        total=uint64_t(_mm512_reduce_add_epi64(acc));
#endif
        for (;i<n;++i) total+=uint32_t(a[i])*uint32_t(b[i]);
        return total;
    }
public:
    std::string digest;
    PacketArchive(const std::string& path,const std::string& hash,const ProfileData& source)
        :file(path),digest(file.hash()) {
        if (digest!=hash) throw std::invalid_argument("packet digest mismatch");
        size_t start=0;
        std::istringstream in(file.line(start));
        std::string tag,binding,extra;
        int t,k;
        if (!(in>>tag>>count>>depth>>t>>k>>binding) || (in>>extra) ||
            (tag!="RPK2" && tag!="RPG1") || start%64 || count!=source.count || binding!=source.digest ||
            std::memcmp(source.file.raw,"RCP2",4) || source.n!=7 || t<2 || t>32 ||
            (tag=="RPK2" ? depth<0 || depth>20 || k!=8 :
                           depth<1 || depth>12 || k<0 || k>4 || (1+depth*(k+1))*(t+1)>1280))
            throw std::invalid_argument("packet and profile archives do not match");
        progressive=tag=="RPG1";
        const int arrays=progressive?3:2;
        width=progressive?t*(k+1):t*k;
        stride=(1+width)*(depth+!progressive);
        file.check_length(start,arrays*stride*sizeof(uint16_t),count);
        p=reinterpret_cast<const uint16_t*>(file.raw+start);
        h=p+stride*count*(arrays-1);
        // Bound shifts and reject a possible SIMD sign bit even on
        // malformed inputs. Validation of the witness itself is offline.
        for (size_t i=0;i<arrays*stride*count;i+=width+1) {
            if (p[i]>38) throw std::invalid_argument("invalid packet scale");
            uint16_t high=0;
            for (int j=1;j<=width;++j) high|=p[i+j];
            if (high>32767) throw std::invalid_argument("invalid packet mantissa");
        }
    }
    int observations() const {return depth;}
    bool can_shift() const {return !progressive;}
    // k is own turns elapsed + 1 if the opponent moved first.
    // For packet j, d=k+j opposing decisions can precede disclosure.
    // Give the opponent the deadline early when d exceeds J+1.
    profile::Score shifted(size_t x,size_t y,int k) const {
        if (k<0 || progressive || x>=count || y>=count)
            throw std::invalid_argument("shifted packet arguments");
        if (k<2) return bonus(x,y,!k);
        const auto a=p+stride*x;
        const auto b=h+stride*y;
        profile::Score sum=0;
        for (int j=0;j<=depth;++j) {
            const int layer=std::min(k+j-1,depth);
            const int skip=8*(k+j-1-layer);
            if (skip>=width) break;
            const auto f=a+j*(width+1);
            const auto g=b+layer*(width+1);
            if (*f) sum+=profile::Score(dot(f+1,g+1+skip,width-skip))<<(*f+*g);
        }
        return sum;
    }
    profile::Score bonus(size_t x,size_t y,bool first) const {
        if (x>=count || y>=count) throw std::out_of_range("packet rank");
        auto a=p+stride*x+first*(progressive ? stride*count : size_t(width+1));
        auto b=h+stride*y;
        profile::Score sum=0;
        for (int j=progressive?1:first;j<=depth;++j) {
            // A nonzero P layer necessarily has exponent >=8 because
            // each positive mass is at least 2^22 in Q48 units.
            if (*a) sum+=profile::Score(dot(a+1,b+1,width))<<(*a+*b);
            a+=width+1;
            b+=width+1;
        }
        return sum;
    }
};
} // namespace race::internal
