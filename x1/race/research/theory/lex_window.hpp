// Single-side lexicographic policy vectors and their independent race payoff.
// Width defaults to K for static tables. On-demand searches can use a prefix.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>

namespace race_theory {
template<int K> struct LexWindow {
    static_assert(K>0);
    using Word=std::uint64_t;
    using Wide=__uint128_t;
    using Vector=std::array<Word,K>;
    struct Witness {
        std::array<Vector,K> choices{};
        Vector ideal() const {
            Vector v;
            for (int i=0;i<K;++i) v[i]=choices[i][i];
            return v;
        }
        static bool better(const Vector &a,const Vector &b,int primary) {
            if (a[primary]!=b[primary]) return a[primary]>b[primary];
            return a>b;
        }
        void add(const Witness &v,Word k,int width=K) {
            for (int i=0;i<width;++i) for (int j=0;j<width;++j)
                choices[i][j]+=k*v.choices[i][j];
        }
        void improve(const Witness &v,int width=K) {
            for (int i=0;i<width;++i) if (better(v.choices[i],choices[i],i)) choices[i]=v.choices[i];
        }
        void check(Word d,int width=K) const {
            auto u=ideal();
            for (int i=0;i<width;++i) {
                const auto &v=choices[i];
                if (!std::is_sorted(v.begin(),v.begin()+width) || v[width-1]>d)
                    throw std::logic_error("bad deadline witness");
                for (int j=0;j<width;++j) if (v[j]>u[j])
                    throw std::logic_error("inconsistent lexicographic choices");
            }
        }
    };
    struct Data {
        Witness free,safe;
        static Data same(Vector v) {
            Data d;
            d.free.choices.fill(v);
            d.safe=d.free;
            return d;
        }
        const Witness &policy(bool restricted) const { return restricted?safe:free; }
    };
    struct Band { Wide lo,hi; };
    static Wide payoff(const Vector &x,const Vector &y,Word d,int width=K) {
        Wide result=Wide(x[width-1])*(d-y[width-1]);
        for (int i=0;i+1<width;++i) result+=Wide(x[i])*(y[i+1]-y[i]);
        return result;
    }
    static Band estimate(const Witness &x,const Witness &y,Word d) {
        auto u=x.ideal(),v=y.ideal();
        Band result{0,~Wide(0)};
        for (int i=0;i<K;++i) {
            result.lo=std::max(result.lo,payoff(x.choices[i],v,d));
            result.hi=std::min(result.hi,payoff(u,y.choices[i],d));
        }
        if (result.lo>result.hi) throw std::logic_error("band inversion");
        return result;
    }
};
} // namespace race_theory
