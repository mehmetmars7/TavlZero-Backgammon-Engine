"""Scores of whole batches of boards. Every score is the next roller's win chance.

Finished games and bearoffs with at most eight checkers per side are read from a
table. Other races get the middle of their pure-race bounds. Our own network,
trained from zero by self-play, scores everything else. With the compact race
tables most bounds are wide. Then the network scores the race too, kept inside
the bounds, and the search goes on. Light uses the browser race model and
keeps its estimates open for deeper search.

The network reads each board from the side that rolls next: 196 inputs for the
checkers, and lookup rows for every four neighbouring points, for the rolls that
hit a blot, and for 24 more dice counts of each side.
"""
import ctypes as C
import hashlib

import numpy as np
import torch
from torch.nn.functional import embedding_bag, linear

from .board import BUILD, library, pointer
from .races import ONE

WEIGHTS_FILE = BUILD.parent/'one_point/data/network.pt'
WEIGHTS_SHA = '4082f35d6d3d7b41bb14e356bb199e22b13c9be229709e8dac66f95842957c31'
NARROW = .005               # widest bounds taken as a result with the compact tables
BEAR_BYTES = (9**6+3003**2)*4
BATCH = 1 << 17
# Rows of the lookup table: 21 windows of 5**4 patterns, two hit counts of 37, then 48 dice counts.
SIZES = np.array(([37]*5+[256, 217]+[37]*8+[148]+[37]*8)*2)
WINDOWS, HITS = 21*625, 2*37
DICE = WINDOWS+HITS+SIZES.cumsum()-SIZES

_lib = library('inputs.so')


class Network:
    def __init__(self, races, device=None, threads=10):
        if hashlib.sha256(WEIGHTS_FILE.read_bytes()).hexdigest() != WEIGHTS_SHA: raise RuntimeError(f'{WEIGHTS_FILE} has changed')
        state = torch.load(WEIGHTS_FILE, map_location='cpu', weights_only=True)['state_dict']
        self.device = device or ('cuda' if torch.cuda.is_available() else 'cpu')
        self.type = torch.float32 if self.device == 'cpu' else torch.float16      # changes scores by about .005 points
        state = {k: v.to(self.device, self.type) for k, v in state.items()}
        self.hidden = [(state[f'hidden_layers.{i}.weight'], state[f'hidden_layers.{i}.bias']) for i in range(4)]
        self.out = state['fc_output.weight'], state['fc_output.bias']
        self.rows, self.shift = state['rows'], state['shift']
        put = lambda a: torch.as_tensor(a, device=self.device)
        # Inputs are made in groups of 24 points. This is their order in the weights.
        own = torch.arange(24)*4
        order = torch.cat([own+u for u in range(4)]+[98+own+u for u in range(4)]+[torch.tensor([96, 194, 97, 195])])
        self.hidden[0] = self.hidden[0][0][:, put(order)], self.hidden[0][1]
        self.window, self.dice = put(np.arange(21)*625), put(DICE)
        self.races, self.threads = races, threads
        self.width = NARROW if races.profile == 'compact' else 1
        self.bear = np.memmap(BUILD/'bear8.bin', np.uint8, 'r')
        if self.bear.nbytes != BEAR_BYTES: raise RuntimeError('bear8.bin has the wrong size. Run make clean and make.')

    def inputs(self, boards):
        """Packed boards for the network, known results or -1, and which are races."""
        n, boards = len(boards), np.ascontiguousarray(boards, np.int32)
        packed, exact, race = np.empty((n, 30), np.int8), np.empty(n, np.float32), np.empty(n, bool)
        _lib.pack(pointer(boards), n, pointer(packed), pointer(exact), pointer(race), pointer(self.bear))
        return packed, exact, race

    @torch.inference_mode()
    def forward(self, packed):
        counts = np.empty((len(packed), 48), np.uint8)
        _lib.dice48(pointer(packed), len(packed), pointer(counts), self.threads, 0)
        out = []
        for lo in range(0, len(packed), BATCH):
            b = torch.from_numpy(packed[lo:lo+BATCH]).to(self.device)
            d = torch.from_numpy(counts[lo:lo+BATCH]).to(self.device)
            t, p, rest = self.type, b[:, :24], b[:, 24:28].to(self.type)
            side = lambda p: [(p >= 1).to(t), (p >= 2).to(t), (p >= 3).to(t), (p.to(t)-3).relu_()/2]
            h = torch.cat([*side(p), *side(-p), rest[:, :2]/2, rest[:, 2:]/15], 1)
            h = linear(h, *self.hidden[0]).relu_()
            s = p.clamp(-2, 2).int()+2
            window = s[:, :21]*125+s[:, 1:22]*25+s[:, 2:23]*5+s[:, 3:]
            hits = b[:, 28:30].int()+torch.tensor([WINDOWS, WINDOWS+37], device=self.device)
            keys = torch.cat([window+self.window, hits, d.int()+self.dice], 1)
            h = torch.cat([h, (embedding_bag(keys, self.rows, mode='sum')+self.shift).relu_()], 1)
            for w, c in self.hidden[1:]: h = linear(h, w, c).relu_()
            out.append(linear(h, *self.out).float().flatten().sigmoid())
        return torch.cat(out).cpu().numpy()

    def values(self, boards):
        """Scores, and which of them come from a table and need no search."""
        packed, score, race = self.inputs(boards)
        race = np.flatnonzero(race)
        light = self.races.profile == 'light'
        if len(race) and light:
            score[race] = self.races.win(packed[race])
        elif len(race):
            bounds = self.races.bounds(boards[race])/ONE
            sure = bounds[:, 1]-bounds[:, 0] <= self.width
            score[race[sure]] = bounds[sure].mean(1)
            race, bounds = race[~sure], bounds[~sure]
        open_ = np.flatnonzero(score < 0)
        solved = score >= 0
        if len(open_): score[open_] = self.forward(packed[open_])
        if len(race):
            if light: solved[race] = False
            else: score[race] = score[race].clip(*bounds.T)
        return score, solved
