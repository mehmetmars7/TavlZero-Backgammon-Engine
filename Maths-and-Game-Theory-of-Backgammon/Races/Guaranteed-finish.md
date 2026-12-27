# The first guaranteed turn in a pure race

Take only the live checkers of one player, at positive distances $d_i$ from their own tray. A separated race has no bar, blocks or contact. Players make complete legal plays, bringing all men home before bearing off, allowing overshoots from the farthest point and using the required number of dice. A nonempty position always permits a play of any single die. Dice are fair and independent.

The [earliest possible finish](Exact-play.md) and [longest legal duration](Duration.md) bound the range of possible finishes. A different quantity governs certainty. Let $F_x(t)$ be the greatest probability of completing layout $x$ in at most $t$ future own turns and $g(x)=\min\{t:F_x(t)=1\}$. This argument derives a closed formula for $g$. The proof applies to the empty board with $e=g=h=0$ and to any number of live men under the same movement rules.

## Theorem 1

Define

$$
\begin{aligned}
P &= \sum_i d_i, &
U &= \sum_i \lceil d_i/2\rceil,\\
D &= \sum_i \left\lfloor\frac{\max(0,d_i-6)}2\right\rfloor,&
A &= \#\{i:d_i\ge3,\ d_i\text{ odd}\},\\
W &= \max\left(0,\left\lfloor\frac{D-A+1}3\right\rfloor\right),&
L &= U+W.
\end{aligned}
$$

The first guaranteed turn is

$$
\boxed{g(x)=\max\{\lceil P/3\rceil,\ \lceil L/2\rceil\}.}
$$

Repeated rolls of 1–2 attain this worst case against a player trying to guarantee an early finish. The theorem does not prescribe how to maximize winning probability when the race is undecided. Evaluating the formula takes one pass over the distances and constant space.

The extra term $W$ matters. For $x=(10,1,1,1,1,1)$, $P=15,\ U=10,\ D=2,\ A=0,\ W=1$. Both naive lower bounds give five. A 1–2 cannot reach home, so its 1 must move the 10 or the 8 and uses none of the ten units of $U$. Six turns are needed for certainty. The term accounts for the restriction on bearing off while outside.

An equivalent formula uses the single additive term

$$
S=\#\{i:d_i=1\}-\sum_i\min(3,\lfloor d_i/2\rfloor).
$$

Then

$$
g(x)=\max\{\lceil P/3\rceil,\lceil U/2\rceil,
                    \lfloor(2P+S+4)/6\rfloor\}.
$$

Indeed $3U+D-A=2P+S$ point by point, and for integer $q$, $\lceil\lfloor q/3\rfloor/2\rceil=\lfloor(q+3)/6\rfloor$.

### Proof of the lower bound

A roll of 1–2 spends at most three pips. We prove that it decreases $L$ by at most two in either order.

* A 2 decreases $U$ and $D$ by at most one each. It never increases $A$.
* A 1 on an odd point at least three decreases both $U$ and $A$ by one, keeping $D$ fixed. Together with the 2, this cannot decrease $D-A$, hence cannot decrease $W$.
* A 1 on point 1 decreases $U$ by one. This bearoff requires all men home. Even if the 2 moved first, $D$ was at most one before this turn, so $W$ was zero.
* A 1 on an even point keeps $U$ fixed, decreases $D$ by at most one and increases $A$ by at most one. The two dice together can therefore decrease $D-A$ by at most three, so $W$ drops by at most one.

The same bounds hold for a final turn ending with unused dice. Thus any strategy on the positive-probability sequence of 1–2 rolls needs at least the stated number of turns.

### Proof of the upper bound

Write $k=\max\{\lceil P/3\rceil,\lceil L/2\rceil\}$. We exhibit a play for every roll that finishes or leaves $P'\le3(k-1)$ and $L'\le2(k-1)$. A terminal leaf is feasible if one die already wins, regardless of which order is required to use both dice or the larger die. In every other case all dice are playable. Induction on $k$ concludes the proof.

1. **All men on point 1.** Remove as many men as possible. Here $k=\lceil P/2\rceil$. Every unfinished turn removes at least two men.
2. **Both dice at least 2, including doubles.** Play from the farthest point on each use. Each die decreases $U$ by at least one, and $W$ cannot increase. Indeed while $D>0$ the farthest distance is at least eight, so $D$ drops by at least one and $A$ by at most one. When $D=0$ it remains zero. Outside case 1 the first die spends at least two pips and the second at least one.
3. **Double 1.** If the farthest point is at least four, spend all four on that man. $U$ decreases by two and $D$ cannot increase. While $D>0$ that man starts at least eight away, so $A$ is unchanged. If $D=0$, $W$ stays zero. If all points are at most three, finish the farthest man and repeat until all four 1s are used or the game ends. The four uses decrease $U$ by at least two, since the first, third, etc. on an odd man and second on a two each spend a unit, and a completed checker costs at most two dice per unit. More explicitly a first man on three already spends two units, a first man on two leaves at least one unit spent by the next two plays, and case 1 covers the rest. Here $W=0$.
4. **A 1 and a die $b\ge2$, with $A>0$.** If there is an odd distance at least nine, spend the 1 on it and $b$ on the resulting even point at least eight. Otherwise spend the 1 on any odd distance at least three and, if $D>0$, use $b$ on a distance at least eight, necessarily even. In either construction with $D>0$, the 1 spends a unit of $U$ and loses one odd source, while $b$ spends at least one unit and decreases $D$ by at least one without losing any odd source. If $D=0$, simply use $b$ on the farthest remaining point. A checker at distance at least two remains after the 1. In all cases $W$ cannot increase and at least three pips are spent.
5. **A 1 and $b\ge2$, with $A=0,D\le1$.** All men are on even points or point 1, with at most a single outsider on eight. Use $b$ on the farthest man, bringing everyone home. If an initial 1 exists, take it off. This spends two units of $U$ and at least three pips, with $W=0$. If no initial 1 exists then $U=P/2$ and $W=0$. Use the 1 anywhere. At least one unit of $U$ and three pips are spent, or the game ends. Since $P/2\le3k/2<2k$ for $k>0$, we had $L\le2k-1$ to begin with, so one unit suffices.
6. **A 1 and $b\ge2$, with $A=0,D\ge2$.** First move an even man at least eight with the 1. This keeps $U$ fixed, decreases $D$ by one and increases $A$ by one. If $b=2$, use it on a man at least eight, which still exists since $D\ge1$ after the 1. This lowers $D$ by another one and keeps $A$ fixed. Thus $D-A$ falls by three. The initial $W\ge1$ falls by one and $U$ falls by one. If $b\ge3$, spend it on the new odd point of at least seven. That decreases $U$ by at least two, with $D$ no larger and $A$ no smaller than at the start. In both cases at least three pips are spent.

These cases exhaust the rolls and layouts. $\square$

One consequence used below is that **every** legal individual die weakly decreases $g$. Neither $P$ nor $D$ increases, $A$ drops by at most one, and a drop in $A$ requires a drop in $U$ of at least one, covering any increase of $W$. This does not say every roll decreases $g$ strictly for every legal play.

## Corollary 2. Positive deadline mass has no gaps

For live $x$, the increments $F_x(t)-F_x(t-1)$ are strictly positive exactly on the integer interval $[e(x),g(x)]$. Here

$$
e(x)=\left\lceil\frac{\sum_i\lceil d_i/6\rceil}{4}\right\rceil.
$$

Each die reduces the numerator by at most one and repeated double sixes achieve it. Outside home, move an outsider. At home remove the farthest man. Thus $F_x(e(x))>0$ and every successor $z$ has $e(z)\le e(x)$.

Induct on pip total. Take $e(x)\le t<g(x)$. In the recursion for $F_x(t)$ some roll has maximum $F_z(t-1)<1$. Pick a maximizing successor $z$ there. It is live, $e(z)\le t$ and $g(z)\ge t$. By induction, $F_z(t)>F_z(t-1)$. That roll's contribution to $F_x(t+1)$ strictly increases, and none decrease. The endpoints follow from the definitions. $\square$

## Corollary 3. Exact classification of certain wins and losses

With $x$ on roll and both sides live,

$$
\begin{aligned}
V(x,y)=1 &\iff g(x)\le e(y),\\
V(x,y)=0 &\iff g(y)< e(x).
\end{aligned}
$$

The forward directions follow by contradiction. If $g(x)>e(y)$, then repeated 1–2 for $x$ and repeated 6–6 for $y$ force a win for $y$ playing to finish early, with positive probability regardless of $x$'s adaptive choices. If $g(y)\ge e(x)$, the reversed dice sequences force a win for $x$. The backward directions use a guaranteeing strategy for the winning side. After a known move, replace $V(x,y)$ by $Q(z,y)=1-V(y,z)$, so $Q=1$ iff $g(z)<e(y)$ and $Q=0$ iff $g(y)\le e(z)$.

Use $g$ for these certainty tests. The rational denominator of an arbitrary remaining game still needs a bound on **all** legal durations such as $h$, since an optimal player may choose to risk a longer game.
