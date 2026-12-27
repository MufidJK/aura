import numpy as np
import pandas as pd
from conftest import frame

from cooling.clean import clean_room


def temps(table):
    return table["temp_c"].tolist()


def test_exact_duplicate_rows_are_removed_and_counted():
    raw = frame([30.0, 29.0, 28.0], ac=[0, 1, 1])
    raw = pd.concat([raw, raw.iloc[[1]]], ignore_index=True)

    table, counts = clean_room(raw, step_min=5)

    assert temps(table) == [30.0, 29.0, 28.0]
    assert counts["exact_duplicates"] == 1
    assert counts["conflicting_times"] == 0


def test_same_time_with_different_values_takes_the_mean_and_is_counted():
    raw = frame([30.0, 29.0], ac=[0, 1], humidity=[60.0, 50.0])
    other = raw.iloc[[1]].assign(temp_c=28.0, humidity_pct=54.0)
    raw = pd.concat([raw, other], ignore_index=True)

    table, counts = clean_room(raw, step_min=5)

    assert temps(table) == [30.0, 28.5]
    assert table["humidity_pct"].tolist() == [60.0, 52.0]
    assert table["ac_on"].tolist() == [0.0, 1.0]
    assert counts["conflicting_times"] == 1
    assert counts["exact_duplicates"] == 0


def test_same_time_with_different_ac_status_is_unknown():
    raw = frame([30.0, 29.0], ac=[0, 1])
    raw = pd.concat([raw, raw.iloc[[1]].assign(ac_on=0.0)], ignore_index=True)

    table, _ = clean_room(raw, step_min=5)

    assert np.isnan(table["ac_on"].iloc[1])


def test_impossible_readings_become_missing_and_are_counted():
    raw = frame(
        [9.9, 10.0, 45.0, 45.1, 30.0, 30.0],
        ac=[0] * 6,
        humidity=[50.0, 50.0, 50.0, 50.0, 0.9, 100.1],
    )
    # At a 15-minute step nothing is filled, so only the range rule acts.
    table, counts = clean_room(raw, step_min=15)

    assert np.isnan(table["temp_c"].iloc[0])
    assert np.isnan(table["temp_c"].iloc[3])
    assert table["temp_c"].iloc[[1, 2]].tolist() == [10.0, 45.0]
    assert np.isnan(table["humidity_pct"].iloc[[4, 5]]).all()
    assert counts["temp_out_of_range"] == 2
    assert counts["humidity_out_of_range"] == 2


def test_gap_of_ten_minutes_is_filled_with_a_straight_line_and_marked():
    raw = frame([30.0, None, None, 27.0], ac=[1] * 4, humidity=[60.0, None, None, 45.0])

    table, counts = clean_room(raw, step_min=5)

    assert temps(table) == [30.0, 29.0, 28.0, 27.0]
    assert table["humidity_pct"].tolist() == [60.0, 55.0, 50.0, 45.0]
    assert table["temp_filled"].tolist() == [False, True, True, False]
    assert table["humidity_filled"].tolist() == [False, True, True, False]
    assert counts["temp_filled"] == 2


def test_gap_longer_than_ten_minutes_stays_missing():
    raw = frame([30.0, None, None, None, 26.0], ac=[1] * 5)

    table, counts = clean_room(raw, step_min=5)

    assert table["temp_c"].iloc[1:4].isna().all()
    assert not table["temp_filled"].any()
    assert counts["temp_missing"] == 3


def test_one_missing_reading_at_fifteen_minute_step_is_not_filled():
    raw = frame([30.0, None, 28.0], ac=[1] * 3, step=15)

    table, _ = clean_room(raw, step_min=15)

    assert np.isnan(table["temp_c"].iloc[1])


def test_gap_without_a_value_on_both_sides_is_not_filled():
    raw = frame([None, 30.0, 29.0, None], ac=[0] * 4)

    table, _ = clean_room(raw, step_min=5)

    assert table["temp_c"].iloc[[0, 3]].isna().all()


def test_missing_time_slots_are_added_with_unknown_ac_status():
    raw = frame([30.0, 29.0, 28.0, 27.0, 26.0], ac=[1] * 5).drop(index=[2])

    table, counts = clean_room(raw, step_min=5)

    assert len(table) == 5
    assert temps(table) == [30.0, 29.0, 28.0, 27.0, 26.0]
    assert np.isnan(table["ac_on"].iloc[2])
    assert counts["rows_added"] == 1


def test_a_step_that_drifts_by_one_minute_adds_no_row():
    raw = frame([30.0, 29.0, 28.0], ac=[0] * 3)
    raw.loc[2, "time"] += pd.Timedelta("1min")

    table, counts = clean_room(raw, step_min=5)

    assert len(table) == 3
    assert counts["rows_added"] == 0


def test_unknown_ac_status_is_never_filled():
    raw = frame([30.0, 29.0, 28.0], ac=[1, None, 1])

    table, counts = clean_room(raw, step_min=5)

    assert np.isnan(table["ac_on"].iloc[1])
    assert counts["ac_unknown"] == 1


def test_ac_log_is_read_at_the_exact_minute_only():
    raw = frame([30.0, 29.0, 28.0], start="2020-01-01 12:03").drop(index=[1])
    log = pd.Series(
        [1.0, 0.0, 1.0],
        index=pd.to_datetime(["2020-01-01 12:03", "2020-01-01 12:08", "2020-01-01 12:12"]),
    )

    table, counts = clean_room(raw, step_min=5, ac_log=log)

    # 12:08 is an added slot: its status was measured. 12:13 has no record at that minute.
    assert table["ac_on"].tolist()[:2] == [1.0, 0.0]
    assert np.isnan(table["ac_on"].iloc[2])


def test_status_computed_from_climate_is_unknown_without_climate():
    raw = frame([30.0, None, 28.0], ac=[0, 0, 0], humidity=[50.0, None, 50.0], step=15)

    table, counts = clean_room(raw, step_min=15, ac_from_climate=True)

    assert np.isnan(table["ac_on"].iloc[1])
    assert table["ac_on"].iloc[[0, 2]].tolist() == [0.0, 0.0]
    assert counts["ac_unknown_no_climate"] == 1
