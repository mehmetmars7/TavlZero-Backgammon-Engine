#pragma once
#include "sparse_clock.hpp"

namespace race::internal::later_clock {
struct Counts {
    uint32_t ways[20][17][16]{};
    Counts() {
        for (int h=0;h<=19;++h) for (int b=0;b<=16;++b) for (int n=0;n<=15;++n) {
            int k=(h+5)/6;
            ways[h][b][n]=h?ways[h-1][b][n]+(n && k<=b?ways[h][b-k][n-1]:0):1;
        }
    }
    uint32_t rank(Board y) const {
        int b=16,n=15;
        uint32_t index=0;
        while (y) {
            int h=top(y);
            if (h>19 || !n || b<1) throw std::logic_error("four-turn capacity");
            index+=ways[h-1][b][n]-(b>=4?ways[h-1][b-4][n]:0);
            b-=(h+5)/6;
            --n;
            y-=unit(h);
        }
        if (b>=4 || b<0) throw std::logic_error("four-turn query");
        return index;
    }
};

class Archive {
    struct Fixed {uint32_t mask;int d;};
    static constexpr int population=5872515,bytes=(population+3)/4;
    std::vector<uint8_t> bits;
    std::vector<uint32_t> rare;
    std::map<Board,std::array<uint16_t,6>> fourth;
    std::map<Board,Fixed> fixed;
    critical::Program program;
    Sparse sparse;
    int signature(Board y) const {
        static const Counts counts;
        uint32_t n=counts.rank(y);
        if (n>=population) throw std::logic_error("four-turn rank");
        int simple=(bits[n/4]>>(2*(n%4)))&3;
        if (simple) return simple;
        auto p=std::lower_bound(rare.begin(),rare.end(),n<<3);
        return p!=rare.end() && (*p>>3)==n?int(*p&7):0;
    }
public:
    void load(const uint8_t* input,size_t length) {
        using critical::demand;
        constexpr size_t head=137*22+bytes+87*4+6730*15;
        demand(length>head);
        auto take=[&](int n){
            Board v=0;
            for (int i=0;i<n;++i) v|=Board(*input++)<<(8*i);
            return v;
        };
        auto code=[&](){
            Board k=take(10),x=k>>6;
            int i=(k>>3)&7,j=k&7;
            demand(x && top(x)<=17 && men(x)<=15 && i>=1 && i<=j && j<=6);
            return k;
        };
        for (int j=0;j<137;++j) {
            Board k=code();
            demand(fourth.empty() || fourth.rbegin()->first<k);
            auto& masks=fourth[k];
            for (auto& mask:masks) mask=uint16_t(take(2));
            demand(masks.front());
        }
        bits.assign(input,input+bytes);
        input+=bytes;
        demand(!(bits.back()>>6));
        for (int j=0;j<87;++j) {
            auto k=uint32_t(take(4)),pos=k>>3;
            demand(pos<population && (k&7)>=4 && (k&7)<=5 &&
                   !(bits[pos/4]>>(2*(pos%4))&3) &&
                   (rare.empty() || (rare.back()>>3)<pos));
            rare.push_back(k);
        }
        for (int j=0;j<6730;++j) {
            Board k=code();
            int d=int(take(1));
            auto mask=uint32_t(take(4));
            demand(mask && d>=5 && d<=12 && (fixed.empty() || fixed.rbegin()->first<k));
            fixed[k]={mask,d};
        }
        std::istringstream circuit(std::string(reinterpret_cast<const char*>(input),length-head));
        program.read(circuit);
        for (const auto& r:program.roots) demand(!fixed.count(r.first));
    }
    void extend(const uint8_t* input,size_t length) {sparse.load(input,length,program);}
    template<class Leave>
    std::vector<size_t> winners(Board x,Roll r,Board y,size_t n,Leave leave,size_t limit,
                                std::function<void()> budget) const {
        int d=duration(y).earliest();
        if (fourth.empty() || n>32 || top(x)>17 || d<4 || d>12) return {};
        auto k=critical::key(x,r);
        uint32_t mask=0;
        if (d==4) {
            auto it=fourth.find(k);
            if (it==fourth.end() || top(y)>19) return {};
            mask=it->second[signature(y)];
        } else if (auto it=fixed.find(k);it!=fixed.end()) {
            if (it->second.d!=d) return {};
            mask=it->second.mask;
        } else {
            auto root=program.lookup(x,r);
            if (!root || root->d!=d) return {};
            mask=sparse.lookup(k,y,d);
            if (!mask) {
                try {
                    mask=critical::Evaluator(program,*root,limit,std::move(budget)).compute(y).winners;
                } catch (critical::Capped&) {return {};}
            }
        }
        if (!mask || (n<32 && mask>>n)) throw std::logic_error("invalid later winner mask");
        std::vector<size_t> order(n),out;
        for (size_t i=0;i<n;++i) order[i]=i;
        std::sort(order.begin(),order.end(),[&](size_t a,size_t b){return leave(a)<leave(b);});
        for (size_t i=0;i<n;++i) if (mask>>i&1) out.push_back(order[i]);
        return out;
    }
};
} // namespace race::internal::later_clock
