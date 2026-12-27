# Sharp support bounds for unbiased three-roll rules

At five plies with the final roll integrated, the correction depends on **three** earlier rolls. We want every two-roll contribution integrated exactly, in every run. The [previous construction](Stream.md) guarantees this after 1,296 paths. Unequal weights and the distinction between doubles and mixed rolls change the answer substantially.

**Theorem.** Consider nonnegative randomized cubature rules on three independent unordered backgammon rolls. Require exact product marginals on every pair in every realization and unbiasedness on every function of all three. The smallest possible maximum support is **509**. The smallest expected support is **508.5**. There is a 509-path rule that also integrates every function of the three double flags exactly in every realization. All required weights are integers divided by 1,296.

### Lower bound

Call a roll D or M. Express all masses in units of $1/1296$. A single path can weigh at most the smallest of its three pair masses. Its maximum is 1 with two or three D, 2 with one D and 4 with none. Let $T$ be the total DDD weight. Pair and marginal balance force the following totals.

| pattern | weight per orientation | maximum per path |
|---|---:|---:|
| DDD | $T$ | 1 |
| DDM | $36-T$ | 1 |
| DMM | $144+T$ | 2 |
| MMM | $756-T$ | 4 |

Therefore the number of positive atoms is at least

$$
T+3(36-T)+3(144+T)/2+(756-T)/4=513-3T/4.
$$

Unbiasedness forces $E T=6$. This proves both lower bounds, including for arbitrary positive real weights. Repeated paths may be merged. No statement here about signed formulas or rules allowed a bias on three-way effects.

### Construction with 509 paths

Index doubles $0,\ldots,5$ and mixed rolls **separately** $0,\ldots,14$. Apply each two-type prescription also to its two cyclic rotations.

1. DDD gets all six permutations of $3,4,5$, weight one.
2. DDM gets each ordered pair of doubles $(x,y)$ unused by DDD. Give it mixed index 2 if both are less than three and unequal. Otherwise use index 0 if $x=y\bmod 3$ and 1 if the residues differ. Weight one. This fills every DD pair. For each double, mixed indices 0 and 1 are completely filled on both sides, as is index 2 when the double is below three.
3. DMM gets a matching for each double. Use the four groups $3{:}5,6{:}8,9{:}11,12{:}14$ of mixed indices. Match within each group by a cyclic shift of $1,1,2,2,0,0$ for doubles $0,\ldots,5$ respectively. For the last three doubles also match 2 with 2. For the last two swap the destinations of 2 and 3. Weight two. This fills every DM pair exactly.
4. MMM gets $(2,2,2)$ with weight two. All remaining cells have weight four. Include $(0,0,0)$ and the three rotations each of $(1,1,2)$ and $(3,3,1)$. For the rest take the undirected edges on the 15 mixed indices, omit all edges inside the four groups of step 3 and omit $(2,3),(1,2),(1,3)$. Partition these 90 edges into 30 triangles and output every permutation of each triangle.

To check step 4, the DMM matchings occupy every directed pair inside each group twice except $(3,3)$, occupy $(2,3),(3,2)$ twice, and $(2,2)$ once. All mixed pairs need weight four in total. After paying the half cell the still needed loops are those at 0, 1 and 3. The three specially designated sets of triples pay these loops and use both orientations of the edges $(1,2),(1,3)$. This leaves precisely the stated undirected graph, with both orientations to pay. Each set of six permutations pays both orientations of every edge of a triangle once per pair projection.

An explicit partition is

```text
( 0, 1,11)  ( 0, 2, 5)  ( 0, 3, 6)
( 0, 4,13)  ( 0, 7,10)  ( 0, 8,14)
( 0, 9,12)  ( 1, 4,12)  ( 1, 5, 7)
( 1, 6,10)  ( 1, 8,13)  ( 1, 9,14)
( 2, 4,11)  ( 2, 6,14)  ( 2, 7,13)
( 2, 8, 9)  ( 2,10,12)  ( 3, 7, 9)
( 3, 8,12)  ( 3,10,13)  ( 3,11,14)
( 4, 6, 9)  ( 4, 7,14)  ( 4, 8,10)
( 5, 6,12)  ( 5, 8,11)  ( 5, 9,13)
( 5,10,14)  ( 6,11,13)  ( 7,11,12)
```

Counts are 96 at weight one, 226 at weight two and 187 at weight four. Here $T=6$, so each flag pattern already has its exact product weight. Permute the labels independently inside D and M on each axis. Every atom is now uniform within its flag pattern. This proves unbiasedness on every table. Optionally permute axes first. Individual path weights are predictable from the design. It is the **sum** that has correct expectation.

### Minimum expected support

With probability $1/6$ use $T=36$, otherwise $T=0$. For the former use the order-six Latin square on DDD and no DDM. For the latter omit DDD and assign mixed index $(x+y)\bmod3$ to every DDM pair $x,y$ and its cyclic rotations. In the first case divide all mixed labels into five groups of three, in the second exclude group zero and use the other four. For DMM use all within-group matches by shift $\lfloor x/2\rfloor$ on double $x$, and cyclic rotations. For MMM use the Latin square with group number $(i+j)/2\bmod 5$ and minor index $(a+b)\bmod 3$ on inputs $(i,a),(j,b)$. Delete all cells where the first two labels have the same group used by DMM. The idempotent group square ensures that this removes exactly the required pairs on all projections. In each case use the maximum weights in the table. Relabel independently as above. These rules have sizes 486 and 513 respectively and the mixture has the required flag law in expectation.
