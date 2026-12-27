# Exact worst-case regret from all available advantage chains

Let $q_i$ be the chance of winning after playing action i. The input
is a set of interval and difference certificates

$$
L_i\le q_i\le U_i,\qquad q_i-q_j\ge d_{ij}\quad (i,j)\in E.
$$

Every terminal, exact-rank, roll-matching or search certificate can
contribute. Values may be scaled to integers by a common denominator.
The following result computes the exact consequences **within this
system of inequalities**. The real game could satisfy stronger ones.

## Simultaneous attainment

First propagate lower bounds backwards and upper bounds forwards to
a fixed point. This costs at most n scans of the arcs for n candidates.
Indeed a positive cycle is infeasible, so a longest path can be simple.
An empty interval or further improvement on scan n means inconsistent
evidence. The tightened L and U vectors are themselves feasible, since
the two propagations respectively impose each edge on L and on U.

For a vertex pair let $D(i,j)$ be the largest path sum, using zero
for the empty path and minus infinity for an unreachable j. For each i
define

$$
f_i(j)=\min\{U_j,L_i-D(i,j)\}.
$$

This is the largest feasible score vector with i fixed at $L_i$.
Every feasible vector with that fixed coordinate obeys the cap by
path addition. The vectors $U_j$ and $L_i-D(i,j)$ each obey the
edge inequalities, the latter by extending a path by one edge. Their
coordinatewise minimum also obeys each inequality. It is at least L
by feasibility of L. Its i-th coordinate is $L_i$.

For any feasible q even without fixing i,
$q_j-q_i\le\min(U_j-L_i,-D(i,j))=f_i(j)-L_i$.
All these bounds are attained **together** at $f_i$. Therefore

* $ \max_q \max_j (q_j-q_i)=\max_j f_i(j)-L_i $.
* i is certified optimal when this is zero. It is strictly optimal if
  excluding i makes the maximum negative. Other candidates of zero
  regret are proved ties.
* j cannot win if $f_i(j)<L_i$ for any i. Conversely, if this
  never occurs, the vector $h(k)=\max(L_k,U_j+D(k,j))$ is feasible
  by the dual argument, with $h(j)=U_j$. For every k we have
  $L_k\le U_j$ and $D(k,j)\le0$, hence $h(k)\le U_j$.
  Thus a survivor can really win under these inequalities.
* The exact lower bound on $q_i-q_j$ in the system is $L_i-f_i(j)$.
  Reverse indices for its exact upper bound.

The feasible extremizers have integer coordinates on the input grid.
No relaxation to rational or real numbers was necessary.
