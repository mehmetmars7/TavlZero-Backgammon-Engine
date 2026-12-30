# Conditional disclosure by partitioning the finish events

## Theorem

Fix a deterministic X commitment depending on X's rolls alone, with
true finish time T. Set s=1 when X rolls first, s=0 otherwise.
Imagine playing out X's rolls even if Y won already. Y must finish by
own turn T−s. The ordinary lower bound for X gives Y the deadline at
time zero, allowing the deadline optimum F_y(T−s). We recover part
of that gap using a decomposition on X alone.

After j observed X rolls, for each specific prefix of those rolls
reserve some probability from the events T=j+t+i for i≥0. A
**packet** is a submeasure with masses proportional to a fixed
finite nonnegative vector q, namely a times q_i at those times,
where t≥1. The multiplier a is conditional on that roll prefix.
Different packets may overlap in their deadline indices or histories
but their *sum as measures* must be dominated by the true joint
distribution of X's rolls. A residual event need not be charged.
One may always split an atom fractionally by an independent private
uniform random variable. No such randomization is required to play.

Write P(x,j,t,q) for the sum of multipliers times their prefix
probabilities, over these packets. For the other player set

    B_0(y,t,q) = Σ_i q_i F_y(t−1+i)
    B_d(y,t,q) = Σ_r Pr(r) max_{v in M(y,r)} B_{d−1}(v,t,q)
    H_d(y,t,q) = Σ_i q_i F_y(t+d−1+i) − B_d(y,t,q).

Here all off-board values of B equal Σ_i q_i. The argument t is
a *local* deadline and does not change in the backup. H_d is
nonnegative. It is the loss from delaying disclosure of a weighted
deadline, relative to optimizing each deadline separately.

**Packet inequality.** Add the following quantity to the ordinary
commitment lower bound for X, reversing the roles to improve the
upper bound.

    Σ_{j≥s,t,q} P(x,j,t,q) H_{j+1−s}(y,t,q).

**Proof.** Conditional on a packet and its X prefix, Y's rolls are
still independent fair dice. Reveal that prefix and the packet identity
to Y upfront. For the first d=j+1−s decisions of Y there is no other
X information that Y could have observed, and X is still live before
each such decision. Even on the final decision the earliest possible
Y deadline t+d−1 is at least d. Reveal the exact deadline immediately
after those d decisions. This player can imitate any original policy
through d, then obtain at least the original conditional reward, since
X rolls are independent of future Y dice and there is no contact.
Its optimal weighted reward is B_d by backward induction. Full disclosure
at the beginning instead gives the weighted sum in H_d. The improvement
therefore holds separately for the mass of every packet. Give Y full
disclosure on the remainder, multiply by the prefix probabilities and
add. This proves the bound even when Y uses all observed X rolls and
actions. The ordinary lower guarantee may first be rounded down using
the recorded commitment CDF. All added terms are independently lower
bounds on the gap to the *true* full-disclosure guarantee.

This construction allows the choice of deadline shapes and the depth
of disclosure to depend on the observed history. RSG1 and RSG2 instead
track a posterior overlap of a single shape per deadline pair and apply
a sequence of disclosure increments. Their gains and the packet gain
cannot simply be added. Take the larger valid gain for a given bank.
