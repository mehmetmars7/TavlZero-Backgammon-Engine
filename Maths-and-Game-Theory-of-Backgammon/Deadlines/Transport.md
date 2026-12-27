# Optimal signed transport at two plies

This is a specialization of the direct comparison operator in *Race Certificates* and the transport idea in *Race Equations*. The payoff is a signed probability difference. The depth limit is exactly two turns after the move under consideration. At the cutoff a live race has interval [0,1], a terminal race has its exact value, and identical states cancel. More informative scalar or structural bounds change the operator and can improve the answers below.

## Definitions and theorem

Write $V(y,w)$ for the win probability with y rolling next against w. Write $M_y(r)$ for the set of resulting layouts on ordered roll r. A winning roll has the empty layout in this set even if other plays keep the game alive. Let $a_y$ be the proportion of the 36 ordered rolls that win immediately.

Make a bipartite graph with **nonwinning** rolls for y on the left and **nonwinning** rolls for t on the right. Draw an edge from r to s when $M_t(s)\subseteq M_y(r)$. Define $k(y,t)$ as maximum matching size divided by 36. Two copies of the same unordered roll are separate vertices. This directed quantity can differ under reversal.

Let $L_d(P,Q)$ denote the lower certificate for V(P) minus V(Q) with d turns of comparison. For all four layouts live,

$$
L_2((y,w),(t,z)) =
    a_y-1 + a_z(1-a_t) + k(y,t)k(z,w).
$$

The first two terms are exactly the difference of the two scalar endpoints at depth two. The last term measures every improvement from cancellation and optimal transport at this depth.

For a decision after which **the same opponent y** will roll, $Q(z,y)=1-V(y,z)$ if z is live and 1 if z is off. For live z and w this gives

$$
Q(z,y)-Q(w,y)\ \ge\
L_2((y,w),(y,z))=(1-a_y)(a_z + k(z,w)-1).
$$

Thus one can certify weak optimality against w for every y by covering every nonwinning roll of z. This bound cannot be strictly positive for live leaves. With z off and w live the lower bound is $a_y$. With w off and z live it is $(1-a_y)a_z-1$. Two finished leaves give zero. In all cases the upper bound is the negative of the swapped lower bound. Each direction gets its own transport.

## Proof

A state switching players negates the direction of the comparison. Write $P_r$ and $Q_s$ for sets of next states after forced ordered rolls on the two sides. A terminal carries a single dummy successor with complementary value. Use the conditional lower bound

$$
C_d(r,s) = \min_{b\in Q_s}\max_{c\in P_r} L_{d-1}(b,c).
$$

This bounds the difference of the conditional optimum probabilities because with exact payoffs the two terms separate. Averaging the conditional differences with any coupling of the two uniform marginals gives the same true difference. Choose the coupling maximizing the averaged lower bound. A permutation suffices by integrality of bipartite assignment. Equivalently, every doubly stochastic matrix is a convex combination of permutations.

For one turn of comparison with both races live, the terminal payoff at the cut is zero or minus one. In a cell of ordered rolls the lower bound is zero precisely when the first roll can win immediately or every second reply can be matched by an identical first successor. For nonwinning first rolls the latter requires nonwinning second rolls, identical opposing layouts, and menu inclusion. Hence

$$
L_1((z,v),(w,u))= a_z-1 + [u=v] k(z,w).
$$

To attain this score, take a maximum matching of the nonwinning rolls and then pair all immediately winning first rolls with unused columns. There are enough unused columns because the matching has at most $36(1-a_z)$ edges. Fill any remaining pairs arbitrarily.

For two turns, examine the first rolls of y and t. In a pair of nonwinning rolls, the minimizing player picks a leave v of t, and the maximizing player picks a leave u of y. The one-turn formula awards a bonus $k(z,w)$ iff every choice of v can be met by u equal to v. This gives the lower payoff in all four cases.

| y roll | t roll | Conditional lower payoff |
|---|---|---|
| winning | winning | 0 |
| winning | nonwinning | $a_z$ |
| nonwinning | winning | $-1$ |
| nonwinning | nonwinning | $a_z-1+[M_t(s)\subseteq M_y(r)]k(z,w)$ |

For example when y can win and t cannot, taking the win gives $a_z$, the one-turn lower bound for the opposing continuation versus zero. Any pair of live replies gives a nonpositive bound. When t can win the minimizing player can force comparison with the corresponding terminal.

Ignoring the bonus, every cell equals minus the indicator that y cannot win plus $a_z$ times the indicator that t cannot win. Its average is fixed by the marginals. The entire remaining optimization is a maximum-cardinality matching of the nonwinning roll graph for y and t. This proves the general formula. For t equal to y, the identity matches every nonwinning roll, proving the common-opponent reduction. The terminal formulas follow by padding the finished game with dummy turns and applying the same cutoff.

The formula for a fixed ordered pair uses two 36-vertex-per-side graphs, at most 21 × 21 distinct set tests per graph, and one matching per graph. With sorted legal menus of maximum size m and N ordered rolls, the naive cost is $O(N^2 m + N^3)$, auxiliary memory $O(N^2)$, plus menu storage. The two graphs can be cached separately. A previously computed pair of counts is enough for any subsequent comparison against a common opponent with known $a_y$.
