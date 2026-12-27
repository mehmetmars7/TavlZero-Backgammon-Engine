"""Boards, legal turns and move notation.

A board is 29 integers: 24 points (White positive, Black negative), the bar and
the borne-off checkers of White and Black, and the side that rolls next (0 or 1).
White moves from index 23 to 0, Black from 0 to 23.
"""
import ctypes as C
from collections import Counter
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT/'build'
ROLLS = [(a, b) for a in range(1, 7) for b in range(a, 7)]
WEIGHTS = np.array([1 if a == b else 2 for a, b in ROLLS])/36
LETTERS = '-ABCDEFGHIJKLMNO'


def library(name):
    path = BUILD/name
    if not path.exists():
        raise FileNotFoundError(f'{path} is missing. Run make in {ROOT} first.')
    return C.CDLL(str(path))


def pointer(a):
    return a.ctypes.data_as(C.c_void_p)


_lib = library('moves.so')


def from_xg(position, dice=None):
    """Board and dice from a full XGID, or from its 26-character board part.

    Capital letters are White. White rolls next unless an XGID says otherwise.
    Cube, score and match length are ignored: the player always plays one point.
    """
    part, *rest = position.strip().removeprefix('XGID=').split(':')
    if len(part) != 26 or any(c.upper() not in LETTERS for c in part):
        raise ValueError('expected an XGID or its 26-character board')
    turn = 0
    if rest:
        if len(rest) < 4 or rest[2] not in ('1', '-1'): raise ValueError('incomplete XGID')
        turn = int(rest[2] == '-1')
        if dice is None and len(rest[3]) == 2 and set(rest[3]) <= set('123456'): dice = tuple(map(int, rest[3]))
    v = [LETTERS.index(c.upper())*(1 if c.isupper() else -1) for c in part]
    board = np.array([*v[1:25], v[25], -v[0], 15-sum(n for n in v if n > 0), 15+sum(n for n in v if n < 0), turn], np.int32)
    validate(board)
    return board, dice


def to_xg(board, dice=None):
    """The 26-character board part, or a full one-point XGID when dice are given."""
    row = [-board[25], *board[:24], board[24]]
    part = ''.join(LETTERS[n] if n >= 0 else LETTERS[-n].lower() for n in row)
    return part if dice is None else f'XGID={part}:0:0:{-1 if board[28] else 1}:{dice[0]}{dice[1]}:0:0:0:1:10'


def validate(board):
    b = np.asarray(board)
    if b.shape != (29,) or b.dtype.kind not in 'iu' or b[28] not in (0, 1): raise ValueError('expected 29 integers')
    if (b[24:28] < 0).any() or b[:24].clip(min=0).sum()+b[24]+b[26] != 15 or (-b[:24]).clip(min=0).sum()+b[25]+b[27] != 15:
        raise ValueError('each side needs 15 checkers')
    if b[26:28].max() == 15: raise ValueError('the game is over')


def flip(board):
    """The same position with colours swapped."""
    b = np.asarray(board, np.int32)
    return np.array([*-b[23::-1], b[25], b[24], b[27], b[26], 1-b[28]], np.int32)


def separated(boards):
    """Live positions where the two sides can no longer meet."""
    b = np.asarray(boards)
    last_white = 23-np.argmax(b[:, 23::-1] > 0, axis=1)
    first_black = np.argmax(b[:, :24] < 0, axis=1)
    return (b[:, 24:26] == 0).all(1) & (b[:, 26:28] < 15).all(1) & (last_white < first_black)


def expand(boards, dice=None):
    """Every board after one turn, and the start and size of each group.

    With dice there is one group per board, otherwise one per board and roll.
    A side that cannot move passes, so no group is empty.
    """
    boards = np.ascontiguousarray(boards, np.int32).reshape(-1, 29)
    groups = len(boards)*(21 if dice is None else 1)
    if dice is not None: dice = np.ascontiguousarray(dice, np.int32).reshape(groups, 2)
    start, count = np.empty(groups, np.int32), np.empty(groups, np.int32)
    size = groups*28
    while True:
        out = np.empty((size, 29), np.int32)
        used = _lib.expand(pointer(boards), len(boards), None if dice is None else pointer(dice), pointer(out), size, pointer(start), pointer(count))
        if used <= size: return out[:used], start, count
        size = used


def lowest(scores, start, count, width):
    """Indices of the lowest scores in each group, best first, padded with -1."""
    scores = np.ascontiguousarray(scores, np.float32)
    out = np.empty((len(start), width), np.int32)
    _lib.lowest(pointer(scores), pointer(start), pointer(count), len(start), width, pointer(out))
    return out


def describe(board, dice, after):
    """Usual notation from the mover's side, such as 24/14* or 8/5(2) 6/3(2)."""
    before, after = np.ascontiguousarray(board, np.int32), np.ascontiguousarray(after, np.int32)
    steps = np.empty(8, np.int32)
    n = _lib.path(pointer(before), int(dice[0]), int(dice[1]), pointer(after), pointer(steps))
    if n < 0: raise ValueError('not a legal turn')
    if not n: return 'no move'
    black = bool(board[28])
    def name(i): return 'bar' if i == -1 else 'off' if i == -2 else str(24-i if black else i+1)
    chains, hit = [], set()
    for a, b in steps[:2*n].reshape(-1, 2).tolist():
        star = b >= 0 and before[b] == (1 if black else -1) and b not in hit
        if star: hit.add(b)
        chain = next((c for c in chains if c[-1][0] == a), None)
        if chain is None: chains.append(chain := [(a, False)])
        chain.append((b, star))
        later = next((c for c in chains if c is not chain and c[0][0] == b), None)
        if later:                                       # another checker already went on from here
            chain += later[1:]
            chains = [c for c in chains if c is not later]
    count, stars = Counter(), set()
    for c in chains:
        key = (25 if c[0][0] == -1 else int(name(c[0][0])),
               '/'.join([name(c[0][0]), *(name(i)+'*' for i, s in c[1:-1] if s), name(c[-1][0])]))
        count[key] += 1
        if c[-1][1]: stars.add(key)
    return ' '.join(k[1]+'*'*(k in stars)+(f'({count[k]})' if count[k] > 1 else '') for k in sorted(count, key=lambda k: -k[0]))


START = from_xg('-b----E-C---eE---c-e----B-')[0]
