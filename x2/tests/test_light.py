"""Match play without external race tables."""
import unittest
import numpy as np

from tavlx2 import Player
from one_point.board import expand, flip, from_xg


class LightMatch(unittest.TestCase):
    def test_moves_cube_and_gammons(self):
        p = Player(profile='light', device='cpu', strong=False)
        board, dice = from_xg('XGID=--ACADD--AAab------cacbba-:0:0:-1:31:0:0:0:5:10')
        six = p.prices.network.chances(np.stack([board, flip(board)]))
        np.testing.assert_allclose(six.sum(1), 1, atol=1e-6)
        np.testing.assert_allclose(six[:, :3].sum(1), .38710262, atol=2e-6)
        np.testing.assert_allclose(six[0], six[1], atol=1e-6)
        self.assertTrue(six[0, 1] > 0 and six[0, 4] > 0)
        m = p.play(board, dice, (5, 5))
        self.assertTrue((expand(board, dice)[0] == m.board).all(1).any())
        self.assertTrue(0 <= m.chance <= 1)
        cube = p.cube(board, (5, 5))
        self.assertTrue(0 <= cube.hold <= 1)
        self.assertIsNone(p.cube(board, (1, 5), crawford=True))
