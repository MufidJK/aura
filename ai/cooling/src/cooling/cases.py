"""Made-up inputs for forecast(), with their outputs, for testing a second implementation.

Every temperature here was invented. None comes from a dataset.
"""

import json

from .forecast import forecast

HOW_TO_USE = (
    "Made-up inputs of forecast(minutes_since_on, temp_now, earlier, target) and the output "
    "that forecast.json gives for them. earlier: the last sessions of the room, oldest first, "
    "temperature against minutes since that session turned on; null is a missing reading. "
    "An expected value of null means there is nothing to say. Compare numbers with a "
    "tolerance of 1e-6."
)
TOLERANCE = 1e-6


def _session(temps, step=15, first=0):
    return {"minutes": [first + step * k for k in range(len(temps))], "temps": temps}


TYPICAL = _session([31.6, 30.4, 29.7, 29.2, 28.9, 28.7, 28.5])
SLOW = _session([30.8, 30.3, 29.9, 29.6, 29.4, 29.3, 29.2])
STRONG = _session([33.0, 30.2, 28.6, 27.6, 27.0, 26.6, 26.3])
WEAK = _session([29.8, 29.7, 29.6, 29.5, 29.5, 29.4, 29.4])
FLAT = _session([29.0] * 9)
WARMING = _session([29.0, 29.1, 29.3, 29.4, 29.5, 29.6, 29.6])
STEEP = _session([34.0, 29.5, 26.5, 25.0, 24.2, 23.8, 23.5])
SHORT = _session([31.0, 29.9, 29.3])  # ends at minute 30
MIDDLE = _session([31.0, 29.9, 29.3, 28.9, 28.6])  # ends at minute 60
HOLE = _session([31.6, 30.4, 29.7, None, None, 28.7, 28.5])  # minutes 45 and 60 missing
FINE = _session([31.0, 30.6, 30.2, 29.9, 29.6, 29.4, None, 29.0, 28.9, 28.8, 28.7, 28.6,
                 28.5, 28.4, 28.4, 28.3, 28.3, 28.2, 28.2], step=5)  # fmt: skip
BEFORE_ON = _session([30.9, 30.8, 30.6, 29.8, 29.2, 28.8, 28.5, 28.3], step=10, first=-10)
NOTHING = _session([None, None, None])

# name, minutes since on, temperature now, target, earlier sessions
INPUTS = [
    ("no earlier session, minute 0", 0, 31.0, 30.0, []),
    ("no earlier session, minute 10", 10, 30.4, 29.4, []),
    ("no earlier session, minute 37", 37, 29.6, 28.6, []),
    ("no earlier session, minute 60", 60, 29.2, 28.2, []),
    ("1 earlier session, minute 0", 0, 31.5, 30.5, [TYPICAL]),
    ("1 earlier session, minute 10", 10, 30.6, 29.6, [STRONG]),
    ("1 earlier session, minute 37", 37, 29.4, 28.4, [TYPICAL]),
    ("1 earlier session, minute 60", 60, 28.9, 27.9, [TYPICAL]),
    ("2 earlier sessions, minute 0", 0, 31.2, 30.2, [TYPICAL, SLOW]),
    ("2 earlier sessions, minute 10", 10, 30.5, 29.5, [TYPICAL, STRONG]),
    ("2 earlier sessions, minute 37", 37, 29.3, 28.3, [TYPICAL, SLOW]),
    ("2 earlier sessions, minute 60", 60, 28.8, 27.8, [STRONG, STRONG]),
    ("3 earlier sessions, minute 0", 0, 32.0, 31.0, [SLOW, TYPICAL, STRONG]),
    ("3 earlier sessions, minute 10", 10, 30.5, 29.5, [STRONG, STRONG, STEEP]),
    ("3 earlier sessions, minute 37", 37, 29.0, 28.0, [SLOW, TYPICAL, STRONG]),
    ("3 earlier sessions, minute 60", 60, 28.5, 27.5, [SLOW, TYPICAL, STRONG]),
    ("4 earlier sessions, the oldest is dropped, minute 10", 10, 30.5, 29.5,
     [STEEP, TYPICAL, SLOW, STRONG]),
    ("4 earlier sessions, the oldest is dropped, minute 37", 37, 29.0, 28.0,
     [WARMING, TYPICAL, SLOW, STRONG]),
    ("5 earlier sessions, only the last 3 count, minute 0", 0, 31.0, 30.0,
     [STEEP, STEEP, SLOW, TYPICAL, SLOW]),
    ("5 earlier sessions, only the last 3 count, minute 10", 10, 31.0, 30.0,
     [WEAK, WEAK, STRONG, STEEP, STRONG]),
    ("only earlier session too short, average curve", 37, 29.5, 28.5, [SHORT]),
    ("one of 3 earlier sessions too short", 10, 30.3, 29.3, [SHORT, STRONG, STRONG]),
    ("earlier session too short for +60 only", 10, 30.3, 29.3, [MIDDLE]),
    ("missing reading now: silent", 10, None, 27.0, [STRONG, STRONG]),
    ("missing readings in an earlier session: gap not filled", 37, 29.3, 28.3, [HOLE]),
    ("one missing reading in 5-minute data is bridged", 10, 30.0, 29.0, [FINE]),
    ("every reading of an earlier session missing", 37, 29.3, 28.3, [NOTHING]),
    ("readings from before the AC turned on", 3, 30.7, 29.7, [BEFORE_ON]),
    ("first 10 minutes, a fast room: silent", 9, 31.0, 30.0, [STEEP, STEEP, STEEP]),
    ("first 10 minutes, minute 5: silent", 5, 31.5, 30.5, [STEEP]),
    ("not sure, the room barely cools: silent", 37, 29.5, 28.5, [WEAK, WEAK, WEAK]),
    ("not sure, nothing changes: silent", 10, 29.0, 28.0, [FLAT, FLAT]),
    ("the room warms while the AC is on: silent", 15, 29.1, 28.1, [WARMING, WARMING]),
    ("target further than 2 degrees: silent", 10, 31.0, 28.0, [STEEP, STEEP, STEEP]),
    ("target already reached: nothing left", 10, 29.0, 29.5, [STRONG]),
    ("no target: temperature only", 10, 30.5, None, [STRONG, STRONG]),
    ("after the first hour: silent", 61, 28.0, 27.0, [TYPICAL]),
    ("fast room, target half a degree below", 10, 31.0, 30.5, [STEEP, STEEP, STEEP]),
    ("fast room, target 1 degree below", 10, 31.0, 30.0, [STEEP, STEEP, STEEP]),
    ("fast room, target 1.5 degrees below", 10, 31.0, 29.5, [STEEP, STEEP, STEEP]),
    ("fast room, target 2 degrees below", 10, 31.0, 29.0, [STEEP, STEEP, STEEP]),
    ("fast room, 1 earlier session, target 2 degrees below", 15, 30.0, 28.0, [STEEP]),
    ("minute between two readings", 22, 29.9, 28.9, [TYPICAL, STRONG]),
]  # fmt: skip


def build(model):
    """The text of forecast_cases.json for this forecast, one case per line."""
    lines = []
    for name, minutes_since_on, temp_now, target, earlier in INPUTS:
        given = {
            "minutes_since_on": minutes_since_on,
            "temp_now": temp_now,
            "target": target,
            "earlier": earlier,
        }
        case = {"name": name, "input": given, "expected": forecast(model=model, **given)}
        lines.append(json.dumps(case, separators=(",", ":"), allow_nan=False))
    head = {"format_version": model["format_version"], "how_to_use": HOW_TO_USE,
            "tolerance": TOLERANCE}  # fmt: skip
    return json.dumps(head)[:-1] + ',\n"cases": [\n' + ",\n".join(lines) + "\n]}\n"
