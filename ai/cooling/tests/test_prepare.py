"""Readers and the whole pipeline, on made-up archives."""

import hashlib
import io
import os
import zipfile
from pathlib import Path

import pandas as pd
import pytest

from cooling import prepare, readers

LOCKED_BYTES = b"made-up bytes that are not a zip archive"


def hanoi_csv(temps, ac):
    lines = ["Year;Month;Day;Hour;Minute;T_Indoor;RH_Indoor;AC_State;Data_Acquisition_Time"]
    times = pd.date_range("2020-06-15 00:00", periods=len(temps), freq="15min")
    for t, temp, on in zip(times, temps, ac):
        value = "" if temp is None else temp
        humidity = "" if temp is None else 60
        # The Year column is wrong on purpose: only the full timestamp counts.
        lines.append(
            f"2021;{t.month};{t.day};{t.hour};{t.minute};{value};{humidity};{on};"
            f"{t:%d.%m.%Y %H:%M}"
        )
    return "\n".join(lines) + "\n"


def zip_bytes(files):
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, "w") as archive:
        for name, text in files.items():
            archive.writestr(name, text)
    return buffer.getvalue()


@pytest.fixture
def data_dir(tmp_path):
    """A data folder shaped like the real one."""
    folder = tmp_path / "data"
    folder.mkdir()
    temps = [31, 31, 31, 30, 29.5, 29, 28.5, 28, 30, 30, 30, 30]
    ac = [0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0]
    rooms = {
        "top/Dataset_AP1/AP1_BR.csv": hanoi_csv(temps, ac),
        "top/Dataset_AP1/AP1_LR.csv": hanoi_csv(temps, [0] * 12),
        "top/Dataset_AP2/AP2_LR.csv": hanoi_csv(temps, ac),
    }
    inner = io.BytesIO()
    with zipfile.ZipFile(inner, "w") as archive:
        for name, text in rooms.items():
            archive.writestr(name, text)
    with zipfile.ZipFile(folder / "made up 49 residential apartments.zip", "w") as outer:
        outer.writestr("top/inner.zip", inner.getvalue())

    times = pd.date_range("2019-05-10 00:03", periods=20, freq="5min")
    envilog = ["datetime,Temperature,RelativeHumidity"] + [
        f"{t:%d-%m-%Y %H:%M},{32 - max(0, i - 6) * 0.2:.1f},45" for i, t in enumerate(times)
    ]
    garud = ["datetime,R,Y,B,AC Status"]
    on_from = times[6] - pd.Timedelta(minutes=2)  # 00:31, two minutes before a reading
    for t in pd.date_range("2019-05-10 00:00", periods=100, freq="1min"):
        garud.append(f"{t:%d-%m-%Y %H:%M},0,0,0,{int(t >= on_from)}")
    (folder / "reside").mkdir()
    (folder / "reside" / "reside.zip").write_bytes(
        zip_bytes(
            {
                "dataset/Envilog/E01.csv": "\n".join(envilog),
                "dataset/Garud/G01.csv": "\n".join(garud),
            }
        )
    )
    (folder / readers.LOCKED_NAME).write_bytes(LOCKED_BYTES)
    return folder


def run(data_dir, out_name):
    out = data_dir.parent / out_name
    report = data_dir.parent / f"{out_name}.md"
    prepare.run(data_dir, out, report_path=report)
    return out, report.read_text(encoding="utf-8")


def test_two_rooms_of_one_apartment_share_one_home(data_dir):
    rooms, _ = readers.read_hanoi(readers.find_sources(data_dir)["hanoi"])

    assert [(r.home, r.room, r.room_type) for r in rooms] == [
        ("HN-AP01", "HN-AP01-BR", "bedroom"),
        ("HN-AP01", "HN-AP01-LR", "living_room"),
        ("HN-AP02", "HN-AP02-LR", "living_room"),
    ]


def test_hanoi_time_comes_from_the_full_timestamp(data_dir):
    rooms, notes = readers.read_hanoi(readers.find_sources(data_dir)["hanoi"])

    assert rooms[0].raw["time"].iloc[0] == pd.Timestamp("2020-06-15 00:00")
    assert notes["date_columns_disagree"] == 36


def test_hyderabad_room_takes_its_status_from_the_one_minute_log(data_dir):
    rooms, _ = readers.read_hyderabad(readers.find_sources(data_dir)["hyderabad"])

    assert [(r.home, r.room, r.room_type, r.step_min) for r in rooms] == [
        ("HY-01", "HY-01-BR", "bedroom", 5)
    ]
    assert rooms[0].ac_log.index[1] == pd.Timestamp("2019-05-10 00:01")


def test_pipeline_writes_the_table_and_the_sessions(data_dir):
    out, _ = run(data_dir, "out")

    table = pd.read_csv(out / "table.csv.gz")
    assert list(table.columns) == [
        "dataset", "home", "room", "room_type", "time", "step_min",
        "temp_c", "humidity_pct", "ac_on", "temp_filled", "humidity_filled",
    ]  # fmt: skip
    assert len(table) == 3 * 12 + 20

    sessions = pd.read_csv(out / "sessions.csv")
    assert sessions["room"].tolist() == ["HN-AP01-BR", "HN-AP02-LR", "HY-01-BR"]
    assert sessions["minutes_on"].tolist() == [75, 75, 65]
    assert sessions["session_id"].iloc[2] == "HY-01-BR-20190510T0033"
    assert sessions["on_time"].tolist() == [
        "2020-06-15 00:30",
        "2020-06-15 00:30",
        "2019-05-10 00:31",
    ]
    assert sessions["temp_before"].tolist() == [31.0, 31.0, 32.0]


def test_two_runs_give_the_same_files(data_dir):
    first, first_report = run(data_dir, "one")
    second, second_report = run(data_dir, "two")

    assert first_report == second_report
    for name in ("table.csv.gz", "sessions.csv"):
        assert (first / name).read_bytes() == (second / name).read_bytes()


def test_the_locked_file_is_only_hashed_never_opened_as_data(data_dir, monkeypatch):
    opened = []
    original = zipfile.ZipFile.__init__

    def spy(self, file, *args, **kwargs):
        opened.append(str(file))
        original(self, file, *args, **kwargs)

    monkeypatch.setattr(zipfile.ZipFile, "__init__", spy)

    _, report = run(data_dir, "out")

    assert opened, "the spy saw no archive at all"
    assert not [name for name in opened if readers.LOCKED_NAME in name]
    assert hashlib.sha256(LOCKED_BYTES).hexdigest() in report
    assert "differs from the expected" in report
    assert "Only the final exam reads it" in " ".join(report.split())


def test_report_holds_no_path_from_this_computer(data_dir):
    _, report = run(data_dir, "out")

    assert str(data_dir.parent) not in report
    assert Path.home().name not in report


def test_report_says_what_was_already_known_about_the_philippine_file(data_dir):
    _, report = run(data_dir, "out")
    report = " ".join(report.split())  # lines are wrapped

    assert "column names and value ranges of 3 rooms were read" in report
    assert "not a completely unseen one" in report
    assert "classrooms and offices, not bedrooms" in report


def test_report_has_no_per_room_table(data_dir):
    _, report = run(data_dir, "out")

    assert "HN-AP" not in report
    assert "HY-0" not in report


def test_report_states_the_limits(data_dir):
    _, report = run(data_dir, "out")
    report = " ".join(report.split())

    assert "can look better than real use" in report
    assert "cannot tell whether an AC is broken" in report
    assert "up to 15 minutes earlier" in report


def test_a_missing_archive_is_named(tmp_path):
    with pytest.raises(FileNotFoundError, match="49 residential apartments"):
        readers.find_sources(tmp_path)


def test_output_inside_the_repository_is_refused_unless_ignored(tmp_path):
    repo = prepare.REPO_ROOT

    for place in (repo, repo / "ai" / "cooling" / "src", repo / "docs" / "tables"):
        with pytest.raises(ValueError, match="inside the repository"):
            prepare.check_out_dir(place)
    assert prepare.check_out_dir(repo / "ai" / "cooling" / "out")
    assert prepare.check_out_dir(repo / "ai" / "cooling" / "data")
    assert prepare.check_out_dir(tmp_path)


@pytest.mark.realdata
@pytest.mark.skipif("AURA_AI_DATA" not in os.environ, reason="AURA_AI_DATA is not set")
def test_real_datasets_have_the_published_homes_and_rooms():
    sources = readers.find_sources(Path(os.environ["AURA_AI_DATA"]))

    hanoi, _ = readers.read_hanoi(sources["hanoi"])
    hyderabad, _ = readers.read_hyderabad(sources["hyderabad"])

    assert (len({r.home for r in hanoi}), len(hanoi)) == (49, 96)
    assert (len({r.home for r in hyderabad}), len(hyderabad)) == (11, 11)
