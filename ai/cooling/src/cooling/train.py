"""Stage 4: train the three models, choose one, and test whether it beats the simple guess.

    python -m cooling.train --out ai/cooling/out

Needs what ``prepare``, ``examples`` and ``baselines`` wrote to ``--out``. Writes the
weights to ``--out``, and CHOICE.json, MODEL_REPORT.md and the charts to ai/cooling.
"""

import argparse
import json
from pathlib import Path

import pandas as pd

from . import choice, model_report, models, sensor, summary
from .baselines import GROUPS_FILE
from .examples import EXAMPLES_FILE
from .prepare import COOLING_DIR, SESSIONS_FILE, TABLE_FILE, check_out_dir

DEFAULT_REPORT = COOLING_DIR / "MODEL_REPORT.md"
DEFAULT_CHOICE = COOLING_DIR / "CHOICE.json"
DEFAULT_CHARTS = COOLING_DIR / "charts"
MODEL_DIR = "model"
WEIGHT_NAMES = [*choice.NAMES, "room_before"]


def _weights_file(name):
    return f"{MODEL_DIR}/weights_{name}.json"


def read_inputs(out):
    """The examples, sessions, table and saved groups of stages 1 to 3."""
    for name, command in (
        (TABLE_FILE, "cooling.prepare"),
        (SESSIONS_FILE, "cooling.prepare"),
        (EXAMPLES_FILE, "cooling.examples"),
        (GROUPS_FILE, "cooling.baselines"),
    ):
        if not (out / name).is_file():
            raise FileNotFoundError(
                f"{name} is not in the --out folder; run python -m {command} first"
            )
    rows = pd.read_csv(out / EXAMPLES_FILE, parse_dates=["time"])
    sessions = pd.read_csv(out / SESSIONS_FILE, parse_dates=["start", "on_time"])
    table = pd.read_csv(out / TABLE_FILE, parse_dates=["time"])
    groups = pd.read_csv(out / GROUPS_FILE)
    return rows, sessions, table, dict(zip(groups["home"], groups["group"]))


def save_weights(learned, out):
    """One JSON file for each model and for "this room before", with its range widths."""
    (out / MODEL_DIR).mkdir(parents=True, exist_ok=True)
    saved = {
        kind: learned.models[kind].weights() | {"widths": learned.widths[kind]}
        for kind in choice.NAMES
    }
    saved["room_before"] = {
        "model": "room_before",
        "curve": models._save_curve(learned.curve),
        "widths": learned.widths["room_before"],
    }
    sizes = {}
    for name in WEIGHT_NAMES:
        path = out / _weights_file(name)
        text = json.dumps(saved[name], separators=(",", ":"), sort_keys=True, allow_nan=False)
        path.write_text(text, encoding="utf-8", newline="\n")
        sizes[name] = path.stat().st_size
    return sizes


def disturbed_results(a, b, table, sessions, groups, chosen):
    """The pass rule on sensor trouble, with the models that are already trained."""
    results = {}
    for name, shift, noise in sensor.SCENARIOS:
        rows, lines = sensor.disturb(table, sessions, shift, noise)
        scored = {
            "A": choice.apply_test_a(a.learned, rows, lines, groups).scored,
            "B": choice.apply_test_b(b.learned["all"], rows, lines).scored,
        }
        results[name] = {
            test: choice.pass_rule(choice.main_rows(part), chosen) for test, part in scored.items()
        }
    return results


def run(
    out_dir,
    report_path=DEFAULT_REPORT,
    choice_path=DEFAULT_CHOICE,
    charts_dir=DEFAULT_CHARTS,
    log=lambda text: None,
):
    out = check_out_dir(out_dir, names=tuple(_weights_file(n) for n in WEIGHT_NAMES))
    rows, sessions, table, groups = read_inputs(out)

    log("test A: each Hanoi group predicted by what the other groups showed")
    a = choice.run_test_a(rows, sessions, groups)
    errors = {
        kind: float(choice.home_errors(choice.main_rows(a.scored), kind).mean())
        for kind in choice.NAMES
    }
    chosen = choice.choose(errors)
    log(f"choosing settings on all Hanoi homes; chosen model: {chosen}")
    settings = choice.final_settings(rows, sessions, groups)
    choice.write_choice(choice_path, chosen, settings)

    log("test B: learned from all Hanoi homes, tested on Hyderabad")
    b = choice.run_test_b(rows, sessions, groups, choice_path)
    results = {"A": a, "B": b}

    log("sensor trouble")
    disturbed = disturbed_results(a, b, table, sessions, groups, chosen)

    log("what a user notices")
    noticed = [chosen, "room_before", "average_curve"]
    info = {
        "chosen": chosen,
        "errors": errors,
        "settings": settings,
        "folds": a.learned,
        "passes": {
            test: {
                kind: choice.pass_rule(choice.main_rows(r.scored), kind) for kind in choice.NAMES
            }
            for test, r in results.items()
        },
        "main": {test: summary.main_table(r.scored) for test, r in results.items()},
        "by_group": {
            test: {c: summary.errors_by(r.scored, c) for c in ("minutes", "earlier")}
            for test, r in results.items()
        },
        "ranges": {
            test: {n: summary.range_rows(r.scored, n) for n in (chosen, "room_before")}
            for test, r in results.items()
        },
        "shares": {test: summary.share_rows(r.scored, noticed) for test, r in results.items()},
        "targets": {
            test: summary.target_rows(r.moments, table, sessions, noticed)
            for test, r in results.items()
        },
        "sensor": disturbed,
        "sizes": save_weights(b.learned["all"], out),
        "charts": [],
    }

    try:
        from . import charts
    except ImportError:
        log("no charts: install ai/cooling/requirements-charts.txt")
    else:
        info["charts"] = charts.draw(info, charts_dir)
    Path(report_path).write_text(model_report.render(info), encoding="utf-8", newline="\n")
    return info


def main(argv=None):
    parser = argparse.ArgumentParser(prog="python -m cooling.train", description=__doc__)
    parser.add_argument("--out", required=True, help="folder that stages 1 to 3 wrote to")
    args = parser.parse_args(argv)
    try:
        info = run(args.out, log=lambda text: print(text, flush=True))
    except (FileNotFoundError, ValueError) as error:
        parser.exit(1, f"error: {error}\n")
    chosen = info["chosen"]
    for test, results in info["passes"].items():
        r = results[chosen]
        print(
            f"test {test}: {chosen} {r['error']:.3f} °C (limit {r['limit']:.3f}), better in "
            f"{r['homes_better']} of {r['homes']} homes (needs {r['homes_needed']}): "
            f"{'meets the rule' if r['passed'] else 'does not meet the rule'}"
        )


if __name__ == "__main__":
    main()
