"""The forecast that ships: "this room before", with the average curve for a new room.

Everything it knows about other homes is in ``forecast.json``. Everything about this room
is what the caller passes in: the temperatures of its earlier AC sessions.

The temperature 15, 30 and 60 minutes ahead is the average change of the last 3 sessions
of the room from the same minute since the AC turned on. Where none of them reaches that
far, it is the average change of the homes in ``forecast.json``. A range around it holds
the truth about 8 times out of 10. "Minutes left" is a span, and is only given when the
rule in ``forecast.json`` allows it.
"""

import json
import math
from functools import lru_cache
from pathlib import Path

import numpy as np

from .baselines import earlier_group, read_curve
from .examples import EARLIER, HORIZONS_MIN, MAX_NOW_MIN, Finished, _mean
from .sessions import MAX_AGE_MIN
from .user import predicted_minutes

FORMAT_VERSION = 1
DEFAULT_FILE = Path(__file__).resolve().parents[2] / "forecast.json"
NOT_BEFORE_MIN = 10  # no minutes left in the first minutes after the AC turned on
_TOLERANCE = 1e-6


def build_model(curve, range_widths, targets):
    """The content of ``forecast.json`` without its texts.

    curve: ``{distance: (minutes since on, change in °C)}``.
    range_widths: ``{distance: {earlier sessions: width in °C}}``, 8 out of 10.
    targets: one rule for each tested drop, smallest first. ``limits_out_of_10`` is None
        where minutes are never shown; else ``widths`` are the limits, shaped like the range.
    """
    return {
        "format_version": FORMAT_VERSION,
        "horizons_min": list(HORIZONS_MIN),
        "sessions_remembered": EARLIER,
        "max_minutes_since_on": MAX_NOW_MIN,
        "max_reading_gap_min": MAX_AGE_MIN,
        "average_curve": {
            str(h): {
                "minutes": [float(v) for v in curve[h][0]],
                "change_c": [float(v) for v in curve[h][1]],
            }
            for h in HORIZONS_MIN
        },
        "range": {"out_of_10": 8, "widths": range_widths},
        "minutes_left": {
            "not_before_min": NOT_BEFORE_MIN,
            "within_min": HORIZONS_MIN[-1],
            "targets": targets,
        },
    }


@lru_cache(maxsize=None)
def load_forecast(path=DEFAULT_FILE):
    """The content of ``forecast.json``."""
    model = json.loads(Path(path).read_text(encoding="utf-8"))
    if model["format_version"] != FORMAT_VERSION:
        raise ValueError(f"forecast format {model['format_version']} is not {FORMAT_VERSION}")
    return model


def forecast(minutes_since_on, temp_now, earlier, target=None, model=None):
    """What the room will do, or None when there is nothing to say.

    minutes_since_on: minutes since the AC turned on.
    temp_now: the last measured temperature in °C, at most 15 minutes old.
    earlier: sessions of this room that ended before this one started, oldest first. Each
        is ``{"minutes": [...], "temps": [...]}``: the measured temperature against the
        minutes since that session turned on, from 15 minutes before it. A missing reading
        is None or left out.
    target: the wanted temperature in °C, for "minutes left".

    None without a current temperature, and outside the first hour. Else ``change_c`` and
    ``temperature_c`` after 15, 30 and 60 minutes, ``range_c`` (low, high),
    ``earlier_sessions`` (how many count) and ``minutes_left``: None, or the span ``from``,
    ``estimate``, ``to`` in minutes.
    """
    model = load_forecast() if model is None else model
    if _missing(temp_now) or _missing(minutes_since_on):
        return None
    if not 0 <= minutes_since_on <= model["max_minutes_since_on"]:
        return None

    recent = [_session(s) for s in list(earlier)[-model["sessions_remembered"] :]]
    group = str(earlier_group([len(recent)])[0])
    change, temperature, limits = {}, {}, {}
    for h in model["horizons_min"]:
        key = str(h)
        value = round(
            float(_mean(s.at(minutes_since_on + h) - s.at(minutes_since_on) for s in recent)), 4
        )
        if math.isnan(value):
            value = _average(model, h, minutes_since_on)
        width = model["range"]["widths"][key][group]
        change[key] = value
        temperature[key] = float(temp_now + value)
        limits[key] = [float(temp_now + value - width), float(temp_now + value + width)]

    return {
        "change_c": change,
        "temperature_c": temperature,
        "range_c": limits,
        "earlier_sessions": len(recent),
        "minutes_left": _minutes_left(model, minutes_since_on, temp_now, target, change, group),
    }


def _missing(value):
    return value is None or math.isnan(value)


def _session(saved):
    """One earlier session as a curve; missing readings are left out."""
    minutes = np.asarray(saved["minutes"], dtype=float)
    temps = np.asarray(saved["temps"], dtype=float)  # None becomes NaN
    keep = ~np.isnan(temps)
    return Finished(None, np.nan, minutes[keep], temps[keep])


def _average(model, horizon, minutes_since_on):
    saved = model["average_curve"][str(horizon)]
    curve = {horizon: (saved["minutes"], saved["change_c"])}
    return float(read_curve(curve, horizon, [minutes_since_on])[0])


def _minutes_left(model, minutes_since_on, temp_now, target, change, group):
    """The span until the target, or None when the forecast is not sure enough to say."""
    rules = model["minutes_left"]
    if _missing(target) or minutes_since_on < rules["not_before_min"]:
        return None
    drop = temp_now - target
    if drop <= _TOLERANCE:
        return None
    # The rule of the smallest tested drop that covers this one.
    rule = next((r for r in rules["targets"] if drop <= r["drop_up_to_c"] + _TOLERANCE), None)
    if rule is None or rule["limits_out_of_10"] is None:
        return None

    horizons = model["horizons_min"]
    middle = np.array([[change[str(h)] for h in horizons]])
    width = np.array([rule["widths"][str(h)][group] for h in horizons])
    warm = predicted_minutes(middle + width, drop)[0]
    if not np.isfinite(warm):
        return None
    return {
        "from": float(predicted_minutes(middle - width, drop)[0]),
        "estimate": float(predicted_minutes(middle, drop)[0]),
        "to": float(warm),
    }
