"""Six chances for whole batches of boards, for the player who rolls next:

  single win, gammon win, backgammon win, single loss, gammon loss, backgammon loss

The network was trained by self-play, starting from x1. It gives the win chance and
how the wins and the losses split. In races the win chance comes from the race evaluator
of x1 and the network only gives the split. When both sides have borne off a checker,
only the winner is open and the race evaluator decides alone.
"""
import hashlib
from pathlib import Path

import numpy as np
import torch
from torch.nn.functional import embedding_bag, linear, logsigmoid

from one_point.board import BUILD, library, pointer
from one_point.network import DICE, HITS, WINDOWS  # noqa: F401
from one_point.races import ONE

FILE = Path(__file__).parent/'data/network.pt'
SHA = 'e69bbf81a0c7b47084d8bdde72322e4af3a204d261fe33e639798e941ac4e50d'
BATCH = 1 << 17
_lib = library('inputs.so')


class Network:
    def __init__(self, races, device=None, threads=8):
        if hashlib.sha256(FILE.read_bytes()).hexdigest() != SHA: raise RuntimeError(f'{FILE} has changed')
        state = torch.load(FILE, map_location='cpu', weights_only=True)['state_dict']
        self.device = device or ('cuda' if torch.cuda.is_available() else 'cpu')
        self.type = torch.float32 if self.device == 'cpu' else torch.float16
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
        self.bear = np.memmap(BUILD/'bear8.bin', np.uint8, 'r')

    @torch.inference_mode()
    def forward(self, packed, counts, win):
        out = []
        for lo in range(0, len(packed), BATCH):
            b, d, known = (torch.from_numpy(a[lo:lo+BATCH]).to(self.device) for a in (packed, counts, win))
            t, p, rest = self.type, b[:, :24], b[:, 24:28].to(self.type)
            side = lambda p: [(p >= 1).to(t), (p >= 2).to(t), (p >= 3).to(t), (p.to(t)-3).relu_()/2]
            h = torch.cat([*side(p), *side(-p), rest[:, :2]/2, rest[:, 2:]/15], 1)
            h = linear(h, *self.hidden[0]).relu_()
            s = p.clamp(-2, 2).int()+2
            window = s[:, :21]*125+s[:, 1:22]*25+s[:, 2:23]*5+s[:, 3:]
            hits = b[:, 28:30].int()+torch.tensor([WINDOWS, WINDOWS+37], device=self.device)
            keys = torch.cat([window+self.window, hits, d.int()+self.dice], 1)
            h = torch.cat([h, torch.relu(embedding_bag(keys, self.rows, mode='sum')+self.shift)], 1)
            for w, c in self.hidden[1:]: h = linear(h, w, c).relu_()
            z = linear(h, *self.out).float()
            # A side with a checker off cannot lose a gammon.
            off, closed = b[:, 26:28] > 0, torch.zeros(len(b), 2, 3, dtype=torch.bool, device=self.device)
            closed[:, 0, 1:], closed[:, 1, 1:] = off[:, 1:], off[:, :1]
            split = z[:, 1:].view(-1, 2, 3).masked_fill(closed, -40).log_softmax(2)
            w = torch.stack([logsigmoid(z[:, 0]), logsigmoid(-z[:, 0])], 1)
            k = known.clamp(1e-9, 1-1e-7)
            w = torch.where(known.isnan()[:, None], w, torch.stack([k.log(), (-k).log1p()], 1))
            out.append((split+w[:, :, None]).flatten(1).exp())
        return torch.cat(out).cpu().numpy()

    def chances(self, boards):
        """Six chances per board."""
        n, boards = len(boards), np.ascontiguousarray(boards, np.int32)
        packed, exact, race = np.empty((n, 30), np.int8), np.empty(n, np.float32), np.empty(n, bool)
        _lib.pack(pointer(boards), n, pointer(packed), pointer(exact), pointer(race), pointer(self.bear))
        i = np.flatnonzero(race)
        if len(i):
            if self.races.profile == 'light': exact[i] = self.races.win(packed[i])
            else: exact[i] = self.races.bounds(boards[i]).mean(1)/ONE
        out, over = np.zeros((n, 6), np.float32), packed[:, 26:28].max(1) == 15
        sure = over | (exact >= 0) & (packed[:, 26:28].min(1) > 0)
        k = np.flatnonzero(sure & ~over)
        out[k, 0], out[k, 3] = exact[k], 1-exact[k]
        k = np.flatnonzero(over)
        out[k, ending(packed[k])] = 1
        counts, live = np.zeros((n, 48), np.uint8), np.flatnonzero(exact < 0)       # the dice counts stay zero in races
        if len(live):
            some, c = np.ascontiguousarray(packed[live]), np.empty((len(live), 48), np.uint8)
            _lib.dice48(pointer(some), len(live), pointer(c), self.threads, 0)
            counts[live] = c
        i = np.flatnonzero(~sure)
        if len(i): out[i] = self.forward(packed[i], counts[i], np.where(exact[i] >= 0, exact[i], np.nan).astype(np.float32))
        return out


def ending(packed):
    """Outcome number of finished games, for the next roller."""
    won = packed[:, 26] == 15
    # The loser's checkers in the winner's home or on the bar, seen from the next roller.
    behind = np.where(won, (packed[:, :6] < 0).any(1) | (packed[:, 25] > 0),
                      (packed[:, 18:24] > 0).any(1) | (packed[:, 24] > 0))
    none = np.where(won, packed[:, 27], packed[:, 26]) == 0
    return np.where(none, 1+behind, 0)+np.where(won, 0, 3)
