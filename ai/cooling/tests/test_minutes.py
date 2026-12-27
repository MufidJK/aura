"""When the forecast may say "minutes left": scoring, the rule, and what it learns from."""

import numpy as np
import pandas as pd
import pytest
from conftest import sessions_of
from test_replay import many_sessions

from cooling import baselines, minutes, ranges, replay
from cooling.forecast import forecast

INF, NAN = np.inf, np.nan


def span(estimate):
    return {"from": estimate - 5, "estimate": estimate, "to": estimate + 5}


def test_the_width_grows_with_how_often_the_truth_should_be_inside():
    errors = pd.DataFrame(
        {"home": "X", "horizon": 30, "earlier": "0", "error": np.arange(1, 11) / 10}
    )

    widths = [ranges.learn_widths(errors, coverage=c)["30"]["0"] for c in (0.5, 0.8, 0.9)]

    assert widths == [0.5, 0.8, 0.9]
    assert ranges.learn_widths(errors)["30"]["0"] == 0.8


def test_means_are_taken_inside_each_level_first():
    home = np.array(["A", "A", "A", "A", "A", "B", "B"])
    point = np.array([1, 1, 1, 1, 2, 1, 1])
    values = np.array([1.0, 1.0, 1.0, 1.0, 0.0, 0.0, 0.0])

    # Points first: A is (1 + 0) / 2, B is 0. Homes alone: A is 4 of 5.
    assert minutes.nested_mean([home, point], values) == pytest.approx(0.25)
    assert minutes.nested_mean([home], values) == pytest.approx(0.4)
    assert minutes.nested_mean([home[:0]], values[:0]) is None


def test_shown_and_right_times_by_hand():
    home = np.array(["X"] * 5 + ["Y"] * 3)
    since = np.array([5, 15, 15, 30, 30, 15, 30, 45])
    #                X: right, wrong, never there, cannot know; Y: right at 10 min, not shown
    real = np.array([NAN, 20.0, 45.0, INF, NAN, 30.0, 30.0, 15.0])
    said = [None, span(15), span(20), span(30), span(30), span(20), span(30), None]

    result = minutes.score([home], since, real, said)

    assert (result["moments"], result["shown"]) == (8, 6)
    assert (result["left_out"], result["never_reached"], result["homes"]) == (1, 1, 2)
    assert result["shown_share"] == pytest.approx((4 / 5 + 2 / 3) / 2)
    assert result["shown_share_from_10"] == pytest.approx((4 / 4 + 2 / 3) / 2)
    assert result["right_share"] == pytest.approx((1 / 3 + 2 / 2) / 2)


def test_without_a_shown_time_there_is_no_share_of_right_ones():
    result = minutes.score([np.array(["X"])], np.array([15]), np.array([20.0]), [None])

    assert (result["shown"], result["shown_share"], result["right_share"]) == (0, 0.0, None)


@pytest.mark.parametrize(
    "shares,chosen",
    [
        ((0.80, 0.90, 0.95), 5),
        ((0.74, 0.75, 0.95), 8),
        ((0.50, 0.7499, 0.76), 9),
        ((0.50, 0.60, 0.74), None),
        ((None, None, 0.90), 9),
    ],
)
def test_the_narrowest_width_that_is_right_often_enough_is_chosen(shares, chosen):
    tried = {width: {"right_share": share} for width, share in zip((5, 8, 9), shares)}

    assert minutes.choose(tried) == chosen


HOMES = [f"H{n}" for n in range(10)]
GROUPS = baselines.make_groups(HOMES)


def made_up_hanoi():
    table = pd.concat(
        [many_sessions(15, n, f"{home}-BR", home) for n, home in enumerate(HOMES)],
        ignore_index=True,
    )
    sessions = sessions_of(table)
    return table, sessions, *replay.moments(table, sessions)


def test_a_test_group_is_never_learned_from():
    table, sessions, rows, earlier = made_up_hanoi()
    group = GROUPS["H3"]
    changed = rows.copy()
    mine = changed["home"].map(GROUPS) == group
    changed.loc[mine, ["ahead_15", "ahead_30", "ahead_60", "room_ahead_30"]] = 9.0

    before = minutes.group_models(rows, GROUPS)[group]
    after = minutes.group_models(changed, GROUPS)[group]

    for h in (15, 30, 60):
        for mine_, theirs in zip(before.curve[h], after.curve[h]):
            assert np.array_equal(mine_, theirs)
    assert before.widths == after.widths


def test_every_width_and_drop_is_tried_and_a_wider_limit_shows_no_more_times():
    table, sessions, rows, earlier = made_up_hanoi()

    tried = minutes.try_widths(table, sessions, rows, earlier, GROUPS)

    assert list(tried) == [1.0, 2.0]
    for drop in tried:
        assert list(tried[drop]) == [5, 8, 9]
        shown = [tried[drop][width]["shown"] for width in (5, 8, 9)]
        assert shown == sorted(shown, reverse=True)
        assert tried[drop][5]["moments"] == len(rows)
    assert tried[1.0][5]["shown"] > 0


def test_what_is_scored_is_the_shipped_forecast_of_the_group_model():
    table, sessions, rows, earlier = made_up_hanoi()
    learned = minutes.group_models(rows, GROUPS)
    model = minutes.model_for(learned[GROUPS["H0"]], {1.0: 8, 2.0: None})

    first = rows[rows["home"] == "H0"].iloc[-1]
    result = forecast(
        first["minutes_since_on"],
        first["temp_now"],
        earlier[first["session_id"]],
        target=first["temp_now"] - 1.0,
        model=model,
    )

    assert model["range"]["widths"] == learned[GROUPS["H0"]].widths[8]
    assert model["minutes_left"]["targets"][1] == {"drop_up_to_c": 2.0, "limits_out_of_10": None}
    assert result is not None
