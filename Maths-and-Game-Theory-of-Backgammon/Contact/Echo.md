# Reducing repeated hits to a finite system

In a class of exchanges with any number of men up to fifteen per player, there are at most **ten** possible recurrent landing distances per player, **five** after one elimination, and only **one scalar** that must be passed between players after solving their private equations. The scalar feedback contracts by at least a factor of 101 per complete exchange. Even that scalar need not be solved to decide which way both players should play the cross-player double fives. The proof uses compulsory play, including short doubles.

These are results for a **conditional game**. They hold exactly if given the exact values on the cut, and give enclosures for intervals. In particular the small Lipschitz constant on the scalar does **not** make the true game insensitive to errors in the other prices.

## The cut

Fix two compatible armies $A_0,A_1$ of up to fourteen live unmarked men each, including possible men on the bar. As always we exclude the bilateral permanent bar lock. The marked man may be **anywhere** among the others, which distinguishes this cut from [farthest-runner play](Duel.md).

At address $(s,q)$ the roller $s$ has army $A_s$ plus one bar man. The other side $t=1-s$ has army $A_t$ plus one man at its **own** distance $1\le q\le24$. Generate the complete legal menu. A pass continues, as does any afterstate of the form

$$
(A_t+\{25\},A_s+\{q'\}), \qquad 1\le q'\le24,
$$

in new roller order. Price every other play at its individual continuation value. This includes positive quiet turns, moves of other men changing either core, and additional hits. On the reverse roll after a pass the marked victim is barred, so only another pass can continue. A mark describes a difference of multisets, with no identity tracking convention.

**Path lemma.** Every positive continuing play hits exactly the extra man at $q$. Its elementary moves have the same edges as a single path from 25 to $q'$. Indeed, no man is borne off, the opponent can only lose occupied checkers to the bar, and on the mover's distance line the integral flow has supply one at 25, demand one at $q'$ and zero elsewhere. All steps strictly decrease distance, so there is no circulation. This also works when a man originally on an intermediate point moves before the new man gets there. Additional men on the bar can rule out such a path. A change of order never licenses an otherwise illegal play. We classify the **result after full legal filtering**.

All legal plays at a fixed roll use the same sum $D$ of face values, by maximal dice use and larger-die priority. Thus $q'=25-D$ is unique when a continuation exists. The total $D$ and the distance to the hit $q$ are both nonempty roll prefix sums in path order, with $q\le D$. The set of possible sums even allowing partial turns is

$$
R=\{1,\ldots,12,15,16,18,20,24\}.
$$

Consequently a distance outside $R$ has no positive successor, a distance outside $25-R$ has no positive predecessor, and the only possible distances on a positive cycle are

$$
R\cap(25-R)=L\cup H,\qquad
L=\{1,5,7,9,10\},\quad H=\{15,16,18,20,24\}.
$$

Here and below we first eliminate pass pairs.

## Exact pass prices and the ten distances

Write $x_{s,q}$ for the current roller's win probability. If $n$ of the 36 ordered outcomes are passes and $m$ would pass after a pass, let $a(x)$ be the **sum** of current-roller utilities over positive outcomes. On a continuing roll use the maximum of the best exit offer (zero if absent) and $1-x_{t,q'}$. Let $b$ be the corresponding sum over positive reverse outcomes in the **original** roller's utility, now taking minima. Substituting the reverse equation gives

$$
x_{s,q}=\frac{36a(x)+nb}{1296-nm}.
$$

Both sides cannot pass forever. Whenever a positive continuation exists the roller faces at most five closed entry points, hence $n\le25$ and $36/(1296-nm)\le1/11$. The sum of all positive weights is at most one. One cannot use $1/36$ universally for a double after eliminating passes.

Here is the full prefix-sum graph before legality removes edges. Only recurrent addresses are shown. A row indicates the possible destinations across **all** rolls.

| $q$ | destinations | special restrictions |
|---:|:---|:---|
|1|18, 20, 24|24 uses a single ace|
|5|5, 10, 15, 16, 18, 20|5 and 10 via 5–5 only|
|7|18| |
|9|16| |
|10|5, 10, 15|5 and 10 via 5–5 only|
|15|5, 10|5–5|
|16|9|4–4|
|18|1, 7|6–6|
|20|5|5–5|
|24|1|6–6|

List each roll order and its possible positive prefix lengths, set $q'=25-D$, take $q$ successively at each visited prefix sum, then restrict to the ten addresses. Every high row has just **one** relevant double and points down to a low distance, with total dependence at most $1/11$. The high responses can therefore be substituted explicitly.

## The only cross-player price

Each low to high to low path now ends at the **same** seat and is monotone in its leaf (two complements). Any direct low to low move must hit the target on a path spending at least 15 pips. Only double fives can visit a low target on that path. If the new roller $t$ has a made point on its own 20, the fourth step is impossible. Otherwise a continuing three-step path would still admit a fourth step, even if that step hit an unmarked blot and so exited. Indeed the first three steps can be made by following the same bar path, any extra bar man would have made those three steps impossible, and blocking only the fourth cannot come from the already hit man at 5 or 10. Maximal dice use therefore forbids the three-step continuation in this case.

Define the single address

$$
P_t=(t,10)\quad\text{if }A_t(20)\ge2,\qquad P_t=(t,5)\quad\text{otherwise}.
$$

All direct low-to-low terms from seat $s$ use only the value at $P_t$. If that address is impossible there can be no such edge.

Fix the opposite price $z$. The at most five private low equations of seat $s$ form a monotone contraction of modulus at most $1/11$. More precisely, if a row has direct cross-player coefficient $c$ (at most $1/11$), the sum of its indirect coefficients is at most $(1-c)/11$. Taking the row attaining the greatest absolute difference of two fixed points yields

$$
\|\Delta x_s\|_\infty\le
\max_{0\le c\le 1/11}\frac{c}{1-(1-c)/11}|\Delta z|
=\frac{11}{111}|\Delta z|.
$$

The value $F_s(z)$ at its own $P_s$ is nonincreasing. Thus $F_0\circ F_1$ is a scalar nondecreasing contraction with modulus at most $121/12321<0.00983$. If a port is absent use the equations with no such cross dependence. A scalar residual $\epsilon$ bounds the scalar error by $\epsilon/(1-121/12321)$ with exact private solves. Alternatively the simultaneous low equations, without private solves, have modulus at most $21/121$ by maximizing $c+(1-c)/11$. These results also imply almost sure exit under any strategy pair by applying the same row bounds to the continuation probabilities. Paired passes have a geometric tail.

The prefix graph gives a second simplification. **Pin the two ports.** For each seat all other low equations can now be solved one scalar at a time. At 1 the returns through 18 or 24 must go to 1 if they continue to a low node. Returning to 7 requires a blocked fourth six on own 24, which would forbid the original opposing blot at distance 1. At 7 the return is to 1 or 7. At 9 it is to 9. At 10 the return through 15 is to the port. If 10 itself is the port, 5 is impossible since own 20 is occupied. So take the unpinned rows in order 1, 7, 9, 10. Each self-return consists of an outer maximum and the complement of a high maximum, a clipped affine term with nonnegative slope. The scalar right side minus the argument is strictly decreasing. Rational breakpoints and linear interpolation give an exact solve for rational prices. The full system is also rational since a maximizing branch choice at the fixed point gives a nonsingular rational linear system.

## Decide the two double fives before solving their joint value

Only cross terms in the **port rows** themselves can sustain feedback between seats. If 10 is not the port its row has no incoming edges from the other lows after high substitution. To see this, a three-fives return to 10 via 15 requires own made 20, and that would make 10 the port. If 10 is the port, 5 is impossible. Consequently when testing $P_s$ only its own 5–5 can access $P_t$ directly.

Assume both 5–5 port continuations exist. Let $e_s$ be the best private exit on that roll (zero if none), $t_s=1-e_s$, and $u_s=F_s(1)$ the private value when the cross option is priced at zero. A zero offer is a safe dummy concession even if no physical exit exists. Let $v_s=F_s(u_t)$. These are four separate **one-seat** solves with $u_s\le v_s$. The true port value lies in $[u_s,v_s]$ by monotonicity and the fixed point equations.

* If $u_t\ge t_s$, seat $s$ may take the exit, giving $(x_s,x_t)=(u_s,v_t)$. If no exit exists, a zero-valued continuation suffices.
* Otherwise, if $u_s\ge t_t$, interchange seats.
* Otherwise both $u_t<t_s$ and $u_s<t_t$. If $v_s\ge t_t$, $(v_s,u_t)$ is an equilibrium, with $s$ continuing and $t$ allowed to exit. Test the mirror case as well. The test is sufficient by direct substitution.
* In the remaining case both $v_t<t_s$ and $v_s<t_t$. **Both** continuations are strictly better than any exit, immediately, without solving for the coupled value.

This decides a maximizing play with ties allowed. The value is unique by contraction. If only one port row can continue, the dependency is one way. The row without a cross option is solved first. This test says nothing about unpriced exit errors. All four quantities use the same exit prices.
