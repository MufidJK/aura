"""The final exam, on the Philippine data.

    python -m cooling.exam --data <folder with filipina-ac.zip> --out ai/cooling/out

Refused without forecast.json and EXAM_PLAN.md: both are frozen before the file is opened.
``--out`` holds what ``prepare`` wrote, for tests A and B and for training M1 and M2 on
Hanoi. Writes EXAM_REPORT.md. Nothing else is written, and forecast.json is only read.
"""

import argparse
from collections import Counter
from pathlib import Path

import numpy as np
import pandas as pd

from . import baselines, choice, exam_report, minutes, models, replay
from .clean import clean_room
from .examples import HORIZONS_MIN, read_stage_1
from .forecast import DEFAULT_FILE, load_forecast
from .philippines import ReaderError, read_philippines
from .prepare import BRIDGE_MIN, COOLING_DIR, SESSION_COLUMNS, TABLE_COLUMNS
from .readers import LOCKED_NAME, LOCKED_SHA256, sha256
from .sessions import find_sessions
from .user import real_minutes

PLAN_FILE = COOLING_DIR / "EXAM_PLAN.md"
REPORT_FILE = COOLING_DIR / "EXAM_REPORT.md"
CHOICE_FILE = COOLING_DIR / "CHOICE.json"
ROOMS, POINTS = ("PH-801", "PH-802", "PH-808", "PH-809"), 8
MAIN_HORIZON, MAIN_MINUTES = baselines.MAIN
INFORMATION_ONLY = ("M1", "M2")
SWITCH_OFF_BELOW = 0.60
BRIDGE = BRIDGE_MIN["hyderabad"]  # the stage 1 rule for 5-minute data
score = minutes.score
render = exam_report.render


class ExamRefused(Exception):
    """Something that must be frozen before the exam is missing."""


def error(scored, levels, name, horizon, minutes_group=None):
    """Average absolute error in °C: the finest level first, then upwards."""
    part = _part(scored, horizon, minutes_group)
    values = (part[name] - part["actual"]).abs()
    return minutes.nested_mean([part[level].to_numpy() for level in levels], values.to_numpy())


def ships(main):
    """The feature ships only if "this room before" is better than "no change"."""
    return bool(round(main["room_before"], 9) < round(main["no_change"], 9))


def switched_off(both):
    """Minutes left are switched off if fewer than 60 % of the shown times are right."""
    share = both["right_share"]
    return bool(share is not None and share < SWITCH_OFF_BELOW - 1e-9)


def _part(scored, horizon, minutes_group):
    keep = scored["horizon"] == horizon
    if minutes_group is not None:
        keep &= scored["minutes"] == minutes_group
    return scored[keep]


def _stack(rows, values):
    """One column per distance, as the rows of ``baselines.guess``: only where answered."""
    return np.concatenate(
        [values[rows[f"ahead_{h}"].notna().to_numpy(), k] for k, h in enumerate(HORIZONS_MIN)]
    )


def _scored(model, rows, earlier, others):
    """Every guess and model against the truth, for the rows of one forecast model."""
    said = replay.run(model, rows, earlier)
    curve = {
        h: (model["average_curve"][str(h)]["minutes"], model["average_curve"][str(h)]["change_c"])
        for h in HORIZONS_MIN
    }
    scored = baselines.guess(rows, curve)
    keys = [str(h) for h in HORIZONS_MIN]
    change = np.array([[f["change_c"][h] for h in keys] for f in said])
    width = np.array([[(f["range_c"][h][1] - f["range_c"][h][0]) / 2 for h in keys] for f in said])
    point = np.column_stack([rows["room"].to_numpy()] * len(keys))
    scored["room_before"] = _stack(rows, change)  # what ships is what is scored
    scored["width"] = _stack(rows, width)
    scored["point"] = _stack(rows, point)
    for name, predicted in others.items():
        scored[name] = _stack(rows, predicted)
    return scored


def evaluate(table, sessions, rows, earlier, parts, levels, others=None):
    """The numbers of one test. ``parts``: ``(forecast model, positions of its rows)``."""
    rows = rows.reset_index(drop=True)
    others = others or {}
    scored = pd.concat(
        [
            _scored(
                model,
                rows.iloc[held].reset_index(drop=True),
                earlier,
                {name: predicted[held] for name, predicted in others.items()},
            )
            for model, held in parts
        ],
        ignore_index=True,
    )

    keys = [rows["room" if level == "point" else level].to_numpy() for level in levels]
    since = rows["minutes_since_on"].to_numpy()
    by_drop, reals, told = {}, [], []
    for drop in minutes.DROPS_C:
        real = real_minutes(table, sessions, rows, drop)
        said = [None] * len(rows)
        for model, held in parts:
            for i, f in zip(held, replay.run(model, rows.iloc[held], earlier, drop=drop)):
                said[i] = f["minutes_left"]
        by_drop[drop] = score(keys, since, real, said)
        reals.append(real)
        told += said
    times = len(minutes.DROPS_C)
    by_drop["both"] = score(
        [np.tile(k, times) for k in keys], np.tile(since, times), np.concatenate(reals), told
    )

    names = [*baselines.GUESSES, *others]
    groups = {MAIN_MINUTES: MAIN_MINUTES, "all": None}
    scored["inside"] = (scored["room_before"] - scored["actual"]).abs() <= scored["width"] + 1e-9
    return {
        "homes": int(rows["home"].nunique()),
        "rooms": int(rows["room"].nunique()),
        "sessions": int(rows["session_id"].nunique()),
        "moments": len(rows),
        "errors": {
            label: {
                h: {name: error(scored, levels, name, h, group) for name in names}
                for h in HORIZONS_MIN
            }
            for label, group in groups.items()
        },
        "ranges": {
            label: {h: _inside(_part(scored, h, group), levels) for h in HORIZONS_MIN}
            for label, group in groups.items()
        },
        "minutes": by_drop,
    }


def _inside(part, levels):
    return minutes.nested_mean(
        [part[level].to_numpy() for level in levels], part["inside"].to_numpy()
    )


def _chosen(model):
    return {r["drop_up_to_c"]: r["limits_out_of_10"] for r in model["minutes_left"]["targets"]}


def _of(table, sessions, dataset):
    return (
        table[table["dataset"] == dataset].reset_index(drop=True),
        sessions[sessions["dataset"] == dataset].reset_index(drop=True),
    )


def test_a(table, sessions, rows, earlier, shipped):
    """Every Hanoi home, with the curve and widths that the other groups showed."""
    groups = baselines.make_groups(rows["home"])
    learned = minutes.group_models(rows, groups)
    group_of = rows["home"].map(groups).to_numpy()
    parts = [
        (minutes.model_for(mine, _chosen(shipped)), np.flatnonzero(group_of == group))
        for group, mine in learned.items()
    ]
    return evaluate(table, sessions, rows, earlier, parts, ["home"])


def prepare_rooms(rooms):
    """The stage 1 table and sessions of the Philippine points, with the stage 1 rules."""
    tables, sessions, counts, excluded = [], [], Counter(), Counter()
    for room in rooms:
        table, room_counts = clean_room(room.raw, room.step_min)
        counts.update(room_counts)
        found, left_out = find_sessions(table, room.step_min, BRIDGE)
        excluded.update(left_out)
        identity = {"dataset": room.dataset, "home": room.home, "room": room.room}
        sessions += [
            {"session_id": f"{room.room}-{s['start']:%Y%m%dT%H%M}", **identity, **s} for s in found
        ]
        table = table.assign(**identity, room_type=room.room_type, step_min=room.step_min)
        tables.append(table[TABLE_COLUMNS])
    return (
        pd.concat(tables, ignore_index=True),
        pd.DataFrame(sessions, columns=SESSION_COLUMNS),
        counts,
        excluded,
    )


def run(
    data_dir,
    out_dir,
    forecast_path=DEFAULT_FILE,
    plan_path=PLAN_FILE,
    choice_path=CHOICE_FILE,
    report_path=REPORT_FILE,
    log=lambda text: None,
):
    missing = [Path(p).name for p in (forecast_path, plan_path) if not Path(p).is_file()]
    if missing:
        raise ExamRefused(f"the exam is refused: {', '.join(missing)} does not exist")
    shipped = load_forecast(Path(forecast_path))
    settings = choice.read_choice(choice_path)["settings"]
    found = sorted(Path(data_dir).rglob(LOCKED_NAME))
    if len(found) != 1:
        raise FileNotFoundError(f"expected one {LOCKED_NAME} in the data folder, found {len(found)}")

    # Everything that does not need the exam data comes first.
    table, sessions = read_stage_1(Path(out_dir))
    log("test A")
    hanoi = _of(table, sessions, "hanoi")
    hanoi_rows, hanoi_earlier = replay.moments(*hanoi)
    sides = {"A": test_a(*hanoi, hanoi_rows, hanoi_earlier, shipped)}
    log("test B")
    hyderabad = _of(table, sessions, "hyderabad")
    rows, earlier = replay.moments(*hyderabad)
    everything = [(shipped, np.arange(len(rows)))]
    sides["B"] = evaluate(*hyderabad, rows, earlier, everything, ["home"])
    log("training M1 and M2 on Hanoi (information only)")
    trained = {
        kind: models.fit(kind, settings[kind], hanoi_rows, hanoi[1]) for kind in INFORMATION_ONLY
    }

    log("reading the exam file")
    rooms, notes = read_philippines(found[0])
    names = sorted({room.home for room in rooms})
    if len(rooms) != POINTS or names != sorted(ROOMS):
        raise ReaderError(
            f"expected 8 measuring points in rooms 801, 802, 808 and 809, found "
            f"{len(rooms)} points in {', '.join(names)}"
        )
    exam_table, exam_sessions, counts, excluded = prepare_rooms(rooms)
    rows, earlier = replay.moments(exam_table, exam_sessions)
    others = {kind: model.predict(rows, exam_sessions) for kind, model in trained.items()}
    everything = [(shipped, np.arange(len(rows)))]
    sides["exam"] = evaluate(
        exam_table, exam_sessions, rows, earlier, everything, ["home", "point"], others
    )

    digest = sha256(found[0])
    info = {
        "forecast": shipped,
        "sides": sides,
        "data": {
            **notes,
            "rooms": len(names),
            "rows": len(exam_table),
            "exact_duplicates": counts["exact_duplicates"],
            "conflicting_times": counts["conflicting_times"],
            "temp_out_of_range": counts["temp_out_of_range"],
            "humidity_out_of_range": counts["humidity_out_of_range"],
            "temp_missing": counts["temp_missing"],
            "ac_unknown": counts["ac_unknown"],
            "sessions": len(exam_sessions),
            "does_not_cool": int(exam_sessions["does_not_cool"].sum()),
            "excluded": dict(excluded),
        },
        "files": {
            "forecast.json": sha256(forecast_path),
            "EXAM_PLAN.md": sha256(plan_path),
            LOCKED_NAME: digest,
        },
        "expected_data": digest == LOCKED_SHA256,
    }
    Path(report_path).write_text(render(info), encoding="utf-8", newline="\n")
    return info


test_a.__test__ = False  # not a pytest test


def main(argv=None):
    parser = argparse.ArgumentParser(prog="python -m cooling.exam", description=__doc__)
    parser.add_argument("--data", required=True, help=f"folder that holds {LOCKED_NAME}")
    parser.add_argument("--out", required=True, help="folder that cooling.prepare wrote to")
    args = parser.parse_args(argv)
    try:
        info = run(args.data, args.out, log=lambda text: print(text, flush=True))
    except (ExamRefused, FileNotFoundError, ValueError) as problem:
        parser.exit(1, f"error: {problem}\n")
    print(exam_report.answer(info))


if __name__ == "__main__":
    main()
