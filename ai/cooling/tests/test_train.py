"""The whole of stage 4 on made-up datasets."""

import re
from importlib.util import find_spec
from pathlib import Path

import pandas as pd
import pytest
from conftest import room, sessions_of

from cooling import baselines, examples, models, prepare, train

draws_charts = pytest.mark.skipif(
    find_spec("matplotlib") is None,
    reason="matplotlib is not installed: pip install -r ai/cooling/requirements-charts.txt",
)


def made_room(home, dataset, per_reading):
    """Four sessions of two hours in one room."""
    temps, ac = [], []
    for k, start in enumerate((31.0, 32.0, 30.5, 31.5)):
        rate = per_reading * (1 + 0.1 * k)
        temps += [start] * 6 + [round(start - rate * i, 2) for i in range(27)]
        ac += [0] * 6 + [1] * 27
    return room(temps, ac, name=f"{home}-BR", home=home, dataset=dataset)


@pytest.fixture(scope="module")
def outputs(tmp_path_factory):
    """Stage 1 to 3 outputs, then stage 4 run twice with few settings."""
    folder = tmp_path_factory.mktemp("train")
    out = folder / "out"
    out.mkdir()
    made = pd.concat(
        [made_room(f"H{n}", "hanoi", 0.05 + 0.01 * n) for n in range(10)]
        + [made_room(f"Y{n}", "hyderabad", 0.08 + 0.02 * n) for n in range(3)],
        ignore_index=True,
    )
    made.to_csv(out / prepare.TABLE_FILE, index=False, compression="gzip")
    sessions_of(made).to_csv(out / prepare.SESSIONS_FILE, index=False)
    examples.run(out)
    baselines.run(out, report_path=folder / "baselines.md")

    written = []
    with pytest.MonkeyPatch.context() as patch:
        patch.setitem(models.SETTINGS, "M2", models.SETTINGS["M2"][1:3])
        patch.setitem(models.SETTINGS, "M3", models.SETTINGS["M3"][:2])
        for name in ("one", "two"):
            target = folder / name
            target.mkdir()
            train.run(
                out,
                report_path=target / "MODEL_REPORT.md",
                choice_path=target / "CHOICE.json",
                charts_dir=target / "charts",
            )
            written.append(target)
    return out, *written


def read(folder, name="MODEL_REPORT.md"):
    return (folder / name).read_text(encoding="utf-8")


def test_two_runs_give_the_same_choice_and_report(outputs):
    _, one, two = outputs

    for name in ("CHOICE.json", "MODEL_REPORT.md"):
        assert (one / name).read_bytes() == (two / name).read_bytes(), name


@draws_charts
def test_two_runs_give_the_same_charts(outputs):
    _, one, two = outputs

    charts = sorted(p.name for p in (one / "charts").iterdir())
    assert len(charts) == 3
    for name in charts:
        assert (one / "charts" / name).read_bytes() == (two / "charts" / name).read_bytes(), name


def test_the_report_answers_what_stage_4_asks(outputs):
    text = " ".join(read(outputs[1]).split())

    for part in (
        "chosen model", "test A", "test B", "this room before", "information only",
        "8 times out of 10", "at most 0.5", "not within 60 minutes", "too warm", "too cold",
        "300 KB", "can look better than real use", "cannot tell whether an AC is broken",
    ):  # fmt: skip
        assert part in text, part
    assert re.search(r"(passed|did not pass)", text)


def test_the_report_holds_no_date_path_user_or_room(outputs):
    report = read(outputs[1])

    assert not re.search(r"\b20\d\d-\d\d-\d\d\b", report)
    assert str(outputs[0].parent) not in report
    assert Path.home().name not in report
    assert not re.search(r"\b[HY]\d-BR\b", report)


def test_the_choice_file_holds_settings_only(outputs):
    choice = read(outputs[1], "CHOICE.json")

    assert set(__import__("json").loads(choice)) == {"choice", "settings"}


def test_weights_go_to_the_out_folder(outputs):
    names = sorted(p.name for p in (outputs[0] / "model").iterdir())

    assert names == [f"weights_{n}.json" for n in ("M1", "M2", "M3", "room_before")]


@draws_charts
def test_charts_stay_small(outputs):
    charts = outputs[1] / "charts"

    assert sum(p.stat().st_size for p in charts.iterdir()) <= 500_000


def test_weights_are_not_written_into_the_repository():
    with pytest.raises(ValueError, match="inside the repository"):
        train.run(prepare.REPO_ROOT / "docs")


def test_a_missing_earlier_stage_is_named(tmp_path):
    with pytest.raises(FileNotFoundError, match="cooling.prepare"):
        train.run(tmp_path)
