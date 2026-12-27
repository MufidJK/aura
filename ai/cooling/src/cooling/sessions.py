"""Find "AC turned on" sessions in one cleaned room table.

Readings are one time step apart. Durations are counted as follows:

- off before the start, and an off gap inside a session: readings x step;
- minutes on: from the first to the last reading of the session, so a drop is only
  ever read while the AC is still on.

Two values describe the moment the AC turned on, as AURA would know it: ``on_time``
(exact where the dataset has a finer AC record, else the first "on" reading) and
``temp_before`` (the last measured temperature before that moment).
"""

from collections import Counter

import numpy as np
import pandas as pd

MIN_OFF_BEFORE_MIN = 30
MIN_ON_MIN = 30
MAX_SESSION_MIN = 120
DROP_AFTER_MIN = (15, 30, 60)
MAX_AGE_MIN = 15  # an older reading does not describe the room any more


def find_sessions(room, step_min, bridge_min, ac_log=None):
    """Return ``(sessions, excluded)``.

    room: ``time``, ``temp_c``, ``humidity_pct``, ``ac_on``, one row per time step.
    ac_log: AC status by time, finer than the readings, used only for ``on_time``.
    bridge_min: longest off gap that is still the same session (compressor cycling).
    excluded: how many starts were left out, by reason.
    """
    ac = room["ac_on"].to_numpy(dtype=float)
    temp = room["temp_c"].to_numpy(dtype=float)
    usable = ~np.isnan(temp) & room["humidity_pct"].notna().to_numpy()
    times = room["time"].tolist()

    sessions, excluded = [], Counter()
    for first, last in _on_periods(ac, step_min, bridge_min):
        reason = _off_before(ac, first, step_min)
        if reason is None and not usable[first]:
            reason = "no_data_at_start"
        if reason is None:
            end = min(last - first, MAX_SESSION_MIN // step_min)
            holes = np.flatnonzero(~usable[first : first + end + 1])
            if holes.size:
                end = int(holes[0]) - 1
            if end * step_min < MIN_ON_MIN:
                reason = "too_short"
        if reason:
            excluded[reason] += 1
            continue
        start = times[first]
        on_time = start if ac_log is None else on_minute(ac_log, start)
        sessions.append(
            _session(
                start,
                on_time,
                temp[first : first + end + 1],
                reading_before(room, on_time),
                step_min,
            )
        )
    return sessions, excluded


def on_minute(ac_log, start):
    """First minute of the unbroken "on" run of the AC record that reaches ``start``.

    A minute that is missing from the record, or has two different entries, ends the run.
    """
    until = ac_log[ac_log.index <= start].groupby(level=0)
    on = until.min().eq(1) & until.max().eq(1)
    first = start
    while on.get(first - pd.Timedelta(minutes=1), False):
        first -= pd.Timedelta(minutes=1)
    return first


def measured(room, column, filled):
    """The column as floats, with filled values taken out: they use a later reading."""
    values = room[column].to_numpy(dtype=float, copy=True)
    if filled in room:
        values[room[filled].to_numpy(dtype=bool)] = np.nan
    return values


def reading_before(room, on_time):
    """Last measured temperature before ``on_time``, at most MAX_AGE_MIN old, else NaN."""
    temp = measured(room, "temp_c", "temp_filled")
    age = ((on_time - room["time"]) / pd.Timedelta(minutes=1)).to_numpy()
    usable = np.flatnonzero((age > 0) & (age <= MAX_AGE_MIN) & ~np.isnan(temp))
    return float(temp[usable[-1]]) if usable.size else np.nan


def _on_periods(ac, step_min, bridge_min):
    """(first, last) reading of each on period, short known off gaps included."""
    periods = []
    for i in np.flatnonzero(ac == 1):
        if periods:
            last = periods[-1][1]
            gap = ac[last + 1 : i]
            if np.all(gap == 0) and gap.size * step_min <= bridge_min:
                periods[-1][1] = int(i)
                continue
        periods.append([int(i), int(i)])
    return periods


def _off_before(ac, first, step_min):
    """Why the time before ``first`` does not allow a session, or None."""
    i = first - 1
    while i >= 0 and ac[i] == 0:
        i -= 1
    if (first - 1 - i) * step_min >= MIN_OFF_BEFORE_MIN:
        return None
    if i < 0 or np.isnan(ac[i]):
        return "off_before_unknown"
    return "off_before_too_short"


def _session(start, on_time, temp, temp_before, step_min):
    session = {
        "start": start,
        "on_time": on_time,
        "minutes_on": (len(temp) - 1) * step_min,
        "temp_start": round(float(temp[0]), 3),
        "temp_before": round(float(temp_before), 3),
    }
    for minutes in DROP_AFTER_MIN:
        k = minutes // step_min
        session[f"drop_{minutes}"] = (
            round(float(temp[0] - temp[k]), 3) if k < len(temp) else None
        )
    session["does_not_cool"] = bool(temp[1:].min() >= temp[0])
    return session
