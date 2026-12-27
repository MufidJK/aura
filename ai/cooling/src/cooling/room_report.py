"""The text of ROOM_TEST_REPORT.md: no names, no places, no dates, no clock times."""

from .examples import HORIZONS_MIN

_LEFT_OUT = {
    "off_before_unknown": "the 30 minutes before were not known to be off",
    "off_before_too_short": "off for less than 30 minutes before",
    "no_data_at_start": "no reading at the start",
    "too_short": "on for less than 30 minutes, or readings missing",
}
_NAMES = {
    "shipped": "Shipped forecast",
    "no_change": "No change",
    "average_curve": "Average curve",
    "M2": "M2 (information only)",
}


def _degrees(value):
    return "-" if value is None else f"{value:.3f}"


def _percent(value):
    return "-" if value is None else f"{value:.0%}".replace("%", " %")


def _shortage(info):
    return (
        f"{info['usable']} usable sessions of the 10 needed, {info['usable_later']} of them "
        "after the first 3 (7 needed)"
    )


def summary(info):
    """One or two lines for the terminal."""
    if not info["enough"]:
        return f"Not enough data yet: {_shortage(info)}."
    errors = info["later"]["errors"][30]
    return (
        f"+30 minutes: shipped {_degrees(errors['shipped'])} °C, "
        f"no change {_degrees(errors['no_change'])} °C."
    )


def _what_follows(info):
    result, errors = info["verdict"], info["later"]["errors"][30]
    lines = ["## What follows", ""]
    if result["hide"]:
        lines.append(
            '- The shipped forecast is worse than guessing "no change": we do not show it to users.'
        )
    else:
        lines.append('- The shipped forecast is not worse than guessing "no change".')
    reasons = []
    if result["m2_better"]:
        reasons.append(
            f"M2 is at least 10 % better than the shipped forecast ({_degrees(errors['M2'])} "
            f"against {_degrees(errors['shipped'])} °C)"
        )
    if result["minutes_close"]:
        reasons.append(
            f"minutes were within 10 minutes {_percent(info['minutes']['within'])} of the time"
        )
    if reasons:
        lines.append(f"- This is worth discussing with the team: {', and '.join(reasons)}.")
    lines.append("- One room never changes `forecast.json` by itself.")
    return lines


def _recording(info):
    lines = [
        "## The recording",
        "",
        f"- Days with data: {info['days']}",
        f"- Readings: {info['readings']}",
        f"- AC sessions found: {info['sessions']}, usable: {info['usable']}, "
        f"usable after the first 3: {info['usable_later']}",
        f"- AC times added by hand: {info['by_hand']}",
        f"- Breaks of more than 2 minutes: {info['breaks']}",
        f"- Lines that could not be read: {info['broken']}",
    ]
    for reason, count in sorted(info["left_out"].items()):
        lines.append(f"- AC starts left out, {_LEFT_OUT.get(reason, reason)}: {count}")
    return lines


def _table(info, part):
    names = list(part["errors"][30])
    lines = [
        "| Ahead | " + " | ".join(_NAMES[n] for n in names) + " | Range holds | Sessions |",
        "|---" * (len(names) + 3) + "|",
    ]
    for h in HORIZONS_MIN:
        ahead = f"**+{h} min (main number)**" if h == 30 and part is info["later"] else f"+{h} min"
        cells = [ahead, *(_degrees(part["errors"][h][n]) for n in names)]
        cells += [_percent(part["range"][h]), str(part["sessions"][h])]
        lines.append("| " + " | ".join(cells) + " |")
    return lines


def _minutes(info):
    m = info["minutes"]
    return [
        "## Minutes to 1 °C below the temperature now",
        "",
        "From minute 10 after the start, from the fourth session on. The middle estimate, "
        "without the rule that keeps it silent. These are not shown to users.",
        "",
        "| | Share | Moments |",
        "|---|---|---|",
        f"| Within 10 minutes of the truth, of the times given | {_percent(m['within'])} | {m['given']} |",
        f"| Missed, of the moments where it was reached | {_percent(m['missed'])} | {m['reached']} |",
        f"| False, of the moments where it was never reached | {_percent(m['false'])} | {m['never']} |",
        "",
        f"Left out because the session ended before the truth was known: {m['unknown']}.",
    ]


def render(info):
    lines = ["# Cooling forecast: test in one room", ""]
    if info["enough"]:
        lines += _what_follows(info)
    else:
        lines.append(
            f"**Not enough data yet.** {_shortage(info).capitalize()}. The numbers below are "
            "given without a conclusion."
        )
    lines += [
        "",
        "One room, scored by the rules of `ROOM_TEST_PLAN.md`.",
        "",
        *_recording(info),
        "",
        "## Error in °C, from the fourth session on",
        "",
        "Moments 10 to 24 minutes after the AC turned on. Each session counts the same. The "
        "range aims to hold the truth 80 % of the time.",
        "",
        *_table(info, info["later"]),
        "",
        "## The first 3 sessions alone",
        "",
        "The dashboard will show no number during these.",
        "",
        *_table(info, info["first"]),
        "",
        *_minutes(info),
        "",
    ]
    if not info["m2"]:
        lines += ["M2 was not compared, its weights are missing (run `python -m cooling.train`).", ""]
    return "\n".join(lines)
