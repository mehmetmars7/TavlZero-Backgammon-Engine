// Tiny, opponent-independent rules for the entire separated domain.
#include "causal.hpp"
#include "../research/theory/finish.hpp"

namespace race::internal::causal {
namespace {
struct Law {
    uint64_t cdf[12];
    uint64_t low;
    uint16_t high;
};
#include "path_data.hpp"
static_assert(std::size(pathwise_indices)==646 && std::size(pathwise_roll_masks)==8777);
static_assert(std::size(simulation_indices)==985 && std::size(simulation_roll_masks)==16726);
static_assert(std::size(joint_indices)==1367 && std::size(laws)==1251);
constexpr auto combinations=[]() {
    std::array<std::array<uint64_t,16>,39> c{};
    for (int i=0;i<=38;i++) {
        c[i][0]=1;
        for (int j=1;j<=std::min(i,15);j++) c[i][j]=c[i-1][j]+c[i-1][j-1];
    }
    return c;
}();
uint64_t rank(Board x) {
    uint64_t k=0;
    for (int slot=15;x;--slot) {
        int d=top(x);
        k+=combinations[d+slot-1][slot];
        x-=unit(d);
    }
    return k;
}
template<size_t N>
int by_key(const uint64_t (&table)[N],uint64_t key,int bits) {
    auto it=std::lower_bound(table,table+N,key<<bits);
    if (it==table+N || (*it>>bits)!=key) return -1;
    return int(*it&((uint64_t(1)<<bits)-1));
}
Board cumulative(const Law& a,int t) {
    return t<=12 ? Board(a.cdf[t-1]) : (Board(a.high)<<64)+a.low;
}
Int big(Board x) {
    Int a;
    mpz_import(a.get_mpz_t(),1,1,sizeof(x),0,0,&x);
    return a;
}
int law(Board x,bool matched,bool competing=false) {
    if (outside(x)>1 || pips(x)>38) return -1;
    const auto key=rank(x);
    if (!matched) return by_key(pathwise_indices,key,11);
    if (competing) return by_key(simulation_indices,key,11);
    return by_key(joint_indices,key,11);
}
}
std::optional<Int> exact(Board x,Board y,bool matched) {
    if (!x || !y) return {};
    int i=law(x,matched);
    if (i<0) return {};
    int j=law(y,matched);
    if (j<0) return {};
    const auto& a=laws[i];
    const auto& b=laws[j];
    // Y finishes on turn t, X may finish on that same own-turn count.
    // Through 12, even the accumulated numerator fits in 125 bits.
    Board sum=0,prior=0;
    for (int t=1;t<=12;t++) {
        auto next=cumulative(b,t);
        sum=1296*sum+(next-36*prior)*cumulative(a,t);
        prior=next;
    }
    Board m=cumulative(b,13);
    Int num=1296*big(sum)+big(m-36*prior)*big(cumulative(a,13));
    static const Int s=[]() {
        Int q;
        mpz_ui_pow_ui(q.get_mpz_t(),36,13);
        return q;
    }();
    // X is surely off by 14, so the final Y mass needs no extra factor 36.
    num+=(s-big(m))*s;
    static const Int step=denominator()/(s*s);
    return Int(num*step);
}

bool policy(Result& b,bool matched) {
    if (b.actions.size()<2 || pips(b.x)>(matched?46:41)) return false;
    int flags=matched ? by_key(simulation_roll_masks,rank(b.x),21)
                      : by_key(pathwise_roll_masks,rank(b.x),21);
    const char* method=matched ? "simulation" : "pathwise";
    if (flags<0 || !(flags&(1<<b.dice.index()))) return false;
    size_t pick=b.actions.size();
    int best=2048;
    for (size_t i=0;i<b.actions.size();i++) {
        int j=law(b.actions[i].move.leave,matched,true);
        if (0<=j && j<best) {best=j;pick=i;}
    }
    if (pick==b.actions.size()) throw std::logic_error("missing pathwise winner");
    // At least one causal child covers every sibling. Each fastest
    // eligible child has the same finish time on every paired dice tape.
    race_theory::Timing y;
    for (Board u=b.y;u;) {
        int d=top(u);
        y.add(d);
        u-=unit(d);
    }
    const int lo=std::min(14,y.earliest()-1);
    const int hi=std::min(14,y.guaranteed());
    const int relevant=(1<<hi)-(1<<lo);
    static const auto unit_gap=[] {
        std::array<Int,14> out;
        out[0]=denominator()/36;
        for (int t=1;t<14;t++) out[t]=out[t-1]/1296;
        return out;
    }();
    for (size_t i=0;i<b.actions.size();i++) if (i!=pick) {
        Board z=b.actions[i].move.leave;
        const auto key=(rank(z)<<11)|best;
        int mask=law(z,matched,true)==best ? 0 :
            (matched ? by_key(simulation_differences,key,14) : by_key(pathwise_differences,key,14));
        if (mask<0) throw std::logic_error("missing pathwise comparison");
        if (int active=mask&relevant) {
            // Force Y to finish on turn t+1. Each 1-2 contributes two
            // ordered outcomes and at least t-lo such rolls are needed.
            int t=__builtin_ctz(unsigned(active));
            b.advantages.push_back({pick,i,unit_gap[t]<<(t-lo),method});
        } else {
            b.advantages.push_back({pick,i,0,method});
            b.advantages.push_back({i,pick,0,method});
        }
    }
    return true;
}
} // namespace race::internal::causal
