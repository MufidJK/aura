"""EXAM_REPORT.md: summary numbers only, the same text on every run."""

from .baseline_report import GUESS_TITLES
from .examples import HORIZONS_MIN
from .report import LOCKED_HISTORY

TITLES = {
    **GUESS_TITLES,
    "M1": "M1 adaptive curve (information only)",
    "M2": "M2 adaptive linear (information only)",
}
TESTS = {"A": "A: Hanoi homes never seen", "B": "B: Hyderabad", "exam": "Exam: Philippines"}
TARGETS = {1.0: "1 °C below now", 2.0: "2 °C below now", "both": "Both together"}

# Every change to the reader after the file was first opened, written by hand.
READER_CORRECTIONS = [
    "One workbook writes a missing time as the text `NaN-NaN-NaN NaN:NaN`, and the reader "
    "stopped on it. It now takes exactly this text as a row without a time, which is dropped "
    "and counted. This was found before any forecast was computed on this data. The reader "
    "was then run alone, to see that it reads the whole file, and the exam was run.",
]


def _table(header, rows):
    lines = [header, ["---"] * len(header), *rows]
    return "\n".join("| " + " | ".join(str(cell) for cell in line) + " |" for line in lines)


def _n(value):
    return "no case" if value is None else f"{value:.3f}"


def _p(value, digits=1):
    return "no case" if value is None else f"{value:.{digits}%}"


def _never_by_rule(forecast):
    return all(r["limits_out_of_10"] is None for r in forecast["minutes_left"]["targets"])


def answer(info):
    """The two decisions, in words. The first sentence is about shipping."""
    from .exam import MAIN_HORIZON, MAIN_MINUTES, ships, switched_off

    result = info["sides"]["exam"]
    main = result["errors"][MAIN_MINUTES][MAIN_HORIZON]
    where = "on the main number of the exam (+30 minutes, 10 to 24 minutes after the AC turned on)"
    mine, still = _n(main["room_before"]), _n(main["no_change"])
    if ships(main):
        first = (
            f"**The cooling forecast ships**: {where}, this room before was off by {mine} °C "
            f"on average and no change by {still} °C."
        )
    else:
        first = (
            f"**We do not ship the cooling forecast**: {where}, this room before was off by "
            f"{mine} °C on average, which is not better than no change at {still} °C."
        )

    both = result["minutes"]["both"]
    if _never_by_rule(info["forecast"]):
        second = (
            '**"Minutes left" is never shown.** On Hanoi no width of the limits was right for '
            "75 % of the shown times, for either target, so the frozen forecast.json shows no "
            "time and the exam has none to judge. The dashboard shows only the temperature."
        )
    elif switched_off(both):
        second = (
            f'**"Minutes left" is switched off in the dashboard**: {_p(both["right_share"])} of '
            "the shown times were right, fewer than 60 %. Only the temperature is shown."
        )
    elif both["right_share"] is None:
        second = '**"Minutes left" could not be judged**: the exam showed no time.'
    else:
        second = (
            f'**"Minutes left" stays on**: {_p(both["right_share"])} of the shown times were '
            "right, at least 60 %."
        )
    return f"{first}\n\n{second}"


def _errors(info, moments):
    errors = info["sides"]["exam"]["errors"][moments]
    header = ["Guess or model", *(f"+{h} min" for h in HORIZONS_MIN)]
    return _table(
        header,
        [
            [TITLES[name], *(_n(errors[h][name]) for h in HORIZONS_MIN)]
            for name in errors[HORIZONS_MIN[0]]
        ],
    )


def _side_by_side(info):
    sides = info["sides"]
    row = lambda label, value: [label, *(value(sides[k]) for k in TESTS)]  # noqa: E731
    rows = [
        row("Homes (exam: rooms)", lambda s: s["homes"]),
        row("Moments", lambda s: f"{s['moments']:,}"),
    ]
    for h in HORIZONS_MIN:
        for name in ("room_before", "no_change"):
            rows.append(
                row(f"+{h} min error, {TITLES[name].lower()} (°C)",
                    lambda s, h=h, name=name: _n(s["errors"]["10-24"][h][name]))
            )  # fmt: skip
    rows += [
        row("+30 min range holds (aim 80 %)", lambda s: _p(s["ranges"]["all"][30], 0)),
        row("Minutes left shown, share of moments", lambda s: _p(s["minutes"]["both"]["shown_share"])),
        row("Shown times that are right", lambda s: _p(s["minutes"]["both"]["right_share"])),
    ]
    return _table(["", *TESTS.values()], rows)


def _ranges(info):
    rows = [
        [f"+{h} min", label, *(_p(info["sides"][k]["ranges"][moments][h], 0) for k in TESTS)]
        for h in HORIZONS_MIN
        for label, moments in (("all", "all"), ("10-24 min", "10-24"))
    ]
    return _table(["Distance", "Moments", *TESTS.values()], rows)


def _tried(forecast):
    tried = forecast["minutes_rule"]["tried_on_test_a"]
    rows = [
        [
            f"{drop} °C below now",
            f"{width} of 10",
            _p(r["shown_share"]),
            _p(r["shown_share_from_10"]),
            _p(r["right_share"]),
            f"{r['shown']:,}",
            f"{r['left_out']:,}",
            r["homes"],
        ]
        for drop, at in tried.items()
        for width, r in at.items()
    ]
    header = [
        "Target", "Limits", "Shown, all moments", "Shown, from minute 10", "Right",
        "Shown times", "Left out", "Homes with a judged time",
    ]  # fmt: skip
    return _table(header, rows)


def _chosen(forecast):
    return "; ".join(
        f"{r['drop_up_to_c']:g} °C: "
        + ("never shown" if r["limits_out_of_10"] is None else f"{r['limits_out_of_10']} of 10")
        for r in forecast["minutes_left"]["targets"]
    )


def _minutes(info):
    rows = []
    for target, title in TARGETS.items():
        for key, test in TESTS.items():
            r = info["sides"][key]["minutes"][target]
            rows.append(
                [title, test, _p(r["shown_share"]), _p(r["shown_share_from_10"]),
                 _p(r["right_share"]), f"{r['shown']:,}", f"{r['left_out']:,}"]
            )  # fmt: skip
    header = [
        "Target", "Test", "Shown, all moments", "Shown, from minute 10", "Right", "Shown times",
        "Left out",
    ]  # fmt: skip
    return _table(header, rows)


def _follows(info):
    from .exam import MAIN_HORIZON, MAIN_MINUTES, ships, switched_off

    main = info["sides"]["exam"]["errors"][MAIN_MINUTES][MAIN_HORIZON]
    both = info["sides"]["exam"]["minutes"]["both"]
    if both["right_share"] is None:
        minutes = "**Not triggered, and nothing to switch off**: no time was shown in the exam."
        if _never_by_rule(info["forecast"]):
            minutes += " The rule fixed on Hanoi already keeps every time hidden."
    elif switched_off(both):
        minutes = f"**Happened**: {_p(both['right_share'])} were right. Minutes left is off."
    else:
        minutes = f"**Did not happen**: {_p(both['right_share'])} were right."
    return "\n".join(
        [
            "1. *The result is published as it is and changes nothing in forecast.json.* "
            "**Applies.** This report is what the script wrote, and the exam only read "
            "forecast.json.",
            "2. *If this room before is not better than no change on the main number, the "
            "feature does not ship.* "
            + ("**Did not happen**: it is better." if ships(main) else "**Happened.**"),
            "3. *If fewer than 60 % of the shown times are right, minutes left is switched "
            f"off.* {minutes}",
        ]
    )


def _data(info):
    data = info["data"]
    left_out = data["excluded"]
    rows = [
        ["Workbooks read", data["workbooks"]],
        ["Measuring points, rooms", f"{data['points']}, {data['rooms']}"],
        ["Rows after joining and cleaning", f"{data['rows']:,}"],
        ["Rows that were in two files or twice", f"{data['exact_duplicates']:,}"],
        ["Times with two rows that differ (mean used)", f"{data['conflicting_times']:,}"],
        ["Rows without a time (dropped)", f"{data.get('rows_without_time', 0):,}"],
        ["Cells that are not numbers (made missing)", f"{data.get('cells_not_numbers', 0):,}"],
        ["Temperature outside 10 to 45 °C (made missing)", f"{data['temp_out_of_range']:,}"],
        ["Humidity outside 1 to 100 % (made missing)", f"{data['humidity_out_of_range']:,}"],
        ["Temperature values left missing", f"{data['temp_missing']:,}"],
        ["Rows with unknown AC status", f"{data['ac_unknown']:,}"],
        ["AC sessions", f"{data['sessions']:,}"],
        ["Sessions that never go below their start temperature", f"{data['does_not_cool']:,}"],
        ["Moments scored", f"{info['sides']['exam']['moments']:,}"],
        *(
            [f"Starts left out: {reason.replace('_', ' ')}", f"{n:,}"]
            for reason, n in sorted(left_out.items())
        ),
    ]
    return _table(["", "Count"], rows)


def _corrections():
    if not READER_CORRECTIONS:
        return "**Corrections of the reader after the file was opened:** none."
    lines = "\n".join(f"{n}. {text}" for n, text in enumerate(READER_CORRECTIONS, 1))
    return f"**Corrections of the reader after the file was opened:**\n\n{lines}"


def render(info):
    files = _table(
        ["File", "SHA-256"], [[name, f"`{digest}`"] for name, digest in info["files"].items()]
    )
    match = "matches" if info["expected_data"] else "differs from"
    return f"""# Cooling forecast: the final exam

Written by `python -m cooling.exam`. Do not edit by hand. Summary numbers only: the data
files stay outside the repository. The plan was written first:
[EXAM_PLAN.md](EXAM_PLAN.md).

## 1. The answer

{answer(info)}

## 2. What this exam is, and is not

{LOCKED_HISTORY}

- The exam has 4 rooms and 8 measuring points. That is too few to say anything about most
  rooms or homes.
- Several air conditioners can work in one room, so a room may already be cooling when one
  measuring point turns on. This is not corrected for.
- The AC status is "power above 20" at that measuring point, a reading every 5 minutes. The
  other two datasets have labels made with help from room temperature; this one does not.
- Every number of the exam is averaged per measuring point first, then per room, then over
  the 4 rooms. Errors are average absolute errors in °C.
- "This room before" uses earlier sessions of the same measuring point.

## 3. Main number and the other distances: 10 to 24 minutes after the start

The main number is the +30 minutes column.

{_errors(info, "10-24")}

All moments, 0 to 60 minutes after the start:

{_errors(info, "all")}

M1 and M2 were trained on Hanoi with the settings of CHOICE.json. They are information only
and change nothing.

## 4. Tests A, B and the exam side by side

The same code and the same `forecast()` for all three. Errors at 10 to 24 minutes after the
start. Tests A and B average per home first, then over homes.

{_side_by_side(info)}

## 5. How often the range holds

The range is meant to hold the true temperature 8 times out of 10. Its widths were learned
on Hanoi and are not changed.

{_ranges(info)}

## 6. Minutes left

The time to a target is a span, from the cool limit of the predicted curve to the warm
limit. It is shown only if the warm limit reaches the target within 60 minutes, never in the
first 10 minutes. A shown time is right when the middle estimate is at most 10 minutes from
the real moment. The narrowest limits (5, 8 or 9 times out of 10) that are right for at
least 75 % of the shown times are taken, for each target alone.

### Fixed on Hanoi (test A), before the exam

{_tried(info["forecast"])}

**Chosen:** {_chosen(info["forecast"])}.

Hanoi has readings only every 15 minutes, so the real moment is known only in steps of 15
minutes there and is recorded up to 15 minutes late.

### With the frozen rule

"Left out" counts shown times whose session ended too early to know the truth. The column of
test A is the data the rule was chosen on.

{_minutes(info)}

## 7. What follows, decided before the exam

{_follows(info)}

## 8. The data and the reader

{_data(info)}

{_corrections()}

## 9. Files

{files}

The data file {match} the expected SHA-256.
"""
