"""One-point checker play for separated backgammon positions."""

from dataclasses import dataclass
from fractions import Fraction
import json

from .decision import select_action
from .solver import RACE, Solver


@dataclass(frozen=True)
class WinProbability:
    """Rational enclosure under optimal future play. Midpoint is an estimate."""

    lower: Fraction
    upper: Fraction
    method: str
    timed_out: bool = False

    def __post_init__(self):
        if not 0 <= self.lower <= self.upper <= 1:
            raise ValueError("invalid win probability interval")

    @property
    def exact(self):
        return self.lower == self.upper

    @property
    def midpoint(self):
        return (self.lower + self.upper) / 2

    def other(self):
        return WinProbability(1 - self.upper, 1 - self.lower, self.method, self.timed_out)

    @classmethod
    def _read(cls, row, metadata):
        return cls(Fraction(row["lo"]), Fraction(row["hi"]),
                   row.get("method", metadata.get("method", "action")),
                   metadata.get("stop") == "clock")


@dataclass(frozen=True)
class Decision:
    action: dict
    certificate: dict

    @property
    def proved(self):
        return self.certificate["proved"]

    @property
    def win_probability(self):
        """Mover's score for the selected leave, even if fallback changed it."""
        return WinProbability._read(self.action, self.certificate)

    @property
    def loss_cap(self):
        return Fraction(self.action["regret"])


class RacePlayer:
    """Use as a context manager. One serial stream per player."""

    def __init__(self, *, budget_ms=100, profile="auto", rule="midpoint"):
        if type(budget_ms) is not int or budget_ms <= 0:
            raise ValueError("budget_ms must be a positive integer")
        if rule not in ("midpoint", "minimax", "pessimist", "optimist"):
            raise ValueError("unknown fallback")
        self.rule = rule
        data = RACE / "data"
        pins = json.loads((RACE / "tools/tables.json").read_text())
        if profile == "auto":
            profile = "full" if all((data / p).is_file() for p in pins) else "compact"
        if profile not in ("compact", "full"):
            raise ValueError("choose compact, full or auto")
        self.profile = profile
        names = ["stress.switch.rcp", "cap.rcp"]
        if profile == "full":
            names.extend(["pair.rcp", "bank.rcp", "outer.rci", "all.rab"])
        exact = [data / "three.rac", data / "six.prt"]
        required = [data / n for n in (pins if profile == "full" else names)]
        if not all(p.is_file() for p in [*exact, *required, RACE / "build/race"]):
            raise FileNotFoundError(
                f"Missing {profile} build. Run make {'full' if profile == 'full' else 'all'} first."
            )

        def pinned(name):
            return data / name, pins[name]

        self.solver = Solver(
            tables=exact,
            budget_ms=budget_ms,
            trusted=[pinned("home.rdp")] if profile == "full" else [],
            profiles=[pinned(n) for n in names],
            packets=pinned("stress5.rpk") if profile == "full" else None,
            extra=[
                "--no-tree",
                "--lookup-first",
                "--search-tables",
                "--simulation",
                "--commitment",
                "--decode-mib",
                "0",
                "--staged-pool",
                "--depth",
                "2",
                "--coupling",
                "5",
                "--policy-depth",
                "0",
                "--reply-depth",
                "1",
                "--adaptive",
                "--guard-us",
                str(min(4500, budget_ms * 500)),
            ],
        )

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.solver.close()

    def warmup(self):
        self.solver.clear()

    def value(self, x, y):
        """Probability for x about to roll against y, with optimal future play."""
        x, y = tuple(x), tuple(y)
        if not x or not y or max(x) + max(y) > 24:
            raise ValueError("expected two nonempty separated layouts")
        record = self.solver.pre_roll_value(x, y)
        return WinProbability._read(record, record)

    def after_move(self, leave, opponent):
        """Mover's probability when the opponent rolls next. An empty leave wins."""
        leave, opponent = tuple(leave), tuple(opponent)
        if not leave:
            if not 1 <= len(opponent) <= 15 or not all(
                type(d) is int and 1 <= d <= 24 for d in opponent
            ):
                raise ValueError("expected a live opponent")
            return WinProbability(Fraction(1), Fraction(1), "terminal")
        return self.value(opponent, leave).other()

    def play(self, x, y, dice):
        x, y = tuple(x), tuple(y)
        if not x or not y or max(x) + max(y) > 24:
            raise ValueError("expected two nonempty separated layouts")
        record = self.solver.best_move(x, y, dice)
        return Decision(select_action(record, self.rule), record)
