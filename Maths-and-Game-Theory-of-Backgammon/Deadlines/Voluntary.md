# A compulsory advance can hurt

Let $F_x(k)$ denote the greatest probability of finishing in at most $k$ own rolls. The opponent Y moves next in $Q(x,y)=1-V(y,x)$. All dice here are
fair and independent. A hypothetical extra die is a **test of an
inequality**, never a change to the rules of the player. The
known-roll example below needs no hypothetical dice.

## Three counterexamples

Take Y with five men on point one. Y always takes exactly two or three
turns. Three are required precisely when both initial rolls are
nondoubles, with probability $25/36$. Thus

$$
Q(x,1^5)=(11/36)F_x(1)+(25/36)F_x(2).
$$

This is valid even with adaptation. On a first roll permitting an
immediate finish, X chooses it. Otherwise it selects a child with
greatest chance of finishing in one further roll. This single policy
attains both maxima. Fix Y's roll stream to get the matching upper
bound, since X cannot beat either known deadline. Play on after the
real game ends for purposes of the argument.

**Closer on one coordinate.** Advancing one two to a one in
$(3,2,1,1)$ reduces $Q$ from $8471/11664$ to $2707/3888$.
Both boards have four immediate winners per 36. The optimal counts by
two turns are 1,292 and 1,236 out of 1,296. The drop is
$175/5832$, just over three percentage points. With X rolling first
against three ones, the corresponding $V$'s are $1651/1944$
and $527/648$.

**An extra single die with free choice of play.** Write

$$
A=(6,4^4,3^2),\qquad B=(4^4,3^2,1).
$$

Applying a compulsory five to A allows only B. In either case seven
men need at least two rolls. Finishing on the second requires two
doubles. The number of successful second rolls under optimal play is

| First double | 11 | 22 | 33 | 44 | 55 | 66 | Total |
|---|---:|---:|---:|---:|---:|---:|---:|
| A | 0 | 0 | 3 | 4 | 3 | 4 | 14 |
| B | 0 | 0 | 0 | 4 | 4 | 4 | 12 |

For each first roll enumerate its full legal leaves, and for each
leaf u count those second doubles d with
$\sum_{p\in u}\lceil p/d\rceil\le4$. Each use removes one such unit.
Take the largest count.

The two post-roll scores against
the same Y are $175/23328$ and $25/3888$.

**Removing a checker can hurt at a known legal roll.** Keep Y as above and give X 5–6.

| X before playing | Complete set of legal leaves | Best win probability |
|---|---|---:|
| $(6^2,5,4^4,3^2)$ | A or $(5,4^4,3^2,1)$ | $175/23328$ |
| $(6^2,4^4,3^2)$ | B | $25/3888$ |

The extra five-point checker can be taken off, along with one six.
The other legal leave has eight successful two-turn sequences. After
deleting that checker the five must instead move a six to one.
The loss is $25/23328$, about **0.10717 percentage points**. This
refutes inclusion monotonicity for a specified roll. The roll has been
conditioned on and the two post-roll boards are different. It does
not by itself decide inclusion monotonicity for $V$ or $Q$ with
the **next** dice still unknown.
