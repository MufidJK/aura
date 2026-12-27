"""MODEL_REPORT.md: summary numbers only, the same text on every run."""

import math

from . import choice, models, user
from .baseline_report import GUESS_TITLES, MORE_LIMITS
from .report import LIMITS

TITLES = {
    **GUESS_TITLES,
    "M1": "M1 adaptive curve",
    "M2": "M2 adaptive linear",
    "M3": "M3 boosted trees",
}
TESTS = {"A": "Test A: Hanoi, homes never seen", "B": "Test B: Hyderabad, learned from Hanoi"}
SHIPPED_WHEN_FAILED = "This room before, with the average curve for a new room"
WEIGHT_LIMIT = 300_000

MODEL_LIMITS = """\
- Test B has only 11 homes, so one home moves its average and its count a lot.
- Hanoi has readings only every 15 minutes. The real time to a target is therefore known
  only in steps of 15 minutes there, which makes "within 10 minutes" hard to reach.
- The range widths and every setting come from Hanoi. Nothing was fitted to a second country.
- M2 and M3 use the temperature itself, so a sensor that reads too warm or too cold changes
  what they say (section 8).
- The models do not know the set temperature, fan speed, outdoor weather, sun, doors or the
  size of the room. Neither does AURA today."""

DEFINITIONS = """\
- **M1, adaptive curve.** The average curve of the training homes. After every session of
  the room it moves towards that room (Bayesian updating). How far depends on how much rooms
  differ and how much sessions of one room differ, both measured on training homes.
- **M2, adaptive linear model.** Ridge regression on the inputs and "this room before", then
  the same room correction on what it still gets wrong.
- **M3, boosted trees.** A small gradient boosting model on the same inputs.

The room correction uses only sessions of the same room that ended before the current one
started. Every home counts the same in training."""


def _table(header, rows):
    lines = [header, ["---"] * len(header), *rows]
    return "\n".join("| " + " | ".join(str(cell) for cell in line) + " |" for line in lines)


def _n(value, digits=3):
    return "no case" if math.isnan(value) else f"{value:.{digits}f}"


def _p(value):
    return "no case" if math.isnan(value) else f"{value:.0%}"


def _setting(setting):
    return ", ".join(f"{key} {value}" for key, value in setting.items()) or "none"


def _verdict(passed):
    return "passed" if passed else "did not pass"


def _four_numbers(passes, chosen):
    a, b = passes["A"][chosen], passes["B"][chosen]
    return (
        f"The chosen model, {TITLES[chosen]}, **{_verdict(a['passed'] and b['passed'])}**: "
        f"test A {a['error']:.3f} °C (at most {a['limit']:.3f} °C) and better than this room "
        f"before in {a['homes_better']} of {a['homes']} homes (needs {a['homes_needed']}); "
        f"test B {b['error']:.3f} °C (at most {b['limit']:.3f} °C) and better in "
        f"{b['homes_better']} of {b['homes']} homes (needs {b['homes_needed']})."
    )


def _answer(info):
    chosen, passes = info["chosen"], info["passes"]
    passed = passes["A"][chosen]["passed"] and passes["B"][chosen]["passed"]
    ship = TITLES[chosen] if passed else SHIPPED_WHEN_FAILED
    return f"{_four_numbers(passes, chosen)}\n\n**What we ship:** {ship}."


def _how_chosen(info):
    errors = _table(
        ["Model", "Test A main number (°C)", "Settings tried", "Settings for all Hanoi homes"],
        [
            [TITLES[k], f"{info['errors'][k]:.3f}", len(models.SETTINGS[k]),
             _setting(info["settings"][k])]
            for k in choice.NAMES
        ],  # fmt: skip
    )
    folds = _table(
        ["Test group of A", *(TITLES[k] for k in ("M2", "M3"))],
        [
            [group, *(_setting(learned.settings[k]) for k in ("M2", "M3"))]
            for group, learned in info["folds"].items()
        ],
    )
    tried_m2 = ", ".join(str(s["alpha"]) for s in models.SETTINGS["M2"])
    return (
        f"{DEFINITIONS}\n\n{errors}\n\n"
        f"Tried for M2: ridge penalty alpha {tried_m2}. Tried for M3: loss squared or absolute "
        f"error, 4, 8 or 15 leaves, 100 or 200 trees, with learning rate "
        f"{models.M3_FIXED['learning_rate']} and at least "
        f"{models.M3_FIXED['min_samples_leaf']} examples in a leaf.\n\n"
        "In test A each test group's settings were chosen with the other four groups only, "
        f"split again by home, on the main number:\n\n{folds}\n\n"
        f"**Choice rule:** the lowest main number in test A; a simpler model at most "
        f"{choice.MARGIN} °C worse is taken instead (M1 is the simplest, then M2, then M3). "
        f"**Chosen: {TITLES[info['chosen']]}.** It was written to CHOICE.json before test B ran."
    )


def _main_numbers(info):
    parts = []
    for test, table in info["main"].items():
        rows = [
            [TITLES[name], f"{r['average']:.3f}", f"{r['middle']:.3f}", f"{r['worst']:.3f}",
             f"{r['lowest_in']} of {table['homes']}",
             "" if name == "room_before" else f"{r['beats_room']} of {table['homes']}"]
            for name, r in table["rows"].items()
        ]  # fmt: skip
        note = ""
        if test == "B":
            note = (
                " Only the chosen model counts; the other two models are shown as "
                "**information only** and did not change the choice."
            )
        duel = ["average_curve", "room_before", *choice.NAMES]
        versus = _table(
            ["Lower error than →", *(TITLES[b] for b in duel)],
            [
                [TITLES[a], *("" if a == b else table["versus"][a][b] for b in duel)]
                for a in duel
            ],
        )
        parts.append(
            f"### {TESTS[test]}\n\n{table['examples']:,} examples from {table['homes']} homes. "
            f"Error in °C.{note}\n\n"
            + _table(
                ["Guess or model", "Average", "Middle home", "Worst home",
                 "Homes where it is the lowest", "Homes better than this room before"],  # fmt: skip
                rows,
            )
            + f"\n\nHead to head, in how many of {table['homes']} homes the row beats the "
            f"column:\n\n{versus}"
        )
    return "\n\n".join(parts)


def _pass_table(info):
    rows = []
    for test, results in info["passes"].items():
        for name, r in results.items():
            role = "chosen" if name == info["chosen"] else "information only"
            rows.append(
                [test, TITLES[name], role, f"{r['error']:.3f}", f"{r['room_before']:.3f}",
                 f"{r['limit']:.3f}", f"{r['homes_better']} of {r['homes']}", r["homes_needed"],
                 "yes" if r["passed"] else "no"]
            )  # fmt: skip
    return (
        "On the main number the model needs an error at least 10 % lower than this room before, "
        "and a lower error than it in more than half of the homes, in test A **and** in test B."
        "\n\n"
        + _table(
            ["Test", "Model", "Role", "Error", "This room before", "Limit", "Homes better",
             "Needed", "Meets both"],  # fmt: skip
            rows,
        )
        + "\n\n"
        + _four_numbers(info["passes"], info["chosen"])
    )


def _distances(info):
    parts = [
        "Average error in °C. The distances are not measured on the same sessions (see the "
        "baseline report), and rows with different numbers of earlier sessions hold different "
        "moments."
    ]
    header = ["Distance", "Group", *(TITLES[n] for n in choice.PREDICTORS)]
    for test, tables in info["by_group"].items():
        for column, text in (("minutes", "minutes since the start"),
                             ("earlier", "earlier sessions of the room")):  # fmt: skip
            rows = [
                [f"+{r['horizon']} min", r["group"], *(f"{r[n]:.2f}" for n in choice.PREDICTORS)]
                for r in tables[column]
            ]
            parts.append(f"### Test {test} by {text}\n\n" + _table(header, rows))
    return "\n\n".join(parts)


def _ranges(info):
    names = [info["chosen"], "room_before"]
    parts = [
        "Each forecast comes with a range, the forecast plus and minus a width, that should "
        "hold the true temperature **8 times out of 10**. The width is learned from the errors "
        "on training homes that the model did not train on, for each distance ahead and number "
        "of earlier sessions (0, 1 to 2, 3 or more). A cell reads: share of the truth inside, "
        "then the width on each side in °C."
    ]
    for test, by_name in info["ranges"].items():
        rows = []
        for i, first in enumerate(by_name[names[0]]):
            cells = [
                f"{_p(by_name[n][i]['inside'])}, ±{by_name[n][i]['width']:.2f}" for n in names
            ]
            rows.append([f"+{first['horizon']} min", first["label"], *cells])
        parts.append(
            f"### Test {test}\n\n"
            + _table(["Distance", "Group", *(TITLES[n] for n in names)], rows)
        )
    return "\n\n".join(parts)


def _noticed(info):
    names = [info["chosen"], "room_before", "average_curve"]
    parts = [
        "### Error at +30 minutes\n\nA cell reads: how often the error is at most 0.5 °C / how "
        "often it is more than 1 °C."
    ]
    for test, rows in info["shares"].items():
        parts.append(
            f"#### Test {test}\n\n"
            + _table(
                ["Moments", *(TITLES[n] for n in names)],
                [
                    [r["label"], *(f"{_p(r[n][0])} / {_p(r[n][1])}" for n in names)]
                    for r in rows
                ],
            )
        )
    parts.append(
        "### Minutes to the target\n\n"
        "The predicted curve is read with straight lines between now and 15, 30 and 60 "
        "minutes, and compared with the first real reading at or below the target. "
        f"**Middle error** and **within {user.CLOSE_MIN} min** use the moments where the room "
        "got there and a time was told. **Told and right** is the share of all moments where "
        f"the room got there in which a time within {user.CLOSE_MIN} minutes was told. "
        "**Missed** says \"not within 60 minutes\" although the room got there; **false "
        "promise** tells a time although it did not. **Left out**: the session ended before "
        "we could know."
    )
    header = ["Moments", "Forecast", "Cases", "Room got there", "Middle error (min)",
              f"Within {user.CLOSE_MIN} min", "Told and right", "Missed", "False promise",
              "Left out"]  # fmt: skip
    for test, targets in info["targets"].items():
        for target, rows in targets.items():
            body = [
                [r["label"], TITLES[n], f"{m['cases']:,}", f"{m['reached']:,}",
                 _n(m["middle_error"], 1), _p(m["within_10"]), _p(m["right_within_10"]),
                 _p(m["said_never_but_reached"]), _p(m["said_reached_but_never"]),
                 f"{m['left_out']:,}"]
                for r in rows
                for n in names
                for m in [r[n]]
            ]  # fmt: skip
            parts.append(
                f"#### Test {test}, {target:.0f} °C below the temperature now\n\n"
                + _table(header, body)
            )
    return "\n\n".join(parts)


def _sensor(info):
    chosen = info["chosen"]
    rows, shifted_fails = [], []
    for name, results in info["sensor"].items():
        for test, r in results.items():
            rows.append(
                [name, test, f"{r['error']:.3f}", f"{r['room_before']:.3f}", f"{r['limit']:.3f}",
                 f"{r['homes_better']} of {r['homes']}", "yes" if r["passed"] else "no"]
            )  # fmt: skip
            if name.startswith("3 °C") and "noise" not in name and not r["passed"]:
                shifted_fails.append(f"{name} (test {test})")
    rows = [
        ["None (as measured)", test, f"{r['error']:.3f}", f"{r['room_before']:.3f}",
         f"{r['limit']:.3f}", f"{r['homes_better']} of {r['homes']}",
         "yes" if r["passed"] else "no"]
        for test, results in info["passes"].items()
        for r in [results[chosen]]
    ] + rows  # fmt: skip
    if shifted_fails:
        verdict = (
            f"**With a 3 °C shift the chosen model fails the pass rule:** "
            f"{', '.join(shifted_fails)}."
        )
        already = [t for t, results in info["passes"].items() if not results[chosen]["passed"]]
        if already:
            verdict += f" As measured, without any shift, it already fails test {', '.join(already)}."
    else:
        verdict = "**A 3 °C shift does not make the chosen model fail the pass rule.**"
    return (
        "The test data as AURA's sensor might read it, without training again. The whole "
        "temperature series changes, including the earlier sessions of the room and the "
        f"answers. Main number, for {TITLES[chosen]} and this room before.\n\n"
        + _table(
            ["Trouble", "Test", TITLES[chosen], "This room before", "Limit", "Homes better",
             "Meets the rule"],  # fmt: skip
            rows,
        )
        + f"\n\n{verdict}"
    )


def _weights(info):
    rows = [
        [TITLES.get(name, name), f"{size / 1000:.1f} KB", "yes" if size <= WEIGHT_LIMIT else "no"]
        for name, size in info["sizes"].items()
    ]
    return (
        "Trained on all Hanoi homes and saved as JSON in the `--out` folder, not in the "
        "repository. The dashboard limit is 300 KB.\n\n"
        + _table(["Weights", "Size", "Within 300 KB"], rows)
    )


def render(info):
    parts = [
        "# Cooling forecast: model report (stage 4)",
        "Written by `python -m cooling.train`. Do not edit by hand. Summary numbers only: the\n"
        "data files and the trained weights stay outside the repository. The locked Philippine\n"
        "file was not used.",
        "## 1. The answer",
        _answer(info),
        "## 2. Limits of the data",
        "\n".join([LIMITS.strip(), MORE_LIMITS.strip(), MODEL_LIMITS]),
        "## 3. The models and the choice",
        _how_chosen(info),
        "## 4. Main number: +30 minutes, 10 to 24 minutes after the start",
        _main_numbers(info),
        "## 5. Pass or fail",
        _pass_table(info),
        "## 6. How sure is the forecast",
        _ranges(info),
        "## 7. What a user notices",
        _noticed(info),
        "## 8. Sensor trouble",
        _sensor(info),
        "## 9. All distances",
        _distances(info),
        "## 10. Size of the trained weights",
        _weights(info),
    ]
    if info["charts"]:
        parts += [
            "## 11. Charts",
            "\n\n".join(f"![{title}](charts/{name})" for name, title in info["charts"]),
        ]
    return "\n\n".join(parts) + "\n"
