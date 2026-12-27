"""Test A, the choice between the three models, and test B.

Test A: for each of the 5 saved groups of Hanoi homes, everything (curve, settings,
weights, range widths) is learned from the other 4 groups, split again by home.
The choice is written to CHOICE.json. Only then can test B run: everything learned from
all Hanoi homes, tested on Hyderabad with the settings in that file.
"""

import json
from dataclasses import dataclass
from pathlib import Path

import numpy as np
import pandas as pd

from . import baselines, models, ranges
from .examples import HORIZONS_MIN

NAMES = ["M1", "M2", "M3"]  # from the simplest to the most complex
PREDICTORS = [*baselines.GUESSES, *NAMES]
WITH_RANGE = ["room_before", *NAMES]
CURVES = ["average_curve", *WITH_RANGE]  # what is predicted for every moment
MARGIN = 0.01  # °C: a simpler model this much worse than the lowest is preferred
IMPROVEMENT = 0.10  # the pass rule: at least 10 % lower than "this room before"


@dataclass
class Learned:
    """Everything learned from a set of training homes."""

    settings: dict
    models: dict
    curve: dict
    widths: dict


@dataclass
class Result:
    moments: pd.DataFrame  # one row per example: predictions at every distance
    scored: pd.DataFrame  # one row per example and distance that has an answer
    learned: dict  # test group, or "all", to Learned


def main_error(rows, at_30):
    """The main number: +30 minutes, 10 to 24 minutes after the start, homes counted alike."""
    keep = (baselines.minute_group(rows["minutes_since_on"]) == baselines.MAIN[1]) & rows[
        "ahead_30"
    ].notna().to_numpy()
    error = np.abs(np.asarray(at_30) - rows["ahead_30"].to_numpy(dtype=float))
    return float(pd.Series(error[keep]).groupby(rows["home"].to_numpy()[keep]).mean().mean())


def cross_predict(kind, setting, rows, sessions, folds, horizons=HORIZONS_MIN):
    """Each fold predicted by a model trained on the other folds."""
    result = np.full((len(rows), len(horizons)), np.nan)
    for fold in np.unique(folds):
        held = folds == fold
        model = models.fit(kind, setting, rows[~held], sessions, horizons)
        result[held] = model.predict(rows[held].reset_index(drop=True), sessions)
    return result


def select_setting(kind, rows, sessions, folds):
    """The setting with the lowest main number across folds. The first one wins a tie."""
    settings = models.SETTINGS[kind]
    if len(settings) == 1:
        return settings[0]
    errors = [
        round(main_error(rows, cross_predict(kind, s, rows, sessions, folds, (30,))[:, 0]), 9)
        for s in settings
    ]
    return settings[int(np.argmin(errors))]


def _folds(rows, groups):
    folds = rows["home"].map(groups)
    if folds.isna().any():
        raise ValueError("a Hanoi home is in no group")
    return folds.to_numpy(dtype=int)


def _scored(rows, curve, predictions):
    """The simple guesses and the models, for every example and distance with an answer."""
    scored = baselines.guess(rows, curve)
    for name, predicted in predictions.items():
        scored[name] = np.concatenate(
            [predicted[rows[f"ahead_{h}"].notna().to_numpy(), k] for k, h in enumerate(HORIZONS_MIN)]
        )
    return scored


def _cross_errors(rows, sessions, folds, settings):
    """Errors on training homes, each predicted without its group: they set the widths."""
    predictions = {
        kind: cross_predict(kind, settings[kind], rows, sessions, folds) for kind in NAMES
    }
    parts = []
    for fold in np.unique(folds):
        held = folds == fold
        parts.append(
            _scored(
                rows[held],
                baselines.learn_curve(rows[~held]),
                {kind: predicted[held] for kind, predicted in predictions.items()},
            )
        )
    return pd.concat(parts, ignore_index=True)


def learn(rows, sessions, groups, settings=None):
    """Learn from these homes only. Settings are chosen across them unless given."""
    rows = rows.reset_index(drop=True)
    folds = _folds(rows, groups)
    if settings is None:
        settings = {kind: select_setting(kind, rows, sessions, folds) for kind in NAMES}
    errors = _cross_errors(rows, sessions, folds, settings)
    widths = {
        name: ranges.learn_widths(errors.assign(error=(errors[name] - errors["actual"]).abs()))
        for name in WITH_RANGE
    }
    fitted = {kind: models.fit(kind, settings[kind], rows, sessions) for kind in NAMES}
    return Learned(settings, fitted, baselines.learn_curve(rows), widths)


def predict_moments(learned, rows, sessions):
    """What each predictor says at every example, with the width of its range."""
    rows = rows.reset_index(drop=True)
    predictions = {
        "average_curve": np.column_stack(
            [
                baselines.read_curve(learned.curve, h, rows["minutes_since_on"])
                for h in HORIZONS_MIN
            ]
        ),
        "room_before": models.room_before(rows, learned.curve),
        **{kind: learned.models[kind].predict(rows, sessions) for kind in NAMES},
    }
    columns = ["dataset", "home", "room", "session_id", "time", "minutes_since_on", "temp_now",
               "earlier_count"]  # fmt: skip
    moments = {name: rows[name].to_numpy() for name in columns}
    earlier = baselines.earlier_group(rows["earlier_count"])
    for name, predicted in predictions.items():
        for k, h in enumerate(HORIZONS_MIN):
            moments[f"{name}_{h}"] = predicted[:, k]
            if name in learned.widths:
                moments[f"{name}_w{h}"] = ranges.width_of(learned.widths[name], h, earlier)
    return pd.DataFrame(moments)


def score(learned, rows, moments):
    """The long table: every example and distance with an answer."""
    rows = rows.reset_index(drop=True)
    stack = lambda name: moments[[f"{name}_{h}" for h in HORIZONS_MIN]].to_numpy()  # noqa: E731
    scored = _scored(rows, learned.curve, {kind: stack(kind) for kind in NAMES})
    for name in WITH_RANGE:
        widths = moments[[f"{name}_w{h}" for h in HORIZONS_MIN]].to_numpy()
        scored[f"w_{name}"] = np.concatenate(
            [widths[rows[f"ahead_{h}"].notna().to_numpy(), k] for k, h in enumerate(HORIZONS_MIN)]
        )
    return scored


def _hanoi(rows):
    return rows[rows["dataset"] == "hanoi"].reset_index(drop=True)


def run_test_a(rows, sessions, groups):
    """Every Hanoi home, predicted with what the other groups showed."""
    hanoi = _hanoi(rows)
    group_of = _folds(hanoi, groups)
    learned = {
        int(group): learn(hanoi[group_of != group], sessions, groups)
        for group in np.unique(group_of)
    }
    return apply_test_a(learned, rows, sessions, groups)


def apply_test_a(learned, rows, sessions, groups):
    """Test A with what was already learned for each group, on these rows."""
    hanoi = _hanoi(rows)
    group_of = _folds(hanoi, groups)
    moments, scored = [], []
    for group, mine in learned.items():
        held = hanoi[group_of == group].reset_index(drop=True)
        at = predict_moments(mine, held, sessions)
        moments.append(at)
        scored.append(score(mine, held, at))
    return Result(
        pd.concat(moments, ignore_index=True), pd.concat(scored, ignore_index=True), learned
    )


def final_settings(rows, sessions, groups):
    """The settings of each model for training on all Hanoi homes."""
    hanoi = _hanoi(rows)
    folds = _folds(hanoi, groups)
    return {kind: select_setting(kind, hanoi, sessions, folds) for kind in NAMES}


def choose(errors):
    """The simplest model whose test A main number is within MARGIN of the lowest."""
    lowest = min(errors.values())
    return next(name for name in NAMES if errors[name] <= lowest + MARGIN + 1e-12)


def write_choice(path, chosen, settings):
    """Settings only, no data."""
    text = json.dumps({"choice": chosen, "settings": settings}, indent=2, sort_keys=True)
    Path(path).write_text(text + "\n", encoding="utf-8", newline="\n")


def read_choice(path):
    if not Path(path).is_file():
        raise FileNotFoundError(
            f"{Path(path).name} does not exist: test B is refused until the model is chosen on test A"
        )
    return json.loads(Path(path).read_text(encoding="utf-8"))


def run_test_b(rows, sessions, groups, choice_path):
    """Learned from all Hanoi homes, tested on Hyderabad. Needs the choice file."""
    settings = read_choice(choice_path)["settings"]
    learned = learn(_hanoi(rows), sessions, groups, settings=settings)
    return apply_test_b(learned, rows, sessions)


def apply_test_b(learned, rows, sessions):
    """Test B with what was already learned from Hanoi, on these rows."""
    held = rows[rows["dataset"] == "hyderabad"].reset_index(drop=True)
    moments = predict_moments(learned, held, sessions)
    return Result(moments, score(learned, held, moments), {"all": learned})


def main_rows(scored):
    horizon, minutes = baselines.MAIN
    return scored[(scored["horizon"] == horizon) & (scored["minutes"] == minutes)]


def home_errors(scored, name):
    """Average absolute error of each home."""
    return (scored[name] - scored["actual"]).abs().groupby(scored["home"]).mean()


def pass_rule(rows, name):
    """At least 10 % lower than "this room before", and better in more than half of the homes."""
    mine, theirs = home_errors(rows, name), home_errors(rows, "room_before")
    result = {
        "error": float(mine.mean()),
        "room_before": float(theirs.mean()),
        "limit": float((1 - IMPROVEMENT) * theirs.mean()),
        "homes": len(mine),
        "homes_needed": len(mine) // 2 + 1,
        "homes_better": int((mine.round(9) < theirs.round(9)).sum()),
    }
    result["passed"] = (
        result["error"] <= result["limit"] + 1e-12
        and result["homes_better"] >= result["homes_needed"]
    )
    return result
