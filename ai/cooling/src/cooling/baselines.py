"""Measure how good simple guesses of the room temperature are.

    python -m cooling.baselines --out <folder>

Test A: Hanoi homes in 5 groups, each group guessed with what the other groups showed.
Test B: everything learned from Hanoi, tested on the Hyderabad homes. No model is trained.
"""

import argparse
import hashlib
from pathlib import Path

import numpy as np
import pandas as pd

from . import baseline_report
from .examples import COUNTS_FILE, EXAMPLES_FILE, HORIZONS_MIN, TREND_MIN
from .prepare import COOLING_DIR, SESSIONS_FILE, check_out_dir

DEFAULT_REPORT = COOLING_DIR / "BASELINE_REPORT.md"
GROUPS_FILE = "groups.csv"
N_GROUPS = 5
SEED = 2026  # fixed: stage 4 must use exactly the same groups
GUESSES = ["no_change", "same_speed", "average_curve", "room_before"]
MINUTE_GROUPS = ["0-9", "10-24", "25-39", "40-60"]
EARLIER_GROUPS = ["0", "1-2", "3+"]
MAIN = (30, "10-24")  # distance in minutes, minutes since the AC turned on


def make_groups(homes):
    """Group 1 to 5 for each home. The order depends only on the seed and the home names."""
    order = sorted(set(homes), key=lambda h: hashlib.sha256(f"{SEED}:{h}".encode()).hexdigest())
    return {home: i % N_GROUPS + 1 for i, home in enumerate(order)}


def minute_group(minutes):
    m = np.asarray(minutes)
    return np.select([m < 10, m < 25, m < 40], MINUTE_GROUPS[:3], MINUTE_GROUPS[3])


def earlier_group(count):
    c = np.asarray(count)
    return np.select([c == 0, c < 3], EARLIER_GROUPS[:2], EARLIER_GROUPS[2])


def learn_curve(training):
    """Average change for each distance and each minute since the AC turned on.

    Each home gives its own mean first, so a home with many sessions does not decide.
    """
    curve = {}
    for h in HORIZONS_MIN:
        known = training.dropna(subset=[f"ahead_{h}"])
        per_home = known.groupby(["minutes_since_on", "home"])[f"ahead_{h}"].mean()
        mean = per_home.groupby("minutes_since_on").mean()
        curve[h] = (mean.index.to_numpy(dtype=float), mean.to_numpy(dtype=float))
    return curve


def read_curve(curve, horizon, minutes):
    """The curve at these minutes, on a straight line between the minutes it was learned at."""
    nodes, values = curve[horizon]
    if not len(nodes):
        return np.full(len(minutes), np.nan)
    return np.interp(np.asarray(minutes, dtype=float), nodes, values)


def guess(test, curve):
    """Every simple guess for every example and distance that has an answer."""
    parts = []
    for h in HORIZONS_MIN:
        known = test[test[f"ahead_{h}"].notna()]
        average = read_curve(curve, h, known["minutes_since_on"])
        room = known[f"room_ahead_{h}"].to_numpy(dtype=float)
        fallback = np.select(
            [~np.isnan(room), known["earlier_count"].to_numpy() == 0],
            ["", "no earlier session"],
            "earlier ones too short",
        )
        parts.append(
            pd.DataFrame(
                {
                    "dataset": known["dataset"].to_numpy(),
                    "home": known["home"].to_numpy(),
                    "session_id": known["session_id"].to_numpy(),
                    "time": known["time"].to_numpy(),
                    "horizon": h,
                    "minutes": minute_group(known["minutes_since_on"]),
                    "earlier": earlier_group(known["earlier_count"]),
                    "actual": known[f"ahead_{h}"].to_numpy(dtype=float),
                    "no_change": 0.0,
                    "same_speed": known["change_last_15"].to_numpy(dtype=float) * h / TREND_MIN,
                    "average_curve": average,
                    "room_before": np.where(np.isnan(room), average, room),
                    "fallback": fallback,
                }
            )
        )
    predictions = pd.concat(parts, ignore_index=True)
    # All guesses are compared on exactly the same examples, so none may be silent.
    silent = [name for name in GUESSES if predictions[name].isna().any()]
    if silent:
        raise ValueError(f"no value for some examples from: {', '.join(silent)}")
    return predictions


def evaluate(data, groups):
    """Predictions of test A and test B."""
    hanoi = data[data["dataset"] == "hanoi"]
    hyderabad = data[data["dataset"] == "hyderabad"]
    group_of = hanoi["home"].map(groups)
    if group_of.isna().any():
        raise ValueError("a Hanoi home is in no group")

    test_a = []
    for group in sorted(set(group_of)):
        in_group = group_of == group
        test_a.append(guess(hanoi[in_group], learn_curve(hanoi[~in_group])))
    return {
        "A": pd.concat(test_a, ignore_index=True),
        "B": guess(hyderabad, learn_curve(hanoi)),
    }


def _errors(predictions):
    return predictions[GUESSES].sub(predictions["actual"], axis=0).abs()


def summarise(predictions, by):
    """Average, middle and worst home of the average absolute error in °C.

    The error is averaged inside each home first, then the homes are compared.
    """
    keyed = _errors(predictions).join(predictions[[*by, "home"]])
    per_home = keyed.groupby([*by, "home"])[GUESSES].mean()
    homes = per_home.groupby(level=by)
    result = {}
    for name in GUESSES:
        result[f"{name}_average"] = homes[name].mean()
        result[f"{name}_middle"] = homes[name].median()
        result[f"{name}_worst"] = homes[name].max()
    result["homes"] = homes.size()
    result["examples"] = predictions.groupby(by).size()
    return pd.DataFrame(result)


def homes_won(predictions):
    """In how many homes each guess has a strictly lower error than all the others."""
    per_home = _errors(predictions).groupby(predictions["home"]).mean().round(9)
    lowest = per_home.eq(per_home.min(axis=1), axis=0)
    alone = lowest.sum(axis=1) == 1
    return {name: int((lowest[name] & alone).sum()) for name in GUESSES}


def homes_beaten(predictions, best):
    """In how many homes ``best`` has a lower error than each of the other guesses."""
    per_home = _errors(predictions).groupby(predictions["home"]).mean().round(9)
    return {
        name: int((per_home[best] < per_home[name]).sum()) for name in GUESSES if name != best
    }


def missing_answers(data, by=()):
    """How many examples have no answer, by dataset, ``by`` and distance."""
    rows = {}
    for h in HORIZONS_MIN:
        missing = data.assign(horizon=h, is_missing=data[f"ahead_{h}"].isna())
        counted = missing.groupby(["dataset", *by, "horizon"])["is_missing"].agg(["sum", "size"])
        for key, value in counted.iterrows():
            rows[key] = {"missing": int(value["sum"]), "examples": int(value["size"])}
    result = pd.DataFrame.from_dict(rows, orient="index")
    result.index.names = ["dataset", *by, "horizon"]
    return result.sort_index()


def run(out_dir, report_path=DEFAULT_REPORT):
    out = check_out_dir(out_dir, names=(GROUPS_FILE,))
    for name, command in (
        (EXAMPLES_FILE, "cooling.examples"),
        (COUNTS_FILE, "cooling.examples"),
        (SESSIONS_FILE, "cooling.prepare"),
    ):
        if not (out / name).is_file():
            raise FileNotFoundError(
                f"{name} is not in the --out folder; run python -m {command} first"
            )
    data = pd.read_csv(out / EXAMPLES_FILE, parse_dates=["time"])
    counts = pd.read_csv(out / COUNTS_FILE)
    sessions = pd.read_csv(out / SESSIONS_FILE)

    groups = make_groups(data.loc[data["dataset"] == "hanoi", "home"])
    results = evaluate(data, groups)
    pd.DataFrame(sorted(groups.items()), columns=["home", "group"]).to_csv(
        out / GROUPS_FILE, index=False, lineterminator="\n"
    )
    text = baseline_report.render(data, sessions, counts, results, groups)
    Path(report_path).write_text(text, encoding="utf-8", newline="\n")
    return results


def main(argv=None):
    parser = argparse.ArgumentParser(prog="python -m cooling.baselines", description=__doc__)
    parser.add_argument("--out", required=True, help="folder that cooling.examples wrote to")
    args = parser.parse_args(argv)
    try:
        results = run(args.out)
    except (FileNotFoundError, ValueError) as error:
        parser.exit(1, f"error: {error}\n")
    horizon, minutes = MAIN
    for test, predictions in results.items():
        main_rows = predictions[
            (predictions["horizon"] == horizon) & (predictions["minutes"] == minutes)
        ]
        row = summarise(main_rows, ["horizon"]).iloc[0]
        print(
            f"test {test}, +{horizon} min at {minutes} min: "
            + ", ".join(f"{name} {row[f'{name}_average']:.3f}" for name in GUESSES)
        )


if __name__ == "__main__":
    main()
