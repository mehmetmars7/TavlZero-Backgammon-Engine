"""Play a single roll, or keep one resident process for a JSON lines stream."""

import argparse
import json
import sys
from . import RacePlayer


def requests(args):
    if args.position:
        if args.value:
            if len(args.position) != 2:
                raise ValueError("expected X Y for --value")
            x, y = args.position
            yield list(map(int, x.split(","))), list(map(int, y.split(","))), None
            return
        if len(args.position) != 4:
            raise ValueError("expected X Y die1 die2")
        x, y, a, b = args.position
        yield (
            list(map(int, x.split(","))),
            list(map(int, y.split(","))),
            [int(a), int(b)],
        )
    else:
        for line in sys.stdin:
            q = json.loads(line)
            if args.value and "dice" in q:
                raise ValueError("omit dice for pre-roll values")
            yield q["x"], q["y"], None if args.value else q["dice"]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument(
        "position",
        nargs="*",
        metavar="FIELD",
        help="X Y die1 die2, or omit for JSON lines",
    )
    p.add_argument("--ms", type=int, default=100)
    p.add_argument("--profile", choices=["auto", "compact", "full"], default="auto")
    p.add_argument("--value", action="store_true", help="pre-roll win probability for X against Y")
    p.add_argument("--certificate", action="store_true")
    args = p.parse_args()
    try:
        with RacePlayer(profile=args.profile, budget_ms=args.ms) as player:
            for x, y, d in requests(args):
                if d is None:
                    v = player.value(x, y)
                    print(json.dumps(dict(profile=player.profile, perspective="x-on-roll",
                                          lo=str(v.lower), hi=str(v.upper), exact=v.exact,
                                          midpoint=float(v.midpoint), method=v.method,
                                          timed_out=v.timed_out)), flush=True)
                    continue
                result = player.play(x, y, d)
                row = dict(
                    profile=player.profile,
                    proved=result.proved,
                    choice="proof" if result.proved else player.rule,
                    action=result.action,
                )
                if args.certificate:
                    row["certificate"] = result.certificate
                print(json.dumps(row, separators=(",", ":")), flush=True)
    except (ValueError, KeyError, TypeError, OSError, RuntimeError) as exc:
        p.error(str(exc))


if __name__ == "__main__":
    main()
