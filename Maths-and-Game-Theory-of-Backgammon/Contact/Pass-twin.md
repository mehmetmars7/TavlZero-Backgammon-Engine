# Turn value and the price of contact options

**Use the value of a pass as an accounting device.** Fix both checker layouts, bars and borne-off counts. Let A be the player on roll and B the player who just moved. Let $q_A(x),q_B(x)$ be own winning probabilities with the corresponding player **on roll**. Obtain the other orientation by changing only the turn. No pass is added to legal play.

## What must be true of a contact price

Define the layout value $F$ and signed turn advantage $T$ by

$$
F=(1+q_A-q_B)/2,\qquad T=q_A+q_B-1.
$$

Then $q_A=F+T/2,\ q_B=1-F+T/2$. The feasible region is exactly $0\le F\le1,\ |T|\le2\min(F,1-F)$. The first coordinate complements on renaming the players, the second is invariant. $F$ is A's value when a fair coin assigns the turn. $T$ is the difference in A's value between keeping and yielding it. Do not constrain it to be positive. A forced move can break a point.

For each roll $r$, use the real legal set including compulsory-use priority. Define the gain relative to the pass by

$$
M_A(x,r)=q_B(x)-\min_{a\in L_A(x,r)}q_B(x_a),\qquad
d_A=E_r M_A-T.
$$

A dance leaves the board unchanged and contributes zero to $M_A$. The gain may be negative when a damaging play is compulsory. By subtraction, **$d_A$ equals one Bellman backup minus $q_A$**, including on a forced pass. Interchange A and B for the other equation. At game value, both mean gains must equal the *same* $T$. Agreement of the two gains alone is insufficient. For instance, assigning both players .6 on an interior patch and all its children gives both gains zero and common residual −.2. These statements concern nonterminal states. Hold solved boundaries fixed.

Let $\sigma(t)=1/(1+e^{-t})$. Use the pair $\sigma(u+v),\sigma(-u+v)$ with antisymmetric coordinate $u$ and symmetric coordinate $v$. Every interior pair is representable, by taking the half difference and half sum of the two logits. A zero of $v$ means zero signed turn advantage. Averaging the two orientations as complements would silently impose that constraint everywhere.

### Play pressure and option prices

Split a complete legal menu into quiet contact, hitting contact, non-hit exit, hitting exit. Use +infinity for absent classes and the minimum B price for each present class. Let $z$ be the global minimum, $y$ the best continuing contact price or $z$ if none, and $w$ the best quiet contact price or $y$ if none. Then

$$
M_A=(q_B(x)-w)+(w-y)+(y-z).
$$

The first term includes forced hits and compulsory exits. The last two are nonnegative prices for **additional** options, in that order. An exiting hit is credited to the exit option. This is an explicit nested accounting convention. The convention covers forced hits without assuming a quiet alternative exists.
