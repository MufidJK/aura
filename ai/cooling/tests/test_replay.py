"""Every example through forecast(): the same as stage 3, and blind to the future."""

import numpy as np
import pandas as pd
import pytest
from conftest import garble_after, room, sessions_of
from test_examples import future_room
from test_forecast import RANGE, widths

from cooling import baselines, replay
from cooling.examples import Readings, finished_sessions
from cooling.forecast import build_model, forecast

WIDE = widths((0.1, 0.1, 0.1), (0.15, 0.15, 0.15), (0.2, 0.2, 0.2))
RULES = [
    {"drop_up_to_c": 1.0, "limits_out_of_10": 8, "widths": WIDE},
    {"drop_up_to_c": 2.0, "limits_out_of_10": 8, "widths": WIDE},
]


def many_sessions(step, seed, name, home):
    """A made-up room with 7 sessions of uneven length and cooling, and a few holes."""
    rng = np.random.default_rng(seed)
    temps, ac = [], []
    for _ in range(7):
        start = 30 + rng.random() * 2
        on = int(rng.integers(30 // step + 1, 100 // step + 1))
        fall = rng.random(on) * 0.05 * step
        temps += list(np.round(np.full(60 // step, start), 1))
        temps += list(np.round(start - np.cumsum(fall), 1))
        ac += [0] * (60 // step) + [1] * on
    table = room(temps, ac, step=step, name=name, home=home)
    table.loc[rng.random(len(table)) < 0.03, "temp_filled"] = True
    return table


def rooms():
    return pd.concat(
        [many_sessions(5, 1, "H1-BR", "H1"), many_sessions(15, 2, "H2-BR", "H2")],
        ignore_index=True,
    )


def curve_model(rows):
    return build_model(baselines.learn_curve(rows), RANGE, RULES)


def test_every_change_is_exactly_the_stage_3_guess():
    table = rooms()
    rows, earlier = replay.moments(table, sessions_of(table))
    model = curve_model(rows)

    said = replay.run(model, rows, earlier)

    guessed = baselines.guess(rows, baselines.learn_curve(rows))
    for h in (15, 30, 60):
        answered = rows[f"ahead_{h}"].notna().to_numpy()
        mine = np.array([f["change_c"][str(h)] for f in said])[answered]
        assert np.array_equal(mine, guessed[guessed["horizon"] == h]["room_before"].to_numpy())
    assert set(guessed["fallback"]) == {"", "no earlier session", "earlier ones too short"}
    assert max(len(sessions) for sessions in earlier.values()) > 3


def test_changing_the_future_changes_no_forecast():
    table, log = future_room()
    sessions = sessions_of(table, ac_log=log)
    rows, earlier = replay.moments(table, sessions)
    model = curve_model(rows)
    before = replay.run(model, rows, earlier, drop=1.0)
    on_times = sessions.set_index("session_id")["on_time"]
    rng = np.random.default_rng(3)

    changed = []
    for row, expected in zip(rows.itertuples(), before):
        future = garble_after(table, row.time, rng)
        future_log = log.copy()
        later = log.index > row.time
        future_log[later] = rng.choice([0.0, 1.0], int(later.sum()))
        on_time = on_times[row.session_id]
        # As a live device would: search the changed data again, keep what ended before.
        found = finished_sessions(future, sessions_of(future, ac_log=future_log))
        history = [{"minutes": f.minutes, "temps": f.temps} for f in found if f.end < on_time]
        temp_now = round(float(Readings(future, "temp_c", "temp_filled").last(row.time)[0]), 4)
        again = forecast(
            (row.time - on_time) / pd.Timedelta(minutes=1),
            temp_now,
            history,
            target=temp_now - 1.0,
            model=model,
        )
        if again != expected:
            changed.append(row.time)

    assert changed == []
    assert any(f["earlier_sessions"] > 1 for f in before), "earlier sessions were never used"
    assert any(f["minutes_left"] for f in before), "minutes left were never tested"


def test_the_target_is_that_far_below_the_temperature_now():
    table = rooms()
    rows, earlier = replay.moments(table, sessions_of(table))
    model = curve_model(rows)

    said = replay.run(model, rows, earlier, drop=1.0)

    for row, result in zip(rows.itertuples(), said):
        assert result == forecast(
            row.minutes_since_on,
            row.temp_now,
            earlier[row.session_id],
            target=row.temp_now - 1.0,
            model=model,
        )
    assert any(f["minutes_left"] for f in said)
    assert all(f["minutes_left"] is None for f in replay.run(model, rows, earlier))


def test_a_session_of_another_room_is_never_passed_in():
    table = rooms()
    rows, earlier = replay.moments(table, sessions_of(table))

    first = rows.groupby("room")["session_id"].first()

    assert [earlier[s] for s in first] == [[], []]
    assert earlier[rows["session_id"].iloc[-1]] != []


def test_no_moment_gives_no_forecast():
    table = rooms()
    rows, earlier = replay.moments(table, sessions_of(table))

    assert all(f is not None for f in replay.run(curve_model(rows), rows, earlier))
    assert len(rows) > 50
    assert len(replay.run(curve_model(rows), rows.iloc[:0], earlier)) == 0
    with pytest.raises(KeyError):
        replay.run(curve_model(rows), rows.iloc[:1], {})
