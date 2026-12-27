"""A made-up bedroom, written as the recorder writes it. No number here was measured.

The AC is off for 60 minutes at 30.0 °C, then on for 90 minutes. While it is on the
temperature falls by ``rate`` °C every minute for 40 minutes and then stays. Every rate is
chosen so that the results can be worked out by hand.
"""

import json
from datetime import datetime, timedelta, timezone

START = datetime(2026, 1, 5, 18, 0, tzinfo=timezone(timedelta(hours=7)))
OFF_MIN, ON_MIN, FALL_MIN = 60, 90, 40
ROOM_C = 30.0
EVERY_S = 15


def stamp(minute):
    """The ``at`` of a record, ``minute`` minutes after the start."""
    return (START + timedelta(minutes=minute)).isoformat(timespec="seconds")


def reading(minute, temp=ROOM_C, ok=True, ts=None):
    return {
        "at": stamp(minute), "kind": "reading", "ts": ts,
        "temp_c": None if temp is None else round(temp, 4),
        "humidity_pct": 60 if ok else None, "temp_ok": ok,
    }  # fmt: skip


def ac(minute, power, source="app", snapshot=False):
    record = {"at": stamp(minute), "kind": "ac", "power": power, "source": source}
    return record | ({"snapshot": True} if snapshot else {})


def hand(minute, power):
    return ac(minute, power, source="hand")


def link(minute, online):
    return {"at": stamp(minute), "kind": "recorder", "online": online}


def session_start(number):
    """The minute at which session ``number`` (from 1) turns on."""
    return number * OFF_MIN + (number - 1) * ON_MIN


def room(rates, first="off", noticed=True, gap=None):
    """The records of one recording with a session for each rate.

    first: what the device says about the AC at the start.
    noticed: False when the device hears nothing and every time is given by hand.
    gap: (from, to) minutes without any message, as when the laptop loses the network.
    """
    records = [link(0, True), ac(0, first, snapshot=True)]
    end = session_start(len(rates)) + ON_MIN + OFF_MIN
    starts = {session_start(n + 1): rate for n, rate in enumerate(rates)}
    entry = ac if noticed else hand
    rate, on_since = 0.0, None
    for quarter in range(int(end * 60 / EVERY_S)):
        minute = quarter * EVERY_S / 60
        if minute in starts:
            rate, on_since = starts[minute], minute
            records.append(entry(minute, "on"))
        if on_since is not None and minute == on_since + ON_MIN:
            on_since = None
            records.append(entry(minute, "off"))
        temp = ROOM_C if on_since is None else ROOM_C - rate * min(minute - on_since, FALL_MIN)
        if gap and gap[0] <= minute < gap[1]:
            continue
        if gap and minute == gap[1]:
            device = "off" if on_since is None else "on"
            records += [link(gap[0], False), link(minute, True), ac(minute, device, snapshot=True)]
        records.append(reading(minute, temp))
    return records


def write(folder, records):
    """One file per day, one line per record, like the recorder."""
    folder.mkdir(parents=True, exist_ok=True)
    days = {}
    for record in records:
        days.setdefault(record["at"][:10], []).append(json.dumps(record))
    for day, lines in days.items():
        (folder / f"room-{day}.jsonl").write_text("\n".join(lines) + "\n", encoding="utf-8")
    return folder
