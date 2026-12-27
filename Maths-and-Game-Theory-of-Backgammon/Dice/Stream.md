# A progressive resolution for unequal roll weights

**Theorem.** There is a list of 1,296 three-roll paths, in 36 successive batches of 36, with the following properties.

* Every batch has the exact marginal dice law at every time and exactly one simultaneous double on each pair of axes.
* In each group of nine consecutive batches **starting at batch 1, 10, 19 or 28**, every two-axis projection of its 324 paths has 324 distinct **unordered** pairs. This is as long as such groups can be. The number of mixed-mixed combinations is $15^2$ and every batch needs 25.
* On the first six in each such group, every particular roll is paired with the double flag of each other coordinate in the right proportion. There is one triple double in those 216 paths.
* Over all 36 batches every two-axis projection contains each pair of **ordered** rolls once. The construction projects down to any two rolls too.
* The **same** randomization makes every fixed prefix of whole batches unbiased for an arbitrary integrand. This includes nonlinear interference between the three rolls.

This is a refinement aimed at conditional estimates and progressive spending. The [216-path construction](Packs.md) has different strengths, particularly face balance and a fourth axis. It does not require the following coding.

### Construction

A slot is $(i,h)$ with $0\le i,h<6$. Group 0 has six doubles. Each of groups 1 through 5 contains three mixed rolls, one per $h\bmod3$, in both orders. Give each axis its own independent bijection of doubles to double slots and mixed rolls to mixed labels.

Use independent $z\in\{0,1,2\}$ and bit $e$, uniformly. The symbols $[x]_d$ denote residues in $0,\ldots,d-1$, and $\oplus$ is bitwise exclusive or. Write the zero-based batch number as $a+3m+9r$ for trits $a,m$ and $0\le r<4$. Set

$$
b=[a+m]_3,\qquad u=\lfloor r/2\rfloor,\quad v=u\oplus [r]_2,\qquad
o=[a+b+z]_3+3([m]_2\oplus [r]_2\oplus e).
$$

For $0\le x<6$ define

$$
L(x,d,t,s)=[x+d]_3+3\left(\lfloor x/3\rfloor\oplus t\oplus
\begin{cases}[m]_2&x\bmod 3=0,\\1\oplus[s]_2&\text{otherwise.}\end{cases}\right),
$$

$$
A(x)=L(x,a,u,[2b+z]_3),\qquad B(x)=L(x,b,v,[-2a-z]_3).
$$

For all $i,j$ from 0 to 5 emit slots

$$
(i,A(j)),\qquad(j,B(i)),\qquad(k,A(i)),\qquad k=[i+j+o]_6.
$$

An independent uniform permutation of the three axes is optional.

### Proof

For each fixed batch the three group numbers are pairwise orthogonal. Each of $A,B$ permutes the six indices since it translates the residue and flips the high bit by a quantity depending only on the residue. Hence each axis uses all slots. Fix a pair of group numbers. The residues of the two slot labels are, up to known translations from those groups and $z$,

| groups fixed | residues modulo three up to translation |
|---|---|
| $i,j$ | $a,b$ |
| $i,k$ | $-b,a$ |
| $j,k$ | $-a,-b$ |

These recover $a,b$ and hence $m$. Thus **even discarding both high bits**, each group pair has all nine label pairs once over a pack with fixed $r$. Keeping both high bits now, as $r$ varies the change in those bits relative to $r=0$ is $(u,v)$ for $i,j$. For $i,k$ the value of $j$ flips its high bit by $u\oplus v$ and so the change is $(v,u)$. For $j,k$ both labels use $i$, whose high bit flips by $u\oplus v$, giving changes $(u,v)$. In each case all four possibilities occur.

For the extra 216-path property first consider a mixed roll against a double. With $m$ fixed each residue on the mixed side occurs once as $a$ cycles. For double against double the relevant labels when $i=j=0$ are $A(0),B(0)$, with high bits $[m]_2\oplus u,[m]_2\oplus v$. For $i=k=0$ they are $A([-o]_6),A(0)$. The first has residue $[-b-z]_3$ and high bit

$$
[m]_2\oplus[[2b+z]_3]_2\oplus v\oplus e.
$$

Indeed if $o\bmod3=0$, then $m=[2b+z]_3$ and the two first terms cancel. Otherwise negation flips the high bit, which explains the 1 in $L$. For $j=k=0$ the two labels are $B([-o]_6),A([-o]_6)$ and the corresponding formula for $B$ uses $[-2a-z]_3,u$ in place of $[2b+z]_3,v$. Each residue appears once with each high bit when $m=0,1$. Thus every specified double meets a double once over those six batches. A triple double requires $o=0$, also once since as $a$ varies the low trit runs over all three and the high bit flips with $m$.

For a fixed individual batch a triple double occurs with probability $1/6$ under $z,e$. Single and pair flag counts are already exact. Inclusion-exclusion therefore gives the correct expected count for every pattern of flags. Independent label permutations give the right conditional joint law. Linearity covers any fixed prefix. A data-dependent stopping time, a chosen ranking or a policy using future sampled dice needs separate analysis.
