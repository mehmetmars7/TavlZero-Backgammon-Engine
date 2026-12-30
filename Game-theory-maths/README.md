# Mathematics of TavlZero

## The value of a checker play

Let $s$ be a position before the roll. For each unordered roll $r$, let $M_r(s)$ be the set of legal successor positions viewed by the next player. Take the successor value to be zero when a move wins immediately. A forced pass still changes the player on roll.

If $V$ is the winning probability of the player about to roll, optimal play in a one-point game satisfies

$$
V(s)=1-\frac{1}{36}\sum_r m_r \min_{t\in M_r(s)} V(t),
\qquad
m_r=\begin{cases}1 & \text{double},\\ 2 & \text{mixed roll}.\end{cases}
$$

There are six doubles and fifteen mixed rolls. The minimum lies inside the sum because a player observes the dice before selecting a move. At a known roll, maximizing the mover’s chance is equivalent to minimizing the opponent’s value on the next turn.

### A bound for a sequence of approximate choices

Suppose a finite search uses the same legal menus and roll weights as a reference calculation. Let the absolute error at every leaf be at most $\epsilon$. Then the two values differ by at most $\epsilon$ at every internal node. Indeed, for two arrays $a,b$ on the same finite set,

$$
\left|\min_i a_i-\min_i b_i\right|\le\max_i |a_i-b_i|.
$$

Complementation preserves absolute error and a probability average cannot increase the largest error. Induction gives the claim. If the estimated winning probability of one move exceeds every rival’s estimate by more than $2\epsilon$, that move is best under the reference calculation.

More generally, allow a local error of at most $\eta_j$ at level $j$ for the same child values. The triangle inequality gives a root error at most $\epsilon+\sum_j\eta_j$. Using only selected moves or a reduced dice rule requires a bound on its own local error. Exact pair probabilities alone give no such guarantee on arbitrary functions of three rolls.

The following chapters develop the proofs, including alternative dice rules and conditional games. The [engine guide](../README.md) describes which choices x1 uses.

## From legal plays to certificates

Start with a separated board. The pip total decreases on every legal turn. Induction then gives a finite value recursion, sharp clocks for completion and a way to compare moves without resolving every value.

- [From the dice to an exact best move](Races/Exact-play.md)
- [Canonical plays and exact local orders](Races/Moves.md)
- [The exact length of a backgammon race](Races/Duration.md)
- [The first guaranteed turn in a pure race](Races/Guaranteed-finish.md)
- [Move certificates from deadlines and regret](Races/Move-certificates.md)
- [Midpoints, worst-case loss and optimality](Races/Midpoint.md)
- [Exact worst-case regret from all available advantage chains](Races/Closure.md)
- [Roll matching as a policy certificate](Races/Roll-matching.md)
- [Comparing random menus by threshold events](Races/Events.md)
- [Denominator bounds from roll multiplicities](Races/Exact.md)
- [A one-sided table with arbitrary outside shapes](Races/Ideals.md)
- [One-sided profiles and opponent-specific utilities](Races/Profiles.md)
- [Exact races at the overlap boundary](Races/Tails.md)
- [Bounding accumulated rounding by two one-sided survival laws](Races/Rounding.md)

## Information and deadlines

Knowing an opponent’s future finishing time changes the set of available strategies. These notes compare what can be achieved under different disclosure rules and give a counterexample to ranking positions by distance alone.

- [A compulsory advance can hurt](Deadlines/Voluntary.md)
- [Conditional disclosure by partitioning the finish events](Deadlines/Packets.md)
- [Revealing a deadline one bit at a time](Deadlines/Progressive.md)
- [Nonanticipation correction from one-sided information](Deadlines/Signals.md)
- [Optimal signed transport at two plies](Deadlines/Transport.md)
- [Optimal clocks for sparse two-sided recursions](Deadlines/Shift.md)

## Hits and contact

A hit can increase the total pip count. Termination and first-return arguments replace induction on pips. The smaller exchange models specify exactly what must be known when play leaves the chosen set of positions.

- [Termination and a sharp additive certificate](Contact/Absorption.md)
- [Solving contact through a boundary of hits](Contact/Hit-boundary.md)
- [The two intermediate points lemma](Contact/Fold.md)
- [Solving an exchange inside a full position](Contact/Duel.md)
- [Reducing repeated hits to a finite system](Contact/Echo.md)
- [Turn value and the price of contact options](Contact/Pass-twin.md)
- [A pip spectrum for compulsory shorts](Contact/Shortfall.md)

## Weighted dice formulas

The 516-point rule in x1 preserves every pair law on three rolls. The 486-point minimum for pair balance and the 509-point bound for randomized unbiased rules solve different optimization problems.

- [Balanced quadrature for two successive rolls](Dice/Quadrature.md)
- [Balanced triples of backgammon rolls](Dice/Balanced-triples.md)
- [Sharp support bounds for unbiased three-roll rules](Dice/Compact.md)
- [A 216-path design for three and four future rolls](Dice/Packs.md)
- [A progressive resolution for unequal roll weights](Dice/Stream.md)

## Bounds and estimation

When two moves share uncertain continuations, subtract their coefficients before bounding the error. For random quadrature the distinction between a fixed action and an action chosen after seeing the estimates is essential.

- [Certifying a search decision with shared leaf values](Search/Signed-bounds.md)
- [Matching replies to bound the change between two optimized scores](Search/Paired-backup.md)
- [Integrating a deeper correction on a fixed policy](Search/Residual-integration.md)
- [The variance cost of exact balance](Search/Peel.md)
- [The value of continuing a calculation](Search/Cut-index.md)
