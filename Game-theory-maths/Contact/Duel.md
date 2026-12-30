# Solving an exchange inside a full position

For this note an exchange can have **arbitrarily many turns**, with hits by either player. Keep all legal alternatives, including a play that leaves the exchange immediately. An exit is priced separately. This isolates a part of the difficulty with double-ended contact.

## The state reduction

Use each player's own distances, bar 25, excluding borne-off men. Remove one farthest man from each side to obtain two multisets $A,B$, the **cores**. Write $m=\max A,\ n=\max B$, using zero for the empty set. Keep the physical identities X and Y fixed through the calculation. While material and both cores are unchanged, a state consists only of the two farthest distances $p,q$ and the player to roll. Determine core membership from the **result** of a whole move. Intermediate checker identities are irrelevant. Full compulsory-use and larger-die tests always precede the decomposition.

Stop at a win, separation, a material change, or a change of either core. Pay a specified continuation value there. Include every opposing response. In particular a move changing a core can beat all moves continuing the exchange. The following facts hold for arbitrary fixed core shapes and all legal reachable positions.

**Theorem 1.** Each non-pass menu has at most two distinct continuing children. One is quiet and one hits. If both exist the mover's final army is identical.

*Proof.* No checker borne off on a continuing move. Every play in the menu consumes the same face sum $d$ by the compulsory rules. For X the new farthest man is necessarily $p-d$ since the other pip contribution is fixed. The other side can only stay put or lose men to the bar. To leave its core unchanged it can lose at most one, a unique farthest man. In that case its new distance is 25. This proves the assertion including when checkers share points. A pass has only the reversed child. □

**Theorem 2.** At most

$$
w=(24-m-n)_+
$$

scalar continuation prices suffice to solve the recurrence **within this exchange**, given its exit values. The same prices work on all starting states with these cores in the same physical seats. When the bound is zero only pass elimination and backward induction are needed. The number of external scores required to supply the exit values can be much larger.

*Proof.* Call a pair locked if $p=m$ or $q=n$. A tied farthest man cannot be hit while the cores stay fixed, and his side cannot make an internal positive move. Any internal move in the locked region is quiet, keeps it locked and decreases $p+q$. Thus process it first.

Designate X. Process the remaining pairs by increasing $(p,q)$ lexicographically. A non-pass X move decreases $p$ even if X hits. A quiet non-pass Y move decreases $q$. For a continuing Y hit into an unlocked position, X is now on roll at 25. X's old man was at distance at least $m+1$, so the hit by Y occurred at a Y-distance $j\le 24-m$. The new Y distance $q'$ satisfies

$$
n+1\le q'\le j\le 24-m.
$$

To see why the checker doing the hit ends at the new farthest distance, label one farthest checker at the start of the turn. The old core consists of all the others. After the turn, the new sum of the nearest checkers is at most the sum of the old core checkers' final distances. If even one old core checker moved, this would be strictly smaller than the required fixed sum. Therefore only the labelled farthest checker could have moved and it ends no farther than the hitting point. This also covers locked targets. A hit into the locked region was processed already.

Only the $w$ entries $(25,q',\text{X to roll})$ can now require a guessed price. Each actually deferred target strictly increases $p$ because an already barred farthest X could not have been hit. Solve simultaneous pass equations by substitution, eliminating the two pass probabilities. Permanent bilateral pass cannot occur. □

The crude size bound is $2\cdot25^2=1250$ before physical exclusions and reachability. One can choose the cheaper designation after constructing the reachable graph. A zero-price designation does **not** exclude internal hits. It excludes the need to circulate guesses on that designation's hits.
