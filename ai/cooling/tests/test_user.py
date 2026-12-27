"""What a user notices: large errors, and minutes until a target."""

import numpy as np
import pandas as pd
import pytest
from conftest import room, sessions_of

from cooling import user

INF, NAN = np.inf, np.nan


def test_predicted_minutes_are_read_on_straight_lines():
    curve = np.array([[-0.5, -1.5, -2.5]])

    assert user.predicted_minutes(curve, 1.0).tolist() == [22.5]
    assert user.predicted_minutes(curve, 2.0).tolist() == [45.0]
    assert user.predicted_minutes(curve, 0.5).tolist() == [15.0]
    assert user.predicted_minutes(curve, 3.0).tolist() == [INF]


def test_the_first_time_the_curve_reaches_the_target_counts():
    curve = np.array([[-1.2, -0.8, -1.5]])

    assert user.predicted_minutes(curve, 1.0).tolist() == pytest.approx([12.5])


def cooling_room(n=31, per_reading=0.1, off_after=6):
    """30 minutes off, then on from 12:30, falling 0.1 a reading every 5 minutes."""
    temps = [30.0] * off_after + [round(30.0 - per_reading * k, 2) for k in range(n)]
    return room(temps, [0] * off_after + [1] * n)


def moments(table, *times, temp_now=None):
    rows = table[table["time"].isin([pd.Timestamp(f"2020-01-01 {t}") for t in times])]
    return pd.DataFrame(
        {
            "room": rows["room"], "session_id": "H1-BR-20200101T1230", "time": rows["time"],
            "temp_now": rows["temp_c"] if temp_now is None else temp_now,
        }
    ).reset_index(drop=True)  # fmt: skip


def test_real_minutes_are_the_first_reading_at_or_below_the_target():
    table = cooling_room()
    at = moments(table, "12:30", "13:00")

    assert user.real_minutes(table, sessions_of(table), at, 1.0).tolist() == [50.0, 50.0]


def test_a_target_not_reached_in_60_minutes_is_not_the_same_as_not_known():
    table = cooling_room()  # the session is cut at 2 hours, 14:30
    at = moments(table, "12:30", "14:00")

    found = user.real_minutes(table, sessions_of(table), at, 2.0)

    assert found[0] == INF  # 60 minutes of the session were seen
    assert np.isnan(found[1])  # the session ended 30 minutes later


def test_a_filled_reading_is_not_a_real_reading():
    table = cooling_room()
    table.loc[table["time"] == pd.Timestamp("2020-01-01 13:20"), "temp_filled"] = True

    found = user.real_minutes(table, sessions_of(table), moments(table, "12:30"), 1.0)

    assert found.tolist() == [55.0]


def test_minutes_to_target_by_hand():
    homes = np.array(["A", "A", "A", "A", "B", "B"])
    real = np.array([15.0, 30.0, INF, NAN, 30.0, INF])
    said = np.array([20.0, INF, 50.0, 10.0, 55.0, INF])

    result = user.target_metrics(homes, real, said)

    assert (result["cases"], result["reached"], result["not_reached"], result["left_out"]) == (
        5, 3, 2, 1,
    )  # fmt: skip
    # Both reached: A off by 5, B off by 25. Each home counts the same.
    assert result["middle_error"] == 5.0
    assert result["within_10"] == pytest.approx(0.5)
    assert result["right_within_10"] == pytest.approx((0.5 + 0.0) / 2)
    assert result["said_never_but_reached"] == pytest.approx((0.5 + 0.0) / 2)
    assert result["said_reached_but_never"] == pytest.approx((1.0 + 0.0) / 2)


def test_without_a_case_the_numbers_are_missing():
    result = user.target_metrics(np.array(["A"]), np.array([NAN]), np.array([10.0]))

    assert result["left_out"] == 1 and result["cases"] == 0
    assert np.isnan(result["middle_error"]) and np.isnan(result["within_10"])


def test_error_shares_count_each_home_the_same():
    homes = np.array(["A"] * 4 + ["B"])
    error = np.array([0.1, 0.5, 0.7, 1.0, 2.0])

    good, bad = user.error_shares(homes, error)

    assert good == pytest.approx((0.5 + 0.0) / 2)
    assert bad == pytest.approx((0.0 + 1.0) / 2)
