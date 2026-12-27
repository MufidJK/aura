"""What a user notices: how often a forecast is far off, and minutes until a target.

A predicted curve is read with straight lines between now and 15, 30 and 60 minutes. It
is compared with the first real reading at or below the target.
"""

import numpy as np
import pandas as pd

from .examples import HORIZONS_MIN, Readings, minutes_of
from .models import home_weights
from .ranges import weighted_quantile

TARGETS_C = (1.0, 2.0)  # below the temperature now
WITHIN_MIN = HORIZONS_MIN[-1]  # a target further away is "not within 60 minutes"
CLOSE_MIN = 10
SMALL_C, LARGE_C = 0.5, 1.0
_TOLERANCE = 1e-6


def predicted_minutes(curve, target):
    """Minutes until each curve reaches the target; infinite if not within 60.

    ``curve`` holds the predicted change at 15, 30 and 60 minutes, one row per moment.
    """
    minutes = (0.0, *HORIZONS_MIN)
    values = np.column_stack([np.zeros(len(curve)), curve])
    result = np.full(len(curve), np.inf)
    for k in range(len(minutes) - 1):
        here = np.isinf(result) & (values[:, k + 1] <= -target + _TOLERANCE)
        step = values[here, k] - values[here, k + 1]
        share = (values[here, k] + target) / step
        result[here] = minutes[k] + (minutes[k + 1] - minutes[k]) * np.clip(share, 0, 1)
    return result


def real_minutes(table, sessions, moments, target):
    """Minutes until the first real reading at or below the target.

    Infinite: not within 60 minutes. Missing: the session ended before we could know.
    Filled values are not real readings.
    """
    lines = sessions.set_index("session_id")
    end_of = pd.to_datetime(lines["start"]) + pd.to_timedelta(
        lines["minutes_on"].astype(float), unit="min"
    )
    moments = moments.reset_index(drop=True)
    now = minutes_of(moments["time"]).to_numpy()
    end = minutes_of(end_of.reindex(moments["session_id"])).to_numpy()
    temp_now = moments["temp_now"].to_numpy(dtype=float)
    rooms = table[table["room"].isin(moments["room"])].groupby("room", sort=False)
    result = np.full(len(moments), np.nan)
    for room, rows in moments.groupby("room", sort=False).indices.items():
        readings = Readings(rooms.get_group(room), "temp_c", "temp_filled")
        for i in rows:
            first = np.searchsorted(readings.minutes, now[i], side="right")
            last = np.searchsorted(
                readings.minutes, min(now[i] + WITHIN_MIN, end[i]), side="right"
            )
            reached = np.flatnonzero(
                readings.values[first:last] <= temp_now[i] - target + _TOLERANCE
            )
            if reached.size:
                result[i] = readings.minutes[first + reached[0]] - now[i]
            elif end[i] >= now[i] + WITHIN_MIN:
                result[i] = np.inf
    return result


def _per_home(homes, values):
    """The mean inside each home, then over the homes; missing without a case."""
    if not len(values):
        return np.nan
    return float(pd.Series(values, dtype=float).groupby(np.asarray(homes)).mean().mean())


def target_metrics(homes, real, predicted):
    """How well the minutes to a target are told. Every home counts the same.

    ``real`` is missing where the session ended too early: those cases are left out.
    """
    homes, real, predicted = (np.asarray(v) for v in (homes, real, predicted))
    known = ~np.isnan(real)
    reached = known & np.isfinite(real)
    never = known & np.isinf(real)
    said = np.isfinite(predicted)
    both = reached & said
    error = np.abs(predicted[both] - real[both])
    close = np.full(len(real), np.inf)
    close[both] = error
    return {
        "cases": int(known.sum()),
        "reached": int(reached.sum()),
        "not_reached": int(never.sum()),
        "left_out": int((~known).sum()),
        "middle_error": (
            weighted_quantile(error, home_weights(homes[both]), 0.5) if both.any() else np.nan
        ),
        "within_10": _per_home(homes[both], error <= CLOSE_MIN + _TOLERANCE),
        "right_within_10": _per_home(homes[reached], close[reached] <= CLOSE_MIN + _TOLERANCE),
        "said_never_but_reached": _per_home(homes[reached], ~said[reached]),
        "said_reached_but_never": _per_home(homes[never], said[never]),
    }


def error_shares(homes, error):
    """How often the error is at most 0.5 °C, and how often it is more than 1 °C."""
    error = np.asarray(error, dtype=float)
    return (
        _per_home(homes, error <= SMALL_C + _TOLERANCE),
        _per_home(homes, error > LARGE_C + _TOLERANCE),
    )
