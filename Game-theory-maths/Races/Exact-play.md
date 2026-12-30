# From the dice to an exact best move

## What is being optimized?

Each win pays one and each loss zero. Both players observe the board and current roll. Future rolls are independent fair pairs. There are no gammons as additional payoffs, cube decisions, bar checkers or opening-roll rules. We seek the highest probability of winning against optimal subsequent play. Several moves can attain it.

Use positive distances to each player's **own** tray. A live layout $x$ contains one to fifteen distances in decreasing order, with borne-off men omitted. Let $P_x$ be their sum and $m_x$ their maximum. In common coordinates the nearest opposing occupied point beyond our men is $25-m_y$. Hence $m_x+m_y\le24$ separates the two sides. Distances only decrease, so every child remains separated. Legal moves depend only on the moving layout and roll. Optimal decisions can still depend on both layouts.

For a die $d$, move any checker at $p>d$ to $p-d$. If all men are home, one can also bear off from $d$, or from the highest occupied point if that point is below $d$. Recheck home eligibility after **each die**. A man outside can come home and another bear off on the same roll.

For unequal dice explore both orders. For doubles use four copies. Keep paths using the maximum number of dice and prefer the larger die if only one of two unequal dice is playable. This is exhaustive by induction on the remaining dice. On any live separated board a die is playable. A man outside can advance, or inside home one can advance, bear off exactly or overshoot. Early stopping is therefore possible only after clearing the board. Paths ending on the same layout have identical future options, so retain one legal path per distinct leave. Write $M_r(x)$ for that set of leaves.

## Bellman equations and proof

Use $V(x,y)$ for the win probability of $x$ **before its own roll**. Use $Q(z,y)$ for the chance of the mover who just left $z$, **with $y$ rolling next**. For one empty side set $V(\varnothing,y)=1$ and $V(x,\varnothing)=0$. Never query two empty sides.

$$
\begin{aligned}
Q(z,y)&=1-V(y,z),\\
A(x,y,r)&=\arg\max_{z\in M_r(x)} Q(z,y),\\
V(x,y)&=\frac{1}{36}\sum_{r} w_r \max_{z\in M_r(x)} Q(z,y).
\end{aligned}
$$

Six doubles have weight one and fifteen mixed rolls weight two. With known dice, evaluate only the middle line and its continuations. The maximum belongs **inside** the expectation since we see our dice before choosing. Simply interchanging the two live arguments of $V$ changes who starts. For example, $V((1),(1))=1$ in either ordering.

**Proof.** Every nonterminal transition strictly decreases $P_x+P_y$. At a terminal state the payoff is fixed. Assume smaller states solved. After a move the opponent obtains its optimal probability in the reversed state, so our score is its complement. On a known roll choosing any maximizer is attainable and no randomized mixture can exceed it. Taking the expectation over the next roll proves the last line. This induction proves both the value and the entire set of best leaves.

## Why exact arithmetic terminates

Let $T_x$ count own turns to finish. Three different clocks have value zero at off. On live boards they satisfy

$$
\begin{aligned}
e(x)&=1+\min_r\min_{z\in M_r(x)}e(z),\\
g(x)&=1+\max_r\min_{z\in M_r(x)}g(z),\\
h(x)&=1+\max_r\max_{z\in M_r(x)}h(z).
\end{aligned}
$$

The earliest possible finish is $e$. The first finish one can guarantee against every dice sequence is $g$. The longest duration over all legal choices is $h$. Each recursion follows by exposing the first roll, then the chosen move. We have $e\le g\le h$.

For $n$ live men with distances $d_i$, put $P=\sum_i d_i$ and $C=\sum_i\lfloor(d_i-1)/2\rfloor$. The [sharp duration proof](Duration.md) gives

$$
h(x)=\min\left(\left\lfloor\frac{2P+n+4}{6}\right\rfloor,
                 \left\lceil\frac{P+n+C}{4}\right\rceil\right).
$$

For the first bound, track $2P+n$. An unfinished turn drops it by at least six except for a drop of five when moving 2 to 1 and overshooting a 1, leaving only ones. That exception can occur once. The final turn costs at least three. Thus $6T_x\le 2P+n+4$. The linked proof also gives a legal construction attaining the smaller bound.

Starting with $x$ on roll, the longest joint game is $H(x,y)=\min(2h(x)-1,2h(y))$. These limits can be attained together until someone finishes because the sides cannot interfere. Separation gives $P_x+P_y\le360$ and $n_x+n_y\le30$. Adding the first bounds yields $h(x)+h(y)\le\lfloor758/6\rfloor=126$. To reach joint turn 126 the first player must need at least 64 own turns and the second at least 63, impossible. Two stacks of fifteen on point 12 each have $h=63$ and can reach joint turn 125.

Pad every game with unused rolls to length 125. Each ordered tape has probability $36^{-125}$. For any deterministic strategies, counting winning tapes gives an integer numerator. Optimal deterministic strategies exist by the induction above. **All exact scores are multiples of $36^{-125}$.** A strict comparison is therefore worth at least one grid unit. With $D=36^{125}$ a direct evaluator is

```text
value(x, y):
    if x is empty: return D
    if y is empty: return 0
    if cached(x, y): return cached numerator
    s = 0
    for each unordered r:
        s += weight(r) * min(value(y, z) for z in M_r(x))
    assert s is divisible by 36
    cache and return D - s / 36

known_roll(x, y, r):
    compute D - value(y, z) for every z in M_r(x)
    return all leaves with the largest numerator
```

Divisibility follows because all child tapes can be padded to 124 rolls before the parent's roll.
