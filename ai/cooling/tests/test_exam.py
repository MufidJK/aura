"""The final exam, run from start to end on made-up files."""

import json
import re
import zipfile
from pathlib import Path

import numpy as np
import pandas as pd
import pytest
from made_up_excel import point_day, sheet, whole_file, workbook, zipped
from test_freeze import stage_1

from cooling import exam, freeze, readers
from cooling.philippines import ReaderError

CHOICE = {
    "choice": "M2",
    "settings": {"M1": {}, "M2": {"alpha": 0.01}, "M3": {"loss": "squared_error"}},
}


@pytest.fixture(scope="module")
def made(tmp_path_factory):
    """Stage 1 files, a frozen forecast, a plan, a choice and a made-up Philippine zip."""
    folder = tmp_path_factory.mktemp("exam")
    out = stage_1(folder / "out")
    freeze.run(out, folder / "forecast.json", folder / "forecast_cases.json")
    (folder / "EXAM_PLAN.md").write_text("the made-up plan\n", encoding="utf-8")
    (folder / "CHOICE.json").write_text(json.dumps(CHOICE), encoding="utf-8")
    (folder / "data").mkdir()
    whole_file(folder / "data" / readers.LOCKED_NAME, np.random.default_rng(5))
    return folder


def run(folder, report="report.md", **change):
    paths = {
        "forecast_path": folder / "forecast.json",
        "plan_path": folder / "EXAM_PLAN.md",
        "choice_path": folder / "CHOICE.json",
        "report_path": folder / report,
    } | change
    info = exam.run(folder / "data", folder / "out", **paths)
    return info, paths["report_path"].read_text(encoding="utf-8")


@pytest.mark.parametrize("missing", ["forecast_path", "plan_path"])
def test_the_exam_is_refused_without_the_two_frozen_files(made, monkeypatch, missing):
    opened = []
    original = zipfile.ZipFile.__init__
    monkeypatch.setattr(
        zipfile.ZipFile,
        "__init__",
        lambda self, file, *a, **k: (opened.append(str(file)), original(self, file, *a, **k))[1],
    )

    with pytest.raises(exam.ExamRefused, match="refused"):
        run(made, report="refused.md", **{missing: made / "not there"})

    assert opened == []
    assert not (made / "refused.md").exists()


def test_two_runs_give_the_same_report(made):
    _, first = run(made, "one.md")
    _, second = run(made, "two.md")

    assert first == second


def test_every_part_of_the_exam_is_computed(made):
    info, report = run(made)
    result = info["sides"]["exam"]

    assert (result["homes"], result["rooms"]) == (4, 8)
    assert info["data"]["sessions"] == 8 * 4
    names = {"no_change", "same_speed", "average_curve", "room_before", "M1", "M2"}
    assert set(result["errors"]["10-24"][30]) == names
    assert set(result["errors"]["10-24"]) == {15, 30, 60}
    assert 0 <= result["ranges"]["all"][30] <= 1
    assert set(result["minutes"]) == {1.0, 2.0, "both"}
    assert result["minutes"]["both"]["moments"] == 2 * result["minutes"][1.0]["moments"]
    assert "information only" in report


def test_the_exam_does_not_change_the_forecast(made):
    before = (made / "forecast.json").read_bytes()

    run(made)

    assert (made / "forecast.json").read_bytes() == before


def test_minutes_left_are_scored_when_the_rule_allows_them(made):
    model = json.loads((made / "forecast.json").read_text(encoding="utf-8"))
    for rule in model["minutes_left"]["targets"]:
        rule["limits_out_of_10"] = 8
        rule["widths"] = {
            h: dict.fromkeys(("0", "1-2", "3+"), 0.01) for h in ("15", "30", "60")
        }
    path = made / "allowed.json"
    path.write_text(json.dumps(model), encoding="utf-8")

    info, report = run(made, "allowed.md", forecast_path=path)

    both = info["sides"]["exam"]["minutes"]["both"]
    assert both["shown"] > 0 and 0 <= both["right_share"] <= 1
    assert f"{both['shown_share']:.1%}" in report


def test_the_report_holds_no_date_name_path_or_single_room(made):
    _, report = run(made)

    assert not re.search(r"\d{4}-\d{2}-\d{2}", report)
    assert not re.search(r"PH-\d|HN-|HY-|\(80\d-\d\)", report)
    assert str(made) not in report and made.name not in report
    assert Path.home().name not in report


def test_the_report_says_what_it_has_to(made):
    _, report = run(made)
    text = " ".join(report.split())

    assert "an early trial, separate from this code, trained and tested other models" in text
    assert "several air conditioners" in text.lower()
    assert "not a completely unseen one" in text
    assert "made-up" not in text  # nothing from the plan file leaks in


def test_a_file_without_all_eight_points_stops_the_exam(made, tmp_path):
    times, temps, power = point_day(np.random.default_rng(1), "2030-03-01 06:00")
    data = tmp_path / "data"
    data.mkdir()
    zipped(
        data / readers.LOCKED_NAME,
        {"Matched (801-1).xlsx": workbook(sheet(times, temps, power))},
    )

    with pytest.raises(ReaderError, match="8 measuring points"):
        exam.run(
            data,
            made / "out",
            forecast_path=made / "forecast.json",
            plan_path=made / "EXAM_PLAN.md",
            choice_path=made / "CHOICE.json",
            report_path=tmp_path / "report.md",
        )


def scored():
    """Room A: point 1 has four errors of 1.0, point 2 one of 0. Room B: one point, 0."""
    return pd.DataFrame(
        {
            "home": ["A"] * 5 + ["B"],
            "point": ["1", "1", "1", "1", "2", "1"],
            "horizon": 30,
            "minutes": "10-24",
            "actual": 0.0,
            "no_change": [1.0, 1.0, 1.0, 1.0, 0.0, 0.0],
        }
    )


def test_an_error_is_per_point_first_then_per_room_then_over_the_rooms():
    assert exam.error(scored(), ["home", "point"], "no_change", 30, "10-24") == pytest.approx(0.25)
    assert exam.error(scored(), ["home"], "no_change", 30, "10-24") == pytest.approx(0.4)


@pytest.mark.parametrize(
    "room_before,no_change,ships", [(0.4, 0.5, True), (0.5, 0.5, False), (0.6, 0.5, False)]
)
def test_the_feature_ships_only_if_it_beats_no_change(room_before, no_change, ships):
    assert exam.ships({"room_before": room_before, "no_change": no_change}) is ships


@pytest.mark.parametrize(
    "right,off", [(0.59, True), (0.5999, True), (0.6, False), (0.9, False), (None, False)]
)
def test_minutes_left_are_switched_off_below_60_percent(right, off):
    assert exam.switched_off({"right_share": right}) is off


def test_the_first_sentence_says_so_when_the_feature_does_not_ship(made):
    info, _ = run(made)
    info["sides"]["exam"]["errors"]["10-24"][30] |= {"room_before": 0.9, "no_change": 0.5}

    first = exam.render(info).split("## 1. The answer\n\n")[1]

    assert first.startswith("**We do not ship the cooling forecast**")
