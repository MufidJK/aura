"""The test data as a sensor that reads wrong would have recorded it.

The whole temperature series changes, so the inputs, the earlier sessions of the room
and the answers change with it. Nothing is trained again.
"""

import numpy as np

from .examples import build_examples
from .sessions import reading_before

SEED = 2026
SCENARIOS = [  # name, shift in °C, standard deviation of the noise in °C
    ("3 °C too warm", 3.0, 0.0),
    ("3 °C too cold", -3.0, 0.0),
    ("Noise of 0.2 °C", 0.0, 0.2),
    ("3 °C too warm and noise", 3.0, 0.2),
    ("3 °C too cold and noise", -3.0, 0.2),
]


def disturb(table, sessions, shift, noise, seed=SEED):
    """``(examples, sessions)`` from a disturbed table. The sessions stay the same ones."""
    changed = table.copy()
    draws = np.random.default_rng(seed).standard_normal(len(changed))
    changed["temp_c"] = changed["temp_c"] + shift + noise * draws
    rooms = changed.groupby("room", sort=False)
    lines = sessions.copy()
    for room, mine in lines.groupby("room", sort=False):
        part = rooms.get_group(room).reset_index(drop=True)
        lines.loc[mine.index, "temp_before"] = [
            round(reading_before(part, on_time), 3) for on_time in mine["on_time"]
        ]
    return build_examples(changed, lines)[0], lines
