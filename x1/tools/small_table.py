"""Rebuild the table of one and two checkers per side, and compare it.

Starts from "anything can happen", 0 to 1, for every position. Each pass takes
all 21 rolls and all legal moves, rounded outwards, so bounds stay valid while
they close in. Both sides' true values must then lie in both tables' bounds.
Run from the one-point folder: python -m tools.small_table
"""
import numpy as np

from one_point import small
from one_point.board import expand

ONE, SIDE = 1 << 56, small.SIDE
MASS = np.array([1 if a == b else 2 for a in range(1, 7) for b in range(a, 7)])


def positions():
    """Boards of every legal pair of sides, White to roll. 25 is the bar."""
    pairs = [(i, j) for i in range(1, 26) for j in range(i+1)]
    boards = []
    for white in pairs:
        for black in pairs:
            b = np.zeros(29, np.int32)
            for p in filter(None, white): b[24 if p == 25 else p-1] += 1
            taken = {p-1 for p in white if 0 < p < 25}
            if any(24-p in taken for p in black if 0 < p < 25): continue
            for p in filter(None, black): b[25 if p == 25 else 24-p] -= -1 if p == 25 else 1
            b[26], b[27] = 15-sum(p > 0 for p in white), 15-sum(p > 0 for p in black)
            boards.append(b)
    return np.array(boards)


def main():
    boards = positions()
    ids = small.codes(boards)
    child, first, at = [], [], 0
    for lo in range(0, len(boards), 4096):
        x, start, count = expand(boards[lo:lo+4096])
        order = np.argsort(start)                       # groups are contiguous, in any order
        code = small.codes(x)
        ends = np.cumsum(count)
        child.append(code[np.repeat(start-ends+count, count)+np.arange(len(x))])
        first.append(at+ends-count)
        at += len(x)
        assert (start[order][1:] == np.cumsum(count[order])[:-1]).all()
    child, first = np.concatenate(child).astype(np.int32), np.concatenate(first)
    lo, hi = np.zeros(SIDE**2, np.int64), np.full(SIDE**2, ONE)
    lo[::SIDE] = 0                                      # no checkers left for the opponent: lost
    hi[::SIDE] = 0
    lo[1:SIDE] = ONE                                    # none left for the roller: won
    print(len(boards), 'positions,', len(child), 'moves', flush=True)
    for n in range(1, 2001):
        a = MASS @ (ONE-np.minimum.reduceat(hi[child], first)).reshape(-1, 21).T
        b = MASS @ (ONE-np.minimum.reduceat(lo[child], first)).reshape(-1, 21).T
        a, b = a//36, -(-b//36)
        same = (a <= lo[ids]).all() and (b >= hi[ids]).all()
        lo[ids], hi[ids] = np.maximum(a, lo[ids]), np.minimum(b, hi[ids])
        width = int((hi[ids]-lo[ids]).max())
        if n % 25 == 0: print(f'pass {n}, widest bounds {width/ONE:.3g}', flush=True)
        if same or width < 2048: break
    t = small.table()[ids]
    assert (t >= 0).all() and (t[:, 0] <= hi[ids]).all() and (lo[ids] <= t[:, 1]).all(), 'the tables disagree'
    print(f'All {len(ids)} bounds agree after {n} passes. Widest: {width} here, {int((t[:, 1]-t[:, 0]).max())} in the file, units of 2**-56.')


if __name__ == '__main__': main()
