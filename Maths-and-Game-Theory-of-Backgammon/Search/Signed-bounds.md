# Certifying a search decision with shared leaf values

Fix the legal menus, the evaluation function, the dice weights and the rule for resolving ties. A certificate in this setting identifies the decision of that specified search. A perfect-play certificate requires true game-value bounds at its leaves.

## Legal witnesses and monotone intervals

Suppose a menu minimizes the next player’s winning probability. A single legal child with value $p$ gives $0\le y\le p$ for the minimum. Every further witness can decrease the upper endpoint. Complete enumeration identifies the exact minimum. An early witness of zero settles the value, although another tied action may have priority in a later expansion.

Propagate intervals across a turn by $[l,u]\mapsto[1-u,1-l]$. For a dice average, average endpoints with the same nonnegative weights. For a minimum take the minima of the respective endpoints. All three operations preserve enclosure by monotonicity in the correctly oriented arguments. A maximizing alternative can be discarded if its upper bound is strictly below a feasible lower bound. Equality needs the prescribed tie rule.

## Subtract before bounding

For a root move $i$ isolate all occurrences of the same unresolved board and roll as one variable $z_h\in[l_h,u_h]$. Suppose

$$
v_i=b_i+\sum_h C_{ih}z_h,\qquad A_i\le b_i\le B_i.
$$

A deeper correction replaces an old value by a new one. Put the known negative old term into the base and the coefficient of the new term into $C$. A stopped branch has zero correction. If a route is still unresolved, a difference of two probabilities lies in $[-1,1]$ and can be enclosed in the base.

With $d_h=C_{ih}-C_{jh}$,

$$
v_i-v_j\ \ge\ A_i-B_j+
\sum_h\left(\max(d_h,0)l_h+\min(d_h,0)u_h\right).
$$

Each term is minimized at the appropriate endpoint. The bound is attained on the independent interval box and remains valid under any further restrictions on that box. In particular, a common coefficient cancels even if the associated leaf is entirely unknown. Resolving one coordinate removes $|d_h|(u_h-l_h)$ of uncertainty from this comparison.

For example, if $v_1=0.31+0.4z$ and $v_2=0.30+0.4z$ with $0\le z\le1$, separate intervals overlap. The shared expression proves the first move better by exactly $0.01$ for every admissible $z$.

## A certificate for the winner

Strictly positive lower margins against all rivals suffice. An adaptive method may decide which unresolved term to inspect next. Its validity comes from the inequalities after inspection. A changed policy can change coefficients, so coefficients attached to abandoned routes must be removed. Reusing a value requires agreement on the board, roll, side, evaluation rule and any state that affects that value.

For floating-point arithmetic, outward enclosures or an explicit roundoff allowance must be included before declaring a positive margin. If the remaining intervals overlap, exact completion under the specified search and its tie rule resolves the comparison.
