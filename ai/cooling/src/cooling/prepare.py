"""Rebuild the clean table, the sessions and the data report.

python -m cooling.prepare --data <folder> --out <folder>
"""

import argparse
import subprocess
from collections import Counter
from pathlib import Path

import numpy as np
import pandas as pd

from . import readers, report
from .clean import clean_room
from .sessions import find_sessions

COOLING_DIR = Path(__file__).resolve().parents[2]
REPO_ROOT = COOLING_DIR.parents[1]
DEFAULT_REPORT = COOLING_DIR / "DATA_REPORT.md"
TABLE_FILE = "table.csv.gz"
SESSIONS_FILE = "sessions.csv"

# Longest off gap that is still one session. Hanoi has none: one "off" reading there can
# stand for almost 30 minutes without cooling, twice the 15-minute limit.
BRIDGE_MIN = {"hanoi": 0, "hyderabad": 15}
READERS = {"hanoi": readers.read_hanoi, "hyderabad": readers.read_hyderabad}

TABLE_COLUMNS = [
    "dataset", "home", "room", "room_type", "time", "step_min",
    "temp_c", "humidity_pct", "ac_on", "temp_filled", "humidity_filled",
]  # fmt: skip
SESSION_COLUMNS = [
    "session_id", "dataset", "home", "room", "start", "on_time", "minutes_on", "temp_start",
    "temp_before", "drop_15", "drop_30", "drop_60", "does_not_cool",
]  # fmt: skip


def check_out_dir(out_dir, names=(TABLE_FILE, SESSIONS_FILE)):
    """Data files may only go outside the repository or into a folder that git ignores."""
    out = Path(out_dir).resolve()
    if out == REPO_ROOT or REPO_ROOT in out.parents:
        for name in names:
            command = ["git", "-C", str(REPO_ROOT), "check-ignore", "-q", str(out / name)]
            if subprocess.run(command, check=False).returncode != 0:
                raise ValueError(
                    "--out is inside the repository and not ignored by git; "
                    "use a folder outside it, or ai/cooling/out"
                )
    return out


def run(data_dir, out_dir, report_path=DEFAULT_REPORT):
    out = check_out_dir(out_dir)
    sources = readers.find_sources(data_dir)
    datasets = {name: _prepare_dataset(name, sources[name]) for name in READERS}

    out.mkdir(parents=True, exist_ok=True)
    table = pd.concat([d["table"] for d in datasets.values()], ignore_index=True)
    table.to_csv(
        out / TABLE_FILE,
        index=False,
        date_format="%Y-%m-%d %H:%M",
        float_format="%.3f",
        lineterminator="\n",
        compression={"method": "gzip", "compresslevel": 6, "mtime": 0},
    )
    sessions = pd.concat([d["sessions"] for d in datasets.values()], ignore_index=True)
    sessions.to_csv(
        out / SESSIONS_FILE, index=False, date_format="%Y-%m-%d %H:%M", lineterminator="\n"
    )

    hashes = {
        name: None if path is None else (path.name, readers.sha256(path))
        for name, path in sources.items()
    }
    text = report.render(datasets, hashes)
    Path(report_path).write_text(text, encoding="utf-8", newline="\n")
    return datasets


def _prepare_dataset(name, path):
    rooms, notes = READERS[name](path)
    counts, excluded = Counter(), Counter()
    tables, sessions, off_gaps = [], [], []
    for room in rooms:
        table, room_counts = clean_room(
            room.raw, room.step_min, ac_log=room.ac_log, ac_from_climate=room.ac_from_climate
        )
        counts.update(room_counts)
        found, left_out = find_sessions(table, room.step_min, BRIDGE_MIN[name], room.ac_log)
        excluded.update(left_out)
        off_gaps += _off_gaps_min(table["ac_on"].to_numpy(), room.step_min)

        identity = {"dataset": name, "home": room.home, "room": room.room}
        sessions += [
            {"session_id": f"{room.room}-{s['start']:%Y%m%dT%H%M}", **identity, **s}
            for s in found
        ]
        table = table.assign(**identity, room_type=room.room_type, step_min=room.step_min)
        table["ac_on"] = table["ac_on"].astype("Int8")
        tables.append(table[TABLE_COLUMNS])

    return {
        "table": pd.concat(tables, ignore_index=True),
        "sessions": pd.DataFrame(sessions, columns=SESSION_COLUMNS),
        "rooms": [(room.home, room.room, room.room_type) for room in rooms],
        "counts": counts,
        "excluded": excluded,
        "notes": notes,
        "off_gaps": off_gaps,
        "bridge_min": BRIDGE_MIN[name],
    }


def _off_gaps_min(ac, step_min):
    """Length of every known off gap between two "on" readings, in minutes."""
    on = np.flatnonzero(ac == 1)
    return [
        int(b - a - 1) * step_min
        for a, b in zip(on[:-1], on[1:])
        if b - a > 1 and np.all(ac[a + 1 : b] == 0)
    ]


def main(argv=None):
    parser = argparse.ArgumentParser(prog="python -m cooling.prepare", description=__doc__)
    parser.add_argument("--data", required=True, help="folder with the downloaded archives")
    parser.add_argument("--out", required=True, help="folder for the table and the sessions")
    args = parser.parse_args(argv)
    try:
        datasets = run(args.data, args.out)
    except (FileNotFoundError, ValueError) as error:
        parser.exit(1, f"error: {error}\n")
    for name, d in datasets.items():
        sessions = d["sessions"]
        print(
            f"{name}: {len({home for home, _, _ in d['rooms']})} homes, {len(d['rooms'])} rooms, "
            f"{len(d['table'])} rows, {len(sessions)} sessions, "
            f"{int(sessions['does_not_cool'].sum())} do not cool"
        )


if __name__ == "__main__":
    main()
