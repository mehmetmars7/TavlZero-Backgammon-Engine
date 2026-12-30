# Exact races at the overlap boundary

Write $V_s(x,y)$ for X's probability of winning, with $s=1$ if X rolls first and $s=0$ if Y rolls first. In particular the score of a candidate leave is $Q(x,y)=V_0(x,y)$. Let $e$ be the earliest and $g$ the guaranteed finish from [the guarantee theorem](Guaranteed-finish.md). All main formulas below use two live sides.

## A pathwise rule for every layout on points one and two

Put $n=\#\text{men}$ and $P=\#\text{ones}+2\#\text{twos}$. Use a one to bear off a one whenever possible, otherwise move a two to one. On every larger die bear off a highest checker. After $U$ individual dice with capped sum $C=\sum\min(2,d)$, the remaining coordinates are exactly

$$
n'=\max(0,n-U,\lceil(P-C)/2\rceil),\qquad
 P'=\max(0,n-U,P-C).
$$

Each coordinate is a lower bound for every play. A die removes at most one checker and at most its capped pips. A remaining man has one or two pips. On a single die with capped value $c$ the stated move attains both lower bounds by inspection. Substituting the two maxima into that single-step formula gives the same expression with $U+1,C+c$, since $1\le c\le2$. This proves the identities in any die order. In particular, the greedy play finishes no later on **each roll stream**. An opponent facing any alternative play can reproduce the response to the greedy play by tracking the greedy layout from the observed dice. This makes the pathwise comparison valid against adaptive opponents, and proves optimality in both seats.

The exact finish CDF is the sum of coefficients with $U\ge n,C\ge P$ in

$$
(10u^2v^3+20u^2v^4+u^4v^4+5u^4v^8)^t /36^t.
$$

Write $F_x(t)$ for the maximum probability of finishing layout $x$ by own turn $t$.

## The boundary product and its converse

Fix Y and let $L=g_y$. The only near-loss boundary for X is

$$
e_x=L-1+s.
$$

If $e_x$ is larger then X loses surely. At equality write $e=e_x$, $a=F_x(e)$, $b=1-F_y(L-1)$, and let $c$ be the smallest chance Y has of missing deadline $L-1$ among policies guaranteeing a finish by $L$. Then

$$
\boxed{a b\ \le\ V_s(x,y)\ \le\ a c.}
$$

For the lower bound X commits to maximizing the probability of the earliest finish. Even with advance disclosure, Y can meet deadline $L-1$ with probability at most $1-b$ when this happens. For the upper bound Y commits to the policy defining $c$. X can win only if that policy misses $L-1$ and X finishes at its earliest turn, with conditional probability at most $a$ even if Y's complete roll stream is given to X. Both products follow from independence of the two dice streams.

Consequently, if a single Y policy attains $F_y(L-1)$ and $F_y(L)=1$, X's value is exactly $a b$. The sign of every known-roll comparison among leaves with $e_z\ge L-1$ depends only on $F_z(L-1)$, since $b>0$. Every tie on that statistic is a genuine tie. This applies to all rolls at parents with $e_x\ge L$. Certain losses can also be separated from positive candidates using only timing.

**Converse.** For a given orientation and opponent Y, assume a compatible live X can have $e_x=L-1+s$. Then the preceding simultaneous-policy condition is necessary for the product $a b$ to be exact for **every** such X.

**Proof.** If joint attainment fails, $L\ge3$, as deadlines one and two can always be maximized together. Write $d$ for Y's highest point, $k=\lceil(24-d)/6\rceil$, and $B=\min(4e,15k)$. Physical feasibility gives $4e-3\le B\le4e$. Take $n=\min(15,B)$ men. Distribute $B$ blocks among them with each count $b_i\in[1,k]$, and put each at distance $1+6(b_i-1)$. This respects separation and has earliest finish $e$.

Commit X to an own-only deterministic policy attaining $F_x(e)$. Inspect the positive-probability event where X's first $e-1$ rolls are double sixes, except that if $4e-B\ge2$ replace the last such roll by 1-2. Before all men are home every six consumes a block and keeps all residues at one. No man can bear off yet. As soon as the block count reaches $n$ all remaining men are ones. Every six thereafter bears off one. When a final 1-2 is used there are already five or six ones before it. The forced result of the prefix is thus three or four ones. A double on X's next roll finishes at $e$, whereas every nondouble forces $e+1$. This holds regardless of the committed policy.

On this common prefix Y makes its first $L-1$ decisions without knowing which of those last two deadlines will apply. Fix Y's randomization. Its common decisions specify one deterministic Y policy through $L-1$, extendable on deadline $L$ by a best final action. Relative to full disclosure this policy loses at least one integer unit at one deadline, hence at least

$$
\min\{6/36^L,30/36^{L+1}\}=30/36^{L+1}
$$

in conditional expected payoff. The factors six and thirty are the ordered double and nondouble counts. On other X histories the disclosure loss is nonnegative. The prefix probability is at least $36^{-(e-1)}$, so

$$
V_s(x,y)\ \ge\ a b+30/36^{e+L}.
$$

This proves the converse. It concerns payoff equality. It does not by itself show that choosing the largest $a$ loses a move comparison.
