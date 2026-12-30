# Denominator bounds from roll multiplicities

The time scale for a joint game, even when sharply bounded, is a poor
choice of a uniform storage scale. A long game needs slow rolls. Every
slow mixed roll has **two** ordered realizations and cancels a factor of
two in its probability. We exploit that arithmetic constraint before
computing any value.

## Denominator theorem

Let m be the maximum number of men on either side. Group live layouts by
pip count. For a position with pip counts p on roll and q off roll, write
S(p) for the positive integers from max(1,p-24) through p-d(p), inclusive,
where d(p)=2 for p<=m+1 and 3 otherwise. Define

    a(p,q) = max({0} ∪ {a(q,s) + 1 + [s<=p-4] : s in S(p)})
    b(p,q) = max({0} ∪ {b(q,s) + 2 : s in S(p)})
    D(p,q) = 2^a(p,q) 3^b(p,q).

**Claim.** Every true pre-roll probability at these pips, in any of the
closed families, has denominator dividing D(p,q).

Every nonwinning play uses the whole roll. It consumes at most 24 pips.
Doubles consume at least four pips. On a mixed roll spending just two pips,
the larger die spends only one. This requires an oversize removal of a
one, hence all men are then on point 1. If it is the first die, p<=m.
If second, the preceding die also spent only one, so p<=m+1. Thus S(p)
contains every live successor pip count. It can be a strict overestimate.

Proceed by increasing p+q. For each roll the minimizing opponent score
is either zero (immediate win) or a particular child's exact score.
A minimum among finitely many rationals is one of them, even at a tie.
If the pip drop is 2 or 3, a surviving child could only result from a
mixed roll, so multiplying by its probability 2/36 contributes at most one
extra 2 and two extra 3s in the denominator. Larger drops can require two
of each. The least common multiple needed to sum these rationals divides
D. Subtracting from 1 preserves this property. Empty successor sets need
D=1. This proves the induction.
