# Integrating a deeper correction on a fixed policy

Let $P$ be the product law on three future rolls. After fixing the earlier replies to root move $a$, let $b_a(i,j,k)$ be the resulting board at the last step and use a special index $0$ for a branch that has already ended. Work throughout in one player’s probability convention.

Write $D_a$ for the shallower value. Define $\delta_b$ as the signed change contributed by replacing a leaf estimate with its complete final-roll average, so the target is $D_a+P\delta_{b_a}$. Let $z_b$ be any vector calculable at every such board and set $\delta_0=z_0=0$. A component of $z$ can be the probability that a roll permits separation, computed by summing the masses of the qualifying rolls. This is a probability of opportunity. The player might decline the exit.

## Correct the residual

Take a randomized quadrature $Q$ with $\mathbb E Q=P$. Fix $\beta$ before drawing it. Then

$$
\widehat V_a=D_a+P(z_{b_a}^{\mathsf T}\beta)
             +Q(\delta_{b_a}-z_{b_a}^{\mathsf T}\beta).
$$

The difference from $D_a+Q\delta_{b_a}$ is $(P-Q)z_{b_a}^{\mathsf T}\beta$, with conditional expectation zero for every fixed tree and coefficient vector. This identity requires no assumption that the linear predictor is accurate. Only the residual needs costly leaf evaluations.

For two candidates $a,c$ sharing $Q$, set $e=(Q-P)(\delta_{b_a}-\delta_{b_c})$ and $u=(Q-P)(z_{b_a}-z_{b_c})$. The gap error is $e-u^{\mathsf T}\beta$. Its mean square is

$$
\mathbb E e^2-2\beta^{\mathsf T}\mathbb E(ue)
  +\beta^{\mathsf T}\mathbb E(uu^{\mathsf T})\beta.
$$

The minimizing coefficients solve $\mathbb E(uu^{\mathsf T})\beta=\mathbb E(ue)$. A vector in the null space has zero dot product with $u$ almost surely and hence with the right-hand side. A solution therefore exists even if some features are redundant. The optimal predictor for the difference may differ from the two separate predictors of individual values.

## A second calculation chosen after a preview

Suppose two possible evaluations $x,y$ are fixed. Randomize their order with a fair coin. On seeing $x$ first, purchase the second evaluation with probability $p$. The reverse order would use probability $q$, obtained by applying the same rule to $y$. Both rates can depend on the respective preview. If the second evaluation is refused, return the first. If acquired, return

$$
U=\frac{px+qy}{p+q}.
$$

Conditional on the unordered pair, the expectation is

$$
\frac{(1-p)x+(1-q)y+(p+q)U}{2}
=\frac{x+y}{2}.
$$

If $p+q=0$, the purchase event is impossible. This proof also works componentwise for vectors of candidate values. Returning the ordinary average on purchase instead introduces conditional bias $(q-p)(x-y)/4$.

## Scope

The identities preserve an integral for a fixed policy. Reselecting replies after observing the quadrature can change the integrand. Maximization, clipping and discarding an incomplete estimate each need their own argument. For a fixed board and fixed seed the quadrature is deterministic. Unbiasedness refers to averaging over the specified randomization.
