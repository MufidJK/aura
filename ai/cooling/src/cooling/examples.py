"""Build the inputs a model may see, and the answers it is scored against.

    python -m cooling.examples --out <folder>

An example is one moment ("now") inside one session: a measured reading while the AC is
on, at most 60 minutes after it turned on. Inputs use readings up to "now" and sessions of
the same room that ended before this one started. Only the answers look ahead.
"""

import argparse
from collections import Counter
from dataclasses import dataclass

import numpy as np
import pandas as pd

from .prepare import SESSIONS_FILE, TABLE_FILE, check_out_dir
from .sessions import DROP_AFTER_MIN, MAX_AGE_MIN, measured

MAX_NOW_MIN = 60
HORIZONS_MIN = (15, 30, 60)
TREND_MIN = 15
EARLIER = 3  # sessions of the same room that are remembered

# What a model may see. Same meaning in both datasets; nothing names the dataset or room.
INPUT_COLUMNS = [
    "temp_now",
    "humidity_now",
    "minutes_since_on",
    "temp_before",
    "change_since_before",
    "change_last_15",
    "earlier_count",
    *(f"earlier_drop_{n}" for n in DROP_AFTER_MIN),
]
# The guess "this room before": past sessions only, at the same minute since the start.
ROOM_COLUMNS = [f"room_ahead_{h}" for h in HORIZONS_MIN]
# Temperature change from now. The only columns that look ahead.
ANSWER_COLUMNS = [f"ahead_{h}" for h in HORIZONS_MIN]
COLUMNS = [
    "dataset", "home", "room", "session_id", "time",
    *INPUT_COLUMNS, *ROOM_COLUMNS, *ANSWER_COLUMNS,
]  # fmt: skip

EXAMPLES_FILE = "examples.csv.gz"
COUNTS_FILE = "example_counts.csv"

_EPOCH = pd.Timestamp("2000-01-01")


def minutes_of(time):
    """Times as minutes on one clock, the one ``Readings`` uses."""
    return (time - _EPOCH) / pd.Timedelta(minutes=1)


class Readings:
    """The measured readings of one column of one room. Filled values are left out."""

    def __init__(self, table, column, filled):
        values = measured(table, column, filled)
        keep = ~np.isnan(values)
        self.minutes = minutes_of(table["time"]).to_numpy()[keep]
        self.values = values[keep]

    def last(self, at):
        """(value, minutes old) of the last reading at or before ``at``.

        None when there is no reading or it is older than MAX_AGE_MIN.
        """
        at = minutes_of(at)
        i = np.searchsorted(self.minutes, at, side="right") - 1
        if i < 0 or at - self.minutes[i] > MAX_AGE_MIN:
            return None
        return self.values[i], at - self.minutes[i]


@dataclass
class Finished:
    """One session as measured temperature against minutes since the AC turned on."""

    end: pd.Timestamp
    temp_before: float
    minutes: np.ndarray
    temps: np.ndarray

    def at(self, minute):
        """Temperature at this minute, on a straight line between two readings."""
        k = np.searchsorted(self.minutes, minute)
        if k < len(self.minutes) and self.minutes[k] == minute:
            return self.temps[k]
        if k in (0, len(self.minutes)) or self.minutes[k] - self.minutes[k - 1] > MAX_AGE_MIN:
            return np.nan
        return np.interp(minute, self.minutes[k - 1 : k + 1], self.temps[k - 1 : k + 1])


def finished_sessions(table, sessions):
    """The sessions of the room in ``table`` as curves, in the order they ended."""
    if not len(sessions):
        return []
    step = int(table["step_min"].iloc[0])
    times = table["time"]
    temp = measured(table, "temp_c", "temp_filled")
    minutes = minutes_of(times).to_numpy()
    finished = []
    for s in sessions[sessions["room"] == table["room"].iloc[0]].to_dict("records"):
        first = int(times.searchsorted(s["start"]))
        last = first + int(s["minutes_on"]) // step
        rows = slice(max(0, first - MAX_AGE_MIN // step - 1), last + 1)
        since = minutes[rows] - minutes_of(s["on_time"])
        keep = (since >= -MAX_AGE_MIN) & ~np.isnan(temp[rows])
        finished.append(Finished(times.iloc[last], s["temp_before"], since[keep], temp[rows][keep]))
    return sorted(finished, key=lambda f: f.end)


def moment_inputs(temp, humidity, finished, now, on_time, temp_before):
    """The inputs and the room guess at ``now``; None when a needed reading is missing.

    Nothing later than ``now`` is read: ``temp`` and ``humidity`` are only asked for
    readings at or before it, and ``finished`` sessions count only if they ended before
    ``on_time``.
    """
    current = temp.last(now)
    moisture = humidity.last(now)
    then = temp.last(now - pd.Timedelta(minutes=TREND_MIN))
    if current is None or moisture is None or then is None or np.isnan(temp_before):
        return None

    temp_now = current[0]
    since_on = (now - on_time) / pd.Timedelta(minutes=1)
    # The older reading can be more than 15 minutes back: give the change per 15 minutes.
    span = TREND_MIN + then[1]
    recent = [s for s in finished if s.end < on_time][-EARLIER:]

    values = {
        "temp_now": temp_now,
        "humidity_now": moisture[0],
        "minutes_since_on": since_on,
        "temp_before": temp_before,
        "change_since_before": temp_now - temp_before,
        "change_last_15": (temp_now - then[0]) * TREND_MIN / span,
        "earlier_count": len(recent),
    }
    for n in DROP_AFTER_MIN:
        values[f"earlier_drop_{n}"] = _mean(s.temp_before - s.at(n) for s in recent)
    for h in HORIZONS_MIN:
        values[f"room_ahead_{h}"] = _mean(s.at(since_on + h) - s.at(since_on) for s in recent)
    return {name: round(float(value), 4) for name, value in values.items()}


def _mean(values):
    """Mean of the values that exist, else missing. Never 0 for "nothing known"."""
    known = [v for v in values if not np.isnan(v)]
    return sum(known) / len(known) if known else np.nan


def build_examples(table, sessions):
    """Return ``(examples, counts)`` from the stage 1 table and sessions.

    counts: moments and sessions that gave no example, by (dataset, reason).
    """
    rows, counts = [], Counter()
    for name, part in table.groupby("room", sort=False):
        part = part.reset_index(drop=True)
        mine = sessions[sessions["room"] == name].sort_values("start")
        if not len(mine):
            continue
        step = int(part["step_min"].iloc[0])
        times = part["time"]
        answer_temp = measured(part, "temp_c", "temp_filled")
        temp = Readings(part, "temp_c", "temp_filled")
        humidity = Readings(part, "humidity_pct", "humidity_filled")
        finished = finished_sessions(part, mine)

        for s in mine.to_dict("records"):
            dataset = s["dataset"]
            if np.isnan(s["temp_before"]):
                counts[dataset, "no_temp_before"] += 1
                continue
            first = int(times.searchsorted(s["start"]))
            last = first + int(s["minutes_on"]) // step
            for i in range(first, last + 1):
                now = times.iloc[i]
                if now - s["on_time"] > pd.Timedelta(minutes=MAX_NOW_MIN):
                    break
                if np.isnan(answer_temp[i]):
                    counts[dataset, "now_not_measured"] += 1
                    continue
                inputs = moment_inputs(
                    temp, humidity, finished, now, s["on_time"], s["temp_before"]
                )
                if inputs is None:
                    counts[dataset, "reading_too_old"] += 1
                    continue
                answers = {}
                for h in HORIZONS_MIN:
                    later = i + h // step
                    change = answer_temp[later] - answer_temp[i] if later <= last else np.nan
                    answers[f"ahead_{h}"] = round(float(change), 4)
                identity = {key: s[key] for key in ("dataset", "home", "room", "session_id")}
                rows.append({**identity, "time": now, **inputs, **answers})
    return pd.DataFrame(rows, columns=COLUMNS), counts


def read_stage_1(folder):
    """The table and the sessions that ``python -m cooling.prepare`` wrote."""
    for name in (TABLE_FILE, SESSIONS_FILE):
        if not (folder / name).is_file():
            raise FileNotFoundError(
                f"{name} is not in the --out folder; run python -m cooling.prepare first"
            )
    table = pd.read_csv(folder / TABLE_FILE, parse_dates=["time"])
    sessions = pd.read_csv(folder / SESSIONS_FILE, parse_dates=["start", "on_time"])
    return table, sessions


def run(out_dir):
    out = check_out_dir(out_dir, names=(EXAMPLES_FILE, COUNTS_FILE))
    examples, counts = build_examples(*read_stage_1(out))
    examples.to_csv(
        out / EXAMPLES_FILE,
        index=False,
        date_format="%Y-%m-%d %H:%M",
        lineterminator="\n",
        compression={"method": "gzip", "compresslevel": 6, "mtime": 0},
    )
    pd.DataFrame(
        [(dataset, reason, n) for (dataset, reason), n in sorted(counts.items())],
        columns=["dataset", "reason", "count"],
    ).to_csv(out / COUNTS_FILE, index=False, lineterminator="\n")
    return examples, counts


def main(argv=None):
    parser = argparse.ArgumentParser(prog="python -m cooling.examples", description=__doc__)
    parser.add_argument("--out", required=True, help="folder that cooling.prepare wrote to")
    args = parser.parse_args(argv)
    try:
        examples, counts = run(args.out)
    except (FileNotFoundError, ValueError) as error:
        parser.exit(1, f"error: {error}\n")
    for dataset, part in examples.groupby("dataset", sort=False):
        print(f"{dataset}: {len(part)} examples from {part['session_id'].nunique()} sessions")
    for (dataset, reason), n in sorted(counts.items()):
        print(f"{dataset}: left out, {reason}: {n}")


if __name__ == "__main__":
    main()
