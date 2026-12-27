"""Read the two training datasets straight from their zip files. Nothing is extracted."""

import hashlib
import io
import re
import zipfile
from collections import Counter
from dataclasses import dataclass
from pathlib import Path

import pandas as pd

HANOI_PATTERNS = ("*49 residential apartments*.zip",)
HYDERABAD_PATTERNS = ("reside.zip", "dataset.zip")

# The final exam. Only its existence and SHA-256 may be read until the model is chosen.
LOCKED_NAME = "filipina-ac.zip"
LOCKED_SHA256 = "80f0984d5350bd6f5544ad5b881c710d49b197ef5c31eb762df7ee25af20a147"


@dataclass
class Room:
    dataset: str
    home: str
    room: str
    room_type: str
    step_min: int
    raw: pd.DataFrame
    ac_log: pd.Series | None = None
    ac_from_climate: bool = False


def find_sources(data_dir):
    """Paths of the source archives in ``data_dir`` or a folder below it."""
    data_dir = Path(data_dir)
    sources = {
        "hanoi": _one(data_dir, HANOI_PATTERNS),
        "hyderabad": _one(data_dir, HYDERABAD_PATTERNS),
    }
    locked = sorted(data_dir.rglob(LOCKED_NAME))
    sources["philippines"] = locked[0] if locked else None
    return sources


def _one(folder, patterns):
    found = sorted({path for pattern in patterns for path in folder.rglob(pattern)})
    if len(found) != 1:
        names = " or ".join(patterns)
        raise FileNotFoundError(f"expected one {names} in the data folder, found {len(found)}")
    return found[0]


def sha256(path):
    digest = hashlib.sha256()
    with open(path, "rb") as file:
        for block in iter(lambda: file.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def read_hanoi(path):
    """Return ``(rooms, notes)``. One CSV per room, 15-minute steps."""
    rooms, notes = [], Counter()
    with zipfile.ZipFile(path) as outer:
        inner = [n for n in outer.namelist() if n.endswith(".zip") and "__MACOSX" not in n]
        archive = zipfile.ZipFile(io.BytesIO(outer.read(inner[0]))) if inner else outer
        members = []
        for name in archive.namelist():
            match = re.search(r"(?:^|/)AP(\d+)_(BR|LR)\.csv$", name)
            if match and "__MACOSX" not in name:
                members.append((int(match[1]), match[2], name))
        for apartment, kind, name in sorted(members):
            home = f"HN-AP{apartment:02d}"
            rooms.append(
                Room(
                    dataset="hanoi",
                    home=home,
                    room=f"{home}-{kind}",
                    room_type="bedroom" if kind == "BR" else "living_room",
                    step_min=15,
                    raw=_hanoi_room(archive.read(name), notes),
                    ac_from_climate=True,
                )
            )
    return rooms, notes


def _hanoi_room(content, notes):
    parts = ["Year", "Month", "Day", "Hour", "Minute"]
    table = pd.read_csv(
        io.BytesIO(content),
        sep=";",
        usecols=parts + ["T_Indoor", "RH_Indoor", "AC_State", "Data_Acquisition_Time"],
    )
    time = pd.to_datetime(table["Data_Acquisition_Time"], format="%d.%m.%Y %H:%M")
    # The Year, Month, ... columns are only compared, never used.
    stated = [time.dt.year, time.dt.month, time.dt.day, time.dt.hour, time.dt.minute]
    differs = sum(table[column] != value for column, value in zip(parts, stated)) > 0
    notes["date_columns_disagree"] += int(differs.sum())
    return pd.DataFrame(
        {
            "time": time,
            "temp_c": table["T_Indoor"].astype(float),
            "humidity_pct": table["RH_Indoor"].astype(float),
            "ac_on": table["AC_State"].astype(float),
        }
    )


def read_hyderabad(path):
    """Return ``(rooms, notes)``. Climate every 5 minutes, AC status every minute."""
    rooms = []
    with zipfile.ZipFile(path) as archive:
        climate = _numbered(archive, r"Envilog/E(\d+)\.csv$")
        current = _numbered(archive, r"Garud/G(\d+)\.csv$")
        for number, name in sorted(climate.items()):
            table = _read_dated(archive.read(name))
            log = _read_dated(archive.read(current[number]))
            home = f"HY-{number:02d}"
            rooms.append(
                Room(
                    dataset="hyderabad",
                    home=home,
                    room=f"{home}-BR",
                    room_type="bedroom",
                    step_min=5,
                    raw=pd.DataFrame(
                        {
                            "time": table["time"],
                            "temp_c": table["Temperature"].astype(float),
                            "humidity_pct": table["RelativeHumidity"].astype(float),
                        }
                    ),
                    ac_log=pd.Series(
                        log["AC Status"].to_numpy(dtype=float),
                        index=pd.DatetimeIndex(log["time"]),
                    ),
                )
            )
    return rooms, Counter()


def _numbered(archive, pattern):
    matches = ((re.search(pattern, name), name) for name in archive.namelist())
    return {int(match[1]): name for match, name in matches if match}


def _read_dated(content):
    table = pd.read_csv(io.BytesIO(content), encoding="utf-8-sig")
    table["time"] = pd.to_datetime(table["datetime"], format="%d-%m-%Y %H:%M")
    return table
