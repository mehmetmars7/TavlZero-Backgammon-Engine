// Exact responses for all positions in which either side can guarantee
// finishing within six turns. Also handles certain outcomes outside that set.
//
// A board uses four bits per point with point 1 in the low nibble.
// Callers validate the live layouts and separation before entering this API.
#pragma once

#include "short.hpp"
#include <limits>
#include <optional>
#include <memory>
#include <functional>

namespace race_theory {
class ShortSolver {
    using Wide = __uint128_t;
    static constexpr std::uint64_t unlimited = std::numeric_limits<std::uint64_t>::max();
    struct Slot {
        Layout x{}, y{};
        Wide value{};
        unsigned tag{};
    };
    std::vector<Slot> slots;
    std::vector<Slot> deeper;
    struct Clock {
        Layout key{};
        Timing time{};
    };
    std::vector<Clock> ages;
    Timing timing(Layout x) {
        auto &item = ages[Hash{}(x) % ages.size()];
        if (item.key != x) item = {x,race_theory::timing(x)};
        return item.time;
    }
    using Response = short_race::Response;
    struct Memo {
        Layout key{};
        std::shared_ptr<const Response> value;
    };
    std::vector<Memo> memo;
    struct Children {
        std::array<std::size_t, 22> index{};
        std::vector<Layout> leaves;
        std::size_t bytes() const {
            return sizeof(Children) + sizeof(Layout)*leaves.capacity();
        }
    };
    struct RowMemo {
        Layout key{};
        std::shared_ptr<const Children> value;
    };
    std::vector<RowMemo> branches;
    std::size_t dynamic = 0;
    struct Limit {};
    std::uint64_t limit = unlimited;
    void poll() const { if (check) check(); }
    const std::vector<Layout> &generate(Moves &moves,Layout x,Roll r) {
        return moves.generate(x,r,[this]{poll();});
    }

    static constexpr Wide unit(int n) {
        Wide s = 1;
        for (int i = 0; i < n; ++i) s *= 36;
        return s;
    }
    static mpz_class number(Wide value) {
        mpz_class out;
        mpz_import(out.get_mpz_t(), 1, 1, sizeof(value), 0, 0, &value);
        return out;
    }

    template<class Compute> Wide cached(Layout x, Layout y, unsigned tag, Compute compute,
                                       const bool *deep = nullptr) {
        poll();
        std::size_t k = Hash{}(x) + 0x9e3779b97f4a7c15ULL*(Hash{}(y) + tag);
        auto &slot = slots[k % slots.size()];
        if (slot.tag == tag && slot.x == x && slot.y == y) {
            ++hits;
            return slot.value;
        }
        std::size_t spare = 0;
        if (deep) {
            spare = k % deeper.size();
            for (std::size_t i = 0; i < std::min<std::size_t>(4,deeper.size()); ++i) {
                auto j = (spare+i)%deeper.size();
                auto &entry = deeper[j];
                if (!entry.tag) { spare = j; break; }
                if (entry.x == x && entry.y == y && entry.tag == tag) {
                    ++hits;
                    return entry.value;
                }
            }
        }
        if (expanded >= limit) throw Limit{};
        ++expanded;
        Wide v = compute();
        auto &dst = deep && *deep ? deeper[spare] : slot;
        dst = {x,y,v,tag};  // recheck full keys on every cache hit
        return v;
    }

    // A repeated d removes one unit of sum ceil(point/d) per legal use.
    // On a mixed roll only one man or two home men can finish immediately.
    static int first(Layout x, const Timing &u) {
        if (u.sixes > 4) return 0;
        int blocks[7]{};
        int high = highest(x), low = high;
        while (x) {
            low = highest(x);
            for (int d = 1; d <= 6; ++d) blocks[d] += (low+d-1)/d;
            x -= point(low);
        }
        int count = 0;
        for (int d = 1; d <= 6; ++d) count += blocks[d] <= 4;
        if (u.men <= 2) for (int a = 1; a < 6; ++a) for (int b = a+1; b <= 6; ++b)
            count += 2 * (u.men == 1 ? high <= a+b : (low <= a && high <= b));
        return count;
    }

    // Numerator of F_x(t) on 36^t. This API uses t <= 7.
    Wide deadline(Layout x, int t) {
        if (!x) return unit(t);
        if (!t) return 0;
        return cached(x, 0, unsigned(t), [&]() -> Wide {
            Timing u = timing(x);
            if (u.earliest() > t) return 0;
            if (u.guaranteed() <= t) return unit(t);
            if (t == 1) return first(x, u);
            Moves moves;
            Wide total = 0, one = unit(t-1);
            for (Roll r : rolls) {
                Wide best = 0;
                for (auto z : generate(moves,x,r)) {
                    best = std::max(best, deadline(z,t-1));
                    if (best == one) break;
                }
                total += r.weight * best;
            }
            return total;
        });
    }
    short_race::Pair descriptor(Layout x) {
        return {36*int(deadline(x,1)), int(deadline(x,2))};
    }
    short_race::Signature signature(Layout x) {
        short_race::Signature s;
        // For the clipped formula, even a slow child can be represented
        // by its first two deadlines. No guarantee about x is needed.
        s.exact = false;
        Moves moves;
        for (auto r : rolls) {
            const auto &m = generate(moves,x,r);
            if (!m.front()) { s.immediate += r.weight; continue; }
            short_race::Menu pairs;
            for (Layout z : m) pairs.push_back(descriptor(z));
            s.menus[short_race::frontier(std::move(pairs))] += r.weight;
        }
        return s;
    }

    std::shared_ptr<const Response> response(Layout x) {
        auto k = Hash{}(x) % memo.size();
        for (std::size_t i = 0; i < std::min<std::size_t>(8,memo.size()); ++i) {
            auto j = (k+i) % memo.size();
            if (!memo[j].value) { k = j; break; }
            if (memo[j].key == x) {
                ++hits;
                return memo[j].value;
            }
        }
        auto &m = memo[k];
        auto value = std::make_shared<const Response>(signature(x));
        if (m.value) dynamic -= sizeof(Response) + m.value->dynamic_bytes();
        dynamic += sizeof(Response) + value->dynamic_bytes();
        m = {x,value};
        return value;
    }
    std::shared_ptr<const Children> children(Layout x) {
        auto &m = branches[Hash{}(x) % branches.size()];
        if (m.key == x && m.value) {
            ++hits;
            return m.value;
        }
        auto v = std::make_shared<Children>();
        Moves moves;
        int limit_g = cap(x,timing(x).guaranteed());
        int i = 0;
        for (auto r : rolls) {
            const auto &legal = generate(moves,x,r);
            if (!legal.front()) v->leaves.push_back(0);
            else for (auto z : legal) {
                // Every retained short mover has an optimum reducing the
                // proved cutoff by at least one. Keep all other movers' plays.
                if (limit_g == 100 || timing(z).guaranteed() < limit_g)
                    v->leaves.push_back(z);
            }
            if (v->index[i] == v->leaves.size()) throw std::logic_error("lost all plays");
            v->index[++i] = v->leaves.size();
        }
        if (v->bytes() <= 16384) {
            if (m.value) dynamic -= m.value->bytes();
            dynamic += v->bytes();
            m = {x,v};
        }
        return v;
    }

    // The exception requires seven turns. A post-roll query can involve 13
    // rolls before that side is forced to win, so 36^13 is a common scale
    // for every exact result and 36^14 suffices for all sums.
    Wide exact(Layout x, Layout y) {
        constexpr Wide one = unit(13);
        if (!x) return one;
        if (!y) return 0;
        bool deep = false;
        return cached(x, y, 8, [&]() -> Wide {
            auto a = timing(x), b = timing(y);
            auto outcome = certainty(a,b,true);
            if (outcome != Outcome::Uncertain) return outcome == Outcome::Win ? one : 0;
            int k = cap(x,a.guaranteed()), n = cap(y,b.guaranteed());
            if (k <= n && b.earliest() == k-1)
                return one - unit(15-2*k)*(unit(k-1)-deadline(x,k-1))*deadline(y,k-1);
            if (k > n && a.earliest() == n)
                return unit(14-2*n)*deadline(x,n)*(unit(n-1)-deadline(y,n-1));
            if (k <= 3) {
                auto [a1,a2] = descriptor(x);
                auto [b1,b2] = descriptor(y);
                return one - unit(9)*((a2-a1)*b1 + (1296-a2)*b2);
            }
            if (n <= 3) return unit(8)*response(x)->loss(descriptor(y));
            if (k <= 4) return unit(7)*response(x)->against(*response(y));
            deep = true;
            auto row = children(x);
            Wide total = 0;
            for (int i = 0; i < 21; ++i) {
                Wide least = one;
                for (auto j = row->index[i]; j < row->index[i+1] && least; ++j)
                    least = std::min(least, exact(y,row->leaves[j]));
                total += rolls[i].weight * least;
            }
            if (total % 36) throw std::logic_error("inexact short score");
            return one - total/36;
        }, &deep);
    }

    static int cap(Layout x, int g) {
        if (g > 6) return 100;
        // The unique failure at six. Its children all have exact cutoffs
        // of at most six, so seven always suffices for this layout.
        return x == point(10)+point(3)+5*point(1) ? 7 : g;
    }
    std::optional<mpq_class> solve(Layout x, Layout y, bool first_roll, std::uint64_t budget) {
        expanded = hits = 0;
        limit = budget;
        poll();
        if (!x || !y) {
            if (!x && !y) throw std::invalid_argument("two empty sides");
            return mpq_class(x ? 0 : 1);
        }
        Timing a = timing(x), b = timing(y);
        auto outcome = certainty(a,b,first_roll);
        if (outcome != Outcome::Uncertain) return mpq_class(outcome == Outcome::Win ? 1 : 0);
        int left = cap(x, a.guaranteed()), right = cap(y, b.guaranteed());
        if (std::min(left,right) > 7) return std::nullopt;
        if (!first_roll) std::swap(x,y);
        constexpr Wide den = unit(13);
        try {
            Wide v = exact(x,y);
            if (v > den) throw std::logic_error("invalid short value");
            mpq_class result(number(first_roll ? v : den-v), number(den));
            result.canonicalize();
            poll();
            return result;
        } catch (const Limit &) {
            return std::nullopt;
        }
    }

public:
    // A host may install a non-reentrant budget check that throws to
    // interrupt. Its exception propagates. Only complete nodes are cached.
    // Reset to {} before any captured caller state goes out of scope.
    std::function<void()> check;
    std::uint64_t expanded = 0, hits = 0;
    explicit ShortSolver(std::size_t entries = 1u << 16)
        : slots(std::max<std::size_t>(1, entries)),
          deeper(std::max<std::size_t>(1,entries / 2 + 1)),
          ages(std::clamp<std::size_t>(entries / 16, 1, 4096)),
          memo(std::clamp<std::size_t>(entries / 16, 1, 4096)),
          branches(std::clamp<std::size_t>(entries / 64, 1, 1024)) {}

    // Payload only. Allocator metadata and temporary storage are separate.
    std::size_t cache_bytes() const {
        return (slots.size()+deeper.size())*sizeof(Slot) + memo.size()*sizeof(Memo)
            + ages.size()*sizeof(Clock)
            + branches.size()*sizeof(RowMemo) + dynamic;
    }
    std::optional<mpq_class> pre(Layout x, Layout y, std::uint64_t budget = unlimited) {
        return solve(x, y, true, budget);
    }
    std::optional<mpq_class> post(Layout x, Layout y, std::uint64_t budget = unlimited) {
        return solve(x, y, false, budget);
    }
};
}  // namespace race_theory
