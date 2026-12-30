"""The best move, and whether to double and take, at any score of a match up to 9 points."""
from dataclasses import dataclass
from time import perf_counter

import numpy as np

from one_point.board import describe, expand, separated, validate
from one_point.races import HOME, Table as Races
from .network import Network
from .prices import Prices, Score, Table

# Steps of a move search: how many of the best moves go on, how far behind the best they may be
# (in points of the present cube), how many rolls ahead, and how many replies are kept at each roll.
STANDARD = (12, None, 1, (2, 1, 1)), (8, .04, 2, (2, 1, 1))
STRONG = (24, None, 1, (2, 1, 1)), (12, .16, 2, (4, 2, 1)), (6, .08, 3, (2, 1, 1))
BAND = .2                   # a cube decision this close (in points of the cube) is searched three rolls deep
LONGEST = 9


@dataclass(frozen=True)
class Move:
    board: np.ndarray       # after the move, the other side to roll
    text: str               # usual notation
    chance: float           # to win the match, for the side that moved
    rolls: int              # how far ahead this move was searched
    others: tuple           # (text, chance, rolls) of the moves that were searched deepest, best first
    ms: float


@dataclass(frozen=True)
class Cube:
    double: bool
    take: bool              # what the other side should do if it is offered
    hold: float             # chance to win the match without a double, for the roller
    taken: float            # after double and take
    passed: float           # after double and pass
    rolls: int
    ms: float


class Player:
    """One caller at a time. strong: the version of the final match. Without it: the quicker standard version.

    Points still needed are given as (White, Black). owner: None for a cube in the middle, 0 White, 1 Black.
    """

    def __init__(self, strong=True, device=None, profile='auto', threads=8):
        if profile == 'auto': profile = 'full' if (HOME/'data/all.rab').exists() else 'compact'
        self.strong, self.profile = strong, profile
        self.prices, self.table, self.scores = Prices(Network(Races(profile), device, threads), None), Table.load(), {}

    def at(self, away, crawford=False):
        a, b = map(int, away)
        if not (1 <= a <= LONGEST and 1 <= b <= LONGEST): raise ValueError(f'both sides must need 1 to {LONGEST} points')
        one = min(a, b) == 1 < max(a, b)
        if crawford and not one: raise ValueError('in the Crawford game exactly one side needs a single point')
        key = a, b, ('crawford' if crawford else 'post') if one else None
        if key not in self.scores: self.scores[key] = Score(a, b, self.table, key[2])
        self.prices.score = self.scores[key]
        return self.prices.score

    def column(self, side, cube, owner):
        """The state of the cube as the side to roll sees it."""
        level = int(cube).bit_length()-1
        if cube != 2**level: raise ValueError('the cube shows 1, 2, 4, 8, ...')
        if (level == 0) != (owner is None): raise ValueError('a cube in the middle shows 1, and an owned cube at least 2')
        c = 0 if owner is None else 2*level-(owner == side)
        score = self.prices.score
        if score.kind == 'crawford' and c: raise ValueError('no cube in the Crawford game')
        if c >= score.columns: raise ValueError('the cube is higher than this score can need')
        return c

    def unit(self, side, column):
        c = 2**((column+1)//2)
        return (self.prices.score.worth(side, c)-self.prices.score.worth(side, -c))/2

    def cube(self, board, away, cube=1, owner=None, crawford=False):
        """Before the roll. None if the side to roll may not double or cannot gain by it."""
        t, board = perf_counter(), np.asarray(board, np.int32)
        validate(board)
        side, score = int(board[28]), self.at(away, crawford)
        c = self.column(side, cube, owner)
        if not score.may(side, c): return None
        k = (c+1)//2
        cash, unit = score.worth(side, 2**k), self.unit(side, c)
        for rolls in (1, 3):
            h = self.prices.hold(board[None], rolls)[0]
            gain, take = min(cash, h[2*k+2])-h[c], cash-h[2*k+2]
            if min(abs(gain), abs(take)) > BAND*unit: break
        return Cube(bool(gain > 1e-7), bool(take >= -1e-7), float(h[c]), float(h[2*k+2]), float(cash), rolls, 1000*(perf_counter()-t))

    def play(self, board, dice, away, cube=1, owner=None, crawford=False):
        t, board = perf_counter(), np.asarray(board, np.int32)
        validate(board)
        if len(dice) != 2 or not set(map(int, dice)) <= set(range(1, 7)): raise ValueError('expected two dice from 1 to 6')
        side, score = int(board[28]), self.at(away, crawford)
        c = self.column(side, cube, owner)
        x, col = expand(board, dice)[0], score.turn[c]
        value, over = self.prices.leaves(x)
        s, depth = value[:, col].copy(), np.zeros(len(x), int)           # chances of the side that rolls next
        live = np.argsort(s, kind='stable')
        steps = STRONG if self.strong and not separated(board[None])[0] else STANDARD
        for most, band, rolls, widths in steps:
            live = live[:most] if band is None else live[:most][s[live[:most]] <= s[live[0]]+band*self.unit(side, c)]
            if len(live) < 2: break
            i = live[~over[live]]
            if len(i): s[i] = self.prices.offer(self.prices.hold(x[i], rolls, widths), x[i, 28])[:, col]
            depth[live] = rolls
            live = live[np.argsort(s[live], kind='stable')]
        names = [(describe(board, dice, x[i]), 1-float(s[i]), int(depth[i])) for i in live]
        return Move(x[live[0]], *names[0], tuple(names), 1000*(perf_counter()-t))
