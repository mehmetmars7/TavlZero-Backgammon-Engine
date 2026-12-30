"""x2 against the decisions of the engine that played the final match. Run from x2: python -m unittest discover -s tests

COUNT=20 positions of every kind by default. DEVICE=cuda or cpu. The stored answers were made on a GPU with the full
race tables. Another answer passes only if it is worth the same, to EQUAL. Decisions are skipped with the compact tables.
"""
import os
from pathlib import Path
import sys
import unittest

import numpy as np

sys.path.insert(0, str(Path(__file__).parents[1]))
from tavlx2 import START, Player  # noqa: E402
from tavlx2.__main__ import read  # noqa: E402
from tavlx2.prices import Score, Table  # noqa: E402

HERE, COUNT, DEVICE = Path(__file__).parent, int(os.environ.get('COUNT', 20)), os.environ.get('DEVICE')
EQUAL = .0005             # match chance
data = {k: v for k, v in np.load(HERE/'decisions.npz').items()}


def match(column, side, away, kind):
    level = (int(column)+1)//2
    owner = None if not column else side if column % 2 else 1-side
    return dict(away=tuple(map(int, away)), cube=2**level, owner=owner, crawford=kind == 1)


class Decisions(unittest.TestCase):
    @classmethod
    def setUpClass(cls): cls.player = Player(device=DEVICE)

    def test_chances(self):
        got = self.player.prices.network.chances(data['net_board'].astype(np.int32))
        exact = np.isnan(data['net_win']) if self.player.profile == 'compact' else np.ones(len(got), bool)
        self.assertLess(abs(got-data['net_six'])[exact].max(), 1e-5 if self.player.prices.network.device == 'cpu' else .02)
        self.assertLess(abs(got.sum(1)-1).max(), 1e-5)

    def full(self):
        if self.player.profile != 'full': self.skipTest('needs the full race tables')

    def loss(self, answer, chosen, column):
        """How much better the stored move is, both looked at two rolls ahead."""
        two, p = np.stack([answer, chosen]).astype(np.int32), self.player.prices
        v = p.offer(p.hold(two, 2), two[:, 28])[:, p.score.turn[int(column)]]
        return v[1]-v[0]

    def moves(self, name, strong):
        self.full()
        self.player.strong = strong
        z = {k[len(name)+1:]: v for k, v in data.items() if k.startswith(name+'_')}
        wrong = []
        for i in range(min(COUNT, len(z['board']))):
            b = z['board'][i].astype(np.int32)
            m = self.player.play(b, z['dice'][i], **match(z['column'][i], b[28], z['away'][i], z['kind'][i]))
            if not (m.board == z['answer'][i]).all() and self.loss(z['answer'][i], m.board, z['column'][i]) > EQUAL: wrong.append((i, m.others[:3]))
        self.assertEqual(wrong, [])

    def test_strong(self): self.moves('strong', True)
    def test_standard(self): self.moves('standard', False)
    def test_races(self): self.moves('race', True)

    def test_cube(self):
        self.full()
        wrong = []
        for i in range(min(COUNT, len(data['cube_board']))):
            b = data['cube_board'][i].astype(np.int32)
            c = self.player.cube(b, **match(data['cube_column'][i], b[28], data['cube_away'][i], data['cube_kind'][i]))
            take = data['cube_question'][i]
            close = abs(c.passed-c.taken if take else min(c.passed, c.taken)-c.hold)
            if (c.take if take else c.double) != data['cube_answer'][i] and close > EQUAL: wrong.append((i, c))
        self.assertEqual(wrong, [])

    def test_both_sides_agree(self):
        b = data['strong_board'][0].astype(np.int32)
        f = np.r_[-b[23::-1], b[25], b[24], b[27], b[26], 1-b[28]]
        x = self.player.cube(b, (3, 5)); y = self.player.cube(f, (5, 3))
        self.assertAlmostEqual(x.hold, y.hold, 3)
        self.assertEqual((x.double, x.take), (y.double, y.take))


class Rules(unittest.TestCase):
    def test_xgid(self):
        b, dice, m = read('XGID=-b----E-C---eE---c-e----B-:1:-1:1:31:2:4:0:5:10')
        self.assertTrue((b == START).all())
        self.assertEqual((dice, m), ((3, 1), dict(away=(3, 1), cube=2, owner=1, crawford=False)))
        self.assertIsNone(read('XGID=-b----E-C---eE---c-e----B-:0:0:1:00:0:0:0:5:10')[1])
        for bad in ('XGID=-b----E-C---eE---c-e----B-:0:0:1:31:0:0:0:0:10', 'XGID=-b----E-C---eE---c-e----B-:0:0:1:D:0:0:0:5:10'):
            with self.assertRaises(ValueError): read(bad)

    def test_scores(self):
        t = Table.load()
        self.assertEqual(t(4, 4), .5)
        self.assertAlmostEqual(t(2, 5)+t(5, 2), 1)
        self.assertEqual(Score(1, 4, t).columns, 1)                     # no cube in the Crawford game
        s = Score(1, 4, t, 'post')
        self.assertFalse(s.may(0, 0)); self.assertTrue(s.may(1, 0))


if __name__ == '__main__': unittest.main()
