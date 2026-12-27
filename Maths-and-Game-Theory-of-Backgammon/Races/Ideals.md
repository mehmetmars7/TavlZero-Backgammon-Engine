# A one-sided table with arbitrary outside shapes

A distance cap includes every pile-up on the farthest point, even if
only a few distant checkers matter. A count cap can exclude an otherwise
ordinary stack just one point outside. Here is an alternative to both.
The family is an order ideal, a set containing every smaller element of
a specified partial order. No monotonicity of game values is assumed.

## Closure and storage theorem

Let n≤15 be the live-count limit. Write a board as a decreasing tuple
s of its distances strictly greater than six and a home suffix. Say
s≤t if s has at most as many elements as t and sᵢ≤tᵢ at every index
of s. The empty shape is the least element. A finite list R of maximal
shapes specifies the entire union of the ideals below them.

Retain every such s with all possible home suffixes. Allow either
exactly n men while outside (fixed version) or up to n men everywhere.
Both versions include every home board with up to n men and off.
A legal single step can only lower or delete an entry of s, or leave s
alone. Sorting after a decrease never increases any order statistic.
The fixed version cannot lose a checker while one is still outside.
These facts prove closure, including intermediate states of a mixed roll,
doubles and any legal suffix after the final entry.

For construction it suffices to lower one positive outside coordinate
by one, removing a seven instead of making a six. Repetition produces
every smaller tuple. To reach u≤s, first lower and delete the trailing
|s|−|u| elements, then lower the others from last to first, respecting
their final order. Each lowering is also a legal one-die step of face one.
Hence this is the least closed shape family with the specified roots
under the convention of keeping every home suffix.

Each nonempty shape s costs exactly

    C(n−|s|+h,h) rows, h=5 fixed, h=6 arbitrary.

Add C(n+6,6) home rows including off. These follow by stars and bars on
six positive home distances, with an additional zero distance for any
earlier bearoffs in the arbitrary version.
