# One-sided profiles and opponent-specific utilities

Three functions encode different constraints on the finishing time.

* F is an upper bound at each deadline. Even if it is exact at every
  deadline, a single policy need not attain it at every deadline.
* Each G is a lower bound on the CDF of **one feasible policy**. Its
  values from different turns can safely appear in the same dot product.
* R optimizes the expectation of a fixed utility of the finishing time.
  Its optimal policy may change with elapsed time even if the current
  checker layout is the same.

The starting point is Atkeson’s commitment bound. The [move certificates](Move-certificates.md) give the information argument.

## Construction

Include the empty board, with all its CDF values one from turn zero.
For each increasing pip layer and live x define, before outward rounding,

    F_x(t) = Σ_r w_r max_{z in M(x,r)} F_z(t-1) / 36
    G_x^j(t) = Σ_r w_r G_{s_j(x,r)}^j(t-1) / 36.

The successor s_j is fixed for each layout, roll and policy, independent of
t. Consequently the second expression is a feasible-policy recursion.
The first is an upper relaxation by induction even if the opponent can
react to our play. Choices for policies 1 to 5 minimize the child cost

    Σ_{t=0}^{h-1} 2^{p_j(t)} (1 - G^j(t))

where, writing a=min(60,t), the powers are 0, a, 60-a, floor(a/2) and
floor((60-a)/2). Policy 1 targets
the expected number of turns. A rounded input can change a policy choice,
so do not infer that this lexicographic tie break always attains the true
minimum. Policies 6 and 7 maximize the CDF lexicographically starting at
the earliest or latest deadline. Ties use increasing (pips, packed board).
Bounds depend only on feasibility. Larger banks of policies can only
improve the direct guarantee, provided the same initial policies are used.
