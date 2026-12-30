# A 216-path design for three and four future rolls

### The exactness target

Roll $r$ has ordered multiplicity $w_r$, one on doubles and two otherwise. The physical dice counts $D_i(r)$ count the two actual faces, and $A(r)$ indicates a double. For any two different time coordinates $s,t$ require in each realized design

$$
\#\{R_s=r\}=6w_r,\quad
 \sum_{R_s=r}D_i(R_t)=2w_r,\quad
 \sum_{R_s=r}A(R_t)=w_r .
$$

These equations integrate every arbitrary function of one complete roll times any linear combination of the face counts and double flag of another. A particular double against the other roll's double flag has mass $1/216$. Thus 216 is the least possible number of equal-weight paths. Also require one occurrence of **every specified triple of axes all doubling**, counting a fourfold double if it occurs. For four axes the fourfold count should average $1/6$ over randomizations.

### Six decks, six tokens each

Use face labels 0 through 5. Deck $i$ contains its own double, then these mixed rolls.

| Deck | Mixed tokens |
|---|---|
| 0 | 12 12 34 35 45 |
| 1 | 03 03 24 25 45 |
| 2 | 04 04 13 15 35 |
| 3 | 14 14 02 05 25 |
| 4 | 23 23 01 05 15 |
| 5 | 01 13 34 24 02 |

Each face occurs twice per deck, and all decks together give the exact ordered distribution. Five decks have a **repeated** mixed token. The repeat is intentional. Take six 36-row blocks. In each time coordinate assign its six decks to the six blocks, once each. Place the six-distinct-token decks in different blocks for the different coordinates. Inside a block arrange for each pair of columns to have the product of their two deck distributions. Then for any token in one column, the other is face- and double-balanced. Summing over blocks gives the claimed equations.

### A collapsed fourth column

Within a block use all 36 pairs $(i,j)$. The third role is $L_{ij}$ for the Latin square given by its rows
`012345 103254 234501 325410 450132 541023`.
For the fourth role choose a coordinate having a repeated token in this block. Assign its four singleton symbols to four disjoint transversals. Here are their column numbers in row order
`023451 132540 204315 315204`.
Assign the duplicated mixed roll to the twelve remaining cells.

Each transversal meets every row, column and Latin symbol exactly once. Its complement after taking all four therefore meets each of them twice. This proves product counts with the other three coordinates. The other roles can tolerate repeated tokens too, simply by giving two of their six symbols the same label. This uses a five-symbol factor with multiplicities $1,1,1,1,2$. The obstruction to two orthogonal Latin squares of order six concerns **six distinct symbols** in both extra roles. Here backgammon's unequal unordered probabilities supply exactly the freedom needed.
