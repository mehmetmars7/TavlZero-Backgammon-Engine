# Bounding accumulated rounding by two one-sided survival laws

This is a posteriori error analysis for a complete rounded Bellman sweep
with denominator S=2ᵇ and nearest-integer rounding after the exact weighted
sum over 36 outcomes. It also gives an a priori precision budget. It uses
no assumed stochastic independence between the players' *choices*.

Let e be the earliest possible own finish, g the smallest number of turns
that suffices against every roll sequence and h the latest finish over
all sequences and legal plays. Each is zero on off. All three quantities
are recomputed and checked from the full legal graph before use.

## When no rounding error is possible

At V(x,y), the player with layout x is on roll. If g(x)≤e(y), x can
force a win. If g(y)<e(x), y can. Both the exact value and the rounded
recursion give the same endpoint. In the first case, on each roll x
can leave some u with g(u)≤g(x)−1<e(y). In the second case every u has
e(u)≥e(x)−1≥g(y). Apply induction to V(y,u) or the exact terminal.
In particular optimal conditional maxima need not be recomputed in
floating point in order to detect this certainty.

In all other states the local error costs at most one half-grid unit.
Taking a maximum or minimum can change an error by at most the largest
child error, even when it changes the chosen move. So in half-grid units
the absolute error is at most W(x,y), the value of the following
cooperative process. Stop at terminal or certain states. Otherwise pay
one here, and on each roll let a single controller choose any legal
child to maximize total remaining expected payments. It may observe
both histories. This is a finite induction in remaining pips.

A quick bound is min(2h(x)−1,2h(y)). A better one uses each player's
maximal *expected* legal duration m, computed by replacing the action
choice by the maximum child m, averaging and adding one. Adaptation
to the other dice stream cannot increase it. Thus
W≤min(2m(x)−1,2m(y)). This bound includes moves made after certainty.

## Product domination for ordered observations

A sharper technique uses any two scalar observations of separately
controlled processes. Let each observation be an integer label of its
own state after a fixed number of its own turns. Absorbed states stay
absorbed. Give each process a fictitious label distribution whose tail
at threshold k is the **maximum** probability of a label ≥k over all
its one-sided controls. Different thresholds may use different controls.
These tails are decreasing and define genuine distributions, though
they may be unattainable by any single policy.

For every coordinatewise nondecreasing payoff of the two labels, its
expected value under any controller observing both histories is at most
the expectation for **independent draws from the two fictitious laws**.
The controls need not be independent. The underlying future random
inputs must be independent, and each action menu and transition must
depend only on that side's state and local input. Fix the interleaving
of turns. Use induction backwards. At an X turn the opponent law is
unchanged. Integrating the payoff over that law leaves a nondecreasing
function of the X label, a constant plus a nonnegative linear
combination of threshold indicators. Apply induction after each
possible move. The maximum of the resulting weighted sum is at most
the sum of the separate maxima with the same nonnegative weights.
Averaging over the observed roll gives precisely the one-sided tail
recursions. The Y step is identical and the base has deterministic
labels. This proof also works with any upper tails that dominate those
recursions and are themselves valid tail sequences.
