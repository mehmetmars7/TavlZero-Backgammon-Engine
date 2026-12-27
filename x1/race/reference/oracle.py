"""Independent small-race oracle, Python 3.10+, standard library only.

Both layouts list distances from the owner's tray, with off men omitted.
Every probability refers to the first player. Public live queries require
two nonempty separated sides. A play contains (source, destination, die)
triples, with destination zero for off. Use small positions for exact DP.
"""
from __future__ import annotations

from collections import Counter
from fractions import Fraction
from functools import lru_cache
from itertools import product

Layout = tuple[int, ...]
Roll = tuple[int, int]
Play = tuple[tuple[int, int, int], ...]
ORDERED = tuple(product(range(1, 7), repeat=2))

# A deliberately loose bound, independent of any sharper duration theorem.
# There are at most 360 pips. Every nonfinal turn removes at least two.
UNIT = 36 ** 180


def layout(points, *, allow_off=False) -> Layout:
    points = tuple(points)
    if (not points and not allow_off) or len(points) > 15:
        raise ValueError("expected 1 to 15 live checkers")
    if any(type(p) is not int or not 1 <= p <= 23 for p in points):
        raise ValueError("distances must be integers between 1 and 23")
    return tuple(sorted(points, reverse=True))


def position(x, y) -> tuple[Layout, Layout]:
    x, y = layout(x), layout(y)
    if x[0] + y[0] > 24:
        raise ValueError("the checkers are not separated")
    return x, y


def roll(dice) -> Roll:
    dice = tuple(dice)
    if len(dice) != 2 or any(type(d) is not int or not 1 <= d <= 6 for d in dice):
        raise ValueError("expected two integer dice between 1 and 6")
    return dice


def _enumerate(x: Layout, dice: Roll) -> dict[Layout, Play]:
    # Keep checker identities fixed through a turn. Only exchangeable men
    # on the same point can be skipped at each node. Score paths by legal
    # die usage before collapsing different paths to the same final layout.
    points = list(x)
    best = (-1, -1)
    results = {}

    def walk(order, path):
        nonlocal best
        high = max(points)
        index = len(path)
        if not high or index == len(order):
            used = index, sum(order[:index])
            if used >= best:
                if used > best:
                    results.clear()
                    best = used
                z = tuple(sorted((p for p in points if p), reverse=True))
                results.setdefault(z, path)
            return
        die = order[index]
        seen = set()
        for i, src in enumerate(points):
            if not src or src in seen:
                continue
            seen.add(src)
            target = max(0, src - die)
            if target == 0 and (high > 6 or (die > src and src != high)):
                continue
            points[i] = target
            walk(order, path + ((src, target, die),))
            points[i] = src

    if dice[0] == dice[1]:
        walk(dice * 2, ())
    else:
        walk(dice, ())
        walk(dice[::-1], ())
    if not results:
        raise ArithmeticError("a live racer must have a legal play")
    return results


def legal_plays(x, dice) -> dict[Layout, Play]:
    """One executable full turn per distinct legal resulting board."""
    return _enumerate(layout(x), roll(dice))


def replay(x, dice, play) -> Layout:
    """Check a path without consulting the generator. Raise on error."""
    x, (a, b) = layout(x), roll(dice)
    live = Counter(x)
    dice_left = Counter((a,) * 4 if a == b else (a, b))
    if a == b:
        # Every use of d decreases sum ceil(p/d) by exactly one.
        required = min(4, sum((p + a - 1) // a for p in x))
    elif len(x) == 1 and x[0] <= min(a, b):
        required = 1
    else:
        # With just one man left, the smaller die can play without
        # clearing the board. With two men either die leaves a move.
        required = 2
    if len(play) != required:
        raise ValueError("compulsory dice usage violated")
    for src, dst, die in play:
        if any(type(v) is not int for v in (src, dst, die)):
            raise ValueError("each move must contain three integers")
        if live[src] <= 0 or dice_left[die] <= 0:
            raise ValueError("no such checker or die")
        if a != b and required == 1 and die != max(a, b):
            raise ValueError("the larger die is compulsory")
        if dst == 0:
            if any(p > 6 for p in live) or src > die or (src < die and max(live) != src):
                raise ValueError("illegal bearoff")
        elif dst < 1 or dst + die != src:
            raise ValueError("wrong destination")
        dice_left[die] -= 1
        live[src] -= 1
        if not live[src]:
            del live[src]
        if dst:
            live[dst] += 1
    return tuple(sorted(live.elements(), reverse=True))


@lru_cache(maxsize=8192)
def _branches(x):
    by_roll = {r: tuple(_enumerate(x, r)) for r in ORDERED if r[0] <= r[1]}
    return tuple(by_roll[min(a, b), max(a, b)] for a, b in ORDERED)


@lru_cache(maxsize=600_000)
def _units(x, y, our_turn):
    # Retain the original player's perspective throughout, including after
    # a known roll. Max and min alternate over 36 equiprobable outcomes.
    if not x:
        return UNIT
    if not y:
        return 0
    total = 0
    if our_turn:
        for moves in _branches(x):
            total += max(_units(z, y, False) for z in moves)
    else:
        for moves in _branches(y):
            total += min(_units(x, v, True) for v in moves)
    num, rem = divmod(total, 36)
    if rem:
        raise ArithmeticError("non-integral result on the padded probability grid")
    return num


def pre_roll_value(x, y) -> Fraction:
    """Winning probability for x, before the next roll by x."""
    return Fraction(_units(*position(x, y), True), UNIT)


def scores(x, y, dice) -> dict[Layout, Fraction]:
    """Winning probability for x after each possible play. The next roll is y's."""
    x, y = position(x, y)
    return {z: Fraction(_units(z, y, False), UNIT) for z in legal_plays(x, dice)}


def clear() -> None:
    _units.cache_clear()
    _branches.cache_clear()


# Pin immutable inputs by content. audit.cpp independently reconstructs every
# value and checks the byte layout, including all off-row entries in RAC1.
_RAC = "d8f9ec525f8215ceb68d5685311c7076c124655b0cdb0d90117d1174faf223e6"
_PRT = "83a70422d29a223f974d7bfe5e8f2782a3f6c22ae150a29646e65a23dd799a51"


class Table:
    """Exact on-demand reader for the two supplied tables or their ZIPs."""

    def __init__(self, path):
        from hashlib import sha256
        from io import BytesIO
        from pathlib import Path
        from zipfile import ZipFile

        path = Path(path)
        if path.suffix == ".zip":
            with ZipFile(path) as archive:
                names = {"Beyond/three.rac", "FullRace/six.prt"}.intersection(archive.namelist())
                if len(names) != 1:
                    raise ValueError("expected one supplied compact table")
                name, = names
                if archive.getinfo(name).file_size not in (14_192_123, 40_900_894):
                    raise ValueError("unexpected uncompressed table length")
                self.data = archive.read(name)
        else:
            if path.stat().st_size not in (14_192_123, 40_900_894):
                raise ValueError("unexpected table length")
            self.data = path.read_bytes()
        self.digest = sha256(self.data).hexdigest()
        stream = BytesIO(self.data)
        if self.digest == _RAC:
            _, exponent, width, n, count = stream.readline().split()
            self.unit, self.width = 36 ** int(exponent), int(width)
            self.layouts = tuple(tuple(map(int, stream.readline().split(b","))) for _ in range(int(n)))
            self.rank = {
                k: {x: i for i, x in enumerate(x for x in self.layouts if x[0] + k <= 24)}
                for k in range(1, 24)
            }
            offset = len(self.layouts)
            self.rows = {}
            for y in self.layouts:
                self.rows[y] = offset
                offset += len(self.rank[y[0]])
            if offset != int(count):
                raise ValueError("RAC1 count mismatch")
        elif self.digest == _PRT:
            _, width, n = stream.readline().split()
            self.unit, self.width = 36 ** 66, int(width)
            self.rank = {}
            self.count = Counter()
            for _ in range(int(n)):
                code, _height = map(int, stream.readline().split())
                x = tuple(p for p in range(6, 0, -1) for _ in range(code >> (4 * p - 4) & 15))
                self.rank[x] = self.count[sum(x)]
                self.count[sum(x)] += 1
            self.layouts = tuple(self.rank)
            offset = 0
            self.rows = {}
            for p, q in sorted(product(self.count, repeat=2), key=lambda pq: (sum(pq), pq[0])):
                self.rows[p, q] = offset
                offset += self.count[p] * self.count[q]
        else:
            raise ValueError("unrecognized or damaged compact table")
        self.header = stream.tell()
        if self.header + offset * self.width != len(self.data):
            raise ValueError("unexpected table payload length")

    def _read(self, x, y):
        if not y:
            return 0
        if not x:
            return self.unit
        try:
            if self.digest == _RAC:
                i = self.rows[y] + self.rank[y[0]][x]
            else:
                i = self.rows[sum(x), sum(y)] + self.count[sum(x)] * self.rank[y] + self.rank[x]
        except KeyError as exc:
            raise ValueError("position outside this table") from exc
        start = self.header + i * self.width
        return int.from_bytes(self.data[start:start + self.width], "little")

    def value(self, x, y) -> Fraction:
        """Pre-roll chance for x. One empty side is allowed at termination."""
        x, y = layout(x, allow_off=True), layout(y, allow_off=True)
        if not (x or y) or (x and y and x[0] + y[0] > 24):
            raise ValueError("unreachable terminal or contact")
        return Fraction(self._read(x, y), self.unit)

    def scores(self, x, y, dice) -> dict[Layout, Fraction]:
        x, y = position(x, y)
        return {z: Fraction(self.unit - self._read(y, z), self.unit) for z in legal_plays(x, dice)}
