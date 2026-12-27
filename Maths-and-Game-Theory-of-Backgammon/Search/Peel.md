# The variance cost of exact balance

## Sharp finite result

Take an arbitrary fully specified list of $m$ positive probability masses $p_i$, $r$ linearly independent columns of inexpensive statistics $X$ including a constant, and a budget of $k$ expensive prices, $r\le k\le m$. The expensive prices $f_i$ are fixed, with **no** statistical model. A list can be the 21 rolls at a decision, an irregular set of distinct continuations, or a set of future dice schedules. Cheap statistics can include any combination of earlier decisions, trial prices, formation masks, terminal flags and roll contrasts. Allow them to vary by board. A single rule can query the same entries for any number of candidate moves.

**Theorem.** There exists an unbiased, nonnegative, nested random rule $Q_k$ on at most $k$ entries, simultaneously for all those budgets. Every draw integrates the $r$ columns exactly and for every table $f$

$$
\operatorname{Var} Q_k f
 \ \le\
 \boxed{\frac{m-k}{(k-r+1)(m-r)}}
 \ \min_b\sum_i p_i(f_i-X_i b)^2 . \tag{1}
$$

If $m=r$ take all entries exactly. For a vector of prices the analogous **matrix** inequality holds in positive semidefinite order. Thus the statement includes every difference of prices even when many moves are competing. It does not require a prior estimate of the coefficients. The residual is the error of the **best hindsight fit on this one board**. The sampling probabilities use no unknown entries. This is an upper bound proportional to a typically unknown quantity, not a confidence interval computed from the sample.

The boxed factor is **best possible uniformly over $p,X$**, even among unbiased randomized adaptive algorithms allowed to query arbitrary individual entries and report any function of the observations. There is a matching lower bound using only values in $[0,1]$. Some specific dice designs or control matrices can do better.

For $r=1$ this is the familiar without-replacement correction on an equal-mass population. Formula (1) works on unequal masses and arbitrary linear controls. At $k=r$ it reduces to the full residual variance. For large $m$ at most $r-1$ independent observations are effectively spent on guaranteeing exact balance. The rule is particularly helpful if the error of the current shallow score lies mostly in a few known directions with **unknown coefficients**.

## Proof of the construction

### Delete at least one atom

At a current support size $n>k$ use the current positive probability vector $x$ and restrict the same features to its support. The local rank $r'$ may have decreased. Write $h=n-r'\ge1$. Let $H$ have orthonormal columns spanning the orthogonal complement of $\mathrm{diag}(\sqrt{x})X$ in ordinary Euclidean coordinates. Put $b_i=H_{i,:}^{\mathsf T}/\sqrt{x_i}$ so that

$$
\sum x_i b_i=0,\quad \sum x_i b_i b_i^\top=I_h,\quad \sum x_i X_i^\top b_i^\top=0.
$$

All updates of the form $x'_j=x_j(1+b_j^\top z)$ preserve the controls.

For any positive definite matrix $D$, form

$$
l_i=\max_j b_j^\top D b_i,\qquad Z=\sum_i x_i l_i.
$$

For every nonzero row $l_i\ge b_i^\top D b_i>0$. Omit zero rows. Select $i$ with probability $x_i l_i/Z$ and use $z=-D b_i/l_i$. This step has mean zero, stays nonnegative and hits a face of the probability simplex. An atom other than $i$ may disappear. Since $Z\ge\operatorname{tr}D$, the conditional second moment satisfies

$$
E[zz^\top]\preceq
 \frac{D}{\operatorname{tr}D}
 \left(\sum_{b_i\ne0}\frac{x_i b_i b_i^\top}{b_i^\top D b_i}\right)D. \tag{2}
$$

Clipping to the actual first face only improves this upper bound. Simply taking $D=I$ does **not** give the needed worst-case guarantee.

### A contracting matrix equation

Use $D=R^{-1}$ with $R$ the positive definite fixed point of

$$
{\cal T}(R)=
 \left(\sum_{b_i\ne0}\frac{x_i b_i b_i^\top}{b_i^\top R^{-1} b_i}\right)^{1/2}.
$$

The square root is the principal matrix square root. The rows span the space, so this map stays positive definite. It is order-preserving by reversal under inversion and operator monotonicity of the square root. It is homogeneous of degree $1/2$. Thus whenever $e^{-a}R\preceq S\preceq e^a R$ we have the same sandwich for the images with exponent $a/2$. Start at the identity and iterate. The exponents for consecutive iterates decrease geometrically. All iterates stay bounded above and bounded away from zero, and the sum of tail exponents tends to zero. Hence they converge in ordinary matrix norm to a positive definite fixed point, unique by the same sandwich.

At that point the parentheses in (2) equal $R^2$, giving the scalar upper bound $I_h/\operatorname{tr}(R^{-1})$. Multiply the equation for $R^2$ by $R^{-1}$ and take traces to obtain $\operatorname{tr}R=\sum_{b_i\ne0}x_i\le1$. Therefore $\operatorname{tr}(R^{-1})\ge h^2$. This proves

$$
E[zz^\top]\preceq I_h/h^2.
$$

A fixed point is sufficient. One can stop at **any** trial $D$ once (2) itself meets the bound. A Loewner sandwich alone cannot be passed through the three matrix factors as though they commuted.

The change in the mean is $\sum_i x_i f_i b_i^\top z$. The squared norm of its coefficient vector is exactly the residual sum of squares from projecting $\operatorname{diag}(\sqrt{x}) f$ off the local feature space. A one-step update therefore has conditional variance at most this residual divided by $h^2$. This gives the bound for arbitrary price vectors, including those badly aligned with the scores used as controls.

### Why the costs telescope

Iterate, recording at threshold $n$ the new distribution once its support is at most $n$. If a step kills several atoms, record that same distribution at the skipped thresholds. Let $e=f-X\beta$ with $\beta$ a best fit under the **initial** weights, and $\sigma^2=p^\top e^2$ where the square is componentwise. The initial mean of $e$ is zero. At threshold $n$ write $V_n=E(Q_n e)^2$. Conditional on the current distribution, the local squared residual is at most

$$
Q_n(e^2)-(Q_n e)^2,
$$

by choosing the initial slopes and recentering. Since every entry's mass is a martingale in decreasing threshold order and $h\ge n-r$ at a deletion, this gives

$$
V_{n-1}\le V_n+(\sigma^2-V_n)/(n-r)^2.
$$

Consequently

$$
\sigma^2-V_k\ge \sigma^2\prod_{j=k-r+1}^{m-r}(1-1/j^2)
 =\sigma^2\,\frac{(k-r)(m-r+1)}{(k-r+1)(m-r)} .
$$

This proves (1). The matrix version follows by testing all linear combinations, since the projection of each combination is the corresponding combination of projections. Generate the weights **before** pricing, then query in the reverse order, reweighting already purchased prices as the support grows. All changes in price estimates have orthogonal errors across disjoint intervals of the threshold. More precisely the changes themselves are uncorrelated, and $\operatorname{Cov}(Q_j f,Q_k f)=V_k$ for $j\le k$.

### Lower bound including adaptive nonlinear rules

Give $r-1$ distinguished entries total mass $\epsilon>0$ and equalize the other $N=m-r+1$ entries. Use the constant and the distinguished singletons as the controls. For $r=1$ take $\epsilon=0$. A rule with finite relative variance and unbiasedness must give the exact answer on the zero table and on each distinguished singleton. It must therefore query **every** distinguished entry almost surely on the zero table. Otherwise on the missing singleton it could observe the same zeros and give the wrong exact answer.

On the zero table some ordinary entry has query probability at most $s/N$ with $s=k-r+1$. Switch the table to one at that entry and zero elsewhere. The probability of ever querying that entry stays the same because every observation before that query is unchanged. Without the query the estimate is zero. Since its mean is $a=(1-\epsilon)/N$, Cauchy gives variance at least $a^2(N/s-1)$. The optimal squared residual is $a(1-1/N)$. Dividing gives $1-\epsilon$ times (1)'s factor. Send $\epsilon$ to zero. This proves the minimax statement without imposing linearity, nonnegative weights, nonadaptivity or a common support order on the lower-bound competitors.
