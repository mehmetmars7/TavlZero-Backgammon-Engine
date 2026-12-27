# Canonical plays and exact local orders

These statements concern live separated positions with the standard bearing
rules. Coordinates decrease toward zero. A *leave* is a resulting checker
layout, irrespective of path. No opponent assumption beyond separation
enters the following reductions.

## One path per leave

For doubles of face d, define

    K = sum over live checkers i of floor(distance_i / d).

**Residue rule.** Until K reaches zero every legal use spends exactly d pips
and decreases K by one. Indeed a nonempty board always has a playable
face and oversize is possible only below d. If K ≤ 4, the entire roll has
a unique leave. After the first K uses it is the multiset of nonzero
residues modulo d. This follows by individual checker accounting, since
reaching K=0 exhausts every whole unit on every man. Every remaining use
removes a highest remaining checker. Stop if empty. Moving the highest
checker each time gives a legal path. If K > 4 every leave costs 4d pips.

**Sorted sources.** For K > 4 write n(s) for the number of moves starting
at s. For any leave z the conservation equation

    n(s) = x(s) + n(s+d) - z(s)

determines every n(s) uniquely by descending s. Play these moves in
descending source order. At each point all incoming checkers are already
present. The only possible bearoffs are exact moves from d, now last,
so if they were legal originally they are still legal. Thus one descending
path suffices for each leave. Enumerating four legal moves with a
nonincreasing source cap gives exactly one path per leave, with no hash or
sort. At the first point where the source multiplicities differ, more moves
leave fewer men at that point, with all higher points identical. Visiting
larger sources first therefore emits increasing packed boards. Some partial
paths have no extension and are skipped.

Equivalently, nonnegative n(s) on s≥d satisfy sum n=4 and
n(s)≤x(s)+n(s+d). When n(d)>0 also require z(s)=0 above 6, where
z(s)=x(s)+n(s+d)-n(s) and n vanishes outside the source range. These
conditions are necessary and sufficient. A generating polynomial can
enumerate source counts chain by chain along the residue classes modulo d.
For each chain process the largest s first, with incoming count i. For each
j from zero to min(4,x(s)+i) append a factor t^j u_s^j and pass incoming j
to the next point down. Truncate degree above four. In the product over
chains take coefficient [t^4] and discard forbidden bearoffs as above.
This counts distinct leaves, including on stacks where labeled-checker
allocations would overcount.

For mixed dice a < b, let H and J denote the two greatest starting
distances, including multiplicities, with J=0 for one man. If H≤a every
possible use removes the current highest man. Play the high die first.
Otherwise both uses are possible, including when the high die alone could
finish. The following canonical choice suffices.

1. Use nonincreasing sources. If the second source is strictly greater
   than the first, it was occupied already. The first move could not be
   an oversize removal. If the second is a bearoff, moving a smaller man
   cannot have put the last outsider home or removed a higher man. The
   exchange therefore preserves legality and the resulting layout.
2. On equal sources use the larger face first. Two men had to be present.
   An exact first bearoff of b would also have been legal before moving a
   man from that same home point with a. An oversize first b is legal
   since a could not remove any higher man. The remaining a still works.
3. For a chain on one man, use the smaller face first. If a path started
   with b and continued from s−b, exchanging faces gives the same endpoint.
   An exact final bearoff after the exchange still finds all men home.
   An oversize one still finds a highest man since s−a is larger than s−b.

To prove uniqueness, the first source s is the highest point whose
occupancy decreased. Its loss equals the number of uses from s. For two
uses from s the order has just been fixed. For one use, a fixed first face
leaves a fixed intermediate board. Different second sources yield different
leaves by the same highest-point test. If the first face differs, compare
the occupancy of s−a>0. The a-first branch added a checker there. The b-first
branch could not add one since its remaining a is played from below s.
Thus the second move after a must start from s−a. This branch changes
exactly one man, so a b-first alternative must also be a chain from s−b,
which rule 3 excludes. If s≤a while H>a, a sorted path cannot start at s
and then use the larger die from s or lower. This covers all cases. Mixed
leaves are sorted once for stable tie selection. There is no deduplication
or assumed maximum menu size.

## The pip locality theorem

**If two legal leaves of a roll have different pip totals, every leave
of that roll lies entirely on points 1–5 or is empty. Their maximum pip
spread is three.** In particular, a single leave retaining a six or an
outsider forces equal pip totals throughout its menu.

Doubles follow from the residue rule. For a < b, if H≥a+b then whichever
die is used first leaves a man at least as high as the second die.
Likewise J≥b preserves a sufficiently high checker. In either case every
play spends a+b. Otherwise H<a+b and J<b. When H≥b, either a touches H
first leaving it below b, or b has to touch H and leaves it below a.
All other men started below b. Thus every leave is supported strictly
below b≤6.

Here is a finite proof of the spread bound with only 4,485 iterations
and no enumeration of layouts. With d used before e, touching H spends

    min(d,H) + min(e,max(J,H-d)).

Touching another man requires J≥d and spends d+min(e,H). Including the
latter even when an exact bearoff is illegal can only increase the tested
spread. Check H in 1..23, J in 0..H, 1≤a<b≤6 and both orders. The
difference of largest and smallest totals never exceeds min(a,b−a)≤3.

The maximum occurs, for example, with (6,3) rolling 6–3. Taking both
off competes with moving the six down to three and then taking one off.
