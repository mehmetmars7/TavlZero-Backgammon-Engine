#pragma once
// One-sided RAB1 projection over the entire legal range. Outside distances
// are observed only through count and total excess above the home board.
#include "profile.hpp"

namespace race::abstract {
struct Shape {
    Board home=0;
    int n=0,k=0,D=0;
    Shape()=default;
    Shape(Board h,int n,int k,int D):home(h),n(n),k(k),D(D) {}
    explicit Shape(Board x) {
        for (int s=top(x);s>6;s=top(x)) {
            int q=count(x,s);
            k+=q;
            D+=q*(s-6);
            x&=unit(s)-1;
        }
        home=x;
        n=men(home)+k;
    }
    int sum() const { return pips(home)+6*k+D; }
    int early() const {return (n+std::max(k,(D+5)/6)+3)/4;}
    int late() const {return (2*sum()+n+4)/6;}
};

struct Ranking {
    uint64_t start[16][16]{},rows=0;
    Family family;
    bool residue;
    explicit Ranking(int m,bool initial,bool folded=false):family{m,23,15,initial},residue(folded) {
        family.validate();
        for (int n=0;n<=m;++n) for (int k=0;k<=n;++k) {
            start[n][k]=rows;
            // For RAB2 the outer index k is the number of six residues.
            if (residue)
                rows+=Family::choose(n-k+4,4)*span(n,k);
            else if (!k || !initial || n==m)
                rows+=Family::choose(n-k+5,5)*(16*k+1);
        }
    }
    int span(int n,int six) const {
        return family.initial && n<family.n ? 1 : 3*n-six+1;
    }
    uint64_t residue_rank(Board home,int n,int q) const {
        const int k=count(home,6);
        home-=k*unit(6);
        uint64_t rank=0;
        for (int j=n-k;j>0;--j) {
            const int d=top(home);
            rank+=profile::Ranking::binom[d+j-2][j];
            home-=unit(d);
        }
        return start[n][k]+rank*span(n,k)+q;
    }
    // Public access after checking family.has(x).
    uint64_t operator()(const Shape& s) const {
        uint64_t rank=0;
        Board x=s.home;
        for (int j=s.n-s.k;j>0;--j) {
            int d=top(x);
            rank+=profile::Ranking::binom[d+j-2][j];
            x-=unit(d);
        }
        return start[s.n][s.k]+rank*(16*s.k+1)+s.D-s.k;
    }
    uint64_t operator()(Board x) const {
        if (!residue) return operator()(Shape(x));
        int q=0;
        for (int d=top(x);d>6;d=top(x)) {
            int t=(d-1)/6, c=count(x,d);
            q+=c*t;
            x=(x&(unit(d)-1))+c*unit(d-6*t);
        }
        return residue_rank(x,men(x),q);
    }
};
} // namespace race::abstract
