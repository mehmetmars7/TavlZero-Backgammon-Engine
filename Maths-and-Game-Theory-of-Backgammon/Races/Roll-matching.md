# Roll matching as a policy certificate

Compare two hypothetical plays by the same player. Couple that player’s rolls in the two plays by a bijection at every step, leaving the opponent’s independent rolls unchanged. Conditional on all preceding rolls, both next rolls are fair. A policy whose continuations dominate every alternative under this coupling is optimal against every adaptive opponent in a pure race.

## Definition and construction

On the one-sided graph use $\succeq$ defined as follows. Off
dominates everything, and no live board dominates off. For two
live boards a and b require a bijection of their 36 ordered rolls
such that each matched a-menu covers the corresponding b-menu.
That is, for every b-child there is an a-child dominating it.
Use the relation recursively. The sum of remaining pips decreases.
Identity and composition of witnesses prove reflexivity and
transitivity, or equivalently induct on the largest pip count
of the two or three layouts. Thus it is safe to retain a greatest
child of a menu whenever one exists.

Define C recursively from off. A live x is in C if every roll of
x has a child in C which dominates **all** the children on that
roll. Make any such selection and continue recursively. In any
comparison from x we may replace its menus by the selected
singletons. Indeed, the selection dominates whichever child was
needed to cover a given rival. Conversely a singleton cover is a
menu cover. Similarly we may reduce a right-hand C board to its
selections, since covering a greatest element covers everything
else. No assumption that every layout has such a policy is made.

To recognize a greatest child among the C children of a roll,
retain the first one, replacing it each time it fails to dominate
a new one. When a greatest one is seen, the retained one after
this step must be greatest. It can never be replaced again.
Always check against **all** actions at the end. This proves
completeness of the tournament even for incomparable siblings.

## Why the certificate works

Induct on the combined pip count of the compared layouts and their common opponent. On the opponent’s roll, both games have the same legal opposing actions by separation. A pointwise comparison for each response survives minimization. On the player’s roll the bijection pairs equally likely outcomes. For every action in the dominated menu a covering action exists in the other menu, so the inductive comparison survives maximization and averaging. The terminal cases follow from the definition of the order. This proves value dominance without giving either player access to future dice.

A selected greatest child in C therefore attains the optimum for every compatible opponent. Subsequent selections remain in C, so induction also proves optimality of the entire policy. Failure to find such a child leaves the comparison open.
