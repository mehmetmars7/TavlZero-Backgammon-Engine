# A pip spectrum for compulsory shorts

An opponent may be forced to waste part of a roll even with no hit. A hypothetical race player cannot voluntarily do that. [Advancement can hurt](../Deadlines/Voluntary.md), so treating a real waste as an automatic disadvantage needs justification. We derive a test for the first wasted roll at **arbitrary fixed made points**, with an explicit set of possible pip totals. It is cheap enough to use as a feature or part of a rigorous probability bound.

Take 15 men each with furthest distances at most 18. Use Y's own coordinates. Consider permanent opposing points $M$ within reach of Y, $m=\min M\ge7$. First treat each of these points as impassable for landing, allowing jumps. Ignore everything else on the opposing side. Let $y_i$ be the starting locations. For the fixed roll $r$ define

$$
{\cal S}_r(y,M)=\left\{\sum_i(y_i-u_i)\ \middle|\
  u_i\in R(y_i),\ \text{there is no legal full use of }r\text{ from }u\right\},
$$

where $R(s)$ is the set of positions individually reachable by any sequence of dice without landing on $M$, staying on the board. The empty sequence is allowed. Use

$$
R(s)=\{s\}\cup\bigcup_{j=\max(1,s-6)}^{s-1}R(j),\qquad R(s)=\varnothing\quad (s\in M)
$$

with the exception for covered points overriding the recurrence.

This is an **exact set for the stated relaxation**. The $u_i$ are labelled for calculating movement, with unlimited stacking. The earlier rolls are coupled in the real game, so a member of the set need not be attainable on any particular prior roll sequence. Until a first adverse interaction and while contact persists, every earlier move is a downward path in this relaxation. With all prior rolls fully played, the cost is exactly their total pip capacity. A prior bearoff is impossible because the opposing side lies at distances at most 18. Therefore absence of that total from the set rules out a short next roll with these blockers. The same necessity works with a known payment from one or more shortened earlier turns.

## A constant number of states suffices per checker

**Doubles.** For each permitted $u$ take consecutive steps of $d$ as long as the destinations are positive and outside $M$. Stop counting at four. Write $K_d(u)$ for this number. Mark a checker stranded if its maximal path of fewer than four steps ends above $m$. Four or more available positive steps in total suffice, since the steps on distinct men can be concatenated. With fewer than four, full use is possible precisely when all high men can pass below $m$. Then move these men across and spend all remaining dice without obstruction, bearing off if necessary. A stranded high man prevents every bearoff. Thus the failing aggregate has total in $\{0,1,2,3\}$ and the stranded flag. Use **eight** states by summing counts and OR-ing flags, discarding totals at least four.

**Mixed $a,b$.** Label each possible $u$ by the two legal first moves with positive destinations. Discard any candidate with a legal positive two-step route in either order. Merge by OR, discarding whenever the two faces can be played on different men. A further digit takes values 0 (below $m$), 1 (single high man able to pass below $m$ on the first face of some order), or 2 (one high man unable to do so or at least two high men). Merge this digit by addition capped at two. Classes zero and one can always play a full roll, because once all have passed there is no further block. In class two any full play must use two positive steps, since a high man remains after the first step. These are exactly the single- and two-man routes already discarded. Thus keep digit two at the end. At most **twelve** states are needed.

For each aggregate $a$ keep a bit vector $B_a$ of possible pip sums, initially only bit zero for the empty aggregate. Append checker $i$ by OR-ing $B_a\ll (y_i-u)$ into the state for the merged label for each $u\in R(y_i)$. Discard states as specified above. The final union over failing states is exact by induction. A vector of 256 bits suffices. This is a multiple-choice subset-sum calculation with a small state for compulsory play. The larger-die rule cannot affect the question of existence of a full play.
