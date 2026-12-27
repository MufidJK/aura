"""Shared test setup: import path, the realdata marker, and made-up tables."""

import sys
from pathlib import Path

import numpy as np
import pandas as pd

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src"))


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
