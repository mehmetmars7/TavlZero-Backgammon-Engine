# Solving contact through a boundary of hits

Use distances from a player’s own tray, with the bar at 25. For a board $s$ before the roll let $V(s)$ denote the chance that the player on roll wins. Write $M_r(s)$ for the distinct legal successor boards after roll $r$, expressed from the next player’s perspective. A compulsory pass reverses the turn. Treat a won move as a successor worth zero to the next player.

$$
V(s)=\sum_r p_r \max_{t\in M_r(s)}(1-V(t)).
$$

The maximum is inside the sum because the roll is visible before play. For any enclosure $L\le V\le U$, the right-hand operator $T$ reverses order. Hence $TU\le V\le TL$. With a boundary of exact values fixed, intersecting these bounds with the previous enclosure preserves validity.

## Eliminate compulsory passes

The two turn orientations have values $X,Y$. Let $p,q$ denote the masses of forced passes and $a,b$ the unconditional contributions of the other rolls, including their probabilities. Then

$$
X=a+p(1-Y),\qquad Y=b+q(1-X),\qquad
X=\frac{a+p(1-b-q)}{1-pq}.
$$

The formula for $Y$ follows by exchanging the seats. Reachable positions exclude permanent bilateral lockout, so $pq<1$. This removes pass-only cycles.

## Order the remaining transitions

Give an unordered pair of layouts the lexicographic rank $(N,P)$ where $N$ counts all live checkers and $P$ is the sum of their distances. Bearing off strictly lowers $N$. Every non-pass play without a hit or bearoff strictly lowers $P$ at fixed $N$. A hit can increase $P$ because a victim moves back to the bar.

Mark the live transitions that fail to lower the rank. After pass elimination these are a subset of hits. Stop also at a terminal or a [separated race](../Races/Exact-play.md). Given putative values $h$ at targets of marked transitions, compute $Hh$ in increasing rank. Read $h$ only when crossing a marked edge. An ordinary arrival at the same board uses its computed value. The simultaneous problem reduces to

$$
h=Fh,\qquad Fh=(Hh)|_{\text{marked targets}},\qquad V=Hh.
$$

Other valid orders compare the two checker lists in a canonical seat order, or the sorted multiset of all distances after the material count. A quiet advance lowers such a sorted list lexicographically. Different orders can leave different sets of hits on the boundary.

## Why the reduced problem has a unique solution

Fix two boundary functions. Under any fixed pair of strategies their payoff difference is bounded by the probability of reaching a marked edge times the sup norm of their difference. Taking optimal responses preserves this uniform bound. The same argument for $F^m$ requires reaching $m$ marked edges.

The [termination bound](Absorption.md) provides a finite $B$ and a uniform probability $\epsilon>0$ of termination within $B$ rolls, whatever the strategies. Reaching $B+1$ marked edges requires surviving at least $B$ rolls. Consequently

$$
\lVert F^{B+1}h-F^{B+1}g\rVert_\infty
\le (1-\epsilon)\lVert h-g\rVert_\infty.
$$

The contracting iterate has a unique fixed point. Applying $F$ to it produces another fixed point of the iterate, hence the same point. This proves uniqueness for $F$ and convergence of successive sweeps. The bound proves existence even when a practical iteration count cannot be inferred.

## The linear problem for fixed play

Choose a fixed physical player for all payoffs and fix both policies. A stopped sweep has the form $h=b+Kh$, with $b$ the contribution of exits and $K$ a nonnegative substochastic transition matrix. The row sums of $K^m$ equal survival probabilities through $m$ boundary crossings. The same bound therefore gives

$$
h=(I-K)^{-1}b=\sum_{j\ge0}K^j b.
$$

For an approximate solution $u$, let $d=b+Ku-u$. If $\lVert K^m\rVert_\infty\le\rho<1$, grouping the series into blocks proves $\lVert h-u\rVert_\infty\le m\lVert d\rVert_\infty/(1-\rho)$. This certificate concerns the fixed policies. Optimality further requires the Bellman inequalities for every legal alternative.
