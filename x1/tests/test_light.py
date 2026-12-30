"""Run with make light and no race data directory."""
import unittest
import numpy as np

from one_point import Player, START, from_xg
from one_point.board import expand, flip


class LightRace(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.player = Player(profile='light', device='cpu', plies=2)

    @classmethod
    def tearDownClass(cls):
        cls.player.close()

    def test_browser_references(self):
        # Summed win outcomes from the browser WebAssembly evaluator.
        cases = [
            ('-CDD-AA------------cabbbb-', 0.60677749),
            ('--ACADD--AAab------cacbba-', 0.38710262),
            ('-FBCB-A-A-------a--dbbacb-', 0.29862651),
        ]
        boards = np.stack([from_xg(f'XGID={b}:0:0:-1:31:0:0:0:1:10')[0] for b, _ in cases])
        for group in (boards, np.stack([flip(b) for b in boards])):
            values, solved = self.player.net.values(group)
            np.testing.assert_allclose(values, [p for _, p in cases], atol=2e-6)
            self.assertFalse(solved.any())
        move = self.player.play(boards[1], (3, 1))
        self.assertFalse(move.proved)
        self.assertEqual(move.kind, 'race')
        self.assertTrue((expand(boards[1], (3, 1))[0] == move.board).all(1).any())

    def test_exact_bearoff_and_contact(self):
        # One checker each on the ace point. The side on roll always wins.
        b = np.zeros(29, np.int32)
        b[0], b[23], b[26:28] = 1, -1, 14
        values, known = self.player.net.values(np.stack([START, b, flip(b)]))
        np.testing.assert_array_equal(known, [False, True, True])
        np.testing.assert_array_equal(values[1:], [1, 1])
        self.assertTrue(0 < values[0] < 1)
