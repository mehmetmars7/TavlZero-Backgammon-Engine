"""516 weighted triples of rolls that stand in for all 9,261.

Every single roll, every pair of rolls and every pattern of doubles keeps its
true probability. The faces are renamed at random for each decision, so no
particular triple is favoured. All moves of one decision share the same triples.
"""
import csv
from functools import lru_cache
from pathlib import Path

import numpy as np

from .board import ROLLS, flip

INDEX = {r: i for i, r in enumerate(ROLLS)}


@lru_cache(maxsize=1)
def schedule():
    rows = list(csv.DictReader((Path(__file__).parent/'data/balanced.csv').read_text().splitlines()))
    cells = np.array([[INDEX[tuple(map(int, r[f'roll{k}']))] for k in (1, 2, 3)] for r in rows])
    return cells, np.array([int(r['numerator'])/int(r['denominator']) for r in rows])


def renamed(faces):
    """New index of each roll after renaming the six faces."""
    return np.array([INDEX[tuple(sorted((faces[a-1], faces[b-1])))] for a, b in ROLLS])


def triples(board, dice, seed):
    """Roll indices and weights. They depend on the position, not on its colours."""
    cells, weights = schedule()
    entropy = np.asarray(board if board[28] == 0 else flip(board), '<i4').view('<u4').tolist()
    rng = np.random.default_rng([seed, 3, *sorted(map(int, dice)), *entropy])
    return np.stack([renamed(rng.permutation(6)+1)[cells[:, k]] for k in range(3)], 1), weights
