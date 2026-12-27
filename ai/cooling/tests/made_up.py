"""Made-up example rows and sessions for the stage 4 tests."""

import numpy as np
import pandas as pd

from cooling import examples

DAY = pd.Timestamp("2020-01-01")
MINUTES = (0, 15, 30, 45, 60)


def session(room, number, ahead_30=-1.0, minutes=(0,), dataset="hanoi", lasts=120, **inputs):
    """One session that starts on day ``number``: its rows and its line in sessions.csv.

    The 15 and 60 minute answers follow the 30 minute one. Inputs that are not given are 0,
    and the values of earlier sessions are missing.
    """
    home = room.rsplit("-", 1)[0]
    on_time = DAY + pd.Timedelta(days=number)
    rows = []
    for minute in minutes:
        values = dict.fromkeys(examples.COLUMNS, 0.0)
        values.update(dict.fromkeys([f"earlier_drop_{n}" for n in (15, 30, 60)], np.nan))
        values.update(dict.fromkeys(examples.ROOM_COLUMNS, np.nan))
        values.update(
            dataset=dataset, home=home, room=room, session_id=f"{room}-{number}",
            time=on_time + pd.Timedelta(minutes=minute), minutes_since_on=minute,
            ahead_15=ahead_30 / 2, ahead_30=ahead_30, ahead_60=ahead_30 * 2,
        )  # fmt: skip
        values.update(inputs)
        rows.append(values)
    line = {
        "session_id": f"{room}-{number}", "dataset": dataset, "home": home, "room": room,
        "start": on_time, "on_time": on_time, "minutes_on": lasts, "temp_before": 30.0,
    }  # fmt: skip
    return rows, line


def made(*sessions):
    """``(rows, sessions)`` as two tables."""
    rows = [row for part, _ in sessions for row in part]
    return (
        pd.DataFrame(rows, columns=examples.COLUMNS),
        pd.DataFrame([line for _, line in sessions]),
    )


def random_homes(seed=0, homes=10, per_home=6, dataset="hanoi", prefix="H"):
    """Homes whose sessions differ by home and by chance, with every input filled."""
    rng = np.random.default_rng(seed)
    sessions = []
    for h in range(homes):
        level = rng.normal(0, 0.5)
        for number in range(per_home):
            rows, line = session(f"{prefix}{h}-BR", number, minutes=MINUTES, dataset=dataset)
            strength = level + rng.normal(-1.0, 0.2)
            for row in rows:
                before = 29 + rng.random() * 3
                now = before - 0.02 * row["minutes_since_on"] + rng.normal(0, 0.1)
                change = strength * np.exp(-row["minutes_since_on"] / 40) + rng.normal(0, 0.1)
                row.update(
                    temp_now=round(now, 1), temp_before=round(before, 1),
                    humidity_now=round(50 + rng.normal(0, 5), 1),
                    change_since_before=round(now - before, 1),
                    change_last_15=round(rng.normal(-0.3, 0.2), 1),
                    earlier_count=min(number, 3),
                    ahead_15=round(change / 2, 1), ahead_30=round(change, 1),
                    ahead_60=round(change * 1.5, 1),
                )  # fmt: skip
                if number:
                    row.update(
                        earlier_drop_15=-level / 2 + 0.5, earlier_drop_30=-level + 1,
                        earlier_drop_60=-level + 1.4, room_ahead_15=change / 2 + 0.05,
                        room_ahead_30=change + 0.05, room_ahead_60=change * 1.5 + 0.05,
                    )  # fmt: skip
            sessions.append((rows, line))
    return made(*sessions)
