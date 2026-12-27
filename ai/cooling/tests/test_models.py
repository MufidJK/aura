"""The three models on made-up tables."""

import json

import numpy as np
import pandas as pd
import pytest
from made_up import MINUTES, made, random_homes, session

from cooling import models

KINDS = ["M1", "M2", "M3"]
SETTINGS = {
    "M1": {},
    "M2": {"alpha": 0.01},
    "M3": {"loss": "squared_error", "max_leaf_nodes": 8, "max_iter": 100},
}
ANSWERS = ["ahead_15", "ahead_30", "ahead_60"]
AT_30 = 1


def two_homes():
    """Two homes with two sessions each. At minute 0 and +30 the home means are -1.2 and -2.2."""
    return made(
        session("A-BR", 0, -1.0), session("A-BR", 1, -1.4),
        session("B-BR", 0, -2.0), session("B-BR", 1, -2.4),
    )  # fmt: skip


def m1():
    return models.fit("M1", {}, *two_homes())


def predict_last(model, *sessions):
    """The +30 prediction for the only row of the last session."""
    rows, lines = made(*sessions)
    return model.predict(rows, lines)[-1, AT_30]


def test_m1_without_an_earlier_session_is_the_average_curve():
    assert predict_last(m1(), session("C-BR", 5, -9.0)) == pytest.approx(-1.7)


def test_m1_moves_towards_the_room_by_a_number_worked_out_by_hand():
    # Residuals against the curve -1.7: home A 0.7 and 0.3, home B -0.3 and -0.7.
    # Sessions of one room: variance 0.08. Rooms: 0.5 - 0.08 / 2 = 0.46.
    one = predict_last(m1(), session("C-BR", 0, -2.7), session("C-BR", 1, -9.0))
    two = predict_last(
        m1(), session("C-BR", 0, -2.7), session("C-BR", 1, -2.5), session("C-BR", 2, -9.0)
    )

    assert one == pytest.approx(-1.7 - 0.46 / (0.46 + 0.08) * 1.0)
    assert two == pytest.approx(-1.7 - 2 * 0.46 / (2 * 0.46 + 0.08) * 0.9)


def test_m1_with_very_many_equal_sessions_comes_close_to_the_room():
    earlier = [session("C-BR", n, -2.7) for n in range(200)]

    assert predict_last(m1(), *earlier, session("C-BR", 300, -9.0)) == pytest.approx(-2.7, abs=0.01)


def test_a_session_that_had_not_ended_when_this_one_started_is_not_used():
    running = session("C-BR", 0, -2.7, lasts=2 * 24 * 60)

    assert predict_last(m1(), running, session("C-BR", 1, -9.0)) == pytest.approx(-1.7)


@pytest.mark.parametrize("kind", KINDS)
def test_the_current_a_later_session_and_another_room_never_change_a_prediction(kind):
    model = models.fit(kind, SETTINGS[kind], *random_homes())
    rows, lines = random_homes(seed=5, homes=3, prefix="T")
    current = rows["session_id"] == "T1-BR-3"
    later = (rows["room"] == "T1-BR") & rows["session_id"].isin(["T1-BR-4", "T1-BR-5"])
    others = rows["room"] != "T1-BR"
    before = model.predict(rows, lines)[current]

    changed = rows.copy()
    changed.loc[current | later | others, ANSWERS] = 7.0
    changed.loc[later | others, ["temp_now", "room_ahead_30", "earlier_drop_30"]] = 7.0

    assert model.predict(changed, lines)[current].tolist() == before.tolist()
    changed.loc[rows["session_id"] == "T1-BR-2", ANSWERS] = 7.0  # an earlier session
    if kind != "M3":
        assert model.predict(changed, lines)[current].tolist() != before.tolist()


@pytest.mark.parametrize("kind", ["M1", "M2"])
def test_a_home_counts_the_same_whatever_its_number_of_sessions(kind):
    rows, lines = random_homes()
    mine = rows[rows["home"] == "H0"]
    again = pd.concat([mine.assign(session_id=mine["session_id"] + "x")] * 3)
    more_lines = lines[lines["home"] == "H0"]
    repeated = (
        pd.concat([rows, again], ignore_index=True),
        pd.concat(
            [lines] + [more_lines.assign(session_id=more_lines["session_id"] + "x")],
            ignore_index=True,
        ),
    )
    target = random_homes(seed=3, homes=2, per_home=1, prefix="T")

    one = models.fit(kind, SETTINGS[kind], rows, lines).predict(*target)
    other = models.fit(kind, SETTINGS[kind], *repeated).predict(*target)

    assert other == pytest.approx(one, abs=1e-9)


@pytest.mark.parametrize("kind", KINDS)
def test_the_saved_weights_predict_what_the_model_predicts(kind):
    model = models.fit(kind, SETTINGS[kind], *random_homes())
    rows, lines = random_homes(seed=9, homes=4, prefix="T")

    saved = json.loads(json.dumps(model.weights(), allow_nan=False))
    again = models.load(saved).predict(rows, lines)

    assert again == pytest.approx(model.predict(rows, lines), abs=1e-5)


def test_trees_send_a_missing_value_the_way_scikit_learn_does():
    rows, lines = random_homes()
    model = models.fit("M3", SETTINGS["M3"], rows, lines)
    holes = rows.copy()
    holes.loc[holes.index % 2 == 0, ["earlier_drop_30", "temp_now", "change_last_15"]] = np.nan

    again = models.load(model.weights()).predict(holes, lines)

    assert again == pytest.approx(model.predict(holes, lines), abs=1e-5)


def test_one_distance_can_be_fitted_alone():
    rows, lines = random_homes()

    one = models.fit("M3", SETTINGS["M3"], rows, lines, horizons=(30,))
    every = models.fit("M3", SETTINGS["M3"], rows, lines)

    assert one.predict(rows, lines)[:, 0].tolist() == every.predict(rows, lines)[:, AT_30].tolist()


def test_the_lists_of_settings_are_short():
    assert models.SETTINGS["M1"] == [{}]
    assert 1 <= len(models.SETTINGS["M2"]) <= 6
    assert 1 <= len(models.SETTINGS["M3"]) <= 12


def test_an_answer_that_is_missing_teaches_nothing():
    rows, lines = two_homes()
    more_rows, more_lines = made(session("A-BR", 2, np.nan, minutes=MINUTES[:1]))

    model = models.fit(
        "M1", {}, pd.concat([rows, more_rows], ignore_index=True),
        pd.concat([lines, more_lines], ignore_index=True),
    )  # fmt: skip

    assert predict_last(model, session("C-BR", 5)) == pytest.approx(-1.7)
