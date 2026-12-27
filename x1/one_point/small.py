"""Bounds for every position with one or two checkers left on each side.

Integers over 2**56 for the next roller. tools/small_table.py checks the file.
"""
from functools import lru_cache
import hashlib
from pathlib import Path

import numpy as np

DATA = Path(__file__).parent/'data/two-checker.npz'
SHA = '85b2badb8aade848d06c1ed8f6eb1ceda5c12382e0a5939d27f1a0ac1a1ac72f'
SIDE = 26*26


@lru_cache(maxsize=1)
def table():
    with np.load(DATA, allow_pickle=False) as z: bounds = z['bounds']
    if hashlib.sha256(bounds.astype('<i8').tobytes()).hexdigest() != SHA: raise RuntimeError(f'{DATA} has changed')
    return bounds


def codes(boards):
    """Position numbers: next roller's side first, farther checker first, 25 = bar."""
    d = np.arange(1, 25)
    def side(p, bar):
        far = np.where(bar > 0, 25, ((p > 0)*d).max(1))
        return 25*far+p.clip(0)@d+25*bar
    white, black = side(boards[:, :24], boards[:, 24]), side(-boards[:, 23::-1], boards[:, 25])
    return np.where(boards[:, 28], black*SIDE+white, white*SIDE+black)


def solve(board, after):
    """Index of the proved best move and its bounds, or None."""
    if min(board[26:28]) < 13: return None
    bounds = table()[codes(after)]
    if (bounds < 0).any(): return None
    i = int(bounds[:, 1].argmin())
    if (np.delete(bounds[:, 0], i) <= bounds[i, 1]).any(): return None
    return i, bounds[i]
