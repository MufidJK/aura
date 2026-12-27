"""Read the Philippine dataset for the final exam. Nothing is extracted to disk.

Only the workbooks with "Matched" in their name are read. The measuring point is in
brackets in the file name, "(808-2)": room 808, point 2. The room is the ``home`` and the
point is the ``room`` of the other datasets. The AC is on while the power is above 20.

Anything that does not look as expected stops the reader: a wrong guess would not be seen
in the results.
"""

import io
import re
import zipfile
from collections import Counter
from datetime import datetime
from pathlib import PurePosixPath

import numpy as np
import pandas as pd

from .readers import Room

STEP_MIN = 5
ON_ABOVE_POWER = 20
NO_TIME = "NaN-NaN-NaN NaN:NaN"  # how some workbooks write a missing time
_POINT = re.compile(r"\((\d{3})-(\d+)\)")
_COLUMNS = {  # name in the output: how the column is named in a workbook
    "time": re.compile(r"MatchedDates"),
    "power": re.compile(r"PowerValues"),
    "temp_c": re.compile(r"Temperature(_[ABC])?"),
    "humidity_pct": re.compile(r"RelativeHumidity(_[ABC])?"),
}


class ReaderError(ValueError):
    """The file does not look as the reader expects."""


def read_philippines(path):
    """Return ``(rooms, notes)``: one ``Room`` for each measuring point."""
    notes, points = Counter(), {}
    with zipfile.ZipFile(path) as archive:
        for name, content in sorted(_workbooks(archive)):
            found = _POINT.findall(PurePosixPath(name).name)
            if not found:
                raise ReaderError(f"no measuring point in brackets in the name: {name}")
            points.setdefault(tuple(int(v) for v in found[-1]), []).append(
                _read_workbook(name, content, notes)
            )
            notes["workbooks"] += 1
    if not points:
        raise ReaderError('no workbook with "Matched" in its name')

    rooms = []
    for (room, point), parts in sorted(points.items()):
        raw = pd.concat(parts, ignore_index=True).sort_values("time", kind="stable")
        _check_step(raw["time"], f"{room}-{point}")
        rooms.append(
            Room(
                dataset="philippines",
                home=f"PH-{room}",
                room=f"PH-{room}-{point}",
                room_type="classroom_or_office",
                step_min=STEP_MIN,
                raw=raw.reset_index(drop=True),
            )
        )
    notes["points"] = len(rooms)
    return rooms, notes


def _workbooks(archive):
    """``(name, content)`` of every "Matched" workbook, also in zips inside the zip."""
    for name in archive.namelist():
        path = PurePosixPath(name)
        if name.endswith("/") or "__MACOSX" in path.parts or path.name.startswith("~$"):
            continue
        suffix = path.suffix.lower()
        if suffix == ".zip":
            with zipfile.ZipFile(io.BytesIO(archive.read(name))) as inner:
                for inside, content in _workbooks(inner):
                    yield f"{name}/{inside}", content
        elif "Matched" in path.name:
            if suffix.startswith(".xls") and suffix != ".xlsx":
                raise ReaderError(f"a matched workbook that is not an .xlsx file: {name}")
            if suffix == ".xlsx":
                yield name, archive.read(name)


def _read_workbook(name, content, notes):
    """``time``, ``temp_c``, ``humidity_pct`` and ``ac_on`` of one workbook."""
    sheets = pd.read_excel(io.BytesIO(content), sheet_name=None, engine="openpyxl")
    tables = [t.rename(columns=lambda c: str(c).strip()) for t in sheets.values()]
    data = [t for t in tables if "MatchedDates" in t.columns]
    if len(data) > 1:
        raise ReaderError(f"more than one sheet with MatchedDates in {name}")
    table = data[0] if data else tables[0]

    columns = {}
    for key, pattern in _COLUMNS.items():
        found = [c for c in table.columns if pattern.fullmatch(c)]
        if len(found) != 1:
            raise ReaderError(
                f"{name} needs exactly one column like {pattern.pattern}, "
                f"its columns are: {', '.join(table.columns)}"
            )
        columns[key] = table[found[0]]

    time = _times(columns.pop("time"), name)
    values = {}
    for key, column in columns.items():
        values[key] = pd.to_numeric(column, errors="coerce")
        notes["cells_not_numbers"] += int((column.notna() & values[key].isna()).sum())
    power = values.pop("power").to_numpy(dtype=float)
    raw = pd.DataFrame(
        {
            "time": time,
            "temp_c": values["temp_c"].astype(float),
            "humidity_pct": values["humidity_pct"].astype(float),
            "ac_on": np.where(np.isnan(power), np.nan, (power > ON_ABOVE_POWER).astype(float)),
        }
    )
    notes["rows_without_time"] += int(raw["time"].isna().sum())
    return raw[raw["time"].notna()]


def _times(column, name):
    """The times of one workbook, to the nearest minute."""
    if pd.api.types.is_datetime64_any_dtype(column):
        times = column
    elif pd.api.types.is_numeric_dtype(column):
        times = pd.to_datetime(column, unit="D", origin="1899-12-30")  # Excel serial number
    else:
        times = pd.Series([_one_time(v, name) for v in column], index=column.index)
    return pd.to_datetime(times).dt.round("min").astype("datetime64[ns]")


def _one_time(value, name):
    if isinstance(value, datetime):
        return value
    if isinstance(value, str):
        if value.strip() == NO_TIME:
            return pd.NaT
        try:
            return datetime.fromisoformat(value.strip())
        except ValueError:
            raise ReaderError(f"a time in an unclear form in {name}: {value!r}") from None
    if value is None or pd.isna(value):
        return pd.NaT
    if isinstance(value, (int, float)):
        return pd.Timestamp("1899-12-30") + pd.Timedelta(days=float(value))
    raise ReaderError(f"a time of an unknown kind in {name}: {type(value).__name__}")


def _check_step(times, point):
    """The joined rows of one point must be readings about 5 minutes apart."""
    gaps = pd.Series(times.unique()).sort_values().diff().dropna() / pd.Timedelta(minutes=1)
    close = int((gaps < 3).sum())
    if close:
        raise ReaderError(
            f"point {point}: {close} times are less than 3 minutes after the one before; "
            "not 5-minute data that lines up"
        )
    if not len(gaps) or gaps.median() != STEP_MIN:
        raise ReaderError(f"point {point}: not 5-minute data")
