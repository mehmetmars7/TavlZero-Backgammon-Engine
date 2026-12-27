#pragma once
// Geometry of RDE1. The common denominator of each pip rectangle is
// computed from legal resource consumption, not observed data.
#include "domain.hpp"
#include <gmpxx.h>

namespace race::exact_layout {

inline mpz_class product(int twos, int threes) {
    if (twos<0 || threes<0) throw std::logic_error("invalid exponents");
    mpz_class x;
    mpz_ui_pow_ui(x.get_mpz_t(),3,threes);
    x<<=twos;
    return x;
}
struct Block {
    int p=0,q=0,a=0,b=0; // denominator 2^a * 3^b
    int child_a=0,child_b=0;
    int width=1;
    size_t at=0, length=0;
    mpz_class den() const { return product(a,b); }
    int right_shift() const { return 2+child_a-a; }
};

class Plan {
    int d;
    std::vector<Block> matrix;
public:
    std::vector<int> sequence;
    size_t length;
    int digits=0;
    const Block& get(int p, int q) const { return matrix.at(p*d+q); }
    const Block& block(int i) const { return matrix.at(i); }
    Plan(const Index& idx, int men, size_t start)
        :d(idx.maxp+1),matrix(d*d),length(start) {
        for (int t=2; t<2*d; ++t)
            for (int p=std::max(1,t-d+1); p<=std::min(t-1,d-1); ++p) {
                const int q=t-p;
                auto& v=matrix[p*d+q];
                sequence.push_back(p*d+q);
                v.p=p; v.q=q;
                // Positive successor pips only. V(y,empty)=0 is a
                // zero summand, with no denominator requirement.
                const int mixed=p<=men+1 ? 2 : 3;
                for (int s=std::max(1,p-24); s<=p-mixed; ++s) {
                    const auto& u=get(q,s);
                    // If fewer than four pips went away, a double
                    // couldn't have left the board alive. The factor
                    // 2 in the mixed-roll weight then cancels one 2.
                    v.a=std::max(v.a,u.a+(s<=p-4 ? 2 : 1));
                    v.b=std::max(v.b,u.b+2);
                    v.child_a=std::max(v.child_a,u.a);
                    v.child_b=std::max(v.child_b,u.b);
                }
                if (v.a>250 || v.b>250 || v.right_shift()<0 || v.right_shift()>2)
                    throw std::invalid_argument("family exceeds global exact grid");
                const auto den=v.den();
                v.width=(mpz_sizeinbase(den.get_mpz_t(),2)+7)/8;
                const auto common=product(v.child_a,v.child_b);
                digits=std::max(digits,int((mpz_sizeinbase(common.get_mpz_t(),2)+57)/58));
                v.at=length;
                v.length=size_t(idx.width(p))*idx.width(q)*v.width;
                if (length>SIZE_MAX-v.length) throw std::overflow_error("exact table too large");
                length+=v.length;
            }
    }
};
} // namespace race::exact_layout
