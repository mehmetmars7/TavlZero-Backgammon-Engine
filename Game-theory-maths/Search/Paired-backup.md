# Matching replies to bound the change between two optimized scores

Two moves lead to two menus with similar strategic choices. Evaluating optimized scores separately can count the same uncertainty twice. At one extreme, two identical noisy menus have **exactly zero difference**, even if we cannot predict the preferred response. The following construction tries to cancel that common optimization uncertainty, by allowing the justification for one candidate to depend on what is played on the other.

## Ordered comparison theorem

Consider two maximizing menus with full continuation means $A_a$ and $B_b$. The target is $D=\max A-\max B$. Use $n$ independent folds. On fold $i$ let $X_{ia},Y_{ib}$ be arbitrary central observations, possibly biased. Suppose that for every pair of actions we have lower and upper observations satisfying

$$
L_{iab}\le X_{ia}-Y_{ib}\le U_{iab},\qquad E L_{iab}\le A_a-B_b\le E U_{iab}.
$$

The first set of inequalities is samplewise. The second concerns expectations. In particular the pairwise bounds need not be differences of two separately calculated bounds. For each $a$ choose a response distribution $q_{ia}$ on B's actions from **other** folds. For each $b$ choose $r_{ib}$ on A's actions in the same way. Then

$$
L=\min_b\frac1n\sum_{i,a}r_{ib}(a)L_{iab},
 \qquad U=\max_a\frac1n\sum_{i,b}q_{ia}(b)U_{iab}
$$

satisfy $E L\le D\le E U$. Indeed for any fixed $a$ the expected weighted upper sum is at least $A_a-\max B$. Take the best $a$ and use convexity of the maximum. The lower bound is symmetric.
