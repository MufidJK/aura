"""Freeze the version that ships, and decide when it may say "minutes left".

    python -m cooling.freeze --out ai/cooling/out

Needs what ``prepare`` wrote to ``--out``. Only the Hanoi rows are used. Writes
forecast.json and forecast_cases.json to ai/cooling.
"""

import argparse
import json
from pathlib import Path

from . import baselines, cases, minutes, replay
from .examples import read_stage_1
from .forecast import DEFAULT_FILE, NOT_BEFORE_MIN, load_forecast
from .user import CLOSE_MIN, WITHIN_MIN

DEFAULT_CASES = DEFAULT_FILE.with_name("forecast_cases.json")
MAX_FORECAST_BYTES = 50_000
MAX_CASES_BYTES = 100_000
NAME = (
    "This room before, with the average curve for a new room: the forecast learns an "
    "average curve from other homes and then learns from the room itself."
)
CREDIT = {
    "data": (
        "Wang, Y., Schwede, D., Pham, T. H. H., Hoa, N. T., Binh, P. T., Thang, N. C. and "
        "Stergiaropoulos, K. (2024). 15-minute measurement datasets from 49 residential "
        "apartments in hot and humid climates for hygrothermal building simulation and "
        "occupant behavior studies. Mendeley Data, v2."
    ),
    "source": "https://doi.org/10.17632/s9wkdww94w.2",
    "licence": "CC BY 4.0",
    "licence_url": "https://creativecommons.org/licenses/by/4.0/",
    "changes": (
        "Cleaned and cut into AC sessions. Only summaries over homes are kept: the average "
        "curve, the range widths and the results of the minutes rule. The authors do not "
        "endorse this project."
    ),
}
_SHARES = ("shown_share", "shown_share_from_10", "right_share")


def decide(table, sessions):
    """The content of forecast.json, from the Hanoi homes of the stage 1 table only."""
    table = table[table["dataset"] == "hanoi"].reset_index(drop=True)
    sessions = sessions[sessions["dataset"] == "hanoi"].reset_index(drop=True)
    rows, earlier = replay.moments(table, sessions)
    groups = baselines.make_groups(rows["home"])
    tried = minutes.try_widths(table, sessions, rows, earlier, groups)
    chosen = {drop: minutes.choose(tried[drop]) for drop in minutes.DROPS_C}
    model = minutes.model_for(minutes.learn(rows, groups), chosen)
    head = {
        "format_version": model["format_version"],
        "name": NAME,
        "credit": CREDIT,
        "learned_from_homes": int(rows["home"].nunique()),
    }
    rule = {
        "decided_on": "Hanoi homes, each predicted by what the other groups showed (test A)",
        "widths_tried_out_of_10": list(minutes.LIMITS_OUT_OF_10),
        "needed_share_right": minutes.NEEDED_SHARE,
        "right_within_min": CLOSE_MIN,
        "not_before_min": NOT_BEFORE_MIN,
        "within_min": WITHIN_MIN,
        "tried_on_test_a": {
            f"{drop:g}": {str(width): _rounded(result) for width, result in at.items()}
            for drop, at in tried.items()
        },
    }
    return head | model | {"minutes_rule": rule}


def _rounded(result):
    return {
        key: round(value, 4) if key in _SHARES and value is not None else value
        for key, value in result.items()
    }


def _write(path, text, limit):
    if len(text.encode("utf-8")) > limit:
        raise ValueError(f"{Path(path).name} would be larger than {limit} bytes")
    Path(path).write_text(text, encoding="utf-8", newline="\n")


def run(out_dir, forecast_path=DEFAULT_FILE, cases_path=DEFAULT_CASES):
    content = decide(*read_stage_1(Path(out_dir)))
    text = json.dumps(content, indent=1, allow_nan=False) + "\n"
    _write(forecast_path, text, MAX_FORECAST_BYTES)
    load_forecast.cache_clear()
    _write(cases_path, cases.build(load_forecast(Path(forecast_path))), MAX_CASES_BYTES)
    return content


def main(argv=None):
    parser = argparse.ArgumentParser(prog="python -m cooling.freeze", description=__doc__)
    parser.add_argument("--out", required=True, help="folder that cooling.prepare wrote to")
    args = parser.parse_args(argv)
    try:
        content = run(args.out)
    except (FileNotFoundError, ValueError) as error:
        parser.exit(1, f"error: {error}\n")
    for drop, at in content["minutes_rule"]["tried_on_test_a"].items():
        for width, r in at.items():
            print(
                f"{drop} °C, limits {width} of 10: shown {r['shown_share']:.1%} of moments "
                f"({r['shown_share_from_10']:.1%} from minute 10), right "
                f"{'no case' if r['right_share'] is None else format(r['right_share'], '.1%')}, "
                f"left out {r['left_out']}, homes {r['homes']}"
            )
    for rule in content["minutes_left"]["targets"]:
        print(f"chosen for {rule['drop_up_to_c']:g} °C: {rule['limits_out_of_10']}")


if __name__ == "__main__":
    main()
