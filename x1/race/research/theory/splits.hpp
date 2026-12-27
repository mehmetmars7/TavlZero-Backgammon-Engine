// Fifteen checkers split between seven and eight, or a reduced problem
// of the same geometry. Men outside stay live until every man is home.
#pragma once
#include "layouts.hpp"
#include <set>

namespace race_theory {
struct Split {
    int eights;
    Roll dice;
    Layout root;
    std::vector<Layout> leaves;
};
struct Splits {
    int men;
    std::vector<Split> menus;
    std::set<Layout> distinct;
    std::uint64_t forced=0,forced_weight=0,weight=0,volume=0,width=0;
    explicit Splits(int n) : men(n) {
        if (n<3 || n>15) throw std::invalid_argument("expected 3 to 15 men");
        Moves gen;
        for (int i=0;i<=n;++i) {
            Layout x=(n-i)*point(7)+i*point(8);
            for (auto dice:rolls) {
                const auto &m=gen(x,dice);
                if (m.empty() || !m.front()) throw std::logic_error("invalid split menu");
                if (m.size()==1) {
                    ++forced;
                    forced_weight+=dice.weight;
                    continue;
                }
                if (m.size()>=63) throw std::logic_error("split selector overflow");
                menus.push_back({i,dice,x,m});
                distinct.insert(m.begin(),m.end());
                weight+=dice.weight;
                volume+=m.size();
                width=std::max(width,std::uint64_t(m.size()));
            }
        }
    }
};
} // namespace race_theory
