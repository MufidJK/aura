"""When the forecast may say "minutes left". Decided on Hanoi only, with the test A groups.

The predicted curve has a warm and a cool limit, and the time to a target is the span
between the two. A time is shown only when the warm limit reaches the target within 60
minutes, never in the first 10 minutes. A shown time is right when the middle estimate is
at most 10 minutes from the real moment. For each drop alone, the narrowest limits that
are right for at least 75 % of the shown times are taken, with every home counting the
same. If no width gets there, that drop never shows minutes.
"""

from dataclasses import dataclass

import numpy as np
import pandas as pd

from . import baselines, ranges, replay
from .forecast import NOT_BEFORE_MIN, build_model
from .user import CLOSE_MIN, TARGETS_C, real_minutes

LIMITS_OUT_OF_10 = (5, 8, 9)  # the only widths that are tried, narrowest first
RANGE_OUT_OF_10 = 8
DROPS_C = TARGETS_C  # below the temperature now
NEEDED_SHARE = 0.75
_SLACK = 1e-6


@dataclass
class Learned:
    """What "this room before" takes from other homes."""

    curve: dict
    widths: dict  # out of 10 -> range_widths of ``build_model``


def nested_mean(keys, values):
    """The mean inside the finest group, then of those means one level up, and so on.

    keys: one array per level, the coarsest first. None without a value.
    """
    if not len(values):
        return None
    means = pd.Series(np.asarray(values, dtype=float)).groupby([np.asarray(k) for k in keys]).mean()
    for levels in range(len(keys) - 1, 0, -1):
        means = means.groupby(level=list(range(levels))).mean()
    return float(means.mean())


def score(keys, minutes_since_on, real, said):
    """How often a time is shown, and how often a shown one is right.

    keys: as in ``nested_mean``. real: minutes until the target, infinite if not within
    60, missing if the session ended too early to know. said: ``minutes_left`` of the
    forecast. A shown time whose truth cannot be known is left out and counted.
    """
    keys = [np.asarray(k) for k in keys]
    real = np.asarray(real, dtype=float)
    shown = np.array([s is not None for s in said], dtype=bool)
    estimate = np.array([np.nan if s is None else s["estimate"] for s in said], dtype=float)
    known = ~np.isnan(real)
    later = np.asarray(minutes_since_on) >= NOT_BEFORE_MIN
    judged = shown & known
    close = np.zeros(len(real), dtype=bool)
    both = judged & np.isfinite(real)
    close[both] = np.abs(estimate[both] - real[both]) <= CLOSE_MIN + _SLACK
    return {
        "moments": len(real),
        "shown": int(shown.sum()),
        "shown_share": nested_mean(keys, shown),
        "shown_share_from_10": nested_mean([k[later] for k in keys], shown[later]),
        "right_share": nested_mean([k[judged] for k in keys], close[judged]),
        "left_out": int((shown & ~known).sum()),
        "never_reached": int((shown & np.isinf(real)).sum()),
        "homes": len(set(keys[0][judged].tolist())),
    }


def choose(tried):
    """The narrowest width that is right often enough, or None."""
    for width in LIMITS_OUT_OF_10:
        share = tried[width]["right_share"]
        if share is not None and share >= NEEDED_SHARE - 1e-9:
            return width
    return None


def learn(rows, groups):
    """Curve and widths from the homes in ``rows``. Each error that sets a width comes from
    a curve that was learned without the group of its home."""
    folds = rows["home"].map(groups).to_numpy()
    errors = pd.concat(
        [
            baselines.guess(rows[folds == fold], baselines.learn_curve(rows[folds != fold]))
            for fold in np.unique(folds)
        ],
        ignore_index=True,
    )
    errors = errors.assign(error=(errors["room_before"] - errors["actual"]).abs())
    widths = {
        n: ranges.learn_widths(errors, coverage=n / 10)
        for n in sorted({*LIMITS_OUT_OF_10, RANGE_OUT_OF_10})
    }
    return Learned(baselines.learn_curve(rows), widths)


def group_models(rows, groups):
    """For each test A group, what the other groups showed."""
    group_of = rows["home"].map(groups)
    if group_of.isna().any():
        raise ValueError("a home is in no group")
    return {int(g): learn(rows[group_of != g], groups) for g in sorted(set(group_of))}


def model_for(learned, chosen):
    """The forecast with these curve and widths. ``chosen``: width out of 10, or None, by drop."""
    rules = []
    for drop, width in chosen.items():
        rule = {"drop_up_to_c": drop, "limits_out_of_10": width}
        if width is not None:
            rule["widths"] = learned.widths[width]
        rules.append(rule)
    return build_model(learned.curve, learned.widths[RANGE_OUT_OF_10], rules)


def forecasts_of_test_a(learned, rows, earlier, groups, chosen, drop=None):
    """One forecast for each row, from the model that never saw its home."""
    group_of = rows["home"].map(groups).to_numpy()
    said = [None] * len(rows)
    for group, mine in learned.items():
        held = np.flatnonzero(group_of == group)
        results = replay.run(model_for(mine, chosen), rows.iloc[held], earlier, drop=drop)
        for i, result in zip(held, results):
            said[i] = result
    return said


def try_widths(table, sessions, rows, earlier, groups):
    """``{drop: {width out of 10: score}}`` on test A, for the Hanoi homes in ``rows``."""
    rows = rows.reset_index(drop=True)
    learned = group_models(rows, groups)
    home = rows["home"].to_numpy()
    real = {drop: real_minutes(table, sessions, rows, drop) for drop in DROPS_C}
    tried = {drop: {} for drop in DROPS_C}
    for width in LIMITS_OUT_OF_10:
        chosen = dict.fromkeys(DROPS_C, width)
        for drop in DROPS_C:
            said = forecasts_of_test_a(learned, rows, earlier, groups, chosen, drop=drop)
            tried[drop][width] = score(
                [home], rows["minutes_since_on"], real[drop], [f["minutes_left"] for f in said]
            )
    return tried
