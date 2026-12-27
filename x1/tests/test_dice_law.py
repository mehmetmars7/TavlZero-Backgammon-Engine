"""Exact integer checks of the fifth-ply cubature rule."""
from collections import Counter
import csv
from itertools import combinations, combinations_with_replacement, product
from math import prod
from pathlib import Path
import unittest


DATA = Path(__file__).resolve().parents[1] / 'one_point' / 'data' / 'balanced.csv'
ROLLS = {a+b: 1 if a == b else 2 for a, b in combinations_with_replacement('123456', 2)}
MASS = 36**2


class DiceLaw(unittest.TestCase):
    def test_schedule(self):
        singles = [Counter() for _ in range(3)]
        pairs = {ij: Counter() for ij in combinations(range(3), 2)}
        patterns = Counter()
        support = set()
        with DATA.open(encoding='ascii', newline='') as file:
            for row in csv.DictReader(file):
                rolls = tuple(row[f'roll{i}'] for i in (1, 2, 3))
                self.assertNotIn(rolls, support)
                support.add(rolls)
                weight = int(row['numerator'])
                self.assertGreater(weight, 0)
                self.assertEqual(int(row['denominator']), MASS)
                for i, roll in enumerate(rolls):
                    self.assertIn(roll, ROLLS)
                    singles[i][roll] += weight
                for (i, j), grid in pairs.items():
                    grid[rolls[i], rolls[j]] += weight
                patterns[tuple(a == b for a, b in rolls)] += weight
        self.assertEqual(len(support), 516)
        self.assertEqual(sum(patterns.values()), MASS)
        for law in singles:
            self.assertEqual(law, {r: 36*m for r, m in ROLLS.items()})
        for grid in pairs.values():
            self.assertEqual(grid, {(r, s): ROLLS[r]*ROLLS[s] for r, s in product(ROLLS, repeat=2)})
        for flags in product((False, True), repeat=3):
            self.assertEqual(patterns[flags]*6**3, MASS*prod(1 if d else 5 for d in flags))


if __name__ == '__main__':
    unittest.main()

