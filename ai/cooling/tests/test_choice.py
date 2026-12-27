"""Tests A and B, the choice between the models and the pass rule."""

import json

import pandas as pd
import pytest
from made_up import random_homes

from cooling import baselines, choice, models


@pytest.mark.parametrize(
    "errors,chosen",
    [
        ((0.35, 0.345, 0.338), "M2"),  # M2 is 0.007 worse than the lowest, M1 0.012
        ((0.348, 0.36, 0.338), "M1"),  # exactly 0.01 worse counts as close enough
        ((0.36, 0.35, 0.338), "M3"),
        ((0.30, 0.35, 0.36), "M1"),
        ((0.36, 0.30, 0.295), "M2"),
    ],
)
def test_the_simplest_model_within_a_hundredth_of_the_lowest_is_chosen(errors, chosen):
    assert choice.choose(dict(zip(("M1", "M2", "M3"), errors))) == chosen


def scored(*rows):
    return pd.DataFrame(rows, columns=["home", "actual", "room_before", "M1"])


def test_the_pass_rule_by_hand():
    rows = scored(
        ("X", -1.0, -0.5, -0.9),  # room before 0.5, model 0.1
        ("Y", -1.0, -0.7, -0.6),  # room before 0.3, model 0.4
        ("Z", -1.0, -0.6, -0.8),  # room before 0.4, model 0.2
    )

    result = choice.pass_rule(rows, "M1")

    assert result["error"] == pytest.approx(0.7 / 3)
    assert result["room_before"] == pytest.approx(0.4)
    assert result["limit"] == pytest.approx(0.36)
    assert (result["homes_better"], result["homes_needed"], result["homes"]) == (2, 2, 3)
    assert result["passed"]


def test_lower_error_but_not_in_more_than_half_of_the_homes_does_not_pass():
    rows = scored(("X", -1.0, 0.0, -1.0), ("Y", -1.0, -0.9, -0.8))

    result = choice.pass_rule(rows, "M1")

    assert result["error"] <= result["limit"]
    assert (result["homes_better"], result["homes_needed"]) == (1, 2)
    assert not result["passed"]


def data():
    hanoi = random_homes(homes=10, per_home=4)
    hyderabad = random_homes(seed=4, homes=3, per_home=4, dataset="hyderabad", prefix="Y")
    rows = pd.concat([hanoi[0], hyderabad[0]], ignore_index=True)
    lines = pd.concat([hanoi[1], hyderabad[1]], ignore_index=True)
    return rows, lines


def groups():
    return baselines.make_groups([f"H{n}" for n in range(10)])


@pytest.fixture
def few_settings(monkeypatch):
    """Fewer settings, so that the whole procedure runs in seconds."""
    monkeypatch.setitem(models.SETTINGS, "M2", models.SETTINGS["M2"][1:3])
    monkeypatch.setitem(models.SETTINGS, "M3", models.SETTINGS["M3"][:2])


def test_every_example_is_tested_once_by_a_model_that_never_saw_its_home(few_settings):
    rows, lines = data()

    result = choice.run_test_a(rows, lines, groups())

    hanoi = rows[rows["dataset"] == "hanoi"]
    assert len(result.moments) == len(hanoi)
    assert len(result.scored) == 3 * len(hanoi)
    assert not result.moments.filter(regex="^(M1|M2|M3)_").isna().any().any()


@pytest.mark.parametrize("home", ["H3", "H7"])
def test_changing_a_test_home_changes_nothing_learned_for_that_test(few_settings, home):
    rows, lines = data()
    group = groups()[home]
    changed = rows.copy()
    mine = changed["home"] == home
    changed.loc[mine, ["ahead_15", "ahead_30", "ahead_60", "temp_now", "room_ahead_30"]] = 9.0

    before = choice.run_test_a(rows, lines, groups()).learned[group]
    after = choice.run_test_a(changed, lines, groups()).learned[group]

    assert after.settings == before.settings
    assert after.widths == before.widths
    for kind in ("M1", "M2", "M3"):
        assert after.models[kind].weights() == before.models[kind].weights()


def test_test_b_is_refused_without_the_choice_file(tmp_path):
    rows, lines = data()

    with pytest.raises(FileNotFoundError, match="test B is refused"):
        choice.run_test_b(rows, lines, groups(), tmp_path / "CHOICE.json")


def test_test_b_learns_from_hanoi_only_with_the_settings_in_the_choice_file(tmp_path):
    rows, lines = data()
    settings = {
        "M1": {},
        "M2": {"alpha": 0.3},
        "M3": {"loss": "squared_error", "max_leaf_nodes": 4, "max_iter": 100},
    }
    path = tmp_path / "CHOICE.json"
    choice.write_choice(path, "M2", settings)

    result = choice.run_test_b(rows, lines, groups(), path)
    changed = rows.copy()
    changed.loc[changed["dataset"] == "hyderabad", ["ahead_15", "ahead_30", "ahead_60"]] = 9.0
    again = choice.run_test_b(changed, lines, groups(), path)

    assert json.loads(path.read_text(encoding="utf-8")) == {"choice": "M2", "settings": settings}
    assert result.learned["all"].settings == settings
    assert set(result.moments["dataset"]) == {"hyderabad"}
    for kind in ("M1", "M2", "M3"):
        assert again.learned["all"].models[kind].weights() == result.learned["all"].models[kind].weights()


def test_the_trained_models_can_be_applied_again_without_training(few_settings, tmp_path):
    rows, lines = data()
    path = tmp_path / "CHOICE.json"
    choice.write_choice(path, "M2", choice.final_settings(rows, lines, groups()))
    a = choice.run_test_a(rows, lines, groups())
    b = choice.run_test_b(rows, lines, groups(), path)

    pd.testing.assert_frame_equal(
        choice.apply_test_a(a.learned, rows, lines, groups()).scored, a.scored
    )
    pd.testing.assert_frame_equal(
        choice.apply_test_b(b.learned["all"], rows, lines).scored, b.scored
    )
