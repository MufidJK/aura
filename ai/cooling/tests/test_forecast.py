"""The shipped forecast, on a small made-up model, against numbers worked out by hand."""

import pytest

from cooling.forecast import build_model, forecast

CURVE = {  # horizon: (minutes since on, change)
    15: ([0, 15, 30, 45, 60], [-1.0, -0.5, -0.3, -0.2, -0.1]),
    30: ([0, 15, 30, 45, 60], [-1.5, -0.8, -0.5, -0.4, -0.3]),
    60: ([0, 15, 30, 45, 60], [-2.0, -1.2, -0.8, -0.6, -0.4]),
}


def widths(at_15, at_30, at_60):
    """Widths for 0, 1 to 2 and 3 or more earlier sessions."""
    groups = ("0", "1-2", "3+")
    return {str(h): dict(zip(groups, w)) for h, w in ((15, at_15), (30, at_30), (60, at_60))}


RANGE = widths((0.4, 0.3, 0.2), (0.6, 0.5, 0.4), (0.8, 0.7, 0.6))
LIMITS = widths((0.2, 0.2, 0.2), (0.3, 0.3, 0.3), (0.4, 0.4, 0.4))
MODEL = build_model(
    CURVE,
    RANGE,
    [
        {"drop_up_to_c": 1.0, "limits_out_of_10": 5, "widths": LIMITS},
        {"drop_up_to_c": 2.0, "limits_out_of_10": None},
    ],
)

STEPS = [0, 15, 30, 45, 60, 75, 90]


def session(temps, minutes=STEPS):
    return {"minutes": minutes[: len(temps)], "temps": temps}


# From minute 15: 31.0 -> 30.2 (+15), 29.6 (+30), 28.9 (+60).
USUAL = session([32.0, 31.0, 30.2, 29.6, 29.2, 28.9, 28.7])
# From minute 15: 30.0 -> 29.6, 29.2, 28.4.
SLOWER = session([30.5, 30.0, 29.6, 29.2, 28.8, 28.4, 28.2])
# From minute 15: 31.0 -> 28.0, 27.0, 26.0: far faster than the others.
UNUSUAL = session([33.0, 31.0, 28.0, 27.0, 26.5, 26.0, 26.0])


def ask(minutes=15, temp=30.0, earlier=(), target=None):
    return forecast(minutes, temp, list(earlier), target=target, model=MODEL)


def changes(result):
    return [result["change_c"][h] for h in ("15", "30", "60")]


def test_without_an_earlier_session_it_is_the_average_curve():
    result = ask()

    assert changes(result) == [-0.5, -0.8, -1.2]
    assert result["earlier_sessions"] == 0
    assert result["temperature_c"] == pytest.approx({"15": 29.5, "30": 29.2, "60": 28.8})
    assert result["range_c"]["15"] == pytest.approx([29.1, 29.9])
    assert result["range_c"]["30"] == pytest.approx([28.6, 29.8])
    assert result["range_c"]["60"] == pytest.approx([28.0, 29.6])


def test_one_earlier_session_is_what_this_room_did():
    result = ask(earlier=[USUAL])

    assert changes(result) == pytest.approx([-0.8, -1.4, -2.1])
    assert result["earlier_sessions"] == 1
    assert result["range_c"]["15"] == pytest.approx([28.9, 29.5])  # the width for 1 to 2
    assert result["range_c"]["60"] == pytest.approx([27.2, 28.6])


def test_two_earlier_sessions_are_averaged():
    result = ask(earlier=[USUAL, SLOWER])

    assert changes(result) == pytest.approx([-0.6, -1.1, -1.85])


def test_three_earlier_sessions_use_the_width_for_three_or_more():
    result = ask(earlier=[USUAL, USUAL, SLOWER])

    assert result["earlier_sessions"] == 3
    assert result["range_c"]["15"] == pytest.approx([29.3333 - 0.2, 29.3333 + 0.2])


def test_only_the_last_three_earlier_sessions_count():
    result = ask(earlier=[UNUSUAL, USUAL, USUAL, SLOWER])

    assert result["earlier_sessions"] == 3
    assert result == ask(earlier=[USUAL, USUAL, SLOWER])
    assert result != ask(earlier=[UNUSUAL, USUAL, SLOWER])


def test_between_two_readings_an_earlier_session_is_a_straight_line():
    result = ask(minutes=10, earlier=[USUAL])

    # Minute 10: 32 - 2/3 = 31.3333. Minute 25: 31 - 2/3 * 0.8 = 30.4667. Four decimals.
    assert result["change_c"]["15"] == -0.8667


def test_a_distance_an_earlier_session_is_too_short_for_takes_the_average_curve():
    short = session([32.0, 31.0, 30.2])  # ends at minute 30

    result = ask(earlier=[short])

    assert changes(result) == pytest.approx([-0.8, -0.8, -1.2])
    assert result["earlier_sessions"] == 1  # it still picks the width


def test_a_too_short_session_is_left_out_of_that_distance_only():
    short = session([32.0, 31.0, 30.2])

    result = ask(earlier=[short, SLOWER])

    assert changes(result) == pytest.approx([-0.6, -0.8, -1.6])


def test_a_gap_of_more_than_15_minutes_is_not_filled():
    holed = session([32.0, 31.0, 30.2, None, 29.2, 28.9, 28.7])  # minute 45 is missing

    result = ask(earlier=[holed])

    assert changes(result) == pytest.approx([-0.8, -0.8, -2.1])  # +30 is the average curve


def test_a_session_without_any_reading_counts_for_nothing():
    empty = session([None, None])

    assert changes(ask(earlier=[empty])) == [-0.5, -0.8, -1.2]


@pytest.mark.parametrize(
    "minutes,temp",
    [(15, None), (15, float("nan")), (None, 30.0), (-1, 30.0), (60.5, 30.0)],
)
def test_without_the_temperature_or_outside_the_first_hour_there_is_no_forecast(minutes, temp):
    assert forecast(minutes, temp, [USUAL], target=29.0, model=MODEL) is None


def test_minute_60_is_still_forecast():
    assert changes(ask(minutes=60)) == [-0.1, -0.3, -0.4]


def test_the_minutes_left_are_a_span_by_hand():
    result = ask(earlier=[USUAL], target=29.0)

    # Middle -0.8 at 15 and -1.4 at 30: -1.0 at 20. Limits 0.2 and 0.3 wide at 15 and 30:
    # cool -1.0 at 15; warm -0.6 and -1.1: -1.0 at 27.
    assert result["minutes_left"] == pytest.approx({"from": 15.0, "estimate": 20.0, "to": 27.0})


def test_not_sure_is_silent_when_the_warm_limit_does_not_arrive_within_60_minutes():
    result = ask(target=29.0)  # middle arrives at 45, warm limit ends at -0.8

    assert result["minutes_left"] is None
    assert changes(result) == [-0.5, -0.8, -1.2]  # the temperature is still given


@pytest.mark.parametrize("minutes", [0, 5, 9.9])
def test_no_minutes_left_in_the_first_10_minutes(minutes):
    result = ask(minutes=minutes, earlier=[UNUSUAL], target=29.0)

    assert result["minutes_left"] is None
    assert result["temperature_c"]["30"] < 29.0  # it would have arrived


def test_minutes_left_from_minute_10():
    assert ask(minutes=10, earlier=[UNUSUAL], target=29.0)["minutes_left"] is not None


@pytest.mark.parametrize(
    "target",
    [
        None,
        30.0,  # already there
        31.0,
        28.5,  # 1.5 °C: the rule of 2 °C, which never shows minutes
        28.0,
        27.9,  # further than anything tested
    ],
)
def test_targets_that_get_no_minutes(target):
    assert ask(earlier=[UNUSUAL], target=target)["minutes_left"] is None


@pytest.mark.parametrize("target", [29.7, 29.0])
def test_a_smaller_drop_uses_the_rule_of_1_degree(target):
    assert ask(earlier=[UNUSUAL], target=target)["minutes_left"] is not None


def test_a_drop_between_1_and_2_degrees_uses_the_rule_of_2_degrees():
    both = build_model(
        CURVE,
        RANGE,
        [
            {"drop_up_to_c": 1.0, "limits_out_of_10": None},
            {"drop_up_to_c": 2.0, "limits_out_of_10": 8, "widths": LIMITS},
        ],
    )

    assert forecast(15, 30.0, [UNUSUAL], target=28.5, model=both)["minutes_left"] is not None
    assert forecast(15, 30.0, [UNUSUAL], target=29.0, model=both)["minutes_left"] is None
