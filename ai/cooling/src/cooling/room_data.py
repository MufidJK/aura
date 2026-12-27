"""From the files of the room recorder to the tables that the forecast is tested on.

The recorder is ``dashboard/tools/record-room.ts``. The rules here are fixed in
ROOM_TEST_PLAN.md. Times are the time the laptop received a message, as UTC.
"""

import json
from collections import Counter
from dataclasses import dataclass
from datetime import datetime, timezone
from pathlib import Path

import numpy as np
import pandas as pd

from .clean import clean_room
from .examples import Readings
from .prepare import BRIDGE_MIN, SESSION_COLUMNS, TABLE_COLUMNS
from .sessions import MIN_OFF_BEFORE_MIN, find_sessions

FILES = "room-*.jsonl"
STEP_MIN = 5
MAX_AGE_MIN = 2  # an older reading says nothing about the room or the AC
SAME_EVENT_MIN = 10  # the device may notice a change this long before the time by hand
SAME_MOMENT_MIN = 2  # a device that says the opposite this close to a time by hand is wrong
BRIDGE = BRIDGE_MIN["hyderabad"]  # the stage 1 rule for 5-minute data
ROOM = "room"
_STATUS = {"on": 1.0, "off": 0.0, "unknown": np.nan}


@dataclass
class Data:
    """One recording. ``table`` and ``sessions`` are shaped like those of stage 1."""

    table: pd.DataFrame
    sessions: pd.DataFrame
    fine: pd.DataFrame  # every real reading, about one every 15 seconds
    left_out: dict
    days: int
    readings: int
    breaks: int
    by_hand: int


def read_records(folder):
    """``(records, broken lines)`` of every day file, in time order."""
    files = sorted(Path(folder).glob(FILES))
    if not files:
        raise FileNotFoundError(f"there is no {FILES} in the --data folder")
    records, broken = [], 0
    for path in files:
        for line in path.read_text(encoding="utf-8", errors="replace").split("\n"):
            if not line.strip():
                continue
            record = _record(line)
            if record is None:
                broken += 1
            else:
                records.append(record)
    return sorted(records, key=lambda r: r["at"]), broken


def _record(line):
    try:
        record = json.loads(line)
        at = datetime.fromisoformat(record["at"])
        if record["kind"] == "ac" and record["power"] not in _STATUS:
            return None
        utc = pd.Timestamp(at.astimezone(timezone.utc).replace(tzinfo=None))
        return record | {"at": utc, "kind": record["kind"], "day": record["at"][:10]}
    except (ValueError, KeyError, TypeError):
        return None


def ac_timeline(records):
    """``(times, status)``: from each time on, the AC status is 1, 0, or unknown (NaN)."""
    age = pd.Timedelta(minutes=MAX_AGE_MIN)
    alive = [r["at"] for r in records if r["kind"] == "reading"]
    events = []
    for this, following in zip(alive, [*alive[1:], None]):
        if following is None or following - this > age:
            events.append((this + age + pd.Timedelta(seconds=1), 0, None))
    for r in records:
        if r["kind"] == "ac":
            events.append((r["at"], 2 if r["source"] == "hand" else 1, r))
    hands = [(r["at"], _STATUS[r["power"]]) for _, order, r in events if order == 2]

    times, status = [], []
    now = np.nan
    word = None  # the status by hand, while nothing newer has replaced it
    fresh = False  # a time by hand since the last gap
    said = None  # what the device said last
    for at, _, r in sorted(events, key=lambda e: e[:2]):
        if r is None:
            now, fresh = np.nan, False
        elif r["source"] == "hand":
            now = word = _STATUS[r["power"]]
            fresh = True
        else:
            value = _STATUS[r["power"]]
            before, said = said, (r["power"], r["source"])
            # A repeated state after a new connection is not a change.
            change = not r.get("snapshot") or (before is not None and said != before)
            if change and _overruled(at, value, hands):
                continue
            if np.isnan(value):
                if word is None:
                    now = np.nan
            elif change:
                now, word = value, None
            elif not fresh:
                now = value if word in (None, value) else np.nan
        times.append(at)
        status.append(now)
    return pd.DatetimeIndex(times), np.array(status, dtype=float)


def _overruled(at, value, hands):
    """A time by hand says better what happened at this moment."""
    same_event = pd.Timedelta(minutes=SAME_EVENT_MIN)
    same_moment = pd.Timedelta(minutes=SAME_MOMENT_MIN)
    for hand_at, hand_value in hands:
        if value == hand_value and pd.Timedelta(0) <= hand_at - at <= same_event:
            return True
        if not np.isnan(value) and value != hand_value and abs(hand_at - at) <= same_moment:
            return True
    return False


def status_at(timeline, moments):
    """The AC status at one moment or at many."""
    times, status = timeline
    index = times.searchsorted(moments, side="right") - 1
    if np.ndim(index) == 0:
        return status[index] if index >= 0 else np.nan
    values = status[np.maximum(index, 0)] if len(status) else np.full(len(index), np.nan)
    return np.where(index >= 0, values, np.nan)


def _real_readings(records):
    """Every reading with a working sensor."""
    rows = [
        (r["at"], r["temp_c"], r.get("humidity_pct"))
        for r in records
        if r["kind"] == "reading" and r.get("temp_ok") and r.get("temp_c") is not None
    ]
    frame = pd.DataFrame(rows, columns=["time", "temp_c", "humidity_pct"])
    return frame.astype({"time": "datetime64[ns]", "temp_c": float, "humidity_pct": float})


def _every_5_minutes(readings, first, last, timeline):
    """The last real reading at each 5-minute moment, at most MAX_AGE_MIN old."""
    step = f"{STEP_MIN}min"
    start = first.ceil(step)
    end = max(start, (last + pd.Timedelta(minutes=MAX_AGE_MIN)).floor(step))
    times = pd.date_range(start, end, freq=step)
    table = pd.DataFrame({"time": times})
    for column in ("temp_c", "humidity_pct"):
        known = Readings(readings, column, "filled")
        found = [known.last(time) for time in times]
        table[column] = [
            np.nan if f is None or f[1] > MAX_AGE_MIN + 1e-9 else f[0] for f in found
        ]
    table["ac_on"] = status_at(timeline, times)
    return table


def _known_off(found, left_out, ac_log):
    """The sessions after 30 minutes of known "off", and the count of the others.

    Stage 1 counts readings: 6 of them, 5 minutes apart, can be only 26 minutes of "off".
    """
    kept, left_out = [], Counter(left_out)
    for session in found:
        start = session["on_time"] - pd.Timedelta(minutes=MIN_OFF_BEFORE_MIN)
        before = ac_log.reindex(pd.date_range(start, periods=MIN_OFF_BEFORE_MIN, freq="min"))
        if before.isna().any():
            left_out["off_before_unknown"] += 1
        elif (before == 1).any():
            left_out["off_before_too_short"] += 1
        else:
            kept.append(session)
    return kept, dict(left_out)


def tables(records):
    """The readings of every 5 minutes with their sessions, by the stage 1 rules."""
    alive = [r["at"] for r in records if r["kind"] == "reading"]
    if not alive:
        raise ValueError("there is no reading in these files")
    timeline = ac_timeline(records)
    readings = _real_readings(records)
    table, _ = clean_room(_every_5_minutes(readings, alive[0], alive[-1], timeline), STEP_MIN)

    # As for Hyderabad: the AC turned on at the first minute of the record that says "on".
    minutes = pd.date_range(
        alive[0].floor("min"), table["time"].iloc[-1], freq="min"
    )
    ac_log = pd.Series(status_at(timeline, minutes), index=minutes)
    found, left_out = _known_off(*find_sessions(table, STEP_MIN, BRIDGE, ac_log), ac_log)

    identity = {"dataset": ROOM, "home": ROOM, "room": ROOM}
    sessions = pd.DataFrame(
        [{"session_id": f"{s['start']:%Y%m%dT%H%M}", **identity, **s} for s in found],
        columns=SESSION_COLUMNS,
    )
    table = table.assign(**identity, room_type="bedroom", step_min=STEP_MIN)[TABLE_COLUMNS]
    age = pd.Timedelta(minutes=MAX_AGE_MIN)
    return Data(
        table=table,
        sessions=sessions,
        fine=readings.assign(room=ROOM),
        left_out=left_out,
        days=len({r["day"] for r in records}),
        readings=len(alive),
        breaks=sum(b - a > age for a, b in zip(alive, alive[1:])),
        by_hand=sum(r["kind"] == "ac" and r["source"] == "hand" for r in records),
    )
