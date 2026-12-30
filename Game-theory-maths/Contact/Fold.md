# The two intermediate points lemma

A large search near the opening has a surprising asymmetry. Even if nearly all *boards* differ, the same moving army occurs with many different opposing armies. Precompute a list of outcomes with unresolved hit and block conditions. The list has just **one record per distinct final moving layout and usage priority** over all die orders. This avoids sorting the legal moves at every board.

### The transit lemma

For a moving layout $x$ and a roll, generate all solo prefixes with ordinary bar priority and bearing rules. A record has the remaining moving layout $z$, priority (dice used, sum used) in lexicographic order, and the set $S$ of positive points landed on. The opponent is absent in this construction. The ordinary filter removes paths whose landings meet a block, then takes the best available priority. Only blots in $S$ are hit. Drop from $S$ every point occupied by the mover at the start. An opposing man cannot have started there and can never come onto the playing field during this move.

**Lemma.** At equal $x,z$ and priority, all these reduced sets have the form $M$ or $M\cup\{v\}$ for at most two possible points $v$ outside $M$. For doubles the reduced set is unique.

* For doubles of step $d$, process sources $p=25,\ldots,1$. Given initial and final counts at $p$, the number departing is $x_p-z_p$ plus the number arriving from $p+d$ (zero beyond 25). There is no other possible source of arrivals. Hence all edge flows and all positive landings are unique. Bearing off by an oversized die affects no positive destination.
* For unequal faces, zero or one die used has a unique reduced set. With two dice, every positive final point unoccupied at the start must have been landed on. A further reduced point must be empty at the end. This requires both an arrival and a departure from that point. With two dice there can be at most one such point per trajectory. It must be reached on the first step and left on the second. There is then a unique net deficit source $u$ determined by $x,z$, including for entry or subsequent bearoff. Its intermediate point is $u-a$ or $u-b$ for faces $a,b$. This lists all possibilities, whether the two moves can also be made independently or in another order.

Take $M$ to be the intersection of reduced sets, $V$ the union less $M$, and $D$ the flag that $M$ itself occurs. Taking an intersection can absorb an obligatory intermediate point into $M$. Let $B,H$ be the opponent's block and blot masks, and $A=V\setminus B$. If $M\cap B$ is nonempty emit nothing. Otherwise

* emit $z$ with hit mask $M\cap H$ if $D$ or $A\setminus H$ is nonempty,
* for each $v\in A\cap H$ emit $z$ with hit mask $(M\cap H)\cup\{v\}$.

The list is exact and duplicate-free. Each optional bit is backed by a specific solo trajectory whose other reduced landings are exactly $M$. Distinct hit masks of real blots give distinct resulting opposing layouts, and different $z$ are already distinct. Process priorities in decreasing order and stop after the first productive priority. If none, emit a pass. This handles one-die high-number priority, compulsory full use, bars and oversize payments. None of the prices or the move-order heuristic enters the proof.
