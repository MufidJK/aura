"""The test data as a sensor that reads wrong would have recorded it."""

import numpy as np
import pandas as pd
import pytest
from conftest import room, sessions_of

from cooling import sensor
from cooling.examples import build_examples


def made_up():
    """Two sessions, so that the second has an earlier one."""
    temps, ac = [], []
    for start, per_reading in ((30.0, 0.1), (31.0, 0.2)):
        temps += [start] * 6 + [round(start - per_reading * k, 1) for k in range(13)]
        ac += [0] * 6 + [1] * 13
    table = room(temps, ac)
    return table, sessions_of(table)


def test_without_a_change_the_examples_are_the_same():
    table, sessions = made_up()

    again, _ = sensor.disturb(table, sessions, shift=0.0, noise=0.0)

    pd.testing.assert_frame_equal(again, build_examples(table, sessions)[0])


def test_a_sensor_3_degrees_too_warm_shifts_readings_but_not_changes():
    table, sessions = made_up()
    before, _ = build_examples(table, sessions)

    after, lines = sensor.disturb(table, sessions, shift=3.0, noise=0.0)

    for column in ("temp_now", "temp_before"):
        assert after[column].tolist() == pytest.approx((before[column] + 3).tolist()), column
    for column in ("change_since_before", "change_last_15", "earlier_drop_30", "room_ahead_30",
                   "ahead_30", "humidity_now"):  # fmt: skip
        assert after[column].to_numpy() == pytest.approx(before[column].to_numpy(), nan_ok=True)
    assert lines["temp_before"].tolist() == pytest.approx((sessions["temp_before"] + 3).tolist())


def test_noise_has_a_fixed_seed():
    table, sessions = made_up()

    one, _ = sensor.disturb(table, sessions, shift=0.0, noise=0.2)
    two, _ = sensor.disturb(table, sessions, shift=0.0, noise=0.2)
    clean, _ = build_examples(table, sessions)

    pd.testing.assert_frame_equal(one, two)
    difference = (one["temp_now"] - clean["temp_now"]).to_numpy()
    assert 0.1 < np.std(difference) < 0.3


def test_the_five_kinds_of_trouble():
    assert [(shift, noise) for _, shift, noise in sensor.SCENARIOS] == [
        (3.0, 0.0), (-3.0, 0.0), (0.0, 0.2), (3.0, 0.2), (-3.0, 0.2),
    ]  # fmt: skip
