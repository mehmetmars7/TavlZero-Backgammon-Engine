# Nonanticipation correction from one-sided information

The usual commitment lower bound gives the adversary our eventual finish time before their first decision. This section recovers part of that information advantage without a table indexed by pairs of player layouts. The correction is an addition to the bound for **one particular feasible policy**. It must be applied before maximizing over policies.

## Regret relative to full disclosure

Call the committed player X and their opponent Y. Use a deterministic feasible policy for X depending only on X's own state, dice and possibly elapsed time. Generate all rolls independently even after a winner is determined. Let $T$ be the resulting own turn of X's finish, with CDF $G_x$, and write $s=1$ when X rolls first or $s=0$ when Y rolls first. Y wins by finishing by own turn $T-s$. The guarantee under full disclosure is

$$
L_s(x,y)=1-\sum_i\Pr(T=i)F_y(i-s).
$$

It permits Y to maximize each deadline separately. Against a real Y policy the difference between X's payoff and this guarantee is the **regret of Y relative to that disclosure**.

On a Y roll $r$, let $v$ be the selected leave. Given remaining Y deadline $a\ge1$, define

$$
C(y,r,v,a)=\max_{w\in M_y(r)}F_w(a-1)-F_v(a-1).
$$

This is zero on a terminal board or after expiry. Every local cost is nonnegative. Summing its expectations over Y turns yields exactly the regret above. Indeed, condition on a complete X roll stream. Y's next roll is independent and the expectation of the first term is the current deadline value. The second is the next value, with terminal payoff zero or one. Telescoping and averaging proves the claim. This argument permits Y to adapt to every X roll already observed.

For now suppose Y rolls first. Let $S_j$ be the first $j$ X rolls and actions. This history is independent of Y's roll sequence. At Y turn $j+1$, write $p_j(i)=\Pr(T=i\mid S_j)$. Conditioning also on Y's past rolls and actions adds no information once $S_j$ is fixed. A branch whose deadline has expired has zero future cost. We may extend all policies arbitrarily after termination.

## A basis of deadline pairs

Fix the positive weights $(q,p)$ of a pair of absolute deadlines $t,t+1$. Set

$$
\lambda_j=\min\{p_j(t)/q, p_j(t+1)/p\},\qquad
 \Lambda_{d,t}(x)=\mathbb E\lambda_{d-1}.
$$

The conditional probability vector dominates $\lambda_j(q,p)$ on those coordinates. Moreover $\lambda_j$ is a nonnegative supermartingale because the minimum of two linear functionals is concave and each posterior coordinate is a martingale. Hence $\Lambda_{d,t}$ decreases weakly with $d$. For a fixed Markov policy the following recurrences use only X's own boards. A policy with a clock can include that clock in the state.

$$
\begin{aligned}
 \Lambda_{1,t}(x)&=\min\{\Delta G_x(t)/q,\Delta G_x(t+1)/p\},\\
 \Lambda_{d+1,t}(x)&=\sum_r p_r\Lambda_{d,t-1}(\pi(x,r)).
 \end{aligned}
$$

These overlaps vanish on a finished board or when the earlier remaining deadline is nonpositive. At that stage the pair is already distinguished by observed progress.

Independently, on Y's boards compute

$$
\begin{aligned}
 B_{0,t}(y)&=qF_y(t)+pF_y(t+1),\\
 B_{d,t}(y)&=\sum_r p_r\max_{v\in M_y(r)}B_{d-1,t-1}(v).
 \end{aligned}
$$

Use $B_{d,t}=B_{0,t}$ at $t=0$ or on an empty board. $B_{d,t}$ is the best weighted reward if Y must choose a common policy for the first $d$ turns before being told which of the two deadlines applies. The unnormalized masses $q,p$ are deliberate. More delayed disclosure cannot help, so $B_{d-1,t}-B_{d,t}\ge0$. Equivalently $H_{d,t}=B_{0,t}-B_{d,t}$ is the least weighted regret on the pair for these first $d$ turns. Its recurrence is an average over rolls of minima over leaves of the weighted local costs plus $H_{d-1,t-1}(v)$.

**Theorem.** For every depth $D\ge1$ a valid additive improvement of the guarantee for this pair is

$$
A_{t,q,p}^{(s)}(x,y)=\sum_{d=1}^{D}
    \Lambda_{d+s,t+s}(x)
    \big(B_{d-1,t}(y)-B_{d,t}(y)\big).
$$

Multiple pairs with disjoint Y deadline sets can be added. Therefore one can maximize independently over any bank of positive weight ratios per pair, then choose a maximum-weight set of nonoverlapping pairs.

**Proof.** First consider $s=0$. Restrict attention to the local costs incurred on outcomes with $T\in\{t,t+1\}$. Conditional on $S_j$, let $a=t-j$, and set $m_i=\mathbb E(\lambda_{j+i-1}\mid S_j)$ for $1\le i\le D-j$, appending $m_{D-j+1}=0$. These numbers decrease weakly and $m_1=\lambda_j$. We claim that the expected local costs on this pair over the remaining $D-j$ decisions from any Y board are at least

$$
\sum_{i=1}^{D-j}(m_i-m_{i+1})H_{i,a}(y).
$$

Induct backward. After the depth limit, after the pair expires or when Y is off the statement holds directly. If $a\le0$, the X history already distinguishes the two outcomes and all coefficients vanish. Otherwise fix Y's next roll and chosen action. The expected local cost on the pair is at least $m_1$ times the weighted local cost because costs are nonnegative. Apply the induction hypothesis to the child and average over the next X observation. Since X is committed independently of the action, the child coefficients average to $m_i-m_{i+1}$ for $i\ge2$. Split the current cost using $m_1=\sum_i(m_i-m_{i+1})$. Each term now contains the weighted local cost and the corresponding remaining $H_{i-1,a-1}$. Minimizing a common action in the sum cannot give a smaller value than minimizing each term separately. Averaging over the current Y roll proves the claim. At the root, summation by parts gives exactly the displayed improvement. For $s=1$, condition first on X's opening roll. The two X finish times are now $t+1,t+2$, and Y acts with one extra X observation already available. This shifts both indices of $\Lambda$ by one. Finally, costs restricted to disjoint deadline events add and cannot exceed total expected regret. This proves the theorem.

For edge weights $a_t=\max_{q,p} A_{t,q,p}$, a scan with two accumulators suffices, updating $D_t=\max(D_{t-1},D_{t-2}+a_t)$ from zero initial values. Each update is nonnegative. One can add any finite collection of other nonnegative deadline shapes using the same argument, replacing the minimum by the minimum of posterior-to-weight ratios over the support. Disjoint weighted intervals then give a sufficient packing rule.

## Using both seats

Add the correction to X's own-policy lower guarantee. For the upper bound subtract the corresponding Y guarantee with the first-turn indicator reversed from one. If a policy bank is present, intersect the corrected band for the particular policy with the existing bank band. It is generally invalid to add a correction computed for one policy to a better guarantee witnessed only by a different policy. The corrected pre-roll bounds also work inside an opposing first-roll refinement. Take the minimum of the two endpoints separately over each opposing reply set and average using outward rounding. Intersect with the direct band. The opponent may choose a different reply on different rolls.

The coefficient tables are one-sided. For $K$ weight ratios, $D$ response layers, maximum support $G$, $N$ boards and $M$ total legal menu volume, straightforward construction takes $O(KDGM)$ arithmetic operations. The serving data require $O(KDGN)$ words. A bonus lookup takes $O(KDG)$ integer operations and constant extra space for fixed $K,D$. This construction does not claim exact equity in general.
