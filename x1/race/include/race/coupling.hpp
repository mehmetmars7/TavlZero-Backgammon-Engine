#pragma once
// Signed comparisons by transport of the dice. All arithmetic is integral.
// 'mass' is the number of ordered outcomes, not the number of roll classes.
// The optional branch cap weakens only lower bounds.
#include "profile.hpp"

namespace race::coupling {
using profile::Score;
using Mask=uint32_t;
constexpr Mask all=(1u<<21)-1;
constexpr Mask bit(int i) { return 1u<<i; }
inline int first(Mask m) { return __builtin_ctz(m); } // m != 0
using Vector=std::array<Score,21>;
using Matrix=std::array<Vector,21>;  // [right][left]
enum class Mode { scalar, identity, greedy, assignment, joint };

struct Counters {
    uint64_t nodes=0, identities=0, assignments=0, branches=0;
    uint64_t coupled=0, improved=0, truncated=0;
};

// Nonnegative gains over a common baseline. An incomplete matching of
// indistinguishable ordered outcomes can always be padded by zero gains.
// Work on one connected component of the positive support at a time.
inline int expand(Mask mask,int* out) {
    int n=0;
    while (mask) {
        const int k=first(mask);
        mask&=mask-1;
        for (int j=0;j<rolls[k].weight();++j) out[++n]=k;
    }
    return n;
}

// Maximum-weight rectangular assignment. Only the feasible primal value
// is used as evidence. Dropping isolated vertices never spoils a bound.
inline Score assignment(const Matrix& gain,Mask right,Mask left) {
    if (!right || !left) return 0;
    int x[37],y[37];
    int n=expand(right,x),m=expand(left,y);
    const bool transpose=n>m;
    if (transpose) std::swap(n,m);
    auto weight=[&](int i,int j) {
        return transpose ? gain[x[j]][y[i]] : gain[x[i]][y[j]];
    };
    constexpr Score big=Score(1)<<120;
    Score u[37]{},v[37]{},slack[37];
    int row[37]{},from[37]{};
    for (int k=1;k<=n;++k) {
        row[0]=k;
        std::fill_n(slack,m+1,big);
        uint64_t locked=0;
        int j=0;
        do {
            locked|=uint64_t(1)<<j;
            const int i=row[j];
            int next=0;
            for (int h=1;h<=m;++h) if (!(locked>>h&1)) {
                Score z=-weight(i,h)-u[i]-v[h];
                if (z<slack[h]) { slack[h]=z; from[h]=j; }
                if (slack[h]<slack[next] ||
                    (slack[h]==slack[next] && !row[h] && row[next])) next=h;
            }
            if (!next) throw std::logic_error("assignment stalled");
            const Score delta=slack[next];
            for (int h=0;h<=m;++h) {
                if (locked>>h&1) { u[row[h]]+=delta; v[h]-=delta; }
                else slack[h]-=delta;
            }
            j=next;
        } while (row[j]);
        do {
            const int h=from[j];
            row[j]=row[h];
            j=h;
        } while (j);
    }
    Score best=0;
    uint64_t used=0;
    for (int j=1;j<=m;++j) if (row[j]) {
        if (row[j]<1 || row[j]>n || (used>>row[j]&1))
            throw std::logic_error("invalid transport assignment");
        used|=uint64_t(1)<<row[j];
        best+=weight(row[j],j);
    }
    if (__builtin_popcountll(used)!=n) throw std::logic_error("incomplete assignment");
    return best;
}

// For each right column, take its most profitable remaining row first.
// The diagonal is another feasible plan. The larger total is a lower
// certificate independent of the quality of this heuristic.
inline Score greedy(const Matrix& g,Mask right,Mask left) {
    int capacity[21];
    for (int r=0;r<21;++r) capacity[r]=rolls[r].weight();
    Score z=0;
    for (Mask col=right;col;col&=col-1) {
        int s=first(col);
        for (int k=0;k<rolls[s].weight();++k) {
            int pick=-1;
            for (Mask row=left;row;row&=row-1) {
                int r=first(row);
                if (capacity[r] && (pick<0 || g[s][r]>g[s][pick])) pick=r;
            }
            if (pick<0 || !g[s][pick]) break;
            --capacity[pick];
            z+=g[s][pick];
        }
    }
    return z;
}

// Each right-hand witness gives a vector of improvements to L_r-U_s.
// A common label i permits a stronger signed constraint d on its incident
// rows. Across other rows the change of right upper bound still applies.
struct Label {
    Score base;      // U_s - h_i >= 0
    Score linked;    // U_s + d
    Mask support;    // rows where the link improves on the base
    Score at(int r,const Vector& lower) const {
        return (support&bit(r)) ? linked-lower[r] : base;
    }
    // Every vector is compared pointwise. If the smaller baseline is
    // already better off its support, only test its potentially costly rows.
    bool dominates(const Label& other,const Vector& lower) const {
        if (base>other.base) return false;
        if (linked<=other.linked && !(support & ~other.support)) return true;
        for (Mask m=support;m;m&=m-1) {
            int r=first(m);
            if (linked-lower[r]>other.at(r,lower)) return false;
        }
        return true;
    }
};
struct Column {
    std::vector<Label> labels;
    Mask active=0;
    void clear() { labels.clear(); active=0; }
    void add(Label l,const Vector& lower) {
        // Most roll classes retain one label. Skip quadratic pruning on
        // unusually large incomparable sets. It is only an optimization.
        if (labels.size()<32) {
            for (const auto& m:labels) if (m.dominates(l,lower)) return;
            size_t n=0;
            for (const auto& m:labels) if (!l.dominates(m,lower)) labels[n++]=m;
            labels.resize(n);
        }
        labels.push_back(l);
    }
};

class Box {
    Vector lower{},upper{};
    std::array<Column,21> columns;
    Matrix cost{};
    Score baseline=0;
    Mask nonzero=0;
    int open=-1;
    int filled=0;

    // Minimum with independently variable witnesses in each cell. At
    // least one label has base zero since some upper endpoint equals U_s.
    void finish_column(int s) {
        auto& c=columns[s];
        const Label* top=nullptr;
        for (auto& l:c.labels) {
            c.active|=l.support;
            if (!l.base) top=&l;
        }
        if (!top) throw std::logic_error("missing top witness");
        if (c.active) nonzero|=bit(s);
        auto& a=cost[s];
        a.fill(0);
        for (Mask m=top->support;m;m&=m-1) {
            int r=first(m);
            a[r]=top->at(r,lower);
            for (const auto& l:c.labels) a[r]=std::min(a[r],l.at(r,lower));
        }
    }

    // Take a product of whole columns, relaxing only those over the cap.
    // A single witness is shared by the two ordered copies of a mixed roll.
    template<class Check>
    Score branch(Mask right,Mask left,Mask remaining,Counters& stats,Check& check) {
        if (!remaining) {
            if ((stats.assignments++ & 15)==0) check();
            return assignment(cost,right,left);
        }
        ++stats.branches;
        const int s=first(remaining);
        const auto prior=cost[s];
        Score low=Score(1)<<120;
        for (const auto& l:columns[s].labels) {
            for (int r=0;r<21;++r) cost[s][r]=l.at(r,lower);
            // A label can have a constant positive cost. Count it even
            // when that right slot is left unmatched within this component.
            for (int r=0;r<21;++r) cost[s][r]-=l.base;
            const Score v=rolls[s].weight()*l.base+
                          branch(right,left,remaining^bit(s),stats,check);
            low=std::min(low,v);
            if (!low) break;
        }
        cost[s]=prior;
        return low;
    }
public:
    // Begin a new comparison and specify the scalar row/column extrema.
    void reset(const Vector& left,const Vector& right) {
        lower=left; upper=right;
        open=-1; filled=0; baseline=0; nonzero=0;
        for (int i=0;i<21;++i) {
            columns[i].clear();
            baseline+=rolls[i].weight()*(left[i]-right[i]);
        }
    }
    // Add the possible maximizers of right roll s, strongest upper first
    // if convenient. Incidence contains all the left rows that have this
    // witness, or admit the specified link to the witness.
    void add(int s,Score high,Mask incidence,Score link=0) {
        if (s!=open) {
            if (open>=0) finish_column(open);
            if (s!=filled++ || s<0 || s>=21) throw std::logic_error("nonconsecutive column");
            open=s;
        }
        if (high>upper[s] || incidence>all) throw std::logic_error("invalid column");
        Mask active=0;
        for (Mask m=incidence;m;m&=m-1) {
            int r=first(m);
            if (high+link>lower[r]) active|=bit(r);
        }
        columns[s].add({upper[s]-high,upper[s]+link,active},lower);
    }
    // Return the signed sum over the 36 outcomes, before division.
    template<class Check>
    Score solve(Mode mode,unsigned cap,Counters& stats,Check check) {
        if (filled!=21 || open!=20 || !cap) throw std::logic_error("incomplete box");
        finish_column(open);
        open=-1;
        ++stats.nodes;
        if (mode==Mode::scalar || !nonzero) return baseline;
        Score same=0;
        for (int s=0;s<21;++s) same+=rolls[s].weight()*cost[s][s];
        stats.identities+=same>0;
        if (mode==Mode::identity) return baseline+same;
        Mask todo=nonzero;
        Score value=0;
        while (todo) {
            Mask right=bit(first(todo)),left=columns[first(todo)].active;
            todo^=right;
            // Only incident roll slots can generate a positive bonus.
            for (Mask prev=0;prev!=right;) {
                prev=right;
                for (Mask m=todo;m;m&=m-1) {
                    int s=first(m);
                    if (columns[s].active&left) {
                        left|=columns[s].active;
                        right|=bit(s);
                        todo^=bit(s);
                    }
                }
            }
            Mask branch_on=0;
            unsigned n=1;
            if (mode==Mode::joint) for (Mask m=right;m;m&=m-1) {
                int s=first(m);
                unsigned choices=unsigned(columns[s].labels.size());
                if (choices<=1) continue;
                if (choices>cap/n) { ++stats.truncated; continue; }
                n*=choices;
                branch_on|=bit(s);
            }
            if (mode==Mode::greedy) value+=greedy(cost,right,left);
            else value+=branch(right,left,branch_on,stats,check);
        }
        if (mode!=Mode::greedy && value<same)
            throw std::logic_error("assignment lost identity bound");
        stats.coupled+=value>same;
        stats.improved+=std::max(value,same)>0;
        return baseline+std::max(value,same);
    }
};
} // namespace race::coupling
