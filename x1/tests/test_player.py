"""The complete player. Needs the build and the race tables, a GPU is optional."""
import json
from pathlib import Path
import unittest

import numpy as np

from one_point import Player, START, describe, from_xg
from one_point.board import WEIGHTS as W, expand, flip, separated
from one_point.dice import triples
from one_point.search import Lines

GOLDEN = [json.loads(s) for s in (Path(__file__).parent/'golden.jsonl').read_text().splitlines()]


def slow_five(net, x, cells, weights):
    """Four and five plies for one move, one board at a time."""
    def best(board, k=1):
        y, start, count = expand(board)
        v, known = net.values(y)
        out = []
        for s, n in zip(start, count):
            order = sorted(range(s, s+n), key=lambda i: v[i])[:k]
            out.append([(y[i], float(v[i]), known[i]) for i in order])
        return out

    def roll(board): return sum(w*(1-g[0][1]) for w, g in zip(W, best(board)))
    four, lines = 0, []
    for w, replies in zip(W, best(x, 2)):
        options = []
        for y, score, known in replies:
            answers = [None]*21
            if not known:
                answers = [min(((v if k else roll(z), z, k) for z, v, k in g), key=lambda q: q[0]) for g in best(y, 2)]
                score = sum(u*(1-a[0]) for u, a in zip(W, answers))
            options.append((score, answers))
        score, answers = min(options, key=lambda q: q[0])
        four += w*(1-score)
        lines.append(answers)
    third, change = {}, 0
    for (a, b, c), w in zip(cells.tolist(), weights):
        line = lines[a][b]
        if line is None or line[2]: continue
        if (a, b) not in third: third[a, b] = best(line[1])
        z, score, known = third[a, b][c][0]
        if not known: change -= w*(roll(z)-score)
    return four, four+change


class Complete(unittest.TestCase):
    @classmethod
    def setUpClass(cls): cls.player = Player(limit_ms=None)
    @classmethod
    def tearDownClass(cls): cls.player.close()

    def test_known_answers(self):
        """Recorded moves and scores, with the full race tables."""
        if self.player.profile != 'full': self.skipTest('recorded with the full race tables')
        for q in GOLDEN:
            want = q[self.player.profile]
            m = self.player.play(*from_xg(q['position']))
            with self.subTest(q['position']):
                self.assertEqual((m.text, m.kind, m.plies), (want['move'], want['kind'], want['plies']))
                self.assertAlmostEqual(m.win, want['win'], delta=2e-4 if m.kind == 'contact' else 1e-9)

    def test_search_matches_plain_recursion(self):
        b, d = from_xg('XGID=-BBBBC----------------cA--:0:0:1:21:0:0:0:1:10')
        search = self.player.search
        search.end = None
        x = expand(b, d)[0]
        x = x[np.argsort(self.player.net.values(x)[0])[[0, 3]]]
        lines, both = Lines(search, x), np.arange(2)
        lines.second(), lines.third(both)
        cells, w = triples(b, d, search.seed)
        four = lines.fourth(both)
        five = four+lines.fifth(cells, w)
        for i in both: np.testing.assert_allclose((four[i], five[i]), slow_five(self.player.net, x[i], cells, w), atol=2e-6)

    def test_every_reply_ends_contact(self):
        """Nothing is left for the later stages here. This once stopped the search with an error."""
        m = self.player.play(*from_xg('XGID=-aA-----------------bbcdc-:0:0:-1:22:0:0:0:1:10'))
        self.assertAlmostEqual(m.win, 1-self.player.search(*from_xg('XGID=-aA-----------------bbcdc-:0:0:-1:22:0:0:0:1:10')).scores.min(), delta=1e-6)

    def test_colours(self):
        for q in GOLDEN[:6]:
            b, d = from_xg(q['position'])
            m, n = self.player.play(b, d), self.player.play(flip(b), d)
            self.assertEqual(m.kind, n.kind)
            if (flip(n.board) == m.board).all(): self.assertEqual(m.text, n.text)
            else: self.assertAlmostEqual(m.win, n.win, delta=1e-3)      # half precision can swap two nearly equal moves

    def test_time_limit(self):
        b, d = from_xg(next(q['position'] for q in GOLDEN if q['full']['plies'] == 5))
        self.player.limit_ms = 1
        try: m = self.player.play(b, d)
        finally: self.player.limit_ms = None
        self.assertTrue(m.stopped and m.plies < 5)
        self.assertTrue((expand(b, d)[0] == m.board).all(1).any())

    def test_race_values_agree(self):
        """The race player's estimate lies in the wider table bounds of its move."""
        for q in GOLDEN:
            b, d = from_xg(q['position'])
            if not separated(b[None])[0]: continue
            m = self.player.play(b, d)
            lo, hi = 1-self.player.net.races.bounds(m.board)[0]/2**56
            self.assertTrue(hi-1e-9 <= m.win <= lo+1e-9)

    def test_whole_game(self):
        rng, b, kinds = np.random.default_rng(5), START, set()
        plies = self.player.plies
        self.player.plies = 2
        try:
            while b[26:28].max() < 15:
                d = tuple(rng.integers(1, 7, 2).tolist())
                m = self.player.play(b, d)
                self.assertEqual(m.text, describe(b, d, m.board))
                self.assertTrue((expand(b, d)[0] == m.board).all(1).any() and 0 <= m.win <= 1)
                kinds.add(m.kind)
                b = m.board
        finally: self.player.plies = plies
        self.assertLessEqual({'contact', 'race'}, kinds)

    def test_bad_input(self):
        done = START.copy()
        done[:24], done[26], done[24:26], done[27] = 0, 15, 0, 15
        for b, d in ((START, (0, 1)), (START, (1, 2, 3)), (START[:28], (1, 2)), (done, (1, 2)), (START+1, (1, 2))):
            with self.assertRaises(ValueError): self.player.play(b, d)


if __name__ == '__main__': unittest.main()
