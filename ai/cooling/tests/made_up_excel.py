"""Made-up workbooks and zips shaped like the Philippine file. Every number is invented."""

import io
import zipfile

import pandas as pd


def sheet(times, temps, power, humidity=None, ending="_A"):
    """The columns of one workbook."""
    return pd.DataFrame(
        {
            "MatchedDates": times,
            "PowerValues": power,
            f"Temperature{ending}": temps,
            f"RelativeHumidity{ending}": humidity if humidity is not None else [60.0] * len(temps),
        }
    )


def workbook(*sheets):
    """The bytes of an .xlsx file with these sheets."""
    buffer = io.BytesIO()
    with pd.ExcelWriter(buffer, engine="openpyxl") as writer:
        for n, table in enumerate(sheets):
            table.to_excel(writer, sheet_name=f"Sheet{n + 1}", index=False)
    return buffer.getvalue()


def zipped(path, files):
    """A zip at ``path`` with ``{name: bytes}``."""
    with zipfile.ZipFile(path, "w") as archive:
        for name, content in files.items():
            archive.writestr(name, content)
    return path


def five_minutes(n, start="2030-03-04 08:00"):
    return list(pd.date_range(start, periods=n, freq="5min"))


def point_day(rng, start, sessions=4):
    """Times, temperatures and power of one point: off 45 minutes, on 75, several times."""
    temps, power = [], []
    for _ in range(sessions):
        warm = round(float(30 + rng.random() * 2), 1)
        fall = rng.random(15) * 0.3
        temps += [warm] * 9 + [round(float(v), 1) for v in warm - fall.cumsum()]
        power += [2.0] * 9 + [900.0] * 15
    return five_minutes(len(temps), start), temps, power


def whole_file(path, rng, points=("801-1", "801-2", "802-1", "802-2", "808-1", "808-2", "809-1", "809-2")):
    """A made-up file with every measuring point, in two overlapping workbooks each."""
    files = {}
    for n, point in enumerate(points):
        times, temps, power = point_day(rng, f"2030-03-{n + 1:02d} 06:00")
        ending = ("_A", "_B", "_C", "")[n % 4]
        half = len(times) // 2
        for part, rows in (("first", slice(0, half + 6)), ("second", slice(half - 6, None))):
            files[f"made up/Matched {part} ({point}).xlsx"] = workbook(
                sheet(times[rows], temps[rows], power[rows], ending=ending)
            )
    return zipped(path, files)
