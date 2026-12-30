# Optimal clocks for sparse two-sided recursions

A sparse Bellman computation with paired entries can use a distinct starting clock for each requested pair. This extra freedom has an exact interpretation. It is sufficient to optimize **all** nested row supports subject to the closure conditions below. The result concerns which dependencies must be visited under a storage pattern. It does not require any estimates of playing strength.

## A family of closed supports

Use finite acyclic one-sided graphs of live layouts and all legal live-to-live turn edges. The terminal payoff needs no stored row. $A(x,y)$ is Y's turn and $B(x,y)$ is X's turn, with fixed first and second coordinates. A support is the set of pairs where entries are kept on each turn. Require the following.

1. Every requested $A(x_i,y_i)$ is present.
2. An A entry requires B at every live Y child, with X unchanged. A B entry requires A at every live X child, with Y unchanged.
3. Whenever B is present, A at that same pair is present.

The third requirement is a storage convention. The Bellman equations by themselves require only the first two. One can account for forced outcomes by cutting the graphs in advance whenever the cuts still fit this model.

From origin $i$ write $d_i(x)$ for the shortest X distance, $b_i(y)$ for the longest Y distance. A zero-length path counts. Unreachable distances are $+\infty$ for X and $-\infty$ for Y.

**Least support without nesting.** Keep A if some $i$ has $d_i(x)\le b_i(y)$, and B if some $i$ has $d_i(x)+1\le b_i(y)$. These sets satisfy all three requirements. A Y child increases the available longest path by at least one, and an X child increases the shortest distance by at most one. To prove minimality, choose the witnessing paths of lengths $d$ and $b$. Traverse the first $d$ Y steps and $d$ X steps alternately to force an A entry. Traverse any remaining Y steps by passing from A to B by the required edge and including A again by condition 3. If $b\ge d+1$, the last such Y step also forces B. Consequently all these entries occur in any allowed support. This gives a lower bound for any nested layout. If only the first two conditions are imposed, exact reachability instead needs **equal** lengths for A and Y length one greater for B, allowing every choice of paths.

Now assign each request an offset $a_i$ and define

$$
m(x)=\min_i(a_i+d_i(x)),\qquad h(y)=\max_i(a_i+b_i(y)).
$$

Use the following support.

$$
A:\quad m(x)\le h(y),\qquad B:\quad m(x)+1\le h(y).
$$

Every request is present since $m(x_i)\le a_i\le h(y_i)$. The same edge inequalities as before prove closure. Sort Y by decreasing $h$. For each X row, both A and B are prefixes in that order. The case $a_i=0$ is the original two-clock rule. One can also tie offsets across any group of requests. To evaluate one such group, its X distances have every X origin in the group as simultaneous sources. The analogous statement holds for Y. Thus the grouped calculation depends only on the two lists of marginal origins per group.

## Completeness for nested rows

Call a support nested if there is one ordering of live Y layouts under which **all** A and B rows are prefixes. Equivalently its rows are totally ordered by inclusion.

**Theorem.** Every nested support satisfying the three requirements contains a support from the offset construction. The offsets can be nonnegative rationals of denominator at most $1+|Y|$, where $|Y|$ is the number of live Y vertices. Requests with the same Y can have the same offset. In particular any nondecreasing objective on supports admits a nested optimum of this form.

**Proof.** A live Y child appears in every row in which the parent appears. Indeed presence in either row forces A there, which in turn forces B and A at the child. Order the Y columns by decreasing number of present rows, breaking ties by increasing pips or any child-first topological order. This preserves all prefixes. In a nested family, two columns of the same frequency have identical row incidence. Every Y edge now goes to a strictly smaller index.

Number these columns from one. Put $T(0)=0$. For $r>0$, let $T(r)$ be the greatest index of a live child of any of the first $r$ columns, or zero if none. Then $T$ is nondecreasing and $T(r)<r$. If the A prefix at X reaches $r$, the B prefix there reaches at least $T(r)$. Every live X child must then have A prefix reaching at least $T(r)$.

Write $r_i$ for the index of $y_i$. At any X vertex reached in $d$ turns from $x_i$, the A prefix therefore reaches at least $T^d(r_i)$, and B reaches at least $T^{d+1}(r_i)$. A Y path of length $l$ from $y_j$ ends at an index at most $T^l(r_j)$.

Let $q_i$ be the least $k$ with $T^k(r_i)=0$. Order the distinct sequences

$$
C_i=(T^{q_i-1}(r_i),T^{q_i-2}(r_i),\ldots,r_i)
$$

lexicographically and assign fractions $0\le\epsilon_i<1$ in the **reverse** order. Equal sequences receive equal fractions. Integer ranks divided by $1+|Y|$ suffice. Take $a_i=\max_j q_j-q_i+\epsilon_i$.

For any nonnegative integers $d,l$ we have

$$
T^d(r_i)<T^l(r_j)
      \quad\Longrightarrow\quad a_i+d>a_j+l .
$$

The right iterate is nonzero. If the left iterate is zero then $d\ge q_i$ while $l<q_j$, proving the implication. Otherwise remaining lifetimes satisfy $q_i-d\le q_j-l$ by monotonicity of $T$. Strict inequality gives the desired comparison immediately. In the equality case, the two reverse sequences' prefixes through that common remaining lifetime are coordinatewise ordered. Their final coordinates satisfy the strict inequality in the premise. Therefore $C_i$ is lexicographically smaller and $\epsilon_i>\epsilon_j$, as needed.

Consider an A cell omitted by the original support. Every relevant X path from $i$ of length $d$ and Y path from $j$ of length $l$ must satisfy $T^d(r_i)<T^l(r_j)$, since the row ends strictly before the column. Taking the shortest X and longest Y paths, over all origins, shows $m(x)>h(y)$. For an omitted B cell use $d+1$ instead of $d$. If one side is altogether unreachable, omission follows from the infinite-distance convention. This proves the containment.

The same argument permits nonnested B subsets, provided A remains nested and all three closure requirements hold. First enlarge each B row to the least A row containing it, or the empty row when it was empty. This does not break closure, since that B row was contained in the A row at X and every A row at a live X child. Apply the theorem, then trim B to exactly the entries demanded by the resulting A rows. The trimmed B cannot contain a cell outside the original B because the resulting A rows are subsets of the original ones. Only the A rows are guaranteed to remain nested after trimming.

### Why fractions can help

Request two pairs $A((4),(1))$ and $A((5),(2))$. Each Y layout always finishes immediately, and each X layout has a live child. Count all stored entries including the requests, without any early terminal simplification. Offsets zero and one half need just three A entries and no B. Nested A rows for two distinct columns cannot use fewer than three cells. Equal integer offsets use at least four A entries. Distinct integer offsets force a B entry at the earlier X paired with the later Y, and at least one further A entry after a live X move. Even dropping unnecessary B entries cannot reduce the integral A count below four.
