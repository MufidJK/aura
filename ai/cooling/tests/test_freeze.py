"""Freezing forecast.json and forecast_cases.json from made-up stage 1 files."""

import json

import pandas as pd
import pytest
from conftest import sessions_of
from test_replay import many_sessions

from cooling import freeze, prepare
from cooling.forecast import forecast, load_forecast


def stage_1(folder, hyderabad_seed=50):
    """table.csv.gz and sessions.csv with 10 made-up Hanoi homes and 2 Hyderabad ones."""
    hanoi = [many_sessions(15, n, f"HN-{n}-BR", f"HN-{n}") for n in range(10)]
    hyderabad = [
        many_sessions(5, hyderabad_seed + n, f"HY-{n}-BR", f"HY-{n}").assign(dataset="hyderabad")
        for n in range(2)
    ]
    table = pd.concat(hanoi + hyderabad, ignore_index=True)
    folder.mkdir()
    table.to_csv(folder / prepare.TABLE_FILE, index=False, compression="gzip")
    sessions_of(table).to_csv(folder / prepare.SESSIONS_FILE, index=False)
    return folder


def frozen(tmp_path, name, **data):
    out = stage_1(tmp_path / name, **data)
    paths = out / "forecast.json", out / "forecast_cases.json"
    freeze.run(out, *paths)
    return paths


def test_two_runs_give_the_same_files(tmp_path):
    first = frozen(tmp_path, "one")
    second = frozen(tmp_path, "two")

    for a, b in zip(first, second):
        assert a.read_bytes() == b.read_bytes()


def test_nothing_from_hyderabad_reaches_the_forecast(tmp_path):
    first, _ = frozen(tmp_path, "one")
    second, _ = frozen(tmp_path, "two", hyderabad_seed=90)

    assert first.read_bytes() == second.read_bytes()


def test_forecast_json_holds_what_it_should_and_no_home(tmp_path):
    path, _ = frozen(tmp_path, "one")
    text = path.read_text(encoding="utf-8")
    model = json.loads(text)

    assert path.stat().st_size <= 50_000
    assert "HN-" not in text and "HY-" not in text and "2020-" not in text
    assert model["format_version"] == 1
    assert model["learned_from_homes"] == 10
    assert set(model["average_curve"]) == {"15", "30", "60"}
    assert model["range"]["out_of_10"] == 8
    assert model["minutes_rule"]["needed_share_right"] == 0.75
    assert model["minutes_rule"]["right_within_min"] == 10
    assert [r["drop_up_to_c"] for r in model["minutes_left"]["targets"]] == [1.0, 2.0]
    assert set(model["minutes_rule"]["tried_on_test_a"]) == {"1", "2"}
    assert set(model["minutes_rule"]["tried_on_test_a"]["1"]) == {"5", "8", "9"}
    assert model["credit"]["licence"] == "CC BY 4.0"
    assert "Wang" in model["credit"]["data"] and model["credit"]["changes"]


def test_the_cases_are_answered_by_the_frozen_file(tmp_path):
    path, cases_path = frozen(tmp_path, "one")

    model = load_forecast(path)
    cases = json.loads(cases_path.read_text(encoding="utf-8"))["cases"]

    assert cases_path.stat().st_size <= 100_000
    assert all(forecast(model=model, **c["input"]) == c["expected"] for c in cases)


def test_a_missing_stage_1_output_is_named(tmp_path):
    with pytest.raises(FileNotFoundError, match="cooling.prepare"):
        freeze.run(tmp_path, tmp_path / "forecast.json", tmp_path / "forecast_cases.json")
