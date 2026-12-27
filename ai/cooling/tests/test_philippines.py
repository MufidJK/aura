"""The reader of the final exam, on made-up workbooks."""

import io

import numpy as np
import pandas as pd
import pytest
from made_up_excel import five_minutes, sheet, workbook, zipped

from cooling.philippines import ReaderError, read_philippines

T = five_minutes(12)
TEMPS = [30.0 - 0.1 * k for k in range(12)]
POWER = [0.0, 20.0, 20.1, 900.0, None, 900.0, 900.0, 900.0, 900.0, 900.0, 900.0, 900.0]


def part(rows, ending="_A", **change):
    table = sheet(T[rows], TEMPS[rows], POWER[rows], ending=ending)
    return table.assign(**change)


def read(tmp_path, files):
    rooms, notes = read_philippines(zipped(tmp_path / "made-up.zip", files))
    return {room.room: room for room in rooms}, notes


def test_only_matched_workbooks_are_read(tmp_path):
    rooms, notes = read(
        tmp_path,
        {
            "a/Matched (801-1).xlsx": workbook(part(slice(0, 12))),
            "a/Raw (801-1).xlsx": b"not a workbook",
            "a/Unmatched (802-1).xlsx": b"not a workbook",
            "a/~$Matched (801-1).xlsx": b"a lock file",
            "__MACOSX/Matched (801-1).xlsx": b"a resource fork",
            "a/notes.txt": b"text",
        },
    )

    assert list(rooms) == ["PH-801-1"]
    assert notes["workbooks"] == 1


def test_the_room_is_the_home_and_the_point_is_the_room(tmp_path):
    rooms, _ = read(
        tmp_path,
        {
            "Matched (808-2).xlsx": workbook(part(slice(0, 12))),
            "Matched (808-1).xlsx": workbook(part(slice(0, 12))),
            "Matched (809-1).xlsx": workbook(part(slice(0, 12))),
        },
    )

    assert [(r.dataset, r.home, r.room, r.step_min) for r in rooms.values()] == [
        ("philippines", "PH-808", "PH-808-1", 5),
        ("philippines", "PH-808", "PH-808-2", 5),
        ("philippines", "PH-809", "PH-809-1", 5),
    ]


def test_power_above_20_means_the_ac_is_on(tmp_path):
    rooms, _ = read(tmp_path, {"Matched (801-1).xlsx": workbook(part(slice(0, 12)))})

    ac = rooms["PH-801-1"].raw["ac_on"].to_numpy()

    assert ac[:4].tolist() == [0, 0, 1, 1]
    assert np.isnan(ac[4])


@pytest.mark.parametrize("ending", ["_A", "_B", "_C", ""])
def test_every_column_ending_is_read(tmp_path, ending):
    rooms, _ = read(tmp_path, {"Matched (801-1).xlsx": workbook(part(slice(0, 12), ending))})

    raw = rooms["PH-801-1"].raw

    assert list(raw.columns) == ["time", "temp_c", "humidity_pct", "ac_on"]
    assert raw["temp_c"].tolist() == pytest.approx(TEMPS)
    assert raw["humidity_pct"].tolist() == [60.0] * 12
    assert raw["time"].tolist() == T


def test_overlapping_files_of_one_point_are_joined(tmp_path):
    rooms, notes = read(
        tmp_path,
        {
            "old/Matched one (801-1).xlsx": workbook(part(slice(0, 8), "_A")),
            "new/Matched two (801-1).xlsx": workbook(part(slice(4, 12), "_B")),
        },
    )

    raw = rooms["PH-801-1"].raw
    assert notes["workbooks"] == 2
    assert len(raw) == 16  # joined as they are; the cleaning rules remove the shared rows
    assert len(raw.drop_duplicates()) == 12
    assert sorted(raw["time"].unique()) == T


def test_a_zip_inside_the_zip_is_read(tmp_path):
    inner = io.BytesIO()
    zipped(inner, {"Matched (802-1).xlsx": workbook(part(slice(0, 12)))})

    rooms, _ = read(tmp_path, {"data/room 802.zip": inner.getvalue()})

    assert list(rooms) == ["PH-802-1"]


@pytest.mark.parametrize(
    "written",
    [
        [t + pd.Timedelta(milliseconds=-1) for t in T],  # how Excel rounding can leave them
        [(t - pd.Timestamp("1899-12-30")) / pd.Timedelta(days=1) for t in T],  # serial numbers
        [t.strftime("%Y-%m-%d %H:%M:%S") for t in T],  # ISO text
    ],
)
def test_the_ways_a_time_may_be_written(tmp_path, written):
    table = part(slice(0, 12), MatchedDates=written)

    rooms, _ = read(tmp_path, {"Matched (801-1).xlsx": workbook(table)})

    assert rooms["PH-801-1"].raw["time"].tolist() == T


def test_a_time_in_an_unclear_form_is_not_guessed(tmp_path):
    table = part(slice(0, 12), MatchedDates=[f"{t:%m/%d/%Y %H:%M}" for t in T])

    with pytest.raises(ReaderError, match="time"):
        read(tmp_path, {"Matched (801-1).xlsx": workbook(table)})


def test_the_placeholder_for_no_time_is_a_row_without_a_time(tmp_path):
    table = part(slice(0, 12), MatchedDates=[f"{t:%Y-%m-%d %H:%M}" for t in T])
    table.loc[[2, 7], "MatchedDates"] = "NaN-NaN-NaN NaN:NaN"

    rooms, notes = read(tmp_path, {"Matched (801-1).xlsx": workbook(table)})

    assert rooms["PH-801-1"].raw["time"].tolist() == [t for n, t in enumerate(T) if n not in (2, 7)]
    assert notes["rows_without_time"] == 2


def test_rows_without_a_time_and_cells_that_are_no_number_are_counted(tmp_path):
    table = part(slice(0, 12)).astype(object)
    table.loc[2, "MatchedDates"] = None
    table.loc[3, "Temperature_A"] = "error"

    rooms, notes = read(tmp_path, {"Matched (801-1).xlsx": workbook(table)})

    raw = rooms["PH-801-1"].raw
    assert len(raw) == 11
    assert (notes["rows_without_time"], notes["cells_not_numbers"]) == (1, 1)
    assert raw["temp_c"].isna().sum() == 1


def test_the_columns_may_be_on_a_later_sheet_and_have_spaces(tmp_path):
    other = pd.DataFrame({"about": ["made up"]})
    table = part(slice(0, 12)).rename(columns={"PowerValues": " PowerValues "})

    rooms, _ = read(tmp_path, {"Matched (801-1).xlsx": workbook(other, table)})

    assert len(rooms["PH-801-1"].raw) == 12


@pytest.mark.parametrize(
    "files,message",
    [
        ({"Raw (801-1).xlsx": b""}, "no workbook"),
        ({"Matched 801-1.xlsx": workbook(part(slice(0, 12)))}, "measuring point"),
        ({"Matched (801-1).xls": b""}, "not an .xlsx"),
        ({"Matched (801-1).xlsx": workbook(part(slice(0, 12)).drop(columns="PowerValues"))},
         "PowerValues"),
        ({"Matched (801-1).xlsx": workbook(part(slice(0, 12)).assign(Temperature_B=30.0))},
         "Temperature"),
        ({"Matched (801-1).xlsx": workbook(part(slice(0, 12)), part(slice(0, 12)))},
         "more than one sheet"),
    ],
)  # fmt: skip
def test_anything_unexpected_stops_the_reader(tmp_path, files, message):
    with pytest.raises(ReaderError, match=message):
        read(tmp_path, files)


def test_times_of_two_files_that_do_not_line_up_stop_the_reader(tmp_path):
    shifted = part(slice(0, 12), MatchedDates=[t + pd.Timedelta(minutes=1) for t in T])

    with pytest.raises(ReaderError, match="5-minute"):
        read(
            tmp_path,
            {
                "Matched one (801-1).xlsx": workbook(part(slice(0, 12))),
                "Matched two (801-1).xlsx": workbook(shifted),
            },
        )


def test_data_with_another_step_stops_the_reader(tmp_path):
    slow = part(slice(0, 12), MatchedDates=list(pd.date_range(T[0], periods=12, freq="15min")))

    with pytest.raises(ReaderError, match="5-minute"):
        read(tmp_path, {"Matched (801-1).xlsx": workbook(slow)})
