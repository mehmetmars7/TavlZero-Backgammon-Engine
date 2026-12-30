"""Match play: every value is the chance to win the match for the player about to roll,
with one column for every state of the cube.

  column 0          the cube in the middle at 1
  columns 2k-1, 2k  the cube at 2^k, owned by the roller, by the other side

A score is what each side still needs, and the kind of game: normal, crawford (one side
has just reached one away: no doubling) or post (after that game). The chances to win a
match from every score come from our own games.

Where the search ends, the six chances become values of the cube: part of the way from a
cube that is never turned to one that is always turned at the best moment.
"""
import json
from functools import lru_cache
from pathlib import Path

import numpy as np

from one_point.board import WEIGHTS, expand, lowest, separated

KINDS = 'normal', 'crawford', 'post'
LIFE = np.array([[.75]*3, [.80]*3])         # how alive the cube is, in contact and in races
CHANCES = Path(__file__).parent/'data/match-chances.json'


class Table:
    """Chances of the first side, by score. The game at (1, b) is the Crawford game unless the kind is post."""

    def __init__(self, values=None):
        self.v = dict(values or {})

    def __call__(self, a, b, kind='normal'):
        if a <= 0: return 1.
        if b <= 0: return 0.
        if a == b == 1: return .5
        if kind == 'crawford' or min(a, b) > 1: kind = 'normal'
        if a == b and (a, b, kind) not in self.v: return .5
        return self.v[a, b, kind] if (a, b, kind) in self.v else 1-self.v[b, a, kind]

    @classmethod
    def load(cls, path=CHANCES):
        with open(path) as f:
            return cls({(a, b, k): v for a, b, k, v in json.load(f)['values']})


class Score:
    """One game of a match, seen by the side with number 0. worth(side, points) is side's chance after it won (or lost, if negative) that many."""

    def __init__(self, a, b, table, kind=None):
        self.away = a, b
        self.kind = kind or ('crawford' if min(a, b) == 1 and max(a, b) > 1 else 'normal')
        after = 'post' if self.kind != 'normal' else 'normal'
        def worth(side, k):
            x, y = self.away[side], self.away[1-side]
            x, y = (x-k, y) if k > 0 else (x, y+k)
            return table(x, y, after)
        self.worth = lru_cache(None)(worth)
        self.top = 0
        if self.kind != 'crawford':
            while 2**self.top < max(a, b): self.top += 1
        self.columns = 1+2*self.top
        self.turn = [0]+[c for k in range(1, self.top+1) for c in (2*k, 2*k-1)]

    def may(self, side, column):
        """Whether side, about to roll, can usefully double."""
        level = (column+1)//2
        return level < self.top and (column == 0 or column % 2 == 1) and 2**level < self.away[side]


def last_roll(boards):
    """Whether one side surely finishes on its next roll: one checker on 1 to 3, or two on 1-1 or 1-2."""
    b = np.asarray(boards)
    def sure(home, off):
        n, a, two, three = 15-off, home[:, 0], home[:, 1], home[:, 2]
        return (n == 1) & (a+two+three == 1) | (n == 2) & (a >= 1) & (a+two == 2)
    return sure(b[:, :3].clip(0), b[:, 26]) | sure((-b[:, 23:20:-1]).clip(0), b[:, 27])


def bent(w, y0, x, y1, y2):
    """The line from (0, y0) over (x, y1) to (1, y2)."""
    x = np.clip(x, 1e-6, 1-1e-6)
    return np.where(w < x, y0+(y1-y0)*w/x, y2+(y1-y2)*(1-w)/(1-x))


def where(line, level):
    """The w at which such a line has this height."""
    y0, x, y1, y2 = line
    low = x*(level-y0)/np.where(y1-y0 > 1e-12, y1-y0, 1e-12)
    high = 1-(1-x)*(y2-level)/np.where(y2-y1 > 1e-12, y2-y1, 1e-12)
    return np.clip(np.where(level < y1, low, high), 0, 1)


def formula(p, score, side, life):
    """Chances from rolling now, for every column. life: one row (middle, owned, owned) per position."""
    p = np.asarray(p, float)
    w, l = p[:, :3].sum(1), p[:, 3:].sum(1)
    won = np.where(w[:, None] > 1e-9, p[:, :3]/np.maximum(w, 1e-9)[:, None], [1, 0, 0])
    lost = np.where(l[:, None] > 1e-9, p[:, 3:]/np.maximum(l, 1e-9)[:, None], [1, 0, 0])
    out = np.empty((len(p), score.columns))
    mine = theirs = None                        # lines of the cube twice as high
    for k in range(score.top, -1, -1):
        c = 2**k
        W, L = (won @ [score.worth(side, c*i) for i in (1, 2, 3)]), (lost @ [score.worth(side, -c*i) for i in (1, 2, 3)])
        cash, lose = score.worth(side, c), score.worth(side, -c)
        half = np.full(len(w), .5)
        straight = L, half, (L+W)/2, W
        up = k < score.top and c < score.away[side]
        down = k < score.top and c < score.away[1-side]
        a = (L, where(theirs, cash), np.full(len(w), cash), W) if up else straight
        b = (L, where(mine, lose), np.full(len(w), lose), W) if down else straight
        dead = p[:, :3].sum(1)*W+p[:, 3:].sum(1)*L
        if k:
            for column, line, j in ((2*k-1, a, 1), (2*k, b, 2)):
                y0, x, y1, y2 = line
                out[:, column] = dead+life[:, j]*(bent(w, y0, x, y1, y2)-dead)
            mine, theirs = a, b
        else:
            if up and down:
                t, h = b[1], a[1]
                live = np.where(w < t, bent(w, *b), np.where(w > h, bent(w, *a), lose+(cash-lose)*(w-t)/np.maximum(h-t, 1e-9)))
            else: live = bent(w, *(a if up else b if down else straight))
            out[:, 0] = dead+life[:, 0]*(live-dead)
    return out


class Prices:
    """Values for all states of the cube at one score, by formula or by looking ahead."""

    def __init__(self, network, score):
        self.network, self.score = network, score

    def offer(self, h, side):
        """Values before the cube decision, from the values of rolling now. side: who rolls, one per row."""
        v = h.copy()
        for s in (0, 1):
            m = np.flatnonzero(side == s)
            for c in range(self.score.columns):
                if len(m) and self.score.may(s, c):
                    k = (c+1)//2
                    v[m, c] = np.maximum(h[m, c], np.minimum(self.score.worth(s, 2**k), h[m, 2*k+2]))
        return v

    def leaves(self, boards):
        """Values before the cube decision, and which games are over."""
        boards = np.asarray(boards, np.int32)
        p, side = self.network.chances(boards), boards[:, 28]
        over, race = boards[:, 26:28].max(1) == 15, separated(boards)
        life = LIFE[race.astype(int)].copy()
        life[over | race & last_roll(boards)] = 0
        h = np.empty((len(boards), self.score.columns))
        for s in (0, 1):
            m = np.flatnonzero(side == s)
            if len(m): h[m] = formula(p[m], self.score, s, life[m])
        v = self.offer(h, side)
        v[over] = h[over]
        return v, over

    def rolls(self, boards, x, start, count, v):
        """For the roller: the value of every roll after the best move, by board, roll and column, and those moves."""
        n = self.score.columns
        top = np.stack([lowest(v[:, c].astype(np.float32), start, count, 1)[:, 0] for c in range(n)], 1)
        return (1-v[top, np.arange(n)]).reshape(len(boards), 21, n)[:, :, self.score.turn], top.reshape(len(boards), 21, n)[:, :, self.score.turn]

    def hold(self, boards, plies=1, widths=(2, 1, 1)):
        """Values of rolling now, `plies` rolls deep."""
        size = 1024 if plies == 1 else 128
        if len(boards) > size: return np.concatenate([self.hold(boards[i:i+size], plies, widths) for i in range(0, len(boards), size)])
        x, start, count = expand(boards)
        v, over = self.leaves(x)
        if plies > 1:
            top = np.stack([lowest(v[:, c].astype(np.float32), start, count, widths[0]) for c in range(self.score.columns)], 1)
            i = np.unique(top[top >= 0])
            i = i[~over[i]]
            if len(i):
                _, first, back = np.unique(x[i].astype('i1').view('V29').ravel(), return_index=True, return_inverse=True)
                y = x[i[first]]
                v[i] = self.offer(self.hold(y, plies-1, widths[1:]), y[:, 28])[back.ravel()]
            keep = np.where(top >= 0, v[top, np.arange(self.score.columns)[None, :, None]], np.inf).min(2)
            best = 1-keep.reshape(len(boards), 21, -1)[:, :, self.score.turn]
        else: best = self.rolls(boards, x, start, count, v)[0]
        return np.einsum('r,brc->bc', WEIGHTS, best)
