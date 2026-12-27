"""Rules, notation, dice schedule and tables. No network needed."""
from collections import Counter
from fractions import Fraction
from itertools import combinations, product
import unittest

import numpy as np

from one_point import small
from one_point.board import ROLLS, START, WEIGHTS, describe, expand, flip, from_xg, lowest, separated, to_xg, validate
from one_point.dice import schedule, triples


def turn(board, dice):
    """Independent rules: every board after a full legal turn, for White."""
    def steps(b, d):
        if b[24]:
            to = 24-d
            if b[to] >= -1: yield 24, to
            return
        for i in range(24):
            if b[i] <= 0: continue
            to = i-d
            if to >= 0:
                if b[to] >= -1: yield i, to
            elif not (b[6:24] > 0).any() and (to == -1 or not (b[i+1:6] > 0).any()): yield i, -1

    def move(b, i, to):
        b = b.copy()
        b[i] -= 1
        if to < 0: b[26] += 1
        elif b[to] == -1:
            b[to] = 1
            b[25] += 1
        else: b[to] += 1
        return b

    def play(b, left):
        found = [(1+n, z, left[0] if n == 0 else 0) for i, to in (steps(b, left[0]) if left else ())
                 for n, z, _ in play(move(b, i, to), left[1:])]
        return found or [(0, b, 0)]
    a, b = dice
    lines = play(board, [a]*4) if a == b else play(board, [a, b])+play(board, [b, a])
    most = max(n for n, *_ in lines)
    lines = [x for x in lines if x[0] == most]
    if most == 1 and a != b:
        high = max(d for *_, d in lines)
        lines = [x for x in lines if x[2] == high]
    out = set()
    for _, z, _ in lines:
        z = z.copy()
        z[28] ^= 1
        out.add(z.tobytes())
    return out


def walk(seed, games):
    """Positions from random games, with the roll to play."""
    rng, out = np.random.default_rng(seed), []
    for _ in range(games):
        b = START.copy()
        while b[26:28].max() < 15:
            d = rng.integers(1, 7, 2)
            out.append((b, d))
            x = expand(b, d)[0]
            b = x[rng.integers(len(x))]
    return out


class Rules(unittest.TestCase):
    @classmethod
    def setUpClass(cls): cls.games = walk(1, 30)

    def test_moves_match_independent_rules(self):
        for b, d in self.games:
            x = expand(b, d)[0]
            white = b if not b[28] else flip(b)
            mine = {(a if not b[28] else flip(a)).tobytes() for a in x}
            self.assertEqual(mine, turn(white, tuple(map(int, d))))
            self.assertEqual(len(mine), len(x))

    def test_batches_match_single_rolls(self):
        boards = np.array([b for b, _ in self.games[::20]])
        x, start, count = expand(boards)
        for i, b in enumerate(boards):
            for r, d in enumerate(ROLLS):
                g = 21*i+r
                self.assertTrue((x[start[g]:start[g]+count[g]] == expand(b, d)[0]).all())

    def test_lowest(self):
        v = np.array([.3, .1, .2, .1, .5], np.float32)
        self.assertEqual(lowest(v, np.array([0, 4], np.int32), np.array([4, 1], np.int32), 3).tolist(), [[1, 3, 2], [4, -1, -1]])

    def test_positions(self):
        for b, d in self.games:
            validate(b)
            again, dice = from_xg(to_xg(b, d))
            self.assertTrue((again == b).all() and dice == tuple(d) and (flip(flip(b)) == b).all())
        for bad in ('', '-b----E-C---eE---c-e----B', '-b----E-C---eE---c-e----Z-', 'O'+'-'*25, '-b----E-C---eE---c-e----B-:0:0', '-P'+'-'*24):
            with self.assertRaises(ValueError): from_xg(bad)

    def test_separated(self):
        for b, _ in self.games:
            white, black = np.flatnonzero(b[:24] > 0), np.flatnonzero(b[:24] < 0)
            want = not b[24:26].any() and len(white) and len(black) and white.max() < black.min()
            self.assertEqual(bool(separated(b[None])[0]), bool(want))

    def test_notation(self):
        def text(xg, dice):
            b, _ = from_xg(xg)
            return {describe(b, dice, x) for x in expand(b, dice)[0]}
        self.assertLessEqual({'8/5 6/5', '24/20', '24/23 13/10'}, text(to_xg(START), (3, 1)))
        self.assertLessEqual({'8/5(2) 6/3(2)', '24/15 13/10', '24/18(2)'}, text(to_xg(START), (3, 3)))
        black = START.copy()
        black[28] = 1
        self.assertIn('8/5 6/5', {describe(black, (3, 1), x) for x in expand(black, (3, 1))[0]})
        hits = text('-----a--a--C'+'-'*14, (3, 3))
        self.assertLessEqual({'11/8*/5*/2 11/8', '11/8*/5* 11/8(2)'}, hits)
        self.assertIn('bar/22 bar/24', text('a'+'-'*24+'O', (3, 1)))
        self.assertEqual({'no move'}, text('-'*19+'bbbbbb'+'A', (3, 1)))
        for b, d in self.games:                         # one name per move, the same for both colours
            x = expand(b, d)[0]
            names = [describe(b, d, a) for a in x]
            self.assertEqual(len(set(names)), len(x))
            self.assertEqual(names, [describe(flip(b), d, flip(a)) for a in x])
        with self.assertRaises(ValueError): describe(START, (3, 1), START)


class Dice(unittest.TestCase):
    def test_schedule_keeps_every_law(self):
        cells, weights = schedule()
        mass = [Fraction(w).limit_denominator(1296) for w in weights]
        law = [Fraction(1 if a == b else 2, 36) for a, b in ROLLS]
        self.assertEqual((len(cells), len(set(map(tuple, cells.tolist())))), (516, 516))
        self.assertEqual(sum(mass), 1)
        for i, j in combinations(range(3), 2):
            pair = Counter()
            for c, m in zip(cells.tolist(), mass): pair[c[i], c[j]] += m
            for a, b in product(range(21), repeat=2): self.assertEqual(pair[a, b], law[a]*law[b])
        doubles = Counter()
        for c, m in zip(cells.tolist(), mass): doubles[tuple(law[k] == Fraction(1, 36) for k in c)] += m
        for flags in product((False, True), repeat=3): self.assertEqual(doubles[flags], Fraction(5**(3-sum(flags)), 216))

    def test_names(self):
        a, w = triples(START, (3, 1), 7)
        self.assertTrue((a == triples(flip(START), (1, 3), 7)[0]).all())
        self.assertFalse((a == triples(START, (3, 2), 7)[0]).all())
        for k in range(3): np.testing.assert_allclose(np.bincount(a[:, k], w, 21), WEIGHTS)


class Small(unittest.TestCase):
    def test_table_satisfies_its_own_recursion(self):
        rng, t = np.random.default_rng(2), small.table()
        for _ in range(300):
            b = np.zeros(29, np.int32)
            for side, sign in ((0, 1), (1, -1)):
                for p in rng.choice(24, 2):
                    if b[p]*sign >= 0: b[p] += sign
            b[26:28] = 15-b[:24].clip(min=0).sum(), 15+b[:24].clip(max=0).sum()
            if b[26:28].max() == 15: continue
            x, start, count = expand(b)
            child, here = t[small.codes(x)], t[small.codes(b[None])][0]
            self.assertTrue((child >= 0).all())
            lo = sum(w*((1 << 56)-int(child[s:s+n, 1].min())) for w, s, n in zip((WEIGHTS*36).round().astype(int).tolist(), start, count))
            hi = sum(w*((1 << 56)-int(child[s:s+n, 0].min())) for w, s, n in zip((WEIGHTS*36).round().astype(int).tolist(), start, count))
            self.assertLessEqual(max(int(here[0])*36, lo), min(int(here[1])*36, hi))


if __name__ == '__main__': unittest.main()
