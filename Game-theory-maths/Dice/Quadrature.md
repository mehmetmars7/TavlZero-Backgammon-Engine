# Balanced quadrature for two successive rolls

Two successive rolls have 441 unordered pairs of outcomes. The following positive quadrature rules integrate selected functions of those outcomes exactly.

A *cell* $(r,s)$ is an unordered roll for each player, denoted by T and F. Let $f(r,s)$ be a numerical comparison, perhaps the difference of the two plans' achieved scores or the change in that difference. Each roll has probability $p_r=w_r/36$, $w=1$ on doubles, 2 otherwise. The true mean is $p^T f p$. A schedule lists $N$ equally weighted cells, with repetitions costing no extra evaluation. Its multiplicity matrix is $X$. Define $D_{ir}$ as the number of occurrences of face $i$ in $r$, and $A_r=1$ for a double. The $D$ counts use the **two physical dice**, even on doubles. Write $\mathbf1$ for the all-ones column of the appropriate size.

## Smallest equal-weight rule for pairwise face balance, 36 distinct cells

Require

$$
X\mathbf1=X^T\mathbf1=w,\qquad D X D^T=4\mathbf1\mathbf1^T,\qquad
D X A=D X^T A=2\mathbf1,\qquad A^T X A=1.
$$

This integrates exactly every function of a single whole roll, and all products of scores of the form $c+\sum_i a_i D_{ir}+b A_r$ on the two rolls. Examples are the physical sum, a valuable face appearing twice counted twice, and the flag for any double. It also integrates every symmetrized statistic of at most two out of the four individual dice. **Four times a particular double's value is generally outside this space.** The marginal weight of a single specified double proves the 36 lower bound.

Use faces $0,\ldots,4$ modulo five plus a special face $\infty$. Write $D_i=(i,i)$ in the following construction only, $S_i=(i,\infty)$, $L_i=(i,i+1)$, $M_i=(i,i+2)$. Use $(\infty\infty,\infty\infty)$ once. For each $i$ take these seven pairs.

$$
(D_i,L_i),\ (S_i,L_i),\ (S_i,M_{i+1}),\ (L_i,D_{i+4}),
(L_i,S_{i+3}),\ (M_i,S_{i+4}),\ (M_i,M_{i+2}).
$$

The roll and double counts follow by inspection. Each finite face occurs twice on the other roll paired with finite doubles. The special face occurs twice against its own double. For finite cross-roll face pairs, tally the differences of the two legs modulo five, over the finite dice of the seven pairs at $i=0$. Each difference occurs four times. The five translates give the required matrix. The special-special multiplicity is four and every remaining pair involving the special face occurs four times. This uses the freedom to order each roll internally. It does not construct two orthogonal Latin squares of order six.

## Strong rule, 216 units of mass, from 111 distinct cells

For **every** fixed T roll integrate all face counts and the double flag of F exactly, and symmetrically for every fixed F roll. Thus

$$
X D^T=X^T D^T=2w\mathbf1^T,\qquad X A=X^T A=w .
$$

The total mass of a row is $6w_r$. This integrates an **arbitrary** whole-roll function on either side times any of the above scores on the other. The product of a *particular* first double and *any* second double has probability $1/216$, so 216 is the smallest equal mass denominator possible. Without the equal weight assumption each row still needs at least five cells. For a conditional row the total probability of doubles is $1/6$ and every face has expected count $1/3$. If there is one double, the remaining edges must cover five vertices with the same weighted degree. Three edges cannot do so (a two-edge path would need both edges at full weight). With two or more doubles, at most two remaining edges leave at least two uncovered vertices which would both require a full $1/6$. Thus 105 distinct cells is a general support lower bound. We do not assert it is tight.

Here is a construction using just **111**, sharing physical cells through multiplicity. Think of mixed rolls as the edges of $K_6$. In each of the five standard perfect matchings give its three edges the cyclic order

$$
(i,\infty),\quad (i-1,i+1),\quad(i-2,i+2).
$$

* Match every double with itself once.
* For each mixed roll $e$ write $u,v$ for its cyclic predecessor and successor. For each face $f$ of $e$ include $(ff,u)$ and $(v,ff)$ once.
* Include $(e,u)$ twice, $(e,e)$ and $(e,v)$ four times each.

Every mixed T row then contains doubles on both faces of $u$, plus two copies of $u$ and four copies on each of its two disjoint partners. Each face occurs four times. The argument for columns interchanges predecessor and successor. A double row gets its own double and five mixed rolls. Every other face occurs twice, because over the five perfect matchings the two *other* edges contain that face four times, and the cyclic orientation puts it on the predecessor twice. For a finite face this last equality follows by translation and the displayed order, or by enumerating the five matchings for face zero and for $\infty$. The argument for a column follows by reversing orientation. This is a property of this orientation. An arbitrary choice of orientations need not have the required balance.

For smaller errors, retain the 66 cells involving at least one double. Replace the mixed-mixed block by ten unweighted edges for each mixed row, with multiplicity allowed. Encode the 15 mixed edges by A through O in lexicographic order with $\infty$ last. Use the following three words at $i=0$ for the three edges of that matching and simultaneously rotate both labels for other $i$.

| Distinct | First | Second | Third |
|---:|---|---|---|
| 161 | AABBHHNNOO | BCHHIIJJKM | BDEEFFJMNN |
| 201 | ABCDHHILNO | ADFGIJJKMO | BCEEFGKLMN |

Each triple satisfies the two matrix equations.

## Exact second moments and sharp constants

Randomly and independently relabel the six faces of each player's whole schedule, uniformly. Use the same resulting cells for both plans. The mean of the sample average is exactly $p^T f p$. Indeed the only orbits of a roll are doubles and mixed. The marginal and double-double equations give all four correct orbit masses. This unbiasedness is for a fixed integrand selected before randomization.

Let $\mathcal H$ have weights $p$ on the 21 rolls. It has the following orthogonal coordinates. Unit directions $a$ with $\sum a_i=0$ refer to the Euclidean norm in six dimensions.

| Name | Dimension | Orthonormal coordinates or description |
|---|---:|---|
| 1 | 1 | Constant |
| $Z$ | 1 | $(6A_r-1)/\sqrt5$ |
| $U$ | 5 | $\sqrt3\sum_i a_i D_{ir}$ |
| $V$ | 5 | $\sqrt{54}\sum_i a_i(1_{r=ii}-D_{ir}/6)$ |
| $W$ | 9 | Zero on doubles, mixed edge weights summing to zero at each vertex |

For example the raw centered diagonal score has squared norm $1/36$. Its projection on the unscaled additive face score has coefficient $1/6$ because the cross moment is $1/18$ and the additive norm squared is $1/3$. This gives $V$ and the normalization. One explicit redundant frame for $W$ is $\sqrt{18}(I-E E^T/4+J/10)$ on the 15 mixed edges, zero elsewhere, with $E_{ei}=1_{i\in e}$ and $J$ all ones. Indeed $E^T E=4 I+J$.

**Variance formula.** Use basis matrices $B_i$ with these columns and define

$$
F_{ij}=B_i^T\operatorname{diag}(p) f\operatorname{diag}(p) B_j,\qquad
K_{ij}=B_i^T X B_j/N.
$$

Ignore blocks with a constant index because their error is zero. Group each index by type $\{Z\},\{U,V\},\{W\}$. Within any pair of types form a matrix $G$, with rows indexed by their pairs of copies, by

$$
G_{ij,kl}=\frac{\langle K_{ij},K_{kl}\rangle_F}{d_i d_j}.
$$

Then the variance is exactly the sum of $G_{ij,kl}\langle F_{ij},F_{kl}\rangle_F$ over these blocks and indices. In particular the largest eigenvalue across these small matrices is a **sharp** bound multiplying the squared $L^2(p\otimes p)$ norm of the nonconstant interactions (subtract both main effects and restore the grand mean).

*Proof.* On the six vertices a matrix commuting with every permutation is constant on and off the diagonal. On the centered subspace it is a scalar. On edges a commuting matrix depends only on the intersection size of two edges. It lies in the span of $I,J,E E^T$, and hence acts as a scalar on $W$. A map between vertices and edges invariant under relabelings depends only on incidence, so its projection between the centered vertex action and $W$ is zero. Constant components decouple by averaging. The $U,V$ actions are identical using the same centered vertex basis. Therefore averaging an outer product of rotated vectors over one permutation gives zero between different types, and the dot product divided by dimension times identity within a type, by taking traces. Apply twice, independently on the two sides, and expand the squared integration error. The resulting quadratic form on the copy indices acts identically at every internal coordinate. Choosing a single coordinate with copies proportional to a top eigenvector attains the bound. This also proves the formula without an irreducibility assumption from representation theory.

For the 36 schedule the nonzero diagonal coefficients are

| Block | Squared-error coefficient |
|---|---:|
| ZV, VZ, UV, VU | $1/20$ |
| ZW, WZ | $1/36$ |
| VV | $1/80$ |
| UW, VW | $5/108,\ 23/2160$ |
| WU, WV | $1/27,\ 73/2160$ |
| WW | $1/48$ |

The only nonzero off-diagonals are UW–VW and WU–WV and their transposes, respectively $+1/\sqrt{23328}$ and $-1/\sqrt{23328}$. The two-by-two determinant tests give a maximum eigenvalue of **1/20**. This is optimal among 36 equal cells obeying all the small-rule moments. For any such rule, in the ZV block the additive term vanishes. There is just one doubly doubled cell, so the normalized error along $Z\otimes V_a$ is $(6\sqrt{54}/(36\sqrt5))a_i$ where $i$ is the selected F double. Its random squared mean is $1/20$. The same worst-case lower bound applies to mixtures of such rules, by averaging over unit directions. Some directions have more variance than under iid sampling.

For 216, all blocks touching a constant, U or Z vanish. The double-double block of any such rule is a permutation, so $K_{VV}$ is $54/216$ times an orthogonal operator in dimension five. The VV coefficient is **1/80**, unavoidable. Again even mixing schedules cannot beat this floor in worst-case risk by taking a trace. All three displayed rules have VW and WV coefficient $1/144$. Their WW coefficients at supports 111, 161 and 201 are respectively $5/144,125/11664,5/1296$. Thus **both larger rules are minimax** under the strong moment requirements at denominator 216. The smaller rule trades off more WW risk against fewer evaluations.
