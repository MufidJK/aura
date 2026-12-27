"""BASELINE_REPORT.md: summary numbers only, the same text on every run."""

from . import baselines
from .examples import HORIZONS_MIN
from .report import LIMITS, TITLES

GUESS_TITLES = {
    "no_change": "No change",
    "same_speed": "Same speed",
    "average_curve": "Average curve",
    "room_before": "This room before",
}
TEST_TITLES = {
    "A": "Test A: Hanoi, each home guessed from the other groups",
    "B": "Test B: a new country, Hyderabad, learned from Hanoi only",
}
LEFT_OUT = [
    ("Sessions with no temperature before the AC turned on", "no_temp_before"),
    ("Moments where the temperature was not measured", "now_not_measured"),
    ("Moments where a needed reading is more than 15 minutes old", "reading_too_old"),
]

MORE_LIMITS = """\
- The main number is measured from 10 to 24 minutes after the AC turned on, not at the
  start, because the start was chosen by people or programs that knew what the temperature
  did next. The dashboard will show nothing in the first 10 minutes.
- Only sessions with at least 30 minutes of AC on are examples. At "now" AURA cannot know
  which session will be shorter, so real use includes moments that were never scored.
- Hyderabad has no licence stated. It is used only for testing: nothing that ships is
  learned from it and none of its data is republished.
- The locked Philippine file was not used for anything here.
"""

PASS_RULE = """\
Fixed before any model was built. **On the main number (+30 minutes, 10 to 24 minutes after
the start) the model must have an average error at least 10 % lower than the best simple
guess, and be better than it in more than half of the homes, in test A and in test B.**"""

MEASURE = """\
An example is one measured reading while the AC is on, 0 to 60 minutes after it turned on.
The answer is the temperature change to 15, 30 and 60 minutes later. It exists only when
that later reading was measured and the AC stayed on in between.

| Guess | What it says |
| --- | --- |
| No change | The temperature stays as it is now. |
| Same speed | The change of the last 15 minutes goes on. |
| Average curve | The average change in other homes at the same minute since the start and the same distance ahead. Each home gives its mean first. |
| This room before | The average change of the last 3 sessions of the same room at the same minute. Where no earlier session reaches that far, the average curve. |

- Error: the average absolute error in °C, computed per home, then over the homes. A cell
  reads "average / middle home / worst home".
- All four guesses are scored on exactly the same examples.
- Hanoi has readings only every 15 minutes, so its curve is learned at minutes 0, 15, 30, 45
  and 60. Between them it is read on a straight line. In Hyderabad this applies to the
  average curve (test B) and to the earlier sessions of the same room.
- In test B, "this room before" uses earlier sessions of the Hyderabad room itself, as AURA
  could."""

# Written by hand after looking at the examples; the script only repeats it.
BY_HAND = """\
A note written by hand by the AI agent that wrote stages 2 and 3. The script repeats it and
does not recompute it, so it describes the source files listed in DATA_REPORT.md and the
rules above.

### The 10 largest errors of the best simple guess

These are "this room before" on the main number.

**Hanoi (test A).** 10 different sessions in 7 homes. In 7 of them the room is warmer 30
minutes later than at "now", although the label still says on: the temperature falls, then
climbs back, and every guess expected more cooling. The other 3 are falls much larger than
usual, 2 to 4 °C in 30 minutes, one of them from an unusually hot room.

**Hyderabad (test B).** Only 6 sessions in 2 homes, because one session gives several
examples at 10 to 24 minutes; one home has 8 of the 10. Three examples come from one session
whose cooling pauses and then falls several degrees more. Three come from two sessions that
cool far less than the earlier sessions of that room. Four are rooms that warm again while
still labelled on.

The data does not say why. Settings, a fan, a door, sun or a wrong "on" label are all
possible, and AURA cannot see most of them either. Among the worst 5 % of examples, 39 %
(Hanoi) and 45 % (Hyderabad) are warmer after 30 minutes, against 5 % of all examples.

On these 10, "this room before" is further off than the average curve (2.8 against 1.9 °C in
Hanoi, 2.9 against 1.8 °C in Hyderabad): three earlier sessions can be unusual themselves.
The 10 were picked by the error of "this room before", so this overstates the difference.

### The two starts do not line up in test B

The Hanoi curve expects less cooling than Hyderabad shows: over 30 minutes it is short by
0.55 °C at 0 to 9 minutes after the start and by 0.20 °C at 10 to 24 minutes (guess minus
truth, per home, then averaged). "This room before" has almost no such lean, because it
learns from the same room. A likely reason is that minute 0 in Hanoi is the first "on"
reading, later in the cooling than the exact on time in Hyderabad. The data cannot prove it.
"""


def render(data, sessions, counts, results, groups):
    parts = [
        "# Cooling forecast: baseline report (stages 2 and 3)",
        "Written by `python -m cooling.baselines`. Do not edit by hand. Summary numbers only:\n"
        "the data files stay outside the repository. No model was trained here.",
        "## 1. Read this first: limits",
        LIMITS.strip() + "\n" + MORE_LIMITS.strip(),
        "## 2. The main number: +30 minutes, 10 to 24 minutes after the start",
        _main_number(results),
        "## 3. The pass rule for stage 4",
        PASS_RULE,
        "## 4. How we measure",
        MEASURE,
        _groups(groups),
        "## 5. Examples",
        _examples(data, sessions, counts),
        "## 6. Missing answers",
        _missing(data),
        '## 7. How often "this room before" is the average curve',
        _fallback(results),
        "## 8. Results by distance, minutes since the start and earlier sessions",
        "Rows with 0, 1 to 2 and 3 or more earlier sessions hold different moments and often\n"
        "different homes, so compare the guesses inside one row first. With 0 earlier sessions\n"
        '"this room before" is the average curve by definition.',
    ]
    for test, predictions in results.items():
        parts.append(f"### {TEST_TITLES[test]}")
        for horizon in HORIZONS_MIN:
            parts.append(f"#### Test {test}, +{horizon} minutes")
            parts.append(_results(predictions[predictions["horizon"] == horizon]))
    if BY_HAND:
        parts += ["## 9. Looked at by hand", BY_HAND.strip()]
    return "\n\n".join(parts) + "\n"


def _table(header, rows):
    lines = [header, ["---"] * len(header), *rows]
    return "\n".join("| " + " | ".join(str(cell) for cell in line) + " |" for line in lines)


def _main_number(results):
    horizon, minutes = baselines.MAIN
    parts = []
    for test, predictions in results.items():
        rows = predictions[
            (predictions["horizon"] == horizon) & (predictions["minutes"] == minutes)
        ]
        if not len(rows):
            parts.append(f"### {TEST_TITLES[test]}\n\nNo example.")
            continue
        s = baselines.summarise(rows, ["horizon"]).iloc[0]
        won = baselines.homes_won(rows)
        homes = int(s["homes"])
        best = min(baselines.GUESSES, key=lambda name: s[f"{name}_average"])
        error = s[f"{best}_average"]
        beaten = baselines.homes_beaten(rows, best)
        table = _table(
            ["Guess", "Average", "Middle home", "Worst home", "Homes where it is the lowest",
             "Homes where the best guess is lower than it"],  # fmt: skip
            [
                [
                    GUESS_TITLES[name],
                    *(f"{s[f'{name}_{stat}']:.3f}" for stat in ("average", "middle", "worst")),
                    f"{won[name]} of {homes}",
                    "" if name == best else f"{beaten[name]} of {homes}",
                ]
                for name in baselines.GUESSES
            ],
        )
        parts.append(
            f"### {TEST_TITLES[test]}\n\n"
            f"{int(s['examples']):,} examples from {homes} homes. Error in °C.\n\n{table}\n\n"
            f"Best simple guess: **{GUESS_TITLES[best]}**, {error:.3f} °C; it has the lowest "
            f"error in {won[best]} of {homes} homes. To pass, a model needs at most "
            f"{0.9 * error:.3f} °C and a lower error than this guess in at least "
            f"{homes // 2 + 1} homes."
        )
    return "\n\n".join(parts)


def _groups(groups):
    rows = []
    for group in sorted(set(groups.values())):
        homes = sorted(home for home, g in groups.items() if g == group)
        rows.append([group, len(homes), ", ".join(homes)])
    return (
        f"**The groups of test A** (seed {baselines.SEED}; homes are ordered by the SHA-256 of "
        f'"seed:home" and dealt into {baselines.N_GROUPS} groups). Both rooms of a home are in '
        "its group. Stage 4 must use these groups.\n\n"
        + _table(["Group", "Homes", "Which"], rows)
    )


def _examples(data, sessions, counts):
    names = [name for name in TITLES if name in set(data["dataset"])]
    of = {name: data[data["dataset"] == name] for name in names}
    minutes = {name: baselines.minute_group(of[name]["minutes_since_on"]) for name in names}
    left = {(row.dataset, row.reason): row.count for row in counts.itertuples()}
    rows = [
        ["Sessions (stage 1)",
         *(f"{(sessions['dataset'] == n).sum():,}" for n in names)],
        ["Sessions with at least one example",
         *(f"{of[n]['session_id'].nunique():,}" for n in names)],
        ["Homes with an example", *(of[n]["home"].nunique() for n in names)],
        ["Examples", *(f"{len(of[n]):,}" for n in names)],
        *(
            [f"Examples {group} minutes after the start",
             *(f"{(minutes[n] == group).sum():,}" for n in names)]
            for group in baselines.MINUTE_GROUPS
        ),
        *([text, *(f"{left.get((n, key), 0):,}" for n in names)] for text, key in LEFT_OUT),
    ]  # fmt: skip
    return _table(["", *(TITLES[n] for n in names)], rows)


def _missing(data):
    overall = baselines.missing_answers(data)
    detail = baselines.missing_answers(
        data.assign(minutes=baselines.minute_group(data["minutes_since_on"])), by=["minutes"]
    )
    names = [name for name in TITLES if name in set(data["dataset"])]

    def cell(table, key):
        if key not in table.index:
            return "no example"
        row = table.loc[key]
        return f"{row['missing']:,} of {row['examples']:,} ({row['missing'] / row['examples']:.1%})"

    rows = []
    for h in HORIZONS_MIN:
        rows.append([f"+{h} min", "all", *(cell(overall, (n, h)) for n in names)])
        rows += [
            [f"+{h} min", group, *(cell(detail, (n, group, h)) for n in names)]
            for group in baselines.MINUTE_GROUPS
        ]
    return (
        _table(["Distance", "Minutes since the start", *(TITLES[n] for n in names)], rows)
        + "\n\nAn answer is missing when the session ended first (the AC turned off, data "
        "stopped, or 2 hours\nwere over) or the later reading was not measured. Answers far "
        "ahead exist only for long\nsessions, so the distances are not measured on the same "
        "sessions."
    )


def _fallback(results):
    rows = []
    for test, predictions in results.items():
        for h in HORIZONS_MIN:
            at = predictions[predictions["horizon"] == h]
            if not len(at):
                continue
            share = at["fallback"].value_counts() / len(at)
            none = share.get("no earlier session", 0.0)
            short = share.get("earlier ones too short", 0.0)
            rows.append(
                [test, f"+{h} min", f"{len(at):,}", f"{none:.1%}", f"{short:.1%}",
                 f"{none + short:.1%}"]
            )  # fmt: skip
    return _table(
        ["Test", "Distance", "Scored examples", "No earlier session",
         "Earlier sessions too short", "Together"],  # fmt: skip
        rows,
    )


def _results(predictions):
    if not len(predictions):
        return "No example."
    parts = []
    everyone = baselines.summarise(predictions.assign(earlier="all"), ["earlier", "minutes"])
    split = baselines.summarise(predictions, ["earlier", "minutes"])
    for earlier, table in (("all", everyone), *((g, split) for g in baselines.EARLIER_GROUPS)):
        for minutes in baselines.MINUTE_GROUPS:
            if (earlier, minutes) not in table.index:
                continue
            row = table.loc[(earlier, minutes)]
            cells = [
                " / ".join(f"{row[f'{name}_{stat}']:.2f}" for stat in ("average", "middle", "worst"))
                for name in baselines.GUESSES
            ]
            parts.append(
                [earlier, minutes, int(row["homes"]), f"{int(row['examples']):,}", *cells]
            )
    return _table(
        ["Earlier sessions", "Minutes since the start", "Homes", "Examples",
         *GUESS_TITLES.values()],  # fmt: skip
        parts,
    )
