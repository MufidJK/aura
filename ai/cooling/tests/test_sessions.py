import numpy as np
import pandas as pd
from conftest import frame

from cooling.sessions import find_sessions, on_minute, reading_before

OFF30 = [0] * 6  # 30 minutes of known "off" at a 5-minute step


def run(ac, temps=None, step=5, bridge=15, ac_log=None, **extra):
    temps = temps if temps is not None else list(np.round(np.linspace(32, 24, len(ac)), 1))
    room = frame(temps, ac=ac, step=step, **extra)
    return find_sessions(room, step_min=step, bridge_min=bridge, ac_log=ac_log)


def cooling(on_readings, start=30.0, per_step=0.1):
    """Flat while off, then a steady fall."""
    return [start] * 6 + [round(start - per_step * k, 1) for k in range(on_readings)]


def test_basic_session_reports_start_length_and_drops():
    ac = OFF30 + [1] * 13 + [0] * 4
    temps = cooling(13) + [29.5] * 4

    sessions, excluded = run(ac, temps)

    assert len(sessions) == 1
    s = sessions[0]
    assert str(s["start"]) == "2020-01-01 12:30:00"
    assert s["minutes_on"] == 60
    assert s["temp_start"] == 30.0
    assert (s["drop_15"], s["drop_30"], s["drop_60"]) == (0.3, 0.6, 1.2)
    assert s["does_not_cool"] is False
    assert not excluded


def test_session_shorter_than_60_minutes_has_no_60_minute_drop():
    sessions, _ = run(OFF30 + [1] * 9, cooling(9))

    assert sessions[0]["minutes_on"] == 40
    assert sessions[0]["drop_30"] == 0.6
    assert sessions[0]["drop_60"] is None


def test_a_drop_is_never_read_from_a_reading_with_the_ac_off():
    # On from 0 to 25 minutes; the reading at 30 minutes is already "off".
    ac = OFF30 + [1] * 6 + [0] * 6
    sessions, excluded = run(ac, cooling(6) + [31.0] * 6)

    assert sessions == []
    assert excluded == {"too_short": 1}


def test_session_of_exactly_30_minutes_is_kept():
    sessions, _ = run(OFF30 + [1] * 7 + [0] * 3)

    assert sessions[0]["minutes_on"] == 30


def test_off_gap_of_15_minutes_is_compressor_cycling():
    ac = OFF30 + [1] * 4 + [0] * 3 + [1] * 4 + [0] * 6

    sessions, excluded = run(ac)

    assert len(sessions) == 1
    assert sessions[0]["minutes_on"] == 50
    assert not excluded


def test_off_gap_of_20_minutes_ends_the_session_and_blocks_the_restart():
    ac = OFF30 + [1] * 8 + [0] * 4 + [1] * 8

    sessions, excluded = run(ac)

    assert [s["minutes_on"] for s in sessions] == [35]
    assert excluded == {"off_before_too_short": 1}


def test_restart_after_30_minutes_off_is_a_second_session():
    ac = OFF30 + [1] * 7 + OFF30 + [1] * 7

    sessions, _ = run(ac)

    assert len(sessions) == 2


def test_ac_already_on_at_the_beginning_of_the_data_is_not_a_session():
    sessions, excluded = run([1] * 10 + [0] * 4)

    assert sessions == []
    assert excluded == {"off_before_unknown": 1}


def test_unknown_time_before_the_start_is_not_off():
    sessions, excluded = run([0] * 3 + [None] + [0] * 3 + [1] * 8)

    assert sessions == []
    assert excluded == {"off_before_unknown": 1}


def test_unknown_ac_status_ends_the_session():
    ac = OFF30 + [1] * 8 + [None] + [1] * 8

    sessions, excluded = run(ac)

    assert [s["minutes_on"] for s in sessions] == [35]
    assert excluded == {"off_before_unknown": 1}


def test_missing_temperature_ends_the_session_without_starting_a_new_one():
    temps = cooling(20)
    temps[6 + 9] = None

    sessions, excluded = run(OFF30 + [1] * 20, temps)

    assert [s["minutes_on"] for s in sessions] == [40]
    assert not excluded


def test_missing_humidity_ends_the_session_too():
    humidity = [50.0] * 26
    humidity[6 + 9] = None

    sessions, _ = run(OFF30 + [1] * 20, cooling(20), humidity=humidity)

    assert [s["minutes_on"] for s in sessions] == [40]


def test_no_temperature_at_the_start_is_excluded():
    temps = cooling(10)
    temps[6] = None

    sessions, excluded = run(OFF30 + [1] * 10, temps)

    assert sessions == []
    assert excluded == {"no_data_at_start": 1}


def test_session_that_does_not_cool_is_kept_and_marked():
    sessions, _ = run(OFF30 + [1] * 8, [30.0] * 6 + [30.0, 30.1, 30.0, 30.2, 30.0, 30.0, 30.3, 30.0])

    assert len(sessions) == 1
    assert sessions[0]["does_not_cool"] is True
    assert sessions[0]["drop_30"] == -0.3


def test_only_the_first_two_hours_are_kept():
    temps = [30.0] * 6 + [30.0] * 25 + [20.0] * 15  # the fall comes after two hours

    sessions, _ = run(OFF30 + [1] * 40, temps)

    assert sessions[0]["minutes_on"] == 120
    assert sessions[0]["does_not_cool"] is True


def test_fifteen_minute_data_without_bridging():
    ac = [0, 0] + [1] * 5 + [0] + [1] * 3

    sessions, excluded = run(ac, step=15, bridge=0)

    assert [s["minutes_on"] for s in sessions] == [60]
    s = sessions[0]
    assert s["drop_15"] is not None and s["drop_60"] is not None
    assert excluded == {"off_before_too_short": 1}


def test_fifteen_minute_session_needs_three_readings():
    sessions, excluded = run([0, 0, 1, 1, 0, 0], step=15, bridge=0)

    assert sessions == []
    assert excluded == {"too_short": 1}


def test_temp_before_is_the_reading_before_the_first_on_reading():
    sessions, _ = run(OFF30 + [1] * 8, [31.0] * 5 + [30.6] + [30.0] * 8)

    assert sessions[0]["temp_before"] == 30.6
    assert sessions[0]["temp_start"] == 30.0
    assert sessions[0]["on_time"] == sessions[0]["start"]  # no finer AC record


def test_on_time_is_the_first_minute_of_the_on_run_in_the_ac_record():
    # Readings every 5 minutes from 12:00; the first "on" reading is 12:30.
    minutes = pd.date_range("2020-01-01 12:00", "2020-01-01 13:10", freq="1min")
    on = {27, 28, 29, 30}  # on since 12:27; 12:25 was on as well, but 12:26 was off again
    log = pd.Series(
        [float(m.minute in on | {25} or m >= minutes[30]) for m in minutes], index=minutes
    )

    sessions, _ = run(OFF30 + [1] * 8, [31.0] * 5 + [30.6] + [30.0] * 8, ac_log=log)

    assert str(sessions[0]["on_time"]) == "2020-01-01 12:27:00"
    assert sessions[0]["temp_before"] == 30.6  # the 12:25 reading is before the AC turned on


def test_on_time_stops_at_a_minute_missing_from_the_ac_record():
    minutes = pd.date_range("2020-01-01 12:00", "2020-01-01 13:10", freq="1min")
    log = pd.Series((minutes >= minutes[21]).astype(float), index=minutes).drop(minutes[26])

    assert str(on_minute(log, minutes[30])) == "2020-01-01 12:27:00"


def test_temp_before_skips_a_filled_reading():
    room = frame([31.0, 30.8, 30.4, 30.0], ac=[0, 0, 0, 1])
    room["temp_filled"] = [False, False, True, False]

    assert reading_before(room, room["time"].iloc[3]) == 30.8


def test_temp_before_older_than_15_minutes_is_missing():
    room = frame([31.0, None, None, None, 30.0], ac=[0] * 4 + [1])

    assert np.isnan(reading_before(room, room["time"].iloc[4]))  # 20 minutes old
    assert reading_before(room, room["time"].iloc[3]) == 31.0  # exactly 15 minutes old
