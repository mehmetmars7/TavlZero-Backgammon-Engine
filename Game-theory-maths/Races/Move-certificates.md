# Move certificates from deadlines and regret

## Finish clocks and certainty

For the three clocks defined in chapter 1, the earliest finish is

$$
e(x)=\left\lceil\frac{\sum_i\lceil d_i/6\rceil}{4}\right\rceil .
$$

Each elementary die can remove at most one unit of the numerator. Repeated double six attains the bound by advancing outside men first and then bearing off the highest men. For the guaranteed finish use

$$
\begin{aligned}
U&=\sum_i\lceil d_i/2\rceil,\quad
D=\sum_i\left\lfloor\max(0,d_i-6)/2\right\rfloor,\\
A&=\#\{i:d_i\ge3,\ d_i\text{ odd}\},\quad
W=\max(0,\lfloor(D-A+1)/3\rfloor),\\
g(x)&=\max(\lceil P/3\rceil,\lceil(U+W)/2\rceil).
\end{aligned}
$$

The [guarantee proof](Guaranteed-finish.md) derives the obstruction on repeated 1–2 and shows how to reduce the bound for every roll. The term $W$ matters outside home. For $(10,1,1,1,1,1)$ the pip and checker bounds alone suggest five turns. A 1–2 cannot bring the ten home, so the one cannot bear off a checker and fails to reduce $U$. The true guarantee is six.

**Before rolling**, $V(x,y)=1$ exactly when $g(x)\le e(y)$, and $V(x,y)=0$ exactly when $g(y)<e(x)$. Equality of finishing turn numbers favors whoever rolls first. Sufficiency follows by following a guaranteeing policy. For necessity, give the would-be winner its repeated worst roll and the other side repeated double six. This finite event has positive probability. **After moving** to a live $z$, the tests become $g(z)<e(y)$ for a certain win and $g(y)\le e(z)$ for a certain loss.

## Deadlines and policies

Write $F_x(t)$ for the largest probability of finishing by own turn $t$. A policy $\pi$ that sees only its own history produces an achievable cumulative distribution $G_x^\pi(t)$. Use zero at time zero for live layouts and one for off at every nonnegative time. For a fixed layout-and-roll policy and $t\ge1$,

$$
\begin{aligned}
F_x(t)&=\sum_r\frac{w_r}{36}\max_{z\in M_r(x)}F_z(t-1),\\
G_x^\pi(t)&=\sum_r\frac{w_r}{36}G_{\pi(x,r)}^\pi(t-1).
\end{aligned}
$$

The first line can choose a different policy at each deadline. Stitching the maxima into one claimed achievable distribution can invalidate a proof. The second line uses the same policy across deadlines. [Profile construction](Profiles.md) gives the one-sided utility recursion.

**A lower bound by revealing a finish time.** Commit $x$ to one feasible policy. Imagine completing its private dice tape even if the game would end sooner. Reveal its finish turn $T$ to $y$. Independence leaves the opposing dice fair. If $x$ goes first, $y$ gets at most $T-1$ turns to beat it. Even with the extra information, the probability of that is at most $F_y(T-1)$. Giving information to the opponent can only weaken our guarantee. With $\Delta F_y(t)=F_y(t)-F_y(t-1)$, rearranging finite sums gives

$$
\mathbb E[1-F_y(T-1)]
=\mathbb E\left[\sum_{t\ge T}\Delta F_y(t)\right]
=\sum_{t\ge1}\Delta F_y(t)G_x^\pi(t).
$$

If $y$ goes first it can win on turn $T$, so use $G_x^\pi(t-1)$. For $s=0$ when $x$ rolls next and $s=1$ otherwise, define

$$
B(x,y,s)=\max_{\pi}\sum_{t\ge1}\Delta F_y(t)G_x^\pi(t-s).
$$

Maximize over available policies **outside the sum**. Exchanging roles now gives the interval

$$
B(x,y,s)\ \le\ \Pr(x\text{ wins})\ \le\ 1-B(y,x,1-s).
$$

This stays safe with a monotone upper envelope for $F$ and lower curves for the individual $G$'s. Raising $F$ decreases the original conditional guarantee. Lowering $G$ then decreases a sum with nonnegative coefficients. Rounding the increments independently could break the argument.

**When no profile is stored.** For $k=1,\ldots,6$, set $R_k=\sum_i\lceil d_i/k\rceil$. One die $a$ can remove at most $\lceil a/k\rceil$ units. Finishing by $t$ requires the sum of these capacities over $t$ rolls to reach $R_k$. Conversely a non-bearoff removes at least $\lfloor a/k\rfloor$ units and each bearoff at least one. If still alive, at most $n-1$ bearoffs occurred. Therefore

$$
\sum_a\lfloor a/k\rfloor\ge R_k+(n-1)(\lfloor6/k\rfloor-1)
$$

forces completion under every policy. Each sum counts doubles four times. Convolving the one-roll distributions gives probabilities of these necessary and sufficient events. Take the minimum upper and maximum lower across $k$.

## Comparing moves before their values converge

Suppose $q_i=Q(z_i,y)$ lies in $[L_i,U_i]$. Intersect valid bounds on the same unknown. Complement reverses endpoints. Maxima, minima and positive weighted sums are monotone, so apply each to both endpoints with outward rounding. For an unvisited branch retain a valid prior interval, even if it is just $[0,1]$. A timeout gives no evidence that an unexplored rival is weak.

For two leaves $z,w$ and a common opposing roll, let $A_v=V(z,v)$ and $B_v=V(w,v)$ over its replies $v$. Since $A_v\ge B_v+\min_u(A_u-B_u)$ for each reply,

$$
\min_v A_v-\min_v B_v\ge\min_v(A_v-B_v).
$$

Averaging over opposing rolls yields a lower bound on $Q(z,y)-Q(w,y)$. This remains valid when the opponent's optimal reply differs between the two games. At a later roll, two expected scores can also be compared by any nonnegative coupling $\gamma$ with row and column sums equal to the roll weights,

$$
36(\mathbb E a-\mathbb E b)=\sum_{r,s}\gamma_{rs}(a_r-b_s).
$$

Expanding the right side proves the identity. Each $a_r,b_s$ already includes optimal play after seeing its own roll. Replacing differences with certified lower bounds preserves the inequality. The coupling pairs terms in a sum and makes no assumption about observing future dice.

## Regret certificates

Let $M=\max_i q_i$ and $R_i=M-q_i$. With scalar intervals alone,

$$
\max(0,\max_j L_j-U_i)\le R_i\le\max(0,\max_{j\ne i} U_j-L_i).
$$

Use upper bound zero for a forced move. The right side excludes self-comparison since $q_i-q_i=0$. A zero upper bound certifies an optimal move. A positive lower bound proves an error. Strict superiority over every other move establishes uniqueness. Two zero upper regrets prove a tie. Overlapping score intervals alone settle none of these questions.

Signed edges can strengthen this. If $q_i-q_j\ge d_{ij}$, then $R_i\le R_j-d_{ij}$. Such differences add along paths. The [closure theorem](Closure.md) gives the extremal feasible scores.
