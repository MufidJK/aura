"""The committed forecast.json and forecast_cases.json. The dashboard code must pass these."""

import json

import pytest

from cooling.forecast import DEFAULT_FILE, forecast, load_forecast

CASES_FILE = DEFAULT_FILE.with_name("forecast_cases.json")


def cases():
    if not CASES_FILE.is_file():
        return []
    return json.loads(CASES_FILE.read_text(encoding="utf-8"))["cases"]


def test_the_files_are_there_and_small():
    assert DEFAULT_FILE.stat().st_size <= 50_000
    assert CASES_FILE.stat().st_size <= 100_000
    assert len(cases()) >= 40


@pytest.mark.parametrize("case", cases(), ids=lambda case: case["name"])
def test_every_case(case):
    result = forecast(model=load_forecast(), **case["input"])

    assert result == case["expected"]


def test_the_cases_cover_what_the_dashboard_must_handle():
    inputs = [case["input"] for case in cases()]
    results = [case["expected"] for case in cases()]

    assert {0, 1, 2, 3} <= {len(i["earlier"]) for i in inputs}
    assert max(len(i["earlier"]) for i in inputs) > 3
    assert {0, 10, 37, 60} <= {i["minutes_since_on"] for i in inputs}
    assert any(i["temp_now"] is None for i in inputs)
    assert any(None in s["temps"] for i in inputs for s in i["earlier"])
    assert any(max(s["minutes"]) < 30 + i["minutes_since_on"] for i in inputs for s in i["earlier"])
    assert any(r is None for r in results)
    assert any(r and r["minutes_left"] is None and i["target"] for i, r in zip(inputs, results))


def test_the_first_10_minutes_are_silent_about_minutes_left():
    early = [c["expected"] for c in cases() if c["input"]["minutes_since_on"] < 10]

    assert early
    assert all(r is None or r["minutes_left"] is None for r in early)


def test_minutes_left_are_in_the_cases_if_the_rule_allows_any():
    rules = load_forecast()["minutes_left"]["targets"]
    shown = [c for c in cases() if c["expected"] and c["expected"]["minutes_left"]]

    assert bool(shown) == any(r["limits_out_of_10"] is not None for r in rules)


def test_nothing_about_a_home_or_a_day_is_in_the_files():
    for path in (DEFAULT_FILE, CASES_FILE):
        text = path.read_text(encoding="utf-8")
        for mark in ("HN-AP", "HY-0", "PH-8", "2019-", "2020-", "2021-"):
            assert mark not in text, mark
