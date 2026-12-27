"""The inputs a model may see, on made-up tables."""

import os
from pathlib import Path

import numpy as np
import pandas as pd
import pytest
from conftest import garble_after, inputs_as_aura_would, room, sessions_of

from cooling import examples, prepare, readers
from cooling.clean import clean_room
from cooling.examples import INPUT_COLUMNS, ROOM_COLUMNS, build_examples

OFF = 6  # readings: 30 minutes off at a 5-minute step


def falling(start, per_reading, n=13):
    return [round(start - per_reading * k, 1) for k in range(n)]


def two_sessions(**change):
    """12:30 to 13:30 falls 0.1 a reading, 14:05 to 15:05 falls 0.2 a reading."""
    temps = [30.0] * OFF + falling(30.0, 0.1) + [31.0] * OFF + falling(30.6, 0.2)
    ac = ([0] * OFF + [1] * 13) * 2
    return room(temps, ac, **change)


def at(table, time):
    """Position of the reading at this time of day."""
    return table.index[table["time"] == pd.Timestamp(f"2020-01-01 {time}")][0]


def example(built, time):
    found = built[built["time"] == pd.Timestamp(f"2020-01-01 {time}")]
    assert len(found) == 1, f"{len(found)} examples at {time}"
    return found.iloc[0]


def build(table, **kwargs):
    return build_examples(table, sessions_of(table, **kwargs))


def test_inputs_and_answers_of_one_moment_by_hand():
    built, _ = build(two_sessions())

    e = example(built, "14:20")

    assert e["temp_now"] == 30.0
    assert e["humidity_now"] == 50.0
    assert e["minutes_since_on"] == 15
    assert e["temp_before"] == 31.0
    assert e["change_since_before"] == -1.0
    assert e["change_last_15"] == -0.6
    assert e["earlier_count"] == 1
    assert (e["earlier_drop_15"], e["earlier_drop_30"], e["earlier_drop_60"]) == (0.3, 0.6, 1.2)
    assert (e["ahead_15"], e["ahead_30"]) == (-0.6, -1.2)
    assert np.isnan(e["ahead_60"])  # the session ends at 15:05
    # The room before, from minute 15 to 30 and to 45. Minute 75 is after its end.
    assert (e["room_ahead_15"], e["room_ahead_30"]) == (-0.3, -0.6)
    assert np.isnan(e["room_ahead_60"])


def test_moments_run_from_the_start_to_60_minutes():
    built, _ = build(two_sessions())

    first = built[built["session_id"] == "H1-BR-20200101T1230"]

    assert first["minutes_since_on"].tolist() == list(range(0, 65, 5))


def test_without_an_earlier_session_its_values_are_missing_not_zero():
    built, _ = build(two_sessions())

    e = example(built, "12:45")

    assert e["earlier_count"] == 0
    for column in ("earlier_drop_15", "earlier_drop_30", "earlier_drop_60", *ROOM_COLUMNS):
        assert np.isnan(e[column]), column


def test_only_the_last_three_earlier_sessions_count():
    temps, ac = [], []
    for per_reading in (0.4, 0.1, 0.2, 0.3, 0.1):
        temps += [31.0] * OFF + falling(31.0, per_reading)
        ac += [0] * OFF + [1] * 13
    built, _ = build(room(temps, ac))

    last = built[built["session_id"] == built["session_id"].iloc[-1]].iloc[0]

    assert last["earlier_count"] == 3
    assert last["earlier_drop_60"] == pytest.approx((1.2 + 2.4 + 3.6) / 3)


def test_a_session_of_another_room_is_never_used():
    other = two_sessions(name="H1-LR")
    later = room([31.0] * OFF + falling(31.0, 0.1), [0] * OFF + [1] * 13, start="2020-01-02 12:00")
    built, _ = build(pd.concat([other, later], ignore_index=True))

    mine = built[built["room"] == "H1-BR"]

    assert (mine["earlier_count"] == 0).all()
    assert mine["earlier_drop_15"].isna().all()


def test_an_earlier_session_counts_only_when_it_ended_before_this_one_started():
    table = two_sessions()
    finished = examples.finished_sessions(table, sessions_of(table))
    first_end = finished[0].end
    readings = [
        examples.Readings(table, "temp_c", "temp_filled"),
        examples.Readings(table, "humidity_pct", "humidity_filled"),
    ]

    def count(on_time):
        now = on_time + pd.Timedelta(minutes=15)
        inputs = examples.moment_inputs(*readings, finished[:1], now, on_time, 30.0)
        return inputs["earlier_count"]

    assert count(first_end + pd.Timedelta(minutes=5)) == 1
    assert count(first_end) == 0
    assert count(first_end - pd.Timedelta(minutes=5)) == 0


def test_a_filled_value_never_reaches_an_input():
    table = two_sessions()
    for time in ("14:00", "14:05"):  # before the AC turned on, and 15 minutes before now
        table.loc[at(table, time), ["temp_c", "temp_filled"]] = [44.0, True]
    table.loc[at(table, "14:15"), ["temp_c", "temp_filled"]] = [44.0, True]
    table.loc[at(table, "14:20"), ["humidity_pct", "humidity_filled"]] = [99.0, True]

    built, _ = build(table)
    e = example(built, "14:20")

    assert e["temp_before"] == 31.0  # 13:55
    assert e["humidity_now"] == 50.0  # 14:15
    # 15 minutes before 14:20 the last measured reading is 13:55: 25 minutes apart.
    assert e["change_last_15"] == pytest.approx((30.0 - 31.0) * 15 / 25)
    assert pd.Timestamp("2020-01-01 14:15") not in set(built["time"])  # a filled "now"
    assert 44.0 not in built[INPUT_COLUMNS].to_numpy()
    assert 99.0 not in built[INPUT_COLUMNS].to_numpy()


# Humidity: the last measured one before 14:25 is from 14:05, 20 minutes old.
# Temperature: at 14:40 the reading 15 minutes back (14:25) is only known from 14:05.
@pytest.mark.parametrize("mark,time", [("humidity_filled", "14:25"), ("temp_filled", "14:40")])
def test_a_reading_older_than_15_minutes_gives_no_example(mark, time):
    table = two_sessions()
    table.loc[at(table, "14:10") : at(table, "14:25"), mark] = True

    built, counts = build(table)

    assert pd.Timestamp(f"2020-01-01 {time}") not in set(built["time"])
    assert counts["hanoi", "reading_too_old"] > 0


def test_without_temp_before_the_session_gives_no_example():
    table = two_sessions()
    table.loc[at(table, "13:50") : at(table, "14:00"), "temp_filled"] = True

    built, counts = build(table)

    assert set(built["session_id"]) == {"H1-BR-20200101T1230"}
    assert counts["hanoi", "no_temp_before"] == 1


def test_an_answer_is_missing_when_the_ac_turned_off_in_between():
    ac = [0] * OFF + [1] * 7 + [0] * 4 + [1] * 2 + [0] * 8
    built, _ = build(room(falling(31.0, 0.1, len(ac)), ac))

    e = example(built, "12:45")  # off from 13:05

    assert e["ahead_15"] == -0.3
    assert np.isnan(e["ahead_30"]) and np.isnan(e["ahead_60"])


def test_a_short_off_gap_is_part_of_the_session_by_the_stage_1_rule():
    ac = [0] * OFF + [1] * 4 + [0] * 3 + [1] * 8
    built, _ = build(room(falling(31.0, 0.1, len(ac)), ac, dataset="hyderabad"))

    assert example(built, "12:45")["ahead_15"] == -0.3


def test_an_answer_is_never_a_filled_reading():
    table = two_sessions()
    table.loc[at(table, "14:35"), "temp_filled"] = True

    built, _ = build(table)

    assert np.isnan(example(built, "14:20")["ahead_15"])
    assert example(built, "14:20")["ahead_30"] == -1.2


def test_minutes_since_on_count_from_the_exact_on_time():
    table = two_sessions(dataset="hyderabad")
    minutes = pd.date_range("2020-01-01 12:00", "2020-01-01 15:30", freq="1min")
    on = ((minutes >= "2020-01-01 12:28") & (minutes <= "2020-01-01 13:30")) | (
        (minutes >= "2020-01-01 14:03") & (minutes <= "2020-01-01 15:05")
    )
    log = pd.Series(on.astype(float), index=minutes)

    built, _ = build(table, ac_log=log)
    e = example(built, "14:20")

    assert e["minutes_since_on"] == 17
    assert e["room_ahead_15"] == pytest.approx(-0.3)  # its readings at minute 17 and 32
    # Minute 15 falls between two of its readings: a straight line between them.
    assert e["earlier_drop_15"] == pytest.approx(30.0 - (29.8 - 0.1 * 3 / 5))


def test_no_input_names_the_dataset_home_or_room():
    assert not {"dataset", "home", "room", "session_id", "time"} & set(INPUT_COLUMNS)
    assert not {"minutes_on", "does_not_cool", "end", "start"} & set(INPUT_COLUMNS)


def future_room():
    """Three sessions with an off gap, so that every input has values."""
    temps, ac = [], []
    for start, per_reading in ((31.0, 0.1), (31.4, 0.3), (30.8, 0.2), (31.2, 0.1)):
        temps += [start] * OFF + falling(start - 0.4, per_reading, 27)
        ac += [0] * OFF + [1] * 10 + [0] * 2 + [1] * 15
    table = room(temps, ac, dataset="hyderabad")
    table["humidity_pct"] = np.round(50 + 5 * np.sin(np.arange(len(table)) / 3), 1)
    minutes = pd.date_range(table["time"].iloc[0], table["time"].iloc[-1], freq="1min")
    status = table.set_index("time")["ac_on"].reindex(minutes, method="bfill")
    return table, status


def test_changing_every_value_after_now_changes_no_input():
    table, log = future_room()
    sessions = sessions_of(table, ac_log=log)
    built, _ = build_examples(table, sessions)
    starts = sessions.set_index("session_id")["start"]
    columns = [*INPUT_COLUMNS, *ROOM_COLUMNS]
    rng = np.random.default_rng(1)

    changed_columns = set()
    for _, e in built.iterrows():
        future = garble_after(table, e["time"], rng)
        future_log = log.copy()
        later = log.index > e["time"]
        future_log[later] = rng.choice([0.0, 1.0], int(later.sum()))
        again = inputs_as_aura_would(
            future, sessions_of(future, ac_log=future_log), starts[e["session_id"]],
            e["time"], ac_log=future_log,
        )  # fmt: skip
        changed_columns |= {
            column for column in columns
            if not np.isclose(again[column], e[column], equal_nan=True, atol=1e-3)
        }  # fmt: skip

    assert changed_columns == set()
    assert len(built) > 20
    assert built[columns].notna().any().all(), "an input was never present, so never tested"


def test_two_runs_give_the_same_files(tmp_path):
    table = two_sessions()
    for folder in ("one", "two"):
        out = tmp_path / folder
        out.mkdir()
        table.to_csv(out / prepare.TABLE_FILE, index=False, compression="gzip")
        sessions_of(table).to_csv(out / prepare.SESSIONS_FILE, index=False)
        examples.run(out)

    for name in (examples.EXAMPLES_FILE, examples.COUNTS_FILE):
        assert (tmp_path / "one" / name).read_bytes() == (tmp_path / "two" / name).read_bytes()
    written = pd.read_csv(tmp_path / "one" / examples.EXAMPLES_FILE)
    assert list(written.columns) == examples.COLUMNS
    assert len(written) == 26


def test_examples_are_not_written_into_the_repository():
    with pytest.raises(ValueError, match="inside the repository"):
        examples.run(prepare.REPO_ROOT / "docs")


def test_a_missing_stage_1_output_is_named(tmp_path):
    with pytest.raises(FileNotFoundError, match="cooling.prepare"):
        examples.run(tmp_path)


@pytest.mark.realdata
@pytest.mark.skipif("AURA_AI_DATA" not in os.environ, reason="AURA_AI_DATA is not set")
@pytest.mark.parametrize("dataset", ["hanoi", "hyderabad"])
def test_real_data_changing_the_future_changes_no_input(dataset):
    """200 random examples; the raw files are changed, then cleaned and searched again."""
    path = readers.find_sources(Path(os.environ["AURA_AI_DATA"]))[dataset]
    rooms = {r.room: r for r in prepare.READERS[dataset](path)[0]}
    data = prepare._prepare_dataset(dataset, path)
    built, _ = build_examples(data["table"], data["sessions"])
    starts = data["sessions"].set_index("session_id")["start"]
    columns = [*INPUT_COLUMNS, *ROOM_COLUMNS]
    rng = np.random.default_rng(7)

    chosen = built.sample(200, random_state=7)
    changed_columns = set()
    for _, e in chosen.iterrows():
        source = rooms[e["room"]]
        raw = garble_after(source.raw, e["time"], rng)
        log = source.ac_log
        if log is not None:
            log = log.copy()
            later = log.index > e["time"]
            log[later] = rng.choice([0.0, 1.0], int(later.sum()))
        table, _ = clean_room(
            raw, source.step_min, ac_log=log, ac_from_climate=source.ac_from_climate
        )
        table = table.assign(
            dataset=dataset, home=source.home, room=source.room, step_min=source.step_min
        )
        again = inputs_as_aura_would(
            table,
            sessions_of(table, ac_log=log, bridge=prepare.BRIDGE_MIN[dataset]),
            starts[e["session_id"]],
            e["time"],
            ac_log=log,
        )
        assert again is not None, f"no inputs any more for {e['session_id']} at {e['time']}"
        changed_columns |= {
            column for column in columns
            if not np.isclose(again[column], e[column], equal_nan=True, atol=1e-3)
        }  # fmt: skip

    assert changed_columns == set()
    assert chosen[columns].notna().any().all(), "an input was never present, so never tested"
