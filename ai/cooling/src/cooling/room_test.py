"""Score the frozen forecast on the recording of one real room.

    python -m cooling.room_test --data <folder of the recorder> --out <folder for the report>

The rules are in ROOM_TEST_PLAN.md and were written before any data existed. The report
goes to --out, outside the repository. forecast.json is only read.
"""

import argparse
import json
from pathlib import Path

import numpy as np

from . import models, replay, room_report
from .exam import _scored
from .examples import HORIZONS_MIN
from .baselines import MAIN
from .forecast import NOT_BEFORE_MIN, load_forecast
from .minutes import nested_mean
from .prepare import COOLING_DIR, REPO_ROOT
from .room_data import read_records, tables
from .user import CLOSE_MIN, predicted_minutes, real_minutes

REPORT_NAME = "ROOM_TEST_REPORT.md"
DEFAULT_WEIGHTS = COOLING_DIR / "out" / "model" / "weights_M2.json"
MAIN_HORIZON, MAIN_MINUTES = MAIN
LEARNING = 3  # the first sessions of a room, during which no number will be shown
ENOUGH_USABLE, ENOUGH_LATER = 10, 7
M2_BETTER = 0.10
MINUTES_SHARE = 0.75
DROP_C = 1.0
_TOLERANCE = 1e-9


def verdict(errors, within):
    """What follows. errors: the main number by guess. within: the share of the minutes."""
    shipped, m2 = errors["shipped"], errors.get("M2")
    return {
        "hide": bool(shipped > errors["no_change"] + _TOLERANCE),
        "m2_better": None if m2 is None else bool(m2 <= (1 - M2_BETTER) * shipped + _TOLERANCE),
        "minutes_close": within is not None and bool(within >= MINUTES_SHARE - _TOLERANCE),
    }


def _errors(scored, keep, names):
    """Errors and how often the range holds at the scored moments of the sessions in ``keep``."""
    result = {"errors": {}, "range": {}, "sessions": {}}
    for h in HORIZONS_MIN:
        if scored is None:
            result["errors"][h] = dict.fromkeys(names)
            result["range"][h], result["sessions"][h] = None, 0
            continue
        part = scored[
            (scored["horizon"] == h)
            & (scored["minutes"] == MAIN_MINUTES)
            & scored["session_id"].isin(keep)
        ]
        sessions = [part["session_id"].to_numpy()]
        result["errors"][h] = {
            name: nested_mean(sessions, (part[name] - part["actual"]).abs()) for name in names
        }
        inside = (part["shipped"] - part["actual"]).abs() <= part["width"] + _TOLERANCE
        result["range"][h] = nested_mean(sessions, inside)
        result["sessions"][h] = int(part["session_id"].nunique())
    return result


def _minutes(model, data, rows, earlier, later):
    """Minutes to DROP_C below the temperature now, from the middle curve alone."""
    rows = rows[(rows["minutes_since_on"] >= NOT_BEFORE_MIN) & rows["session_id"].isin(later)]
    rows = rows.reset_index(drop=True)
    real, said = np.array([]), np.array([])
    if len(rows):
        real = real_minutes(data.fine, data.sessions, rows, DROP_C)
        change = [
            [f["change_c"][str(h)] for h in HORIZONS_MIN]
            for f in replay.run(model, rows, earlier)
        ]
        said = predicted_minutes(np.array(change), DROP_C)

    known, given = ~np.isnan(real), np.isfinite(said)
    reached, never = np.isfinite(real), np.isinf(real)
    close = np.zeros(len(real), dtype=bool)
    both = reached & given
    close[both] = np.abs(said[both] - real[both]) <= CLOSE_MIN + _TOLERANCE

    def share(of, what):
        return nested_mean([rows["session_id"].to_numpy()[of]], what[of]) if of.any() else None

    return {
        "within": share(known & given, close),
        "missed": share(reached, ~given),
        "false": share(never, given),
        "given": int((known & given).sum()),
        "reached": int(reached.sum()),
        "never": int(never.sum()),
        "unknown": int((~known).sum()),
    }


def evaluate(data, model, m2=None):
    """Every number of the report."""
    sessions = data.sessions.sort_values("start")
    first = set(sessions["session_id"].iloc[:LEARNING])
    later = set(sessions["session_id"].iloc[LEARNING:])
    names = ["shipped", "no_change", "average_curve", *(["M2"] if m2 else [])]

    rows, earlier = replay.moments(data.table, data.sessions)
    scored = None
    if len(rows):
        others = {"M2": m2.predict(rows, data.sessions)} if m2 else {}
        # What ships is what is scored, with the same guesses as in the exam.
        scored = _scored(model, rows, earlier, others).rename(columns={"room_before": "shipped"})

    usable = set()
    if scored is not None:
        main = (scored["horizon"] == MAIN_HORIZON) & (scored["minutes"] == MAIN_MINUTES)
        usable = set(scored.loc[main, "session_id"])
    enough = len(usable) >= ENOUGH_USABLE and len(usable & later) >= ENOUGH_LATER

    info = {
        "days": data.days,
        "readings": data.readings,
        "breaks": data.breaks,
        "by_hand": data.by_hand,
        "sessions": len(sessions),
        "left_out": data.left_out,
        "usable": len(usable),
        "usable_later": len(usable & later),
        "enough": enough,
        "m2": m2 is not None,
        "later": _errors(scored, later, names),
        "first": _errors(scored, first, names),
        "minutes": _minutes(model, data, rows, earlier, later),
    }
    info["verdict"] = (
        verdict(info["later"]["errors"][MAIN_HORIZON], info["minutes"]["within"]) if enough else None
    )
    return info


def check_report_dir(out_dir):
    """The report is about one bedroom: it never goes into the repository."""
    out = Path(out_dir).resolve()
    if out == REPO_ROOT or REPO_ROOT in out.parents:
        raise ValueError("--out must be a folder outside the repository")
    return out


def run(data_dir, out_dir, weights_path=DEFAULT_WEIGHTS):
    out = check_report_dir(out_dir)
    records, broken = read_records(data_dir)
    weights = Path(weights_path)
    m2 = models.load(json.loads(weights.read_text(encoding="utf-8"))) if weights.is_file() else None

    info = evaluate(tables(records), load_forecast(), m2) | {"broken": broken}
    out.mkdir(parents=True, exist_ok=True)
    (out / REPORT_NAME).write_text(room_report.render(info), encoding="utf-8", newline="\n")
    return info


def main(argv=None):
    parser = argparse.ArgumentParser(prog="python -m cooling.room_test", description=__doc__)
    parser.add_argument("--data", required=True, help="the --out folder of the room recorder")
    parser.add_argument("--out", required=True, help="folder for the report, outside the repository")
    parser.add_argument("--weights", default=DEFAULT_WEIGHTS, help="M2 weights of cooling.train")
    args = parser.parse_args(argv)
    try:
        info = run(args.data, args.out, args.weights)
    except (FileNotFoundError, ValueError) as error:
        parser.exit(1, f"error: {error}\n")
    print(f"report: {Path(args.out) / REPORT_NAME}")
    print(room_report.summary(info))


if __name__ == "__main__":
    main()
