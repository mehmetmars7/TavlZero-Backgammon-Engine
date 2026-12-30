# Revealing a deadline one bit at a time

A player who sees the exact deadline in advance has an advantage. The
[fixed packet](Packets.md) argument gives that player several turns of
ignorance followed by complete information. Actual roll histories
usually give partial information on many successive turns. We can bound
that game too, with a short list of common response functions.

## A family of deadline games

Fix a legal X policy that depends only on X's own roll history. Imagine
sampling all X rolls up to absorption. Let Y try to finish by its last
winning turn, whose index depends on this sample. Use the *remaining*
number of Y turns as the local deadline. Races have no contact, so the
sample and Y's entire dice tape are independent.

Define a response function B(y,k,d,t). The deadline is t plus the sum
of k independent fair zero-one bits. At the start Y knows the parameters.
The first bit is revealed just after Y makes decision d+1, then one
more after each subsequent decision. For k>0 take t≥k+d. For k=0 take
d=0. If y is off the response is one. Otherwise, with v ranging over
legal Y leaves on the realized roll r,

    B(y,0,0,t) = F_y(t)
    B(y,k,0,t) = E_r max_v [B(v,k−1,0,t−1) + B(v,k−1,0,t)] / 2    (k>0)
    B(y,k,d,t) = E_r max_v B(v,k,d−1,t−1)                         (d>0).

These are the exact optimal success probabilities in these games.
The choice precedes the revelation. A longer delay cannot help, since
a player with earlier disclosure can ignore it. The difference

    H(y,k,d,t) = Σ_i C(k,i) F_y(t+i) / 2^k − B(y,k,d,t)

is nonnegative by granting all bits upfront.

## Building the games from genuine histories

For Y to roll next, decompose submeasures of the true future X histories
at the current X board x. A component of type (k,d,t) must satisfy both
of the following conditions.

* The actual remaining deadline under its normalized measure has the
  specified binomial law.
* Given that component's identity, the success probability of *any*
  Y strategy observing the usual X rolls and plays is at most B(y,k,d,t)
  for every y. This includes strategies depending on arbitrary fixed past
  information.

The components are disjoint allocations of probability mass. Fractions
of an atom are allowed, using an auxiliary private uniform independent
of all dice. Denote their masses by f(x,k,d,t). An absorbing X child
will use the bookkeeping convention f(off,0,0,0)=1. A live X has at least
one turn left. Grant full disclosure on unallocated mass.

**Induction.** For one fixed X commitment, average the child f arrays
over the upcoming X roll and play to obtain m. Knowledge of that X
roll and play can distinguish children, but each child component of
the same type has the same deadline law and response guarantee. Thus
any mixture of them has the guarantee even if the child identity is
disclosed at that time. An off-board child means no further Y decisions
and F_v(0) indicates whether Y is already off.

Suppose Y is to act now, before the upcoming X roll. For each k one
can choose any equal masses a from two child groups with offsets t
and t+1. All their delays can be shortened to zero, increasing the
response bound. The newly combined component has type (k+1,0,t+1)
and mass 2a. The current Y decision must be **common** to both groups
on each Y roll, since the group has not been learned. Conditional on
the combined component, either group has probability one half and
the current Y dice are still fair. Give Y the group and child identity
after the decision. The conditional upper bound for continuation is
the corresponding B on the chosen leave. Averaging at this point,
then maximizing over the common decision, proves exactly the middle
recurrence. Including the current turn shifts the lower offset up by
one. The fair choice between groups adds one binomial bit. This
argument requires no claim that the actual future dice reveal literally
one fair bit.

An unpaired child component can become (k,d+1,t+1) with the same
mass using the last recurrence. With no bits use (0,0,t+1) and the
ordinary deadline recursion. Delays can be truncated downward. This
establishes both inductive requirements. Splitting a component to
make equal masses uses a constant fraction, independent of histories
within it. Hence the induction preserves its normalized guarantees.
