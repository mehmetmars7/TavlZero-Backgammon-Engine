"""Command line: python -m tavlx2 XGID"""
import argparse
import json
import sys

from one_point.board import from_xg, to_xg
from .player import Player


def read(xgid):
    """Board, dice or None, and the match: points still needed (White, Black), cube, owner, Crawford game."""
    p = xgid.strip().removeprefix('XGID=').split(':')
    if len(p) < 9: raise ValueError('expected a complete XGID')
    level, owner, _, roll, white, black, rule, length = [p[1], p[2], p[3], p[4], *p[5:9]]
    level, owner, white, black, rule, length = map(int, (level, owner, white, black, rule, length))
    if roll not in ('00', '0') and not (len(roll) == 2 and set(roll) <= set('123456')):
        raise ValueError('the dice must be two digits, or 00 for the cube decision before the roll')
    if not length: raise ValueError('x2 plays matches. An XGID of a money game has no match length')
    if owner not in (-1, 0, 1) or level < 0: raise ValueError('wrong cube')
    board, _ = from_xg(xgid)
    match = dict(away=(length-white, length-black), cube=2**level, owner={0: None, 1: 0, -1: 1}[owner], crawford=bool(rule))
    return board, None if roll in ('00', '0') else tuple(map(int, roll)), match


def main():
    p = argparse.ArgumentParser(prog='python -m tavlx2', description='The best move for a roll, or the cube decision if the dice in the XGID are 00.')
    p.add_argument('xgid', nargs='+', help='complete XGIDs of match positions, in quotes')
    p.add_argument('--standard', action='store_true', help='the quicker version')
    p.add_argument('--device', choices=('cuda', 'cpu'))
    p.add_argument('--profile', choices=('auto', 'full', 'compact', 'light'), default='auto', help='race evaluator shared with x1')
    p.add_argument('--json', action='store_true', help='one JSON record per position')
    a = p.parse_args()
    if a.profile == 'light':
        print('Light profile: race win chances are estimated with the browser model.', file=sys.stderr)
    try: asked = [read(x) for x in a.xgid]
    except ValueError as e: p.error(str(e))
    player = Player(not a.standard, a.device, a.profile)
    if player.profile == 'compact': print('Compact race tables: weaker in races than the tested engine. See the table installation in README.md.', file=sys.stderr)
    for board, dice, match in asked:
        try: m = player.play(board, dice, **match) if dice else player.cube(board, **match)
        except ValueError as e: p.error(str(e))
        if dice:
            if a.json: print(json.dumps(dict(move=m.text, chance=round(m.chance, 6), rolls=m.rolls, ms=round(m.ms), after=to_xg(m.board), searched=[dict(move=t, chance=round(c, 6), rolls=r) for t, c, r in m.others])))
            else:
                print(f'{m.text}   {100*m.chance:.2f}% to win the match   ({m.rolls} rolls ahead, {m.ms:.0f} ms)')
                for text, chance, rolls in m.others[1:]: print(f'  {text:24s} {100*chance:.2f}%')
        elif m is None: print(json.dumps(dict(double=False, possible=False)) if a.json else 'No double: not allowed, or it cannot gain anything at this score')
        elif a.json: print(json.dumps(dict(double=m.double, take=m.take, hold=round(m.hold, 6), taken=round(m.taken, 6), passed=round(m.passed, 6), rolls=m.rolls, ms=round(m.ms))))
        else:
            print(f'{"Double" if m.double else "No double"}, {"take" if m.take else "pass"}   ({m.rolls} rolls ahead, {m.ms:.0f} ms)')
            print(f'  chance to win the match: no double {100*m.hold:.2f}%, double and take {100*m.taken:.2f}%, double and pass {100*m.passed:.2f}%')


if __name__ == '__main__': main()
