from fractions import Fraction


def select_action(result, rule="midpoint", *, extra_regret=None):
    """Return the action (with its own bounds and regret) for one legal leave.

    extra_regret is an optional maximum increase over the solver's certified
    worst-case loss, in probability units, e.g. Fraction(1,10000) = 0.01 pp.
    If a candidate fails this test we retain the original choice.
    """
    if rule not in ("minimax", "midpoint", "pessimist", "optimist"):
        raise ValueError("unknown decision rule")
    if extra_regret is not None:
        extra_regret = Fraction(extra_regret)
        if not 0 <= extra_regret <= 1:
            raise ValueError("extra regret must be in [0,1]")
    base = next(a for a in result["actions"] if a["leave"] == result["leave"])
    if result["proved"] or rule == "minimax":
        return base
    alive = sorted(
        (a for a in result["actions"] if a["survivor"]), key=lambda a: tuple(a["leave"])
    )
    if not alive:
        raise ValueError("solver returned no candidates")
    fields = {"pessimist": ("lo",), "optimist": ("hi",), "midpoint": ("lo", "hi")}[rule]
    best = max(alive, key=lambda a: sum(Fraction(a[k]) for k in fields))
    if (
        extra_regret is not None
        and Fraction(best["regret"]) > Fraction(base["regret"]) + extra_regret
    ):
        return base
    return best
