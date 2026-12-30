"""Contact search. Close decisions go deeper, others stay fast.

  1  Score every legal move with the network. Keep 12, plus the best race exit.
  2  Add the opponent's best reply to each of the 21 rolls.
  3  Add our best answer to each of the 21 rolls after the two best replies.
     Up to 8 moves within 1.2 points get this, plus the race exit.
  4  Up to 4 moves within 0.6 points: two replies, two answers, all rolls.
  5  One more roll along the chosen lines, on 516 balanced triples of rolls.

A score is the win chance of the side that rolls next, so our best move has the
lowest. A stage that runs out of time is dropped for all moves, never for some.
"""
from dataclasses import dataclass
from time import perf_counter

import numpy as np

from .board import WEIGHTS as W, expand, lowest, separated
from .dice import triples

FIRST, DEEPER, BAND = 12, 8, .012
KEEP, NEAR = 4, .006
BATCH = 128
SEED = 612025


class TimeUp(Exception):
    pass


@dataclass(frozen=True)
class Found:
    boards: np.ndarray          # every legal move
    best: int
    scores: np.ndarray          # deepest score of each move
    depth: np.ndarray           # plies behind each score
    plies: int                  # last stage completed
    stopped: bool               # whether time ran out


def unique(boards):
    _, first, back = np.unique(boards.astype('i1').view('V29').ravel(), return_index=True, return_inverse=True)
    return boards[first], back.ravel()


class Search:
    def __init__(self, net, seed=SEED):
        self.net, self.seed = net, seed
        self.end, self.rate = None, .00028          # seconds per expanded board, updated as we go

    def spread(self, boards, k):
        """The k best moves on every roll: boards, scores and solved flags."""
        x, start, count = expand(boards)
        v, known = self.net.values(x)
        i = lowest(v, start, count, k)
        shape = len(boards), 21, k
        return x[i].reshape(*shape, 29), np.where(i >= 0, v[i], np.inf).reshape(shape), (known[i] | (i < 0)).reshape(shape)

    def batches(self, boards, k):
        out = []
        for lo in range(0, len(boards), BATCH):
            part, now = boards[lo:lo+BATCH], perf_counter()
            if self.end is not None and now+.004+self.rate*len(part) >= self.end: raise TimeUp
            out.append(self.spread(part, k))
            if len(part) >= 32: self.rate = (self.rate+(perf_counter()-now)/len(part))/2
        return [np.concatenate(a) for a in zip(*out)]

    def __call__(self, board, dice, limit_ms=None, plies=5):
        self.end = None if limit_ms is None else perf_counter()+limit_ms/1000
        x, start, count = expand(board, dice)
        v, known = self.net.values(x)
        depth, done, stopped = np.ones(len(x), int), 1, False
        ids = lowest(v, start, count, FIRST)[0]
        ids = ids[ids >= 0]
        exits = np.flatnonzero(separated(x))
        leave = exits[v[exits].argmin()] if len(exits) else None
        if leave is not None and leave not in ids: ids = np.append(ids, leave)
        best, live = ids[0], ids[~known[ids]]
        try:
            if plies > 1 and len(ids) > 1 and len(live) and v[best] > 0:
                lines = Lines(self, x[live])
                slot = np.full(len(x), -1)
                slot[live] = np.arange(len(live))
                v[live], depth[live], done = lines.second(), 2, 2
                order = ids[v[ids].argsort(kind='stable')]
                best = order[0]
                pool = order[:max(2, min(DEEPER, int((v[order]-v[best] <= BAND).sum())))]
                if leave is not None and leave not in pool: pool = np.append(pool, leave)
                live, v = pool[~known[pool]], v.astype(float)
                if plies > 2 and len(live):
                    v[live], depth[live], done = lines.third(slot[live]), 3, 3
                    order = pool[v[pool].argsort(kind='stable')]
                    best = order[0]
                    near = order[:KEEP][v[order[:KEEP]] <= v[best]+NEAR]
                    live = near[~known[near]]
                    if plies > 3 and len(near) > 1 and len(live):
                        v[live], depth[live], done = lines.fourth(slot[live]), 4, 4
                        best = near[v[near].argmin()]
                        if plies > 4:
                            v[live] += lines.fifth(*triples(board, dice, self.seed))
                            depth[live], done = 5, 5
                            best = near[v[near].argmin()]
        except TimeUp:
            stopped = True
        return Found(x, self.safe_exit(x, best), v, depth, done, stopped)

    def safe_exit(self, x, best):
        """If we leave contact, take another exit when the bounds prove it better."""
        if self.net.races.profile == 'light': return int(best)
        exits = np.flatnonzero(separated(x))
        if best not in exits or len(exits) < 2: return int(best)
        bounds = self.net.races.bounds(x[exits])
        j = bounds[:, 1].argmin()
        return int(exits[j] if bounds[j, 1] < bounds[exits == best, 0][0] else best)


class Lines:
    """Replies to the candidate moves, and the lines that continue from them."""

    def __init__(self, search, candidates):
        self.search = search
        self.boards, start, count = expand(candidates)
        self.score, self.known = search.net.values(self.boards)
        self.replies = lowest(self.score, start, count, 2).reshape(-1, 21, 2)      # move, roll, reply
        self.row = np.full(len(self.boards), -1)

    def second(self):
        return (1-self.score[self.replies[:, :, 0]]) @ W

    def third(self, moves):
        r = self.replies[moves]
        self.ids = r[(r >= 0) & ~self.known[r]]
        self.score = self.score.astype(float)
        if len(self.ids):
            self.row[self.ids] = np.arange(len(self.ids))
            self.answers, self.answer, self.solved = self.search.batches(self.boards[self.ids], 2)
            self.score[self.ids] = (1-self.answer[:, :, 0]) @ W
        return (1-np.where(r >= 0, self.score[r], np.inf).min(2)) @ W

    def fourth(self, moves):
        r = self.replies[moves]
        reply, self.line = self.score.copy(), np.full((len(self.ids), 21), -1)
        rows = self.row[r[r >= 0]]
        rows = rows[rows >= 0]                                   # replies that are not solved
        if len(rows):                                            # none if every reply ends contact
            s = self.answer[rows].astype(float)
            open_ = np.flatnonzero(~self.solved[rows])
            if len(open_):
                u, back = unique(self.answers[rows].reshape(-1, 29)[open_])
                self.third_roll = [a[:, :, 0] for a in self.search.batches(u, 1)]
                s.flat[open_] = ((1-self.third_roll[1]) @ W)[back]
                line = np.full(s.shape, -1)
                line.flat[open_] = back
                self.line[rows] = np.take_along_axis(line, s.argmin(2)[:, :, None], 2)[:, :, 0]
            reply[self.ids[rows]] = (1-s.min(2)) @ W
        q = np.where(r >= 0, reply[r], np.inf)
        self.chosen = np.take_along_axis(r, q.argmin(2)[:, :, None], 2)[:, :, 0]
        return (1-q.min(2)) @ W

    def fifth(self, cells, weights):
        """Change of each move's score when the third roll's best move is searched."""
        change, rows = np.zeros(len(self.chosen)), self.row[self.chosen]
        if not (rows >= 0).any(): return change
        line = np.where(rows[:, :, None] >= 0, self.line[rows], -1)
        leaf = line[:, cells[:, 0], cells[:, 1]]
        move, cell = np.nonzero(leaf >= 0)
        if not len(move): return change
        boards, score, solved = self.third_roll
        at = leaf[move, cell], cells[cell, 2]
        live = ~solved[at]
        move, cell, at = move[live], cell[live], (at[0][live], at[1][live])
        if not len(move): return change
        u, back = unique(boards[at])
        deeper = (1-self.search.batches(u, 1)[1][:, :, 0]) @ W
        np.add.at(change, move, -weights[cell]*(deeper[back]-score[at]))
        return change
