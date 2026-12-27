"""DATA_REPORT.md: summary numbers only, the same text on every run."""

import pandas as pd

from . import readers
from .clean import HUMIDITY_RANGE_PCT, MAX_FILL_MIN, TEMP_RANGE_C

TITLES = {"hanoi": "Hanoi", "hyderabad": "Hyderabad"}
REFERENCE_SESSIONS = 344  # another analysis of the 11 Hyderabad bedrooms

RULES = [
    ("Exact duplicate rows removed", "exact_duplicates"),
    ("Times with two rows that differ (mean used)", "conflicting_times"),
    (f"Temperature outside {TEMP_RANGE_C[0]:.0f} to {TEMP_RANGE_C[1]:.0f} °C (made missing)",
     "temp_out_of_range"),
    (f"Humidity outside {HUMIDITY_RANGE_PCT[0]:.0f} to {HUMIDITY_RANGE_PCT[1]:.0f} % "
     "(made missing)", "humidity_out_of_range"),
    ("Empty rows added for time steps with no reading", "rows_added"),
    (f"Temperature values filled (gap of at most {MAX_FILL_MIN} min)", "temp_filled"),
    (f"Humidity values filled (gap of at most {MAX_FILL_MIN} min)", "humidity_filled"),
    ("Temperature values left missing", "temp_missing"),
    ("Humidity values left missing", "humidity_missing"),
    ("AC status made unknown: computed from climate, but no climate",
     "ac_unknown_no_climate"),
    ("Rows with unknown AC status", "ac_unknown"),
]  # fmt: skip

REASONS = [
    ("Time before the start is not known (data start, gap)", "off_before_unknown"),
    ("AC was off for less than 30 minutes before", "off_before_too_short"),
    ("No temperature or humidity at the start", "no_data_at_start"),
    ("Less than 30 minutes of AC on with usable readings", "too_short"),
]

AC_STATUS = """\
The status in both datasets is a **derived label, not a remote-control log**. In both,
room temperature helped to make it, so it is not independent of what we want to predict.

**Hanoi.** The dataset authors (Wang et al.) computed `AC_State` from the indoor climate.
Their [article on the data](https://doi.org/10.3390/app15094741) cites a
[2022 method](https://proceedings.open.tudelft.nl/clima2022/article/view/419): the AC counts as on while
temperature and absolute humidity are both far below the room's recent daily maxima, the
on and off moments are placed at local extremes of the two, and a check removes short
on/off changes. The 2022 paper reports F1 scores of 0.82 to 0.90 on four rooms, against
labels that people read from the same climate curves. The paper does not say which
settings made the published column.

**Hyderabad.** The RESIDE-AC authors (Tejaswini et al.) tagged `AC Status`
[by hand](https://doi.org/10.1186/s42162-022-00225-4) from the measured electric current.
They checked an "on" against a temperature drop 5 minutes later, and marked "off" when
the current fell and the temperature rose for 15 minutes.

What this means for our results:

- An "AC on" that does not cool is rare or removed by construction, above all in Hanoi.
  The share of sessions that do not cool is **not** how often a real AC fails to cool.
- In Hanoi the start was placed with the later temperature curve in view. AURA knows only
  the moment it sends the IR command, so results on Hanoi will look better than real use.
- A model can partly learn the labelling rule instead of the room.
"""

# Repeated by every report.
LIMITS = """\
- The numbers can look better than real use. Both AC labels were made with help from room
  temperature, so the moment the AC turned on was chosen by people or programs that knew
  what the temperature did next.
- A model built on this data cannot tell whether an AC is broken: an "AC on" that does not
  cool is rare or removed by construction.
- In Hanoi the start is the first "on" reading, so the true start can be up to 15 minutes
  earlier. In Hyderabad it is the exact minute in the 1-minute AC record.
"""

# What was already known about the locked file before this code was written.
LOCKED_HISTORY = """\
Its rooms are classrooms and offices, not bedrooms. Before this work, the column names and
value ranges of 3 rooms were read to check the zip, and an early trial, separate from this
code, trained and tested other models on this dataset (random forest at +30 minutes:
1.08 °C, average curve: 1.31 °C). It is still a useful final exam, because no choice in this
code is made with it, but it is not a completely unseen one."""

CURVE_CHECK = """\
A note written by hand by the AI agent that wrote stage 1. The script repeats it and does
not recompute it, so it describes the files in section 7 and the rules above. For each
dataset it looked at plots of 12 sessions, from 1 hour before the start to 2.5 hours
after: 8 picked at random from different rooms, and 4 with the smallest 30-minute drop.

**Hanoi.** The 8 random sessions look like a cooling room: a clear fall of temperature
and humidity at the start. In 2 of them the temperature climbs again during the last
readings still labelled "on". The 4 weakest do not look convincing: one stays flat for two
hours, one had already cooled before the labelled start, one gets warmer for 45 minutes
first, and one dips briefly and comes back.

**Hyderabad.** The 8 random sessions look like a cooling room. In several the fall starts
5 to 10 minutes before the first "on" reading. The 4 weakest are real cooling that is
interrupted: the room warms again within the first 30 minutes, in places by several
degrees during an off gap that the 15-minute rule keeps inside the session.
"""


def render(datasets, hashes):
    parts = [
        "# Cooling forecast: data report (stage 1)",
        "Written by `python -m cooling.prepare`. Do not edit by hand. Summary numbers only:\n"
        "the data files stay outside the repository.",
        "## 1. Datasets",
        _overview(datasets),
        "## 2. What was removed or changed",
        _changes(datasets),
        "## 3. Sessions",
        _sessions(datasets),
        "## 4. Start temperature and drop",
        _drops(datasets),
        "## 5. Sessions that do not cool",
        _not_cooling(datasets),
        "## 6. How the AC status was made",
        AC_STATUS.strip(),
        "**Limits that every report repeats.**",
        LIMITS.strip(),
        "## 7. Source files",
        _sources(hashes),
    ]
    if CURVE_CHECK:
        parts += ["## 8. Temperature curves, looked at by hand", CURVE_CHECK.strip()]
    return "\n\n".join(parts) + "\n"


def _table(header, rows):
    lines = [header, ["---"] * len(header), *rows]
    return "\n".join("| " + " | ".join(str(cell) for cell in line) + " |" for line in lines)


def _overview(datasets):
    rows = []
    for name, d in datasets.items():
        table = d["table"]
        rows.append(
            [
                TITLES[name],
                len({home for home, _, _ in d["rooms"]}),
                len(d["rooms"]),
                f"{table['time'].min():%Y-%m-%d}",
                f"{table['time'].max():%Y-%m-%d}",
                f"{len(table):,}",
                f"{table['step_min'].iloc[0]} min",
                *(f"{table[c].isna().mean():.2%}" for c in ("temp_c", "humidity_pct", "ac_on")),
            ]
        )
    header = ["Dataset", "Homes", "Rooms", "First day", "Last day", "Rows", "Step",
              "No temperature", "No humidity", "AC unknown"]  # fmt: skip
    return _table(header, rows)


def _changes(datasets):
    rows = [
        [text, *(f"{d['counts'][key]:,}" for d in datasets.values())] for text, key in RULES
    ]
    notes = [
        "- A gap is the number of missing readings times the step. One missing 15-minute "
        "reading is already longer than the limit, so nothing is filled in 15-minute data.",
        "- `ac_on` is never filled. In Hyderabad it is read from the 1-minute log at the "
        "same minute as the temperature reading.",
    ]
    if "hanoi" in datasets:
        notes.append(
            f"- Hanoi's `Year` to `Minute` columns disagree with `Data_Acquisition_Time` in "
            f"{datasets['hanoi']['notes']['date_columns_disagree']:,} rows. Only the full "
            "timestamp is used."
        )
    header = ["Rule", *(TITLES[name] for name in datasets)]
    return _table(header, rows) + "\n\n" + "\n".join(notes)


def _sessions(datasets):
    rules = """\
A session starts at the first "on" reading after at least 30 minutes of known "off". It
needs at least 30 minutes of AC on, keeps at most 2 hours, and ends at unknown AC status
or missing temperature or humidity. "Minutes on" runs from the first to the last reading
with the AC on, and a drop is read only inside that span: by the first "off" reading the
room has often started to warm again. So a session needs 7 readings at a 5-minute step,
or 3 at a 15-minute step."""

    gap_rows = []
    for name, d in datasets.items():
        gaps = d["off_gaps"]
        step = d["table"]["step_min"].iloc[0]
        gap_rows.append(
            [
                TITLES[name],
                f"{d['bridge_min']} min" if d["bridge_min"] else "none",
                f"{min(gaps)} min" if gaps else "no gap",
                sum(g == step for g in gaps),
            ]
        )
    gap_table = _table(
        ["Dataset", "Off gap kept inside a session", "Shortest off gap", "Gaps of one reading"],
        gap_rows,
    )
    gap_text = """\
**15-minute data.** One "off" reading counts as 15 minutes, but the AC may have been off
for anything up to almost 30, and shorter cycling cannot be seen at all. For Hanoi the
rule is therefore: **any "off" reading ends the session**. The published Hanoi labels have
no short off gaps, so this choice changes no session there."""

    totals = _table(
        ["Dataset", "Sessions", "Homes with a session", "Rooms with a session",
         "Rooms never on"],  # fmt: skip
        [
            [
                TITLES[name],
                len(d["sessions"]),
                d["sessions"]["home"].nunique(),
                d["sessions"]["room"].nunique(),
                int((d["table"].groupby("room")["ac_on"].sum() == 0).sum()),
            ]
            for name, d in datasets.items()
        ],
    )
    left_out = _table(
        ["Starts left out", *(TITLES[name] for name in datasets)],
        [[text, *(d["excluded"][key] for d in datasets.values())] for text, key in REASONS],
    )
    parts = [rules, totals, left_out, gap_table, gap_text]
    if "hyderabad" in datasets:
        parts.append(_cross_check(datasets["hyderabad"]["sessions"]))
    parts += ["### Sessions per room", _per_room(datasets)]
    return "\n\n".join(parts)


def _cross_check(sessions):
    found = len(sessions)
    difference = (found - REFERENCE_SESSIONS) / REFERENCE_SESSIONS
    return (
        f"**Cross-check.** Another analysis with almost the same rules found "
        f"{REFERENCE_SESSIONS} sessions in the 11 Hyderabad bedrooms. This run finds {found} "
        f"({difference:+.1%}). Part of the difference comes from asking for 30 minutes between "
        "the first and the last \"on\" reading (7 readings, not 6)."
    )


def _per_room(datasets):
    """How sessions spread over rooms. No per-room table: only the spread."""
    rows = []
    for name, d in datasets.items():
        count = d["sessions"]["room"].value_counts()
        per_room = [int(count.get(room, 0)) for _, room, _ in d["rooms"]]
        rows.append(
            [TITLES[name], min(per_room), f"{pd.Series(per_room).median():g}", max(per_room)]
        )
    return _table(["Dataset", "Fewest", "Middle room", "Most"], rows)


def _median(series, digits=2):
    values = series.dropna()
    return f"{values.median():.{digits}f} (n={len(values)})" if len(values) else "no session"


def _last_step_change(d):
    """Median temperature change from the reading before the start to the start."""
    step = pd.to_timedelta(d["table"]["step_min"].iloc[0], unit="min")
    before = d["sessions"].assign(time=d["sessions"]["start"] - step)
    joined = before.merge(d["table"][["room", "time", "temp_c"]], on=["room", "time"])
    change = (joined["temp_start"] - joined["temp_c"]).dropna()
    if not len(change):
        return "no session"
    return f"mean {change.mean():+.2f}, median {change.median():+.2f} (n={len(change)})"


def _drops(datasets):
    columns = [("Start temperature (°C)", "temp_start"), ("Drop after 15 min (°C)", "drop_15"),
               ("Drop after 30 min (°C)", "drop_30"), ("Drop after 60 min (°C)", "drop_60")]  # fmt: skip
    rows = [
        [text, *(_median(d["sessions"][column].astype(float)) for d in datasets.values())]
        for text, column in columns
    ]
    rows.append(
        ["Change in the last step before the start (°C)",
         *(_last_step_change(d) for d in datasets.values())]
    )  # fmt: skip
    sessions = [d["sessions"] for d in datasets.values()]
    rows += [
        ["Temperature before the AC turned on, `temp_before` (°C)",
         *(_median(s["temp_before"].astype(float)) for s in sessions)],
        ["First \"on\" reading minus `temp_before` (°C)",
         *(_median((s["temp_start"] - s["temp_before"]).astype(float)) for s in sessions)],
        ["First \"on\" reading after `on_time` (min)",
         *(_median((s["start"] - s["on_time"]) / pd.Timedelta(minutes=1), 0) for s in sessions)],
    ]  # fmt: skip
    text = (
        "Medians. A positive drop means the room got cooler. \"Change in the last step\" shows "
        "how much of the cooling is already over at the first \"on\" reading: a negative value "
        "means `temp_start` is lower than the temperature one step earlier. The drops above are "
        "counted from `temp_start`; the last three rows describe the moment the AC turned on."
    )
    return _table(["", *(TITLES[name] for name in datasets)], rows) + "\n\n" + text


def _not_cooling(datasets):
    def share(mask):
        return f"{int(mask.sum())} of {len(mask)} ({mask.mean():.1%})" if len(mask) else "0 of 0"

    rows = [
        ["Never below the start temperature",
         *(share(d["sessions"]["does_not_cool"].astype(bool)) for d in datasets.values())],
        ["Not below the start temperature after 30 minutes",
         *(share(d["sessions"]["drop_30"].astype(float) <= 0) for d in datasets.values())],
    ]  # fmt: skip
    text = (
        "All of them stay in `sessions.csv`; the first row is the `does_not_cool` mark. It is "
        "strict: one reading 0.1 °C below the start already counts as cooling. Read section 6 "
        "before using these numbers."
    )
    return _table(["", *(TITLES[name] for name in datasets)], rows) + "\n\n" + text


def _sources(hashes):
    rows = []
    for name, found in hashes.items():
        label = TITLES.get(name, "Philippines (locked final exam)")
        if found is None:
            rows.append([label, "not found", ""])
        else:
            rows.append([label, f"`{found[0]}`", f"`{found[1]}`"])
    text = _table(["Dataset", "File", "SHA-256"], rows)
    locked = hashes.get("philippines")
    if locked:
        verdict = "matches" if locked[1] == readers.LOCKED_SHA256 else "differs from"
        text += (
            f"\n\nThe Philippine file {verdict} the expected SHA-256. The data stages do not "
            "extract, list or read it; they only hash its bytes. Only the final exam reads it "
            "([EXAM_REPORT.md](EXAM_REPORT.md))."
        )
    return text + "\n\n" + LOCKED_HISTORY
