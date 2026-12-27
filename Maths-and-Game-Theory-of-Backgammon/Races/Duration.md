# The exact length of a backgammon race

Consider a no-contact race under the usual rules for using both dice, playing doubles four times and bearing off. Let $x=(d_1,\ldots,d_n)$ list the distances of the remaining checkers from their owner’s tray. Define

$$
P=\sum_i d_i,\qquad C=\sum_i\left\lfloor\frac{d_i-1}{2}\right\rfloor .
$$

Here $C$ counts the moves of two pips that can be made while keeping every checker on the board.

**Theorem.** The largest possible number of own turns to finish, over all rolls and legal plays, is

$$
\boxed{h(x)=\min\left\{
\left\lfloor\frac{2P+n+4}{6}\right\rfloor,
\left\lceil\frac{P+n+C}{4}\right\rceil
\right\}.}
$$

Repeated rolls of 1–2 suffice to attain this maximum. The empty board has length zero. The maximum gives a search horizon even when the players optimise their chances of winning.

## Two upper bounds

Track $U=2P+n$ and $W=P+n+C$. On a nonfinal turn every die is playable. A double consumes at least four pips. A turn consuming exactly three pips either bears off a checker or uses a 2 to move a checker forward by two pips, decreasing $C$ by at least one. In all these cases $U$ falls by at least six and $W$ by at least four.

If only two pips are consumed, bearing off two checkers achieves the same bounds. The sole exception is moving a checker from 2 to 1 and then bearing off from 1 with an oversized die. This leaves only ones, so it can happen at most once. The decreases are then five and three.

On the final turn the decreases are at least three and two. Thus any play taking $t$ turns satisfies

$$
U\ge 6(t-1)-1+3=6t-4,\qquad
 W\ge 4(t-1)-1+2=4t-3.
$$

These give the two stated bounds.

## A play that attains a bound

Write $P-n=3q+r$, where $0\le r<3$, and put $k=\min(q,C)$. Roll 1–2 throughout. In the first $k$ turns, distribute $k$ twos among the checkers, assigning at most $\lfloor(d_i-1)/2\rfloor$ to checker $i$. At least $k$ further pips remain above point 1, so assign $k$ ones as well. Play the assigned moves in any order consistent with the dice. No checker passes point 1, so the moves are legal even before all checkers are home.

**If $k=q$**, just $r$ pips remain above point 1. For $r=0$, finish the ones in pairs. For $r>0$, there is one 2, one 3 or a pair of 2s, besides any ones. A single 1–2 can leave exactly $n-1$ ones in each case. The total is

$$
q+\left\lceil\frac{n+\mathbf{1}_{\{r>0\}}}{2}\right\rceil
 =\left\lfloor\frac{2P+n+4}{6}\right\rfloor.
$$

**If $k=C<q$**, the initial assignment exhausts every checker’s capacity for twos. There remain $R=P-n-3C$ checkers on 2 and $n-R$ on 1. On each pair of twos, move one to 1 and bear the other off. If a single 2 remains, move it to 1 and bear one checker off. Finish the ones in pairs. Writing $R=2j+s$ with $s\in\{0,1\}$, the total is

$$
C+j+s+\left\lceil\frac{n-j-s}{2}\right\rceil
 =\left\lceil\frac{P+n+C}{4}\right\rceil.
$$

In each case a legal play reaches an upper bound, proving equality.

## Two players and the sharp global bound

If A rolls first from $x$ against B at $y$, count each player’s roll as one turn. The exact maximum game length is

$$
\boxed{H(x,y)=\min\{2h(x)-1,\ 2h(y)\}.}
$$

A’s turns are odd and B’s are even. Neither can postpone finishing past their own bound. Because play is separated, both can follow the construction simultaneously until the first finishes.

The two farthest distances sum to at most 24, so with at most 15 checkers each we have $P_x+P_y\le360$ and $n_x+n_y\le30$. Adding the first upper bounds gives $h(x)+h(y)\le126$. A game reaching turn 126 would require A to survive 63 turns and B to take at least 63, which would require a sum of at least 127. Hence **125 turns suffice**. Both players with 15 checkers on their respective 12-points attain this bound since each has $h=63$.

With fair independent dice, padding shorter paths with unused rolls shows that every optimal win probability is an integer multiple of $36^{-H(x,y)}$. This follows because backward induction on the finite game admits deterministic optimal moves.
