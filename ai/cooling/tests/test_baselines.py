"""The simple guesses and how they are scored, on made-up tables."""

import re
from pathlib import Path

import numpy as np
import pandas as pd
import pytest
from conftest import room, sessions_of

from cooling import baselines, examples, prepare

NAN = float("nan")


def row(home, minute, ahead_30=-1.0, dataset="hanoi", kind="BR", trend=-0.4, room_30=NAN,
        earlier=0):  # fmt: skip
    """One example. The 15 and 60 minute values follow the 30 minute one."""
    values = dict.fromkeys(examples.COLUMNS, 0.0)
    values.update(
        dataset=dataset, home=home, room=f"{home}-{kind}", minutes_since_on=minute,
        change_last_15=trend, earlier_count=earlier,
        ahead_15=ahead_30 / 2, ahead_30=ahead_30, ahead_60=ahead_30 * 2,
        room_ahead_15=room_30 / 2, room_ahead_30=room_30, room_ahead_60=room_30 * 2,
    )  # fmt: skip
    return values


def table(*rows):
    return pd.DataFrame(rows, columns=examples.COLUMNS)


def training():
    return table(
        row("A", 0, -1.0), row("A", 0, -2.0), row("B", 0, -0.5),
        row("A", 15, -0.4), row("B", 15, -0.6),
    )  # fmt: skip


def test_average_curve_is_the_mean_of_the_home_means():
    curve = baselines.learn_curve(training())

    # Minute 0: home A -1.5, home B -0.5. Pooled over sessions it would be -1.17.
    assert baselines.read_curve(curve, 30, [0, 15]) == pytest.approx([-1.0, -0.5])
    assert baselines.read_curve(curve, 60, [0]) == pytest.approx([-2.0])


def test_average_curve_is_read_on_a_straight_line_between_its_minutes():
    curve = baselines.learn_curve(training())

    assert baselines.read_curve(curve, 30, [6]) == pytest.approx([-1.0 + 0.5 * 6 / 15])


def test_each_guess_by_hand():
    curve = baselines.learn_curve(training())
    test = table(
        row("Y", 6, -0.9, trend=-0.4, room_30=-0.7, earlier=2),
        row("Y", 6, -0.9, trend=0.2, earlier=0),
        row("Y", 6, -0.9, trend=0.2, earlier=1),
    )

    guesses = baselines.guess(test, curve)
    at_30 = guesses[guesses["horizon"] == 30].reset_index(drop=True)
    at_60 = guesses[guesses["horizon"] == 60].reset_index(drop=True)

    assert at_30["actual"].tolist() == [-0.9] * 3
    assert at_30["no_change"].tolist() == [0.0] * 3
    assert at_30["same_speed"].tolist() == pytest.approx([-0.8, 0.4, 0.4])
    assert at_60["same_speed"].tolist() == pytest.approx([-1.6, 0.8, 0.8])
    assert at_30["average_curve"].tolist() == pytest.approx([-0.8] * 3)
    assert at_30["room_before"].tolist() == pytest.approx([-0.7, -0.8, -0.8])
    assert at_30["fallback"].tolist() == ["", "no earlier session", "earlier ones too short"]


def test_no_guess_is_scored_where_the_answer_is_missing():
    curve = baselines.learn_curve(training())

    guesses = baselines.guess(table(row("Y", 0, NAN)), curve)

    assert len(guesses) == 0


def hanoi_homes():
    rows = []
    for n in range(10):
        for kind in ("BR", "LR"):
            for minute in (0, 15, 30, 45, 60):
                rows.append(row(f"H{n}", minute, -0.1 * n - 0.01 * minute, kind=kind))
    rows.append(row("Y1", 6, -0.9, dataset="hyderabad"))
    return table(*rows)


def test_five_groups_hold_every_home_once_in_the_same_way_every_time():
    homes = [f"H{n}" for n in range(12)]

    groups = baselines.make_groups(homes)

    assert groups == baselines.make_groups(homes[::-1] + homes)
    assert sorted(groups) == sorted(homes)
    assert sorted(pd.Series(groups).value_counts()) == [2, 2, 2, 3, 3]


@pytest.mark.parametrize("kind", ["BR", "LR"])
def test_answers_of_a_test_home_do_not_change_what_was_learned_for_it(kind):
    """Both rooms of a home are in one group, so neither room teaches the other."""
    data = hanoi_homes()
    groups = baselines.make_groups([f"H{n}" for n in range(10)])
    home = "H3"
    changed = data.copy()
    changed.loc[changed["room"] == f"{home}-{kind}", ["ahead_15", "ahead_30", "ahead_60"]] = 9.0

    before = baselines.evaluate(data, groups)["A"]
    after = baselines.evaluate(changed, groups)["A"]

    mine = before["home"] == home
    assert after.loc[mine, "average_curve"].tolist() == before.loc[mine, "average_curve"].tolist()
    other_group = before["home"].map(groups) != groups[home]
    assert (after.loc[other_group, "average_curve"] != before.loc[other_group, "average_curve"]).any()


def test_test_b_learns_from_hanoi_only():
    data = hanoi_homes()
    groups = baselines.make_groups([f"H{n}" for n in range(10)])
    changed = data.copy()
    changed.loc[changed["dataset"] == "hyderabad", ["ahead_15", "ahead_30", "ahead_60"]] = 9.0

    before = baselines.evaluate(data, groups)["B"]
    after = baselines.evaluate(changed, groups)["B"]

    assert after["average_curve"].tolist() == before["average_curve"].tolist()
    assert set(before["home"]) == {"Y1"}


def test_every_example_is_tested_once_in_test_a():
    data = hanoi_homes()
    groups = baselines.make_groups([f"H{n}" for n in range(10)])

    a = baselines.evaluate(data, groups)["A"]

    assert len(a) == 3 * 10 * 2 * 5  # distances x homes x rooms x moments


def scored(*rows):
    return pd.DataFrame(
        rows, columns=["home", "horizon", "minutes", "earlier", "actual", *baselines.GUESSES]
    )


def test_error_is_averaged_per_home_before_homes_are_averaged():
    predictions = scored(
        *[("X", 30, "10-24", "0", -1.0, 0.0, -1.0, -1.0, -1.0)] * 3,
        ("Y", 30, "10-24", "0", -2.0, 0.0, -2.0, -1.0, -2.0),
    )

    result = baselines.summarise(predictions, ["horizon", "minutes"]).loc[(30, "10-24")]

    assert result["homes"] == 2 and result["examples"] == 4
    assert result["no_change_average"] == 1.5  # not 1.25, the mean over examples
    assert result["no_change_middle"] == 1.5
    assert result["no_change_worst"] == 2.0
    assert result["average_curve_average"] == 0.5


def test_a_home_is_won_only_with_a_strictly_lower_error():
    predictions = scored(
        ("X", 30, "10-24", "0", -1.0, 0.0, -1.0, -0.5, -0.8),
        ("Y", 30, "10-24", "0", -1.0, 0.0, -0.5, -0.9, -0.9),  # two guesses share the lowest
    )

    assert baselines.homes_won(predictions) == {
        "no_change": 0,
        "same_speed": 1,
        "average_curve": 0,
        "room_before": 0,
    }


def test_groups_of_minutes_and_of_earlier_sessions():
    assert baselines.minute_group([0, 9, 10, 24, 25, 39, 40, 60]).tolist() == [
        "0-9", "0-9", "10-24", "10-24", "25-39", "25-39", "40-60", "40-60",
    ]  # fmt: skip
    assert baselines.earlier_group([0, 1, 2, 3]).tolist() == ["0", "1-2", "1-2", "3+"]


def test_missing_answers_are_counted_at_each_distance():
    data = table(row("A", 0), row("A", 15, NAN))
    data.loc[0, "ahead_60"] = NAN

    missing = baselines.missing_answers(data)

    assert missing.loc[("hanoi", 15), "missing"] == 1
    assert missing.loc[("hanoi", 60), "missing"] == 2
    assert missing.loc[("hanoi", 60), "examples"] == 2


def long_room(home, dataset, per_reading):
    """Two sessions of two hours, so that every distance has answers."""
    temps, ac = [], []
    for start in (31.0, 32.0):
        temps += [start] * 6 + [round(start - per_reading * k, 2) for k in range(27)]
        ac += [0] * 6 + [1] * 27
    return room(temps, ac, name=f"{home}-BR", home=home, dataset=dataset)


@pytest.fixture
def stage_outputs(tmp_path):
    made = pd.concat(
        [long_room("H1", "hanoi", 0.1), long_room("H2", "hanoi", 0.2),
         long_room("Y1", "hyderabad", 0.15)],
        ignore_index=True,
    )  # fmt: skip

    def write(name):
        out = tmp_path / name
        out.mkdir()
        made.to_csv(out / prepare.TABLE_FILE, index=False, compression="gzip")
        sessions_of(made).to_csv(out / prepare.SESSIONS_FILE, index=False)
        examples.run(out)
        baselines.run(out, report_path=tmp_path / f"{name}.md")
        return out, (tmp_path / f"{name}.md").read_text(encoding="utf-8")

    return write


def test_two_runs_give_the_same_report_and_groups(stage_outputs):
    first, first_report = stage_outputs("one")
    second, second_report = stage_outputs("two")

    assert first_report == second_report
    assert (first / baselines.GROUPS_FILE).read_bytes() == (second / baselines.GROUPS_FILE).read_bytes()


def test_report_states_the_rule_and_the_limits(stage_outputs, tmp_path):
    _, report = stage_outputs("one")
    text = " ".join(report.split())

    assert "at least 10 % lower than the best simple guess" in text
    assert "more than half of the homes" in text
    assert "can look better than real use" in text
    assert "cannot tell whether an AC is broken" in text
    assert "up to 15 minutes earlier" in text
    assert "nothing in the first 10 minutes" in text


def test_report_holds_no_date_path_user_or_room(stage_outputs, tmp_path):
    _, report = stage_outputs("one")

    assert not re.search(r"\b20\d\d-\d\d-\d\d\b", report)
    assert str(tmp_path) not in report
    assert Path.home().name not in report
    assert "H1-BR" not in report


def test_baselines_are_not_written_into_the_repository():
    with pytest.raises(ValueError, match="inside the repository"):
        baselines.run(prepare.REPO_ROOT / "docs")


def test_a_missing_examples_file_is_named(tmp_path):
    with pytest.raises(FileNotFoundError, match="cooling.examples"):
        baselines.run(tmp_path)


def test_a_guess_without_a_value_stops_the_scoring():
    data = hanoi_homes()
    data.loc[data["dataset"] == "hyderabad", "change_last_15"] = np.nan

    with pytest.raises(ValueError, match="same_speed"):
        baselines.evaluate(data, baselines.make_groups([f"H{n}" for n in range(10)]))


def test_one_guess_against_each_other_one_home_by_home():
    predictions = scored(
        ("X", 30, "10-24", "0", -1.0, 0.0, -1.0, -0.5, -0.8),
        ("Y", 30, "10-24", "0", -1.0, 0.0, -0.5, -0.9, -0.9),
    )

    # An equal error does not count as lower.
    assert baselines.homes_beaten(predictions, "room_before") == {
        "no_change": 2,
        "same_speed": 1,
        "average_curve": 1,
    }
