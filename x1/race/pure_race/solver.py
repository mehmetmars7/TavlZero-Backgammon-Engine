"""Streaming Python interface to the C++ race solver (stdlib, Python 3.10+).

A Solver owns one persistent subprocess. Do not issue concurrent requests on
one instance. Returned JSON probabilities are exact strings "n/d" suitable
for fractions.Fraction.
"""

from __future__ import annotations

import json
from pathlib import Path
from subprocess import PIPE, Popen

RACE = Path(__file__).resolve().parents[1]


def _board(points):
    points = tuple(points)
    if not all(type(p) is int and 1 <= p <= 23 for p in points) or len(points) > 15:
        raise ValueError("expected at most 15 positive checker distances <= 23")
    return ",".join(map(str, points)) or "off"


def _dice(dice):
    dice = tuple(dice)
    if len(dice) != 2 or any(type(i) is not int or not 1 <= i <= 6 for i in dice):
        raise ValueError("expected two dice between 1 and 6")
    return [str(i) for i in dice]


class Solver:
    def __init__(
        self,
        *,
        binary=None,
        budget_ms=None,
        exact=False,
        nodes=None,
        tables=(),
        trusted=(),
        profiles=(),
        signals=None,
        boundary=None,
        splits=None,
        packets=None,
        clocks=None,
        decision=None,
        frontier=None,
        extra=(),
    ):
        args = [str(binary or RACE / "build" / "race"), "batch"]
        if exact:
            args.append("--exact")
        if budget_ms is not None:
            args.extend(("--budget-ms", str(budget_ms)))
        if nodes is not None:
            args.extend(("--nodes", str(nodes)))
        for table in tables:
            args.extend(("--table", str(table)))
        for path, sha256 in trusted:
            args.extend(("--trusted-table", str(path), sha256))
        for path, sha256 in profiles:
            args.extend(("--profiles", str(path), sha256))
        if signals is not None:
            path, sha256 = signals
            args.extend(("--signals", str(path), sha256))
        if boundary is not None:
            path, sha256 = boundary
            args.extend(("--boundary", str(path), sha256))
        if clocks is not None:
            path, sha256 = clocks
            args.extend(("--clocks", str(path), sha256))
        if packets is not None:
            path, sha256 = packets
            args.extend(("--packets", str(path), sha256))
        if decision is not None:
            path, sha256 = decision
            args.extend(("--decision", str(path), sha256))
        if frontier is not None:
            path, sha256 = frontier
            args.extend(("--frontier", str(path), sha256))
        if splits is not None:
            path, sha256 = splits
            args.extend(("--splits", str(path), sha256))
        self.proc = Popen(
            [*args, *extra], text=True, stdin=PIPE, stdout=PIPE, bufsize=1
        )

    def _request(self, *words):
        self.proc.stdin.write(" ".join(words) + "\n")
        self.proc.stdin.flush()
        reply = self.proc.stdout.readline()
        if not reply:
            raise RuntimeError(f"race process exited with status {self.proc.wait()}")
        ans = json.loads(reply)
        if ans.get("status") == "INVALID_POSITION":
            raise ValueError(ans["error"])
        return ans

    def best_move(self, x, y, dice):
        return self._request("best", _board(x), _board(y), *_dice(dice))

    def pre_roll_value(self, x, y):
        return self._request("value", _board(x), _board(y))

    def compare_moves(self, x, y, move_a, move_b, dice=None):
        """Compare two final layouts. If supplied, check their common dice."""
        roll = [] if dice is None else _dice(dice)
        return self._request(
            "compare", _board(x), _board(y), *roll, _board(move_a), _board(move_b)
        )

    def clear(self):
        self._request("clear")

    def close(self):
        if not self.proc.stdin.closed:
            self.proc.stdin.close()
            self.proc.stdout.close()
        self.proc.wait()

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()
