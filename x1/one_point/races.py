"""Separated races, from the race engine in the folder race."""
import ctypes as C
import hashlib
import json
import os
from pathlib import Path
import sys

import numpy as np

from .board import ROOT, library, pointer

ONE = 1 << 56
HOME = Path(os.environ.get('PURE_RACE_DIR', ROOT/'race')).resolve()
SMALL = {'three.rac': 'd8f9ec525f8215ceb68d5685311c7076c124655b0cdb0d90117d1174faf223e6',
         'six.prt': '83a70422d29a223f974d7bfe5e8f2782a3f6c22ae150a29646e65a23dd799a51'}


def engine(profile, budget_ms):
    """The race player. It searches, so it is stronger than one table lookup."""
    if not (HOME/'pure_race').is_dir():
        raise FileNotFoundError(f'No race engine in {HOME}. Set PURE_RACE_DIR to its folder.')
    if str(HOME) not in sys.path: sys.path.insert(0, str(HOME))
    from pure_race import RacePlayer
    return RacePlayer(budget_ms=budget_ms, profile=profile)


class Light:
    """Estimate the next roller's chance directly, without any race files in HOME."""

    profile = 'light'

    def __init__(self):
        path = ROOT/'one_point/data/race.npz'
        if hashlib.sha256(path.read_bytes()).hexdigest() != '356f46f7199cf6a0ee34bf2ac9c3d47ade3ddff6ffc768eca31d9e2e1e9a895f':
            raise RuntimeError(f'{path} has changed')
        with np.load(path, allow_pickle=False) as data:
            weights = np.ascontiguousarray(data['weights'], dtype=np.float32)
        self.lib = library('light.so')
        self.lib.light_win.restype = None
        if not self.lib.light_init(pointer(weights), weights.size):
            raise RuntimeError('Unexpected race model size')

    def win(self, packed):
        """Only pass rows flagged as races by the native input encoder."""
        rows = np.ascontiguousarray(packed, np.int8).reshape(-1, 30)
        out = np.empty(len(rows), np.float32)
        self.lib.light_win(pointer(rows), len(rows), pointer(out))
        return out


def evaluator(profile):
    if profile == 'light': return Light()
    if profile not in ('compact', 'full'): raise ValueError('unknown race profile')
    return Table(profile)


class Table:
    """Win bounds of races reached inside the search. One table per process."""

    def __init__(self, profile):
        self.profile = profile
        pins = json.loads((HOME/'tools/tables.json').read_text())
        tables, profiles = dict(SMALL), ['stress.switch.rcp', 'cap.rcp']
        if profile == 'full':
            tables['home.rdp'] = pins['home.rdp']
            profiles += ['pair.rcp', 'bank.rcp', 'outer.rci', 'all.rab']
        self.lib = library('race.so')
        self.lib.race_error.restype = C.c_char_p

        def names(items):
            flat = [s.encode() for name, digest in items for s in (str(HOME/'data'/name), digest)]
            return (C.c_char_p*len(flat))(*flat), len(items)
        self._check(self.lib.race_open(*names(list(tables.items())), *names([(n, pins[n]) for n in profiles])))

    def _check(self, status):
        if status: raise RuntimeError(self.lib.race_error().decode())

    def bounds(self, boards):
        """Integers over 2**56 for the next roller. Contact gets the whole range."""
        b = np.ascontiguousarray(boards, np.int32).reshape(-1, 29)
        out = np.empty((len(b), 2), np.int64)
        self._check(self.lib.race_bounds(pointer(b), len(b), pointer(out)))
        return out


def sides(board):
    """Distances of the live checkers to their own tray, next roller first."""
    white, black = board[:24], -board[23::-1]
    pair = (black, white) if board[28] else (white, black)
    return tuple([i+1 for i in range(24) for _ in range(max(0, int(p[i])))] for p in pair)


def after(board, leave):
    """The board after the next roller keeps checkers at these distances."""
    out, leave, t = np.array(board, np.int32), np.asarray(leave, int), int(board[28])
    if t:
        out[:24] = out[:24].clip(min=0)
        np.subtract.at(out, 24-leave, 1)
    else:
        out[:24] = out[:24].clip(max=0)
        np.add.at(out, leave-1, 1)
    out[26+t], out[28] = 15-len(leave), 1-t
    return out
