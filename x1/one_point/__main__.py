"""Command line: python -m one_point POSITION [DICE]"""
import argparse
import json
import sys

from .board import START, from_xg, to_xg
from .player import Player


def record(m):
    return dict(move=m.text, win=round(m.win, 6), kind=m.kind, plies=m.plies, proved=m.proved, stopped=m.stopped,
                ms=round(m.ms, 1), after=to_xg(m.board), searched=[dict(move=t, win=round(w, 6), plies=p) for t, w, p in m.others])


def report(m):
    source = dict(forced='only legal move', solved='two-checker table', race='race engine', contact=f'{m.plies} plies')[m.kind]
    print(f'{m.text}   {100*m.win:.2f}% wins   ({source}{", proved best" if m.proved and m.kind != "forced" else ""}{", time limit reached" if m.stopped else ""}, {m.ms:.0f} ms)')
    for text, win, plies in m.others[1:]: print(f'  {text:24s} {100*win:.2f}%   {plies} plies')


def main():
    p = argparse.ArgumentParser(prog='python -m one_point', description='Best one-point move for a position and a roll.')
    p.add_argument('position', nargs='?', help='XGID, its 26-character board, or start')
    p.add_argument('dice', nargs='?', help='two digits such as 31, if the XGID has none')
    p.add_argument('--lines', action='store_true', help='read JSON lines with position and dice from standard input')
    p.add_argument('--json', action='store_true', help='print one JSON record')
    p.add_argument('--device', choices=('cuda', 'cpu'))
    p.add_argument('--profile', choices=('auto', 'full', 'compact', 'light'), default='auto')
    p.add_argument('--ms', type=int, help='longest contact search, 0 for no limit. Default: 5000 on a GPU, 30000 on a CPU')
    p.add_argument('--plies', type=int, choices=range(1, 6), default=5)
    a = p.parse_args()
    if a.profile == 'light':
        print('Light profile: race win chances are estimated with the browser model.', file=sys.stderr)
    if a.lines == (a.position is not None): p.error('give a position, or --lines')

    def read(position, dice):
        board, dice = (START, dice) if position == 'start' else from_xg(position, dice)
        if not dice: raise ValueError('no dice given')
        dice = tuple(map(int, str(dice) if isinstance(dice, int) else dice))
        if len(dice) != 2 or not set(dice) <= set(range(1, 7)): raise ValueError('expected two dice from 1 to 6')
        return board, dice
    try:
        ask = None if a.lines else read(a.position, a.dice)
    except ValueError as e: p.error(str(e))
    with Player(device=a.device, profile=a.profile, limit_ms='auto' if a.ms is None else a.ms or None, plies=a.plies) as player:
        if ask: return print(json.dumps(record(player.play(*ask)))) if a.json else report(player.play(*ask))
        for line in filter(str.strip, sys.stdin):
            try:
                q = json.loads(line)
                out = record(player.play(*read(q['position'], q.get('dice'))))
            except (ValueError, KeyError, TypeError) as e: out = dict(error=f'{type(e).__name__}: {e}')
            print(json.dumps(out), flush=True)


if __name__ == '__main__': main()
