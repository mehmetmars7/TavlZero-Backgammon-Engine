"""The complete player: contact by search, races by the pure-race engine.

With the compact race tables, races that the engine cannot settle to within half
a point are searched like contact.
"""
from dataclasses import dataclass
from time import perf_counter

import numpy as np

from . import races, small
from .board import START, describe, expand, separated, validate
from .network import NARROW, Network
from .search import Search


@dataclass(frozen=True)
class Move:
    board: np.ndarray           # after the move, with the other side to roll
    text: str
    win: float                  # estimated chance of winning the game, 0 to 1
    kind: str                   # forced, solved, contact or race
    plies: int                  # last search stage completed, 0 without a search
    proved: bool                # no legal move is better under perfect play
    stopped: bool               # the time limit cut the search short
    ms: float
    others: tuple = ()          # (move, win, plies) for the moves searched deepest


class Player:
    """One caller at a time. Use as a context manager to stop the race process.

    device    'cuda' or 'cpu'. Default: a CUDA GPU when there is one.
    profile   'light' for the browser race model, 'full', 'compact' or 'auto' for tables.
    limit_ms  longest contact search, or None for no limit. Default: 5 s on a GPU, 30 s on a CPU.
    race_ms   search target of the race engine.
    """

    def __init__(self, *, device=None, profile='auto', limit_ms='auto', race_ms=95, plies=5):
        if plies not in range(1, 6): raise ValueError('plies must be 1 to 5')
        self.race = None if profile == 'light' else races.engine(profile, race_ms)
        self.profile = self.race.profile if self.race is not None else 'light'
        self.net = Network(races.evaluator(self.profile), device)
        self.search = Search(self.net)
        self.plies, self.limit_ms = plies, limit_ms
        if limit_ms == 'auto': self.limit_ms = 30000 if self.net.device == 'cpu' else 5000
        if self.race is not None: self.race.warmup()
        for dice in ((4, 1), (2, 1)): self.search(START, dice, plies=min(plies, 3 if self.net.device == 'cpu' else 5))

    def __enter__(self): return self
    def __exit__(self, *_): self.close()
    def close(self):
        if self.race is not None: self.race.solver.close()

    def play(self, board, dice):
        """Best move for the side to roll."""
        begin = perf_counter()
        board = np.asarray(board)
        validate(board)
        board, dice = board.astype(np.int32), tuple(map(int, dice))
        if len(dice) != 2 or not set(dice) <= set(range(1, 7)): raise ValueError('expected two dice from 1 to 6')

        def move(after, win, kind, plies=0, proved=False, stopped=False, others=()):
            return Move(after, describe(board, dice, after), float(win), kind, plies, proved, stopped, 1000*(perf_counter()-begin), others)
        x = expand(board, dice)[0]
        if len(x) == 1: return move(x[0], 1-self.net.values(x)[0][0], 'forced', proved=True)
        if self.race is not None and separated(board[None])[0]:
            r = self.race.play(*races.sides(board), dice)
            if self.profile == 'full' or r.loss_cap <= NARROW:
                after, p = races.after(board, r.action['leave']), r.win_probability
                win = p.midpoint
                if self.profile != 'full' and p.upper-p.lower > NARROW and p.upper < 1:
                    win = np.clip(1-self.net.values(after[None])[0][0], float(p.lower), float(p.upper))
                return move(after, win, 'race', proved=r.proved, stopped=r.certificate.get('stop') == 'clock')
        elif (exact := small.solve(board, x)) is not None:
            i, bounds = exact
            return move(x[i], 1-float(bounds.mean())/races.ONE, 'solved', proved=True)
        f = self.search(board, dice, self.limit_ms, self.plies)
        rank = sorted(range(len(x)), key=lambda i: (i != f.best, -f.depth[i], f.scores[i]))[:5]
        others = tuple((describe(board, dice, x[i]), 1-float(f.scores[i]), int(f.depth[i])) for i in rank)
        kind = 'race' if separated(board[None])[0] else 'contact'
        return move(x[f.best], 1-f.scores[f.best], kind, f.plies, stopped=f.stopped, others=others)
