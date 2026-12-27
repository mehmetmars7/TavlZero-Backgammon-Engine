# Termination and a sharp additive certificate

Consider two finite sets of up to 15 men including both bars. A point cannot contain both colours. Exclude the impossible state with both players barred and both home boards fully closed. That state cannot be reached from a legal game. A player still on the bar after moving could only have entered checkers, so cannot have closed its home board that turn. To put the other side on the bar by such a play it must have found an unmade point in the other home board.

McMullen's argument, as described by [Zare](https://bkgm.com/articles/Zare/BackgammonEnds.html) and [Charmoy](https://bkgm.com/articles/Charmoy/BackgammonEnds.pdf), uses the fact that repeated rolls can force termination. Charmoy §7 discusses 3–6 and gives 6,008 rolls from a specified board and 54,064 with the same word for every board. We refine the potential and the handling of positions where both sides are barred. An important detail in adapting the argument is that bearing off a man from distance 1 need not spend three actual pips.

## A minimax problem with 25 variables

Look for the smallest maximum weight of any checker in an additive potential decreasing by at least one **per played die** on any 3 or 6, even after a hit. Use zero off, positive weights on 1 to 25 and no board-specific terms. Write $u_d$ for the weight of a man at distance $d$ to his tray. Put $t=\max(0,d-a)$ for $a\in\{3,6\}$. A sufficient system is

$$
u_d\ge 1+u_t+\mathbf1_{t>0}\max(0,u_{25}-u_{25-t}).
$$

It is also necessary for the elementary problem allowing both quiet and hitting single steps. This local problem intentionally ignores the other die. The term with a positive part charges exactly the worst reset at that landing. Importantly, a landing on a man already hit earlier in the turn cannot cause a second such reset.

**The optimum is 44.** Here is an integer witness with $u_{25}=9$.

$$
u_{1+3k}=1+k,\qquad
u_{2+3k}=9+k,\qquad
u_{3k}=8+k+\binom{k}{2}\quad(k\ge1).
$$

Take only indices 1 through 25. On the first progression the victim, if any, is on a multiple of three and already worth at least nine. On the second it is on the second progression and again worth at least nine. On the third progression, moving from $3k$ to $3(k-1)>0$ drops $k$ and can add at most $k-1$. Moving six drops at least as much as required, since the pair of inequalities for two threes implies the one for six even when the intermediate point is blocked. Bearing off drops at least one.

Conversely $u_{22}\ge8$ by eight quiet threes. Considering entry with a three and a hit on the victim's three gives $u_{25}\ge1+u_{22}+u_{25}-u_3$, hence $u_3\ge9$. The quiet path from 25 gives $u_{25}-u_{25-3j}\ge j$. So for $k=2,\ldots,8$, a three from $3k$ hitting the corresponding victim gives $u_{3k}\ge u_{3(k-1)}+k$. Thus $u_{24}\ge9+2+\cdots+8=44$. This lower bound is specific to the normalized additive step certificate. It says nothing about the shortest forcing word.

## Why passes cannot spoil the argument

A **jam** means both sides on the bar and both having made their own three and six. Outside a jam at least one side can play part of a 3–6. If one player is on the bar and blocked on both entries, their unbarred adversary can play six to three. If neither is barred, an all-home player can use a six. Otherwise a farthest man unable to move with either die faces two enemy stacks three apart. The other side can move between these stacks with a three. If both are barred, absence of a jam gives an open entry. This argument proves availability of some move, not permission to ignore the other die.

A jam cannot newly arise on 3–6. An active player still barred must have made only entries. Hitting an unbarred rival on entry requires that rival's three or six to be unmade, and moving while both barred cannot create missing home points. A pass changes nothing.

If the sum of weights is $W$, any two consecutive 3–6 turns outside a jam cost at least one while play continues. Both live sides together require weight at least two. Thus $2(W-1)$ consecutive 3–6 rolls suffice. In particular, for $N$ live men at most $2(44N-1)$ suffice. For $N\le9$ a jam would require at least ten men and is impossible. This proves a uniform exit path in all the material layers without a reachability test.

## A bound independent of the checker layout

Use $S$ for 2,638 consecutive rolls of 3–6. From any non-jam start this suffices. In a jam each side has at most eleven men barred. At least one player has an available entry die $d\in\{1,2,4,5\}$. Give this player three double-$d$ turns, interleaved with 3–6 for the rival. Until the chosen player's bar empties the rival must pass, and the entry remains available. Thus the bar empties at least once. These six turns work in either order of seats. They cannot finish in a jam, by the following detail.

After the first clearance, before each remaining double-$d$ there have been at most two intervening rival rolls of 3–6 in total. They can have created at most four new bar men on the chosen side. A legal double-$d$ entry must then empty that bar, since the entry point stays open for all remaining copies. A blocked double is a pass. A jam can neither be created by such a pass nor by a 3–6. This proves the six-turn claim even if the first clearance occurred on the first double.

Consequently **2,644 rolls suffice with a word chosen from the initial position**. The probability of seeing a suitable one is at least $(1/36)^3(1/18)^{2641}$, using the three doubles only in case of a jam. A **single common word of 23,790 rolls** works regardless of the initial board. Begin with $S$. Then for each of eight player/die pairs in a fixed order give the six-turn trial and follow it with $S$. Either the game was already over, the probe was unavailable and the jam remained unchanged, or the game must end during that trial or the following $S$. The sequence works even if moves depend on the entire dice tape.

For nonanticipating strategies, conditional survival over successive blocks is at most geometric with the indicated positive block probability. A fixed boundary reached earlier can only help. For fair independent rolls, the ordinary Bellman operator applied for one block is therefore a strict sup-norm contraction, by bounding the influence of arbitrary leaf payoffs by the maximal surviving mass. Its unique fixed point also solves the one-step equation by commutation, and iteration converges. Finite maxima give deterministic stationary optimal play. Fixing such policies leaves a transient rational linear system, so the values are rational. None of these facts implies a small denominator or a cheap full-game calculation.
