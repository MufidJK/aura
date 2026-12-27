"""The scoring of the test in one room, on made-up rooms whose results are worked out by hand.

The room of ``HAND``: sessions 1 to 3 fall 0.05 °C a minute for 40 minutes (2 °C), sessions
4 to 10 only 0.04 (1.6 °C). The moments 10, 15 and 20 minutes after the start are scored.

+30 minutes, real change in sessions 4 to 10: -1.2, -1.0, -0.8 (no change is 1.0 off).
The forecast repeats the last 3 sessions:

    session 4 (three fast ones before): -1.5, -1.25, -1.0      errors .3, .25, .2      = .25
    session 5 (two fast, one slow):     -1.4, -1.1667, -.9333  errors .2, .1667, .1333 = .1667
    session 6 (one fast, two slow):     -1.3, -1.0833, -.8667  errors .1, .0833, .0667 = .0833
    sessions 7 to 10:                    real                   no error

so the main number is (.25 + .1667 + .0833) / 7 = 0.0714.

Minutes to 1 °C below, from minute 10 on. A slow session gets there 25 minutes after minute
10 and 15, and never after minute 20 and 25; from minute 30 the session ends too early to
know. Session 4 says 20, 22.5 and 30 minutes (the last one is false), sessions 5 to 10 say a
time only at 10 and 15, all within 10 minutes. So within 10 minutes: (2/3 + 6) / 7 = 0.952,
missed: none, false: (1/2) / 7 = 0.071.

The first 3 sessions: sessions 2 and 3 repeat session 1 exactly. Session 1 only has the
average curve of forecast.json: -0.9252, -0.6887, -0.5899 against -1.5, -1.25, -1.0, which
is .5154 off. So (.5154 + 0 + 0) / 3 = 0.1718.
"""

import json
import re

import numpy as np
import pytest

from cooling import models, room_test
from cooling.forecast import load_forecast
from cooling.prepare import REPO_ROOT

from made_up import random_homes
from made_up_room import ac, link, reading, room, session_start, write

HAND = [0.05] * 3 + [0.04] * 7


def scored(tmp_path, records, weights=None):
    data = write(tmp_path / "data", records)
    return room_test.run(data, tmp_path / "out", weights or tmp_path / "no_weights.json")


def report(tmp_path):
    return (tmp_path / "out" / room_test.REPORT_NAME).read_text(encoding="utf-8")


@pytest.fixture(scope="module")
def by_hand_worked(tmp_path_factory):
    folder = tmp_path_factory.mktemp("hand")
    return scored(folder, room(HAND)), report(folder)


class TestWorkedOutByHand:
    def test_the_sessions_and_when_it_counts(self, by_hand_worked):
        info, _ = by_hand_worked
        assert (info["sessions"], info["usable"], info["usable_later"]) == (10, 10, 7)
        assert info["enough"]
        assert info["left_out"] == {}

    def test_the_main_number_from_the_fourth_session_on(self, by_hand_worked):
        errors = by_hand_worked[0]["later"]["errors"][30]
        assert errors["shipped"] == pytest.approx(0.0714, abs=2e-4)
        assert errors["no_change"] == pytest.approx(1.0)
        assert by_hand_worked[0]["later"]["sessions"][30] == 7

    def test_15_and_60_minutes_and_the_range(self, by_hand_worked):
        later = by_hand_worked[0]["later"]
        assert later["errors"][15]["shipped"] == pytest.approx(0.3 / 7, abs=2e-4)
        assert later["errors"][60]["shipped"] == pytest.approx(0.0714, abs=2e-4)
        assert later["range"] == {15: 1.0, 30: 1.0, 60: 1.0}

    def test_the_first_3_sessions_alone(self, by_hand_worked):
        first = by_hand_worked[0]["first"]
        assert first["errors"][30]["shipped"] == pytest.approx(0.5154 / 3, abs=2e-4)
        assert first["errors"][30]["average_curve"] == pytest.approx(0.5154, abs=2e-4)
        assert first["sessions"][30] == 3

    def test_minutes_to_1_degree(self, by_hand_worked):
        minutes = by_hand_worked[0]["minutes"]
        assert minutes["within"] == pytest.approx((2 / 3 + 6) / 7)
        assert minutes["missed"] == 0.0
        assert minutes["false"] == pytest.approx(0.5 / 7)
        assert (minutes["given"], minutes["reached"], minutes["never"]) == (15, 14, 14)
        assert minutes["unknown"] == 7 * 11 - 28

    def test_what_follows(self, by_hand_worked):
        info, text = by_hand_worked
        assert info["verdict"] == {"hide": False, "m2_better": None, "minutes_close": True}
        assert "worth discussing with the team" in text
        assert "not worse than" in text
        assert "never changes `forecast.json` by itself" in text
        assert "not enough data" not in text.lower()

    def test_the_report_has_no_clock_times_dates_or_paths(self, by_hand_worked):
        _, text = by_hand_worked
        assert not re.search(r"\d\d:\d\d|\d{4}-\d\d|\\|/Users/|[A-Z]:", text)
        assert "M2 was not compared" in text


def test_a_device_that_notices_nothing_gives_the_same_with_times_by_hand(tmp_path, by_hand_worked):
    info = scored(tmp_path, room(HAND, noticed=False))
    assert info["later"] == by_hand_worked[0]["later"]
    assert info["by_hand"] == 20


class TestTooFewSessions:
    def test_the_report_says_it_at_the_top_and_gives_no_conclusion(self, tmp_path):
        info = scored(tmp_path, room(HAND[:9]))
        assert (info["usable"], info["usable_later"], info["enough"]) == (9, 6, False)
        assert info["verdict"] is None
        text = report(tmp_path)
        assert text.split("\n")[2].startswith("**Not enough data yet.**")
        assert "0.08" in text  # the numbers are still given: (.25+.1667+.0833)/6
        for word in ("What follows", "worth discussing", "show it to users"):
            assert word not in text

    def test_without_any_session(self, tmp_path):
        info = scored(tmp_path, room([]))
        assert (info["sessions"], info["usable"], info["enough"]) == (0, 0, False)
        assert info["later"]["errors"][30]["shipped"] is None
        assert "Not enough data yet" in report(tmp_path)


def test_a_gap_in_the_middle_of_a_session(tmp_path):
    start = session_start(4)
    info = scored(tmp_path, room(HAND, gap=(start + 35, start + 55)))
    # What is left of session 4 is 35 minutes: a session, but too short for +30 minutes.
    assert (info["sessions"], info["usable"], info["usable_later"]) == (10, 9, 6)
    assert info["left_out"] == {"off_before_unknown": 1}  # after the gap the AC was on already
    assert info["breaks"] == 1
    assert info["later"]["sessions"][30] == 6


def test_an_unknown_ac_status_is_not_off(tmp_path):
    info = scored(tmp_path, room(HAND, first="unknown"))
    assert info["sessions"] == 9
    assert info["left_out"] == {"off_before_unknown": 1}


@pytest.mark.parametrize(
    "off_for,sessions,left_out", [(29, 0, {"off_before_too_short": 1}), (30, 1, {})]
)
def test_an_on_needs_30_minutes_of_known_off(tmp_path, off_for, sessions, left_out):
    # 29 minutes are 6 readings of 5 minutes, which the rule of stage 1 alone would accept.
    on = 10 + off_for
    changes = [link(0, True), ac(0, "on", snapshot=True), ac(10, "off"), ac(on, "on")]
    info = scored(tmp_path, changes + [reading(m) for m in range(on + 80)])
    assert info["sessions"] == sessions
    # The first "on": nobody knows the time before the recording.
    assert info["left_out"] == {"off_before_unknown": 1} | left_out


def test_when_it_is_worse_than_no_change_it_is_not_shown(tmp_path):
    # After three sessions that cool, the room stops cooling: the forecast keeps expecting it.
    info = scored(tmp_path, room([0.05] * 3 + [0.0] * 7))
    assert info["verdict"]["hide"] is True
    assert "do not show it to users" in report(tmp_path)


class TestVerdict:
    @pytest.mark.parametrize(
        "shipped,no_change,hide", [(0.5, 0.5, False), (0.5001, 0.5, True), (0.4, 0.5, False)]
    )
    def test_worse_than_no_change(self, shipped, no_change, hide):
        assert room_test.verdict({"shipped": shipped, "no_change": no_change}, None)["hide"] is hide

    @pytest.mark.parametrize("m2,better", [(0.45, True), (0.4501, False), (0.6, False), (None, None)])
    def test_m2_at_least_10_percent_better(self, m2, better):
        errors = {"shipped": 0.5, "no_change": 1.0} | ({} if m2 is None else {"M2": m2})
        assert room_test.verdict(errors, None)["m2_better"] is better

    @pytest.mark.parametrize("within,close", [(0.75, True), (0.7499, False), (None, False)])
    def test_minutes_within_10_at_least_75_percent(self, within, close):
        errors = {"shipped": 0.5, "no_change": 1.0}
        assert room_test.verdict(errors, within)["minutes_close"] is close


def test_m2_trained_on_hanoi_is_scored_on_the_same_moments(tmp_path):
    rows, sessions = random_homes()
    weights = tmp_path / "weights_M2.json"
    weights.write_text(json.dumps(models.fit("M2", {"alpha": 0.1}, rows, sessions).weights()))
    info = scored(tmp_path, room(HAND), weights)
    assert np.isfinite(info["later"]["errors"][30]["M2"])
    assert info["later"]["sessions"][30] == 7
    assert info["verdict"]["m2_better"] in (True, False)
    text = report(tmp_path)
    assert "M2 (information only)" in text and "not compared" not in text


def test_the_forecast_is_only_read(tmp_path):
    before = load_forecast()
    scored(tmp_path, room(HAND[:4]))
    assert load_forecast() == before


@pytest.mark.parametrize("inside", [REPO_ROOT, REPO_ROOT / "ai" / "cooling" / "out", REPO_ROOT / "new"])
def test_the_report_is_never_written_into_the_repository(tmp_path, inside, capsys):
    data = write(tmp_path / "data", room(HAND[:1]))
    with pytest.raises(SystemExit) as stopped:
        room_test.main(["--data", str(data), "--out", str(inside)])
    assert stopped.value.code == 1
    assert "outside the repository" in capsys.readouterr().err
    assert not (inside / room_test.REPORT_NAME).exists()


def test_the_command(tmp_path, capsys):
    data = write(tmp_path / "data", room(HAND[:2]))
    room_test.main(["--data", str(data), "--out", str(tmp_path / "out")])
    assert "not enough data yet" in capsys.readouterr().out.lower()
    assert "Not enough data yet" in report(tmp_path)
