#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using Key=__uint128_t; // four bits per point
struct Hash {
    size_t operator()(Key k)const{
        uint64_t v=uint64_t(k)+uint64_t(k>>64)*0x9e3779b97f4a7c15ULL;
        v^=v>>30; v*=0xbf58476d1ce4e5b9ULL;
        v^=v>>27; v*=0x94d049bb133111ebULL;
        return v^(v>>31);
    }
};
inline Key mark(int d){return Key(1)<<(4*(d-1));}
inline int high(Key k){
    if(uint64_t(k>>64))return 32-__builtin_clzll(uint64_t(k>>64))/4;
    return k?16-__builtin_clzll(uint64_t(k))/4:0;
}
inline int pips(Key k){
    int n=0; for(int i=1;k;i++,k>>=4)n+=int(k&15)*i;return n;
}
inline Key parse(std::string s){
    std::istringstream is(s); std::string t; Key k=0; int n=0;
    if(s.empty()||s.back()==',')throw std::invalid_argument("Empty board or point");
    while(std::getline(is,t,',')){
        if(t.empty()||t.find_first_not_of("0123456789")!=std::string::npos)throw std::invalid_argument("Bad point");
        int d=std::stoi(t);
        if(d<1||d>23||++n>15)throw std::invalid_argument("Use up to 15 distances in 1..23");
        k+=mark(d);
    }
    return k;
}
inline std::string show(Key k){
    if(!k)return "off";
    std::string s;
    while(k){int h=high(k); if(!s.empty())s+=',';s+=std::to_string(h);k-=mark(h);}
    return s;
}
inline std::pair<int,int> dice(std::string s){
    if(s.size()!=3||s[1]!='-'||s[0]<'1'||s[0]>'6'||s[2]<'1'||s[2]>'6')
        throw std::invalid_argument("Use a roll like 3-2");
    return {s[0]-48,s[2]-48};
}
inline void walk(Key k,int d,int e,int n,std::vector<Key>& out){
    if(!k||!n){out.push_back(k);return;}
    int h=high(k);
    if(h<d){ walk(k-mark(h),e,e,n-1,out); return; }
    // While outside, use only sources strictly above the die.
    for(int i=d+(h>6);i<=h;i++)if(k&(15*mark(i)))
        walk(k-mark(i)+(i>d?mark(i-d):0),e,e,n-1,out);
}
inline std::vector<Key> moves(Key k,int a,int b){
    std::vector<Key> out;
    walk(k,a,b,a==b?4:2,out);
    if(a!=b)walk(k,b,a,2,out);
    std::sort(out.begin(),out.end());
    out.erase(std::unique(out.begin(),out.end()),out.end());
    return out;
}
