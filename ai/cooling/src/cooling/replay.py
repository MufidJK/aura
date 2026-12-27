"""Every example of the datasets, asked of ``forecast()``, so that what is scored is what ships.

The examples are those of stage 2. For each one the forecast gets what AURA would have:
the minutes since the AC turned on, the temperature now, and the temperatures of the
earlier sessions of the room that ended before this one started.
"""

from .examples import build_examples, finished_sessions
from .forecast import forecast


def moments(table, sessions):
    """``(rows, earlier)``: the examples, and the earlier sessions for each session id."""
    rows, _ = build_examples(table, sessions)
    earlier = {}
    for name, part in table.groupby("room", sort=False):
        part = part.reset_index(drop=True)
        mine = sessions[sessions["room"] == name]
        finished = finished_sessions(part, mine)
        for session_id, on_time in zip(mine["session_id"], mine["on_time"]):
            earlier[session_id] = [
                {"minutes": f.minutes, "temps": f.temps} for f in finished if f.end < on_time
            ]
    return rows, earlier


def run(model, rows, earlier, drop=None):
    """One forecast for each row. With ``drop``, the target is that far below the temperature now."""
    return [
        forecast(
            row.minutes_since_on,
            row.temp_now,
            earlier[row.session_id],
            target=None if drop is None else row.temp_now - drop,
            model=model,
        )
        for row in rows.itertuples()
    ]
