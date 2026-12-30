# Balanced triples of backgammon rolls

Let $R$ be the 21 unordered rolls. A double has multiplicity $m_r=1$ and a mixed roll has $m_r=2$. For $f:R^3\to\mathbb R$ the full average uses $21^3=9{,}261$ values. We seek a positive rule

$$
Qf=\frac{1}{1296}\sum_{i,j,k} x_{ijk} f(i,j,k)
$$

with each pair projection equal to its product law. For example, $\sum_k x_{ijk}=m_i m_j$. The other two conditions follow by cycling the indices. Summing over a further coordinate gives the exact single-roll probabilities. By linearity the rule integrates every sum of functions of at most two coordinates, including overlapping pairs.

## The sharp bound for pair balance alone

Write D for a double and M for a mixed roll. At a supported point of mass $x$ with three pair targets $a,b,c$, nonnegativity implies $x\le\min(a,b,c)$. Charge the point $x(1/a+1/b+1/c)/3$. Each cell in each pair grid contributes a third, so the total charge is 441.

The difference between one support point and its charge is at least

$$
x\left(\max(1/a,1/b,1/c)-\frac{1/a+1/b+1/c}{3}\right).
$$

This excess is at least $x/12$ for DMM, $x/3$ for DDM and zero for the other types. In each grid the mass on opposite types is $2\cdot6\cdot30=360$. A triple of mixed types occurs in exactly two such projections. The total DMM and DDM mass is therefore 540. Every rule has at least $441+540/12=486$ points. Equality forces zero DDM mass.

## Attaining 486

Number the doubles modulo six. Index the mixed rolls by $(g,a)$ with $g$ modulo five and $a$ modulo three.

| Type | Construction | Points | Mass each |
|---|---|---:|---:|
| DDD | $i+j+k=0$ modulo six | 36 | 1 |
| DMM and its two rotations | Use the same mixed group twice and $a+b+d=0$ modulo three for double $d$ | 270 | 2 |
| MMM | Choose distinct groups $g,h$. The third group is $(g+h)/2$ modulo five and its second index is $-a-b$ modulo three. | 180 | 4 |

The first rule fills each DD pair once. The second fills each DM pair once and each same-group MM pair twice. In the third rule any two group indices determine the missing index, which differs from both. This fills the remaining MM cells once.

## The additional constraint in x1

Every minimum pair-balanced rule puts mass 36 on DDD, since all DD mass must then lie there. Independence requires mass $1296/6^3=6$. Relabelling faces alone preserves this discrepancy.

Choose one double and one mixed label on each axis. On this binary cube subtract one unit from DDD and each DMM corner, and add one unit to each DDM corner and MMM. Each fixed pair sees two opposite changes. Thus every pair projection is preserved. The [x1 rule](../../x1/one_point/data/balanced.csv) uses 30 such exchanges while maintaining nonnegativity. Its support has 516 points. The resulting masses are

| Pattern | Mass for each orientation | Independent probability |
|---|---:|---:|
| DDD | 6 | $1/216$ |
| DDM | 30 | $5/216$ |
| DMM | 150 | $25/216$ |
| MMM | 750 | $125/216$ |

For independent uniform face permutations on the three axes, every point becomes uniform within its pattern. Since the pattern masses are exact, $\mathbb E[Qf]=\mathbb E[f]$ for each fixed integrand. Sharing a permutation across alternatives preserves this identity for a fixed difference. The maximum of several random estimates can still be biased. A fixed seed makes one realization reproducible.

The [sharp support theorem](Compact.md) gives a different 509-point construction with exact pattern masses. Its bound on support does not determine the error for a particular function.
