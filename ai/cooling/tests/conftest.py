"""Shared test setup: import path, the realdata marker, and made-up tables."""

import sys
from pathlib import Path

import numpy as np
import pandas as pd

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src"))

from cooling.examples import Readings, finished_sessions, moment_inputs  # noqa: E402
from cooling.sessions import find_sessions, on_minute, reading_before  # noqa: E402


def pytest_configure(config):
    config.addinivalue_line(
        "markers",
        "realdata: needs the real datasets; set AURA_AI_DATA to the folder that holds them",
    )


def frame(temps, ac=None, humidity=None, step=5, start="2020-01-01 12:00"):
    """A made-up room table with one row per time step. None means missing."""
    n = len(temps)
    data = {
        "time": pd.date_range(start, periods=n, freq=f"{step}min"),
        "temp_c": np.array([np.nan if t is None else t for t in temps], dtype=float),
        "humidity_pct": np.array(
            [np.nan if h is None else h for h in (humidity or [50.0] * n)], dtype=float
        ),
    }
    if ac is not None:
        data["ac_on"] = np.array([np.nan if a is None else a for a in ac], dtype=float)
    return pd.DataFrame(data)


def room(temps, ac, step=5, name="H1-BR", home="H1", dataset="hanoi", humidity=None,
         start="2020-01-01 12:00"):  # fmt: skip
    """A made-up room shaped like the stage 1 table."""
    table = frame(temps, ac=ac, humidity=humidity, step=step, start=start)
    return table.assign(
        dataset=dataset, home=home, room=name, step_min=step,
        temp_filled=False, humidity_filled=False,
    )  # fmt: skip


def sessions_of(table, ac_log=None, bridge=15):
    """sessions.csv for a made-up table, found by the stage 1 rules."""
    rows = []
    for name, part in table.groupby("room", sort=False):
        part = part.reset_index(drop=True)
        found, _ = find_sessions(part, int(part["step_min"].iloc[0]), bridge, ac_log)
        identity = {"dataset": part["dataset"].iloc[0], "home": part["home"].iloc[0], "room": name}
        rows += [
            {"session_id": f"{name}-{s['start']:%Y%m%dT%H%M}", **identity, **s} for s in found
        ]
    return pd.DataFrame(rows)


def garble_after(table, now, rng):
    """Replace every value later than ``now`` with a random one."""
    later = (table["time"] > now).to_numpy()
    changed = table.copy()
    n = int(later.sum())
    changed.loc[later, "temp_c"] = np.where(rng.random(n) < 0.1, np.nan, rng.uniform(12, 44, n))
    changed.loc[later, "humidity_pct"] = np.where(
        rng.random(n) < 0.1, np.nan, rng.uniform(5, 99, n)
    )
    if "ac_on" in changed:
        changed.loc[later, "ac_on"] = rng.choice([0.0, 1.0, np.nan], n)
    for column in ("temp_filled", "humidity_filled"):
        if column in changed:
            changed.loc[later, column] = rng.random(n) < 0.3
    return changed


def inputs_as_aura_would(table, sessions, start, now, ac_log=None):
    """The inputs at ``now`` computed the way a live device would.

    Only the start of the running session is taken as given. Nothing about how long it
    lasts is used: the sessions are searched again in the table that is passed in.
    """
    on_time = start if ac_log is None else on_minute(ac_log, start)
    return moment_inputs(
        Readings(table, "temp_c", "temp_filled"),
        Readings(table, "humidity_pct", "humidity_filled"),
        finished_sessions(table, sessions),
        now=now,
        on_time=on_time,
        temp_before=reading_before(table, on_time),
    )
