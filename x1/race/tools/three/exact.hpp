#pragma once
// Fixed unsigned integer. Choose enough bits for the largest weighted sum 36^(EXPONENT+1).
#ifndef EXPONENT
#define EXPONENT 125
#endif
static_assert(EXPONENT>=1 && EXPONENT<=125);
constexpr int WORDS=((EXPONENT+1)*517+6399)/6400;
#include <array>
#include <cstdint>
#include <ostream>
#include <stdexcept>
#include <string>
struct Exact {
    using Word=std::uint64_t;
    using Pair=__uint128_t;
    std::array<Word,WORDS> d;
    Exact()=default;
    Exact(Word v): d{v} {}
    friend bool operator<(const Exact& a,const Exact& b){
        for(int k=WORDS-1;k>=0;--k)if(a.d[k]!=b.d[k])return a.d[k]<b.d[k];
        return false;
    }
    friend bool operator>(const Exact& a,const Exact& b){return b<a;}
    Exact& operator+=(const Exact& b){
        Pair c=0;
        for(int i=0;i<WORDS;i++){
            c+=Pair(d[i])+b.d[i];
            d[i]=Word(c);
            c>>=64;
        }
        return *this;
    }
    friend Exact operator-(const Exact& a,const Exact& b){
        Exact r;
        Word carry=0;
        for(int i=0;i<WORDS;i++){
            Pair z=Pair(a.d[i])-b.d[i]-carry;
            r.d[i]=Word(z);
            carry=Word(z>>127);
        }
        return r;
    }
    friend Exact operator*(Word w,const Exact& a){
        Exact r;
        Pair c=0;
        for(int i=0;i<WORDS;i++){
            c+=Pair(w)*a.d[i];
            r.d[i]=Word(c);
            c>>=64;
        }
        return r;
    }
    Word divide(Word by){
        Pair rem=0;
        for(int i=WORDS-1;i>=0;--i){
            Pair n=(rem<<64)+d[i];
            d[i]=Word(n/by);
            rem=n%by;
        }
        return Word(rem);
    }
    explicit operator long double()const{
        long double a=0;
        for(int i=WORDS-1;i>=0;--i)a=a*0x1p64L+d[i];
        return a;
    }
    friend std::ostream& operator<<(std::ostream& os,Exact a){
        std::string s;
        do {s=char('0'+a.divide(10))+s;} while(Exact(0)<a);
        return os<<s;
    }
    static Exact scale(){
        Exact p=1;
        for(int k=0;k<EXPONENT;k++)p=36*p;
        return p;
    }
};
inline Exact average36(Exact n){
    if(n.divide(36))throw std::logic_error("Inexact division in exact mode");
    return n;
}
static_assert(sizeof(Exact)==8*WORDS);
