"""The numbers of the model report. Summaries only: nothing names a home or a room.

Every number is computed inside each home first, so each home counts the same.
"""

import numpy as np
import pandas as pd

from . import baselines, choice, user
from .examples import HORIZONS_MIN

# The groups of moments that sections of the report are split by.
SPLITS = [
    ("All", None, None),
    *((f"{g} earlier", "earlier", g) for g in baselines.EARLIER_GROUPS),
    *((f"{g} min", "minutes", g) for g in baselines.MINUTE_GROUPS),
]
_SLACK = 1e-9


def _mask(frame, column, group):
    return np.ones(len(frame), bool) if column is None else (frame[column] == group).to_numpy()


def _homes_mean(frame, values):
    return float(pd.Series(np.asarray(values, dtype=float)).groupby(frame["home"].to_numpy()).mean().mean())


def main_table(scored):
    """The main number of every guess and model, and home against home."""
    rows = choice.main_rows(scored)
    errors = pd.DataFrame(
        {name: choice.home_errors(rows, name) for name in choice.PREDICTORS}
    )
    rounded = errors.round(9)
    lowest = rounded.eq(rounded.min(axis=1), axis=0)
    alone = lowest.sum(axis=1) == 1
    table = {
        name: {
            "average": float(errors[name].mean()),
            "middle": float(errors[name].median()),
            "worst": float(errors[name].max()),
            "lowest_in": int((lowest[name] & alone).sum()),
            "beats_room": int((rounded[name] < rounded["room_before"]).sum()),
        }
        for name in choice.PREDICTORS
    }
    versus = {
        a: {b: int((rounded[a] < rounded[b]).sum()) for b in choice.PREDICTORS}
        for a in choice.PREDICTORS
    }
    return {"rows": table, "versus": versus, "homes": len(errors), "examples": len(rows)}


def errors_by(scored, column):
    """Average error for each distance and group (``None``: one group of all)."""
    groups = [None] if column is None else (
        baselines.EARLIER_GROUPS if column == "earlier" else baselines.MINUTE_GROUPS
    )
    found = []
    for h in HORIZONS_MIN:
        at = scored[scored["horizon"] == h]
        for group in groups:
            part = at[_mask(at, column if group else None, group)]
            if len(part):
                errors = {
                    name: float(choice.home_errors(part, name).mean())
                    for name in choice.PREDICTORS
                }
                found.append({"horizon": h, "group": group or "all", **errors})
    return found


def range_rows(scored, name):
    """How often the truth was inside the range, and the range's half width."""
    found = []
    for h in HORIZONS_MIN:
        at = scored[scored["horizon"] == h]
        for label, column, group in SPLITS[:4]:
            part = at[_mask(at, column, group)]
            if len(part):
                inside = (part[name] - part["actual"]).abs() <= part[f"w_{name}"] + _SLACK
                found.append(
                    {
                        "horizon": h,
                        "label": label,
                        "inside": _homes_mean(part, inside),
                        "width": _homes_mean(part, part[f"w_{name}"]),
                    }
                )
    return found


def share_rows(scored, names):
    """Error at +30 minutes: how often at most 0.5 °C, and how often more than 1 °C."""
    at = scored[scored["horizon"] == 30]
    found = []
    for label, column, group in SPLITS:
        part = at[_mask(at, column, group)]
        if len(part):
            shares = {
                name: user.error_shares(part["home"], (part[name] - part["actual"]).abs())
                for name in names
            }
            found.append({"label": label, **shares})
    return found


def target_rows(moments, table, sessions, names):
    """Minutes to 1 and 2 °C below now: ``{target: [row per group of moments]}``."""
    moments = moments.assign(
        earlier=baselines.earlier_group(moments["earlier_count"]),
        minutes=baselines.minute_group(moments["minutes_since_on"]),
    )
    result = {}
    for target in user.TARGETS_C:
        real = user.real_minutes(table, sessions, moments, target)
        said = {
            name: user.predicted_minutes(
                moments[[f"{name}_{h}" for h in HORIZONS_MIN]].to_numpy(), target
            )
            for name in names
        }
        rows = []
        for label, column, group in SPLITS:
            keep = _mask(moments, column, group)
            if keep.any():
                rows.append(
                    {
                        "label": label,
                        **{
                            name: user.target_metrics(
                                moments["home"].to_numpy()[keep], real[keep], said[name][keep]
                            )
                            for name in names
                        },
                    }
                )
        result[target] = rows
    return result
