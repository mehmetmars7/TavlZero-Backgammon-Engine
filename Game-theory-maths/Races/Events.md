# Comparing random menus by threshold events

This argument gives a way to compare two dice decisions without requiring a **single fixed coupling** to witness the inequality for every possible continuation. It is useful both for recursive dominance and for comparing positions at a search cutoff. The required bit masks fit in an unsigned 32-bit integer. Every double contributes weight one and every other unordered roll contributes weight two.

## Dominance from threshold events

Fix any common compatible opponent. Write $A_r,B_s$ for the two menus of children after each unordered roll. Let $f$ be their still-unknown continuation value in $[0,1]$ from our perspective. For example $f(z)=Q(z,y)$ for a common opponent $y$. An immediate win has value one. Let $a\succeq b$ mean that $f(a)\ge f(b)$ has been proved, possibly by recursion. The probability that a random menu has at least one member of $S$ is $h_A(S)$, and similarly for $B$.

The layer-cake identity gives

$$
\mathbb E\max_{a\in A_r} f(a)-\mathbb E\max_{b\in B_s} f(b)
  = \int_0^1 \big(h_A(S_t)-h_B(S_t)\big)\,dt,\qquad
  S_t=\{i:f(i)\ge t\}.
$$

Every $S_t$ is upward closed under all proved links and contains the terminal win. Any uniform lower bound on the integrand holds for the difference. In particular, if every possible integrand is nonnegative then the first board is at least as good as the second. The test is universal over the common opponents for which all links hold. To propagate a pre-roll inequality to a post-roll inequality, take minima over **the same set** of opposing replies, then expectations. Opponents may choose different replies in the two games.

For one threshold take $F$ to be the mask of $A$-rolls containing an immediate win. For each distinct right child $b$, construct two masks

$$
T_b=F\cup\{r:\exists a\in A_r,\ a\succeq b\},\qquad
 R_b=\{s:b\in B_s\}.
$$

Include reflexivity among the links. Write $w(M)$ for the sum of roll weights in a mask. A valid lower bound times 36 is

$$
\boxed{\min_{M\supseteq F} w(M) -
                   w\left(\bigcup_{b:T_b\subseteq M}R_b\right).}
$$

Indeed, use the actual left-hit mask at that threshold. Every right hit corresponds to some $b$ whose required left hits are a subset of this mask. If $\succeq$ is a preorder on the union of all labels and the terminal win is strictly above all live labels in this preorder, this bound is sharp given just these constraints. Take all the right children with $T_b\subseteq M$, add the terminal win, and take their upward closure. Its left hits are contained in $M$ by transitivity. Its right hits contain all the counted rolls. Assign one to this upward set and zero elsewhere. The same reasoning applies with no terminal label if none is required. Missing comparisons can weaken a certificate without invalidating it.

For a scalar bound, a fixed coupling of the rolls may need to cover **all** right alternatives at once in each paired roll. This can be wasteful. With two equiprobable rolls take $A=\{\{a\},\{b\}\}$ and $B=\{\{a,b\},\{c\}\}$, with $c$ below both $a,b$, which are incomparable. Threshold dominance holds because $\min(f(a),f(b))\ge f(c)$. No assignment of single rolls covers the first $B$-menu. In general, weighted matching implies threshold dominance by looking at the hit event in each matched pair. Threshold dominance need not give a fixed matching.
