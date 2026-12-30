# The value of continuing a calculation

A fifth-ply comparison can first visit a cheap fourth-ply policy, then open more options and more dice. Suppose the noisy fourth-ply correction is often worthless by itself. It might still be the best computation if it **reveals when to pay for** an unusually useful continuation. Rank such an upgrade by the best ratio over *stopping policies*, including the price of reaching their useful cases. Then clip all later probabilities to those of the prerequisites. This solves a conditional allocation problem with arbitrary effects of the observations on later costs and value. Negative immediate gains are allowed.

### Unbiased variable depth

A path through a finite information tree eventually determines a target $Z$. A potential search trajectory is independent of its own roulette draw $U$ uniform on $[0,1]$. After initial features, let $m_0$ be an initial estimate, $m_i$ the estimate after buying stage $i$, $m_k=Z$. Costs $C_i$ are incurred on buying, possibly learned only afterwards. The stage order and estimates may use the observations so far. Define a total probability $p_i$ before buying stage $i$, nonincreasing down the path, $p_0=1$, $p_i\ge\epsilon>0$. Stop just before the first purchase with $U\ge p_i$. Output

$$
Y=m_0+\sum_{i=1}^k\frac{{\bf1}\{U<p_i\}}{p_i}(m_i-m_{i-1}).
$$

Conditional on all potential observations, $E_U Y=Z$. Defining $L_i=(Z-m_i)^2$, the exact extra variance is

$$
\sum_{i=1}^k (p_i^{-1}-p_{i-1}^{-1})L_{i-1}
=\sum_{i=1}^k (p_i^{-1}-1)(L_{i-1}-L_i).
$$

Indeed the covariance of two normalized indicators is $1/\max(p_i,p_j)-1$. Each increase of inverse probability multiplies the squared sum of all remaining increments. This also proves that for the chosen observation filtration a **conditional mean** is an optimal center at every intermediate node, since the multipliers on losses are nonnegative and known there. The result holds for the *paired difference* as target. It does not require linear approximations, and an inaccurate center or probability leaves the expectation intact.

### The optimal index

Fix ordered potential observations and centers. The decision before each stage corresponds to a node $v$ of a finite forest. Forest nodes may encode only bins of the observations, as long as each has a unique predecessor and the entire schedule can be reproduced from the observations. Let $I_v$ denote the indicator of that history along the potential path, without the roulette. Define

$$
a_v=E[I_v(L_{i-1}-L_i)],\qquad c_v=E[I_v C_i]>0.
$$

The coefficients $a_v$ can have either sign. For mean work priced at $\nu>0$ the objective up to additive constants is

$$
\min\sum_v (a_v/p_v+\nu c_v p_v),\qquad \epsilon\le p_{\rm child}\le p_{\rm parent}\le1.
$$

For each $v$ take the largest ratio

$$
d_v=\max_{S}\frac{\sum_{u\in S} a_u}{\sum_{u\in S}c_u},
$$

where $S$ contains $v$ and any subset of descendants closed under taking predecessors through $v$. Such a set is a stopping policy that pays at least for the first upgrade at $v$. Its numerator telescopes to the expected reduction of prediction loss upon stopping, weighted by the chance of reaching $v$. With conditional mean centers this is the expected variance revealed. Define $r_v=\min_{u\preceq v}d_u$ including $v$. An optimal solution is

$$
p_v=\min\{1,\max\{\epsilon,\sqrt{(r_v)_+/\nu}\}\}.
$$

**Proof by integration.** Write each summand as its value at $\epsilon$ plus the integral of $\nu c_v-a_v/t^2$ from $\epsilon$ to $p_v$. At each threshold $t$ choose an ancestor-closed set of purchases maximizing total $a_v-z c_v$, for $z=\nu t^2$. The optimal excess conditional on including $v$ in its subtree satisfies

$$
D_v(z)=a_v-zc_v+\sum_{\text{children }u}\max(0,D_u(z)).
$$

It is positive exactly for $z<d_v$. Thus the best sets include a node just when this test passes at all ancestors and itself, ignoring ties. These sets are nested as $t$ increases and therefore simultaneously attainable by the displayed rule. This proof works even for **nonconvex** signed summands. A price yielding the desired mean work also solves the constrained problem there. If the minimum useful probabilities already attain all gains, leave unused work. With a zero floor, skipping a region altogether needs a proof that the remaining estimator correction vanishes there. A missing calibration cell is insufficient.

**Algorithm without enumerating stopping rules.** Process a node after its children. Start with a block containing just that node. Whenever its mean ratio is no larger than the highest ratio of its current child blocks, absorb that highest block, adding gains and costs, and expose its children for future merges. After processing the forest assign the resulting block ratios to their members.

To verify, for each processed subtree the sum of the positive parts of block excesses equals $\max(D_v(z),0)$ for every real $z$. In the construction each absorption increases the current ratio and the sequence of absorbed ratios decreases weakly. Hence all absorbed ratios are at least the final root ratio and all remaining child ratios at most it. For $z$ below that root ratio the absorbed blocks all contribute and the root excess is positive. For $z$ equal to the root ratio the dynamic program gives zero, and above it $D_v$ decreases. This proves the invariant by induction and identifies the root ratio as $d_v$. Absorbing blocks into ancestors clips precisely to the minimum ratio on the ancestral path. To obtain the price from a desired mean cost, sweep the linear pieces in $1/\sqrt{\nu}$.
