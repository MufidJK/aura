"""Three charts from summary numbers only. Needs ``requirements-charts.txt``.

Each entity keeps its colour in every chart: the chosen model blue, "this room before"
orange, the average curve aqua, anything else grey. Every bar carries its value.
"""

from pathlib import Path

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt  # noqa: E402

from .model_report import TITLES  # noqa: E402

CHOSEN, ROOM, CURVE, OTHER = "#257de0", "#f47230", "#00b894", "#b5b5b5"
INK, SOFT, GRID = "#191919", "#666666", "#e6e6e6"
TEST_NAMES = {"A": "Test A: Hanoi", "B": "Test B: Hyderabad"}
STYLE = {
    "svg.hashsalt": "aura-cooling",  # the same file on every run
    "font.family": "DejaVu Sans",
    "font.size": 9,
    "text.color": INK,
    "axes.labelcolor": SOFT,
    "axes.edgecolor": GRID,
    "xtick.color": SOFT,
    "ytick.color": SOFT,
}


def _colour(name, chosen):
    return {chosen: CHOSEN, "room_before": ROOM, "average_curve": CURVE}.get(name, OTHER)


def _clean(axes):
    for side in ("top", "right"):
        axes.spines[side].set_visible(False)
    axes.tick_params(length=0)
    axes.set_axisbelow(True)


def _grouped(axes, groups, series, label):
    """Side by side bars. ``series`` is ``[(name, colour, values)]``."""
    width = 0.8 / len(series)
    for i, (name, colour, values) in enumerate(series):
        where = [x - 0.4 + width * (i + 0.5) for x in range(len(groups))]
        bars = axes.bar(where, values, width * 0.92, color=colour, label=name)
        axes.bar_label(bars, labels=[label(v) for v in values], fontsize=7, padding=1, color=INK)
    axes.set_xticks(range(len(groups)), groups)


def _save(figure, folder, name):
    figure.savefig(folder / name, format="svg", metadata={"Date": None, "Creator": None})
    plt.close(figure)


def _by_guess(info, folder, name):
    figure, panels = plt.subplots(1, len(info["main"]), figsize=(9, 3.6), sharey=True)
    for axes, (test, table) in zip(panels, info["main"].items()):
        names = list(table["rows"])
        values = [table["rows"][n]["average"] for n in names]
        bars = axes.barh(
            range(len(names)), values, 0.7, color=[_colour(n, info["chosen"]) for n in names]
        )
        axes.bar_label(bars, labels=[f"{v:.2f}" for v in values], fontsize=8, padding=2)
        limit = info["passes"][test][info["chosen"]]["limit"]
        axes.axvline(limit, color=INK, linewidth=1, linestyle=(0, (4, 3)))
        axes.set_yticks(range(len(names)), [TITLES[n] for n in names])
        axes.set_xlim(0, max(values) * 1.15)
        axes.set_title(f"{TEST_NAMES[test]} (dashed: pass limit {limit:.3f})", fontsize=9)
        axes.set_xlabel("average error, °C")
        _clean(axes)
    panels[0].invert_yaxis()
    figure.suptitle("Error at +30 minutes, 10 to 24 minutes after the start", fontsize=10)
    figure.tight_layout()
    _save(figure, folder, name)


def _by_earlier(info, folder, name):
    names = ["average_curve", "room_before", info["chosen"]]
    figure, panels = plt.subplots(1, len(info["by_group"]), figsize=(9, 3.4), sharey=True)
    for axes, (test, tables) in zip(panels, info["by_group"].items()):
        rows = [r for r in tables["earlier"] if r["horizon"] == 30]
        _grouped(
            axes,
            [f"{r['group']} earlier" for r in rows],
            [(TITLES[n], _colour(n, info["chosen"]), [r[n] for r in rows]) for n in names],
            lambda v: f"{v:.2f}",
        )
        axes.set_title(TEST_NAMES[test], fontsize=9)
        axes.margins(y=0.15)
        _clean(axes)
    panels[0].set_ylabel("average error at +30 min, °C")
    figure.legend(*panels[0].get_legend_handles_labels(), loc="lower center", ncol=3,
                  frameon=False)  # fmt: skip
    figure.suptitle("Error by number of earlier sessions of the room, all moments", fontsize=10)
    figure.tight_layout(rect=(0, 0.07, 1, 1))
    _save(figure, folder, name)


def _range_holds(info, folder, name):
    names = [info["chosen"], "room_before"]
    figure, panels = plt.subplots(2, len(info["ranges"]), figsize=(9, 5.6), sharey=True)
    for column, (test, by_name) in enumerate(info["ranges"].items()):
        splits = [
            (
                f"{TEST_NAMES[test]}, by distance",
                lambda r: r["label"] == "All",
                lambda r: f"+{r['horizon']} min",
            ),
            (
                f"{TEST_NAMES[test]}, +30 min",
                lambda r: r["label"] != "All" and r["horizon"] == 30,
                lambda r: r["label"],
            ),
        ]
        for axes, (title, keep, tick) in zip(panels[:, column], splits):
            rows = {n: [r for r in by_name[n] if keep(r)] for n in names}
            _grouped(
                axes,
                [tick(r) for r in rows[names[0]]],
                [(TITLES[n], _colour(n, info["chosen"]), [r["inside"] for r in rows[n]])
                 for n in names],  # fmt: skip
                lambda v: f"{v:.0%}",
            )
            axes.axhline(0.8, color=INK, linewidth=1, linestyle=(0, (4, 3)))
            axes.set_ylim(0, 1.08)
            axes.set_yticks([0, 0.2, 0.4, 0.6, 0.8, 1.0], ["0", "20%", "40%", "60%", "80%", "100%"])
            axes.set_title(title, fontsize=9)
            _clean(axes)
    figure.legend(*panels[0, 0].get_legend_handles_labels(), loc="lower center", ncol=2,
                  frameon=False)  # fmt: skip
    figure.suptitle("How often the truth is inside the range (dashed: the aim, 80%)", fontsize=10)
    figure.tight_layout(rect=(0, 0.05, 1, 1))
    _save(figure, folder, name)


CHARTS = [
    ("error_by_guess.svg", "Error by guess and model", _by_guess),
    ("error_by_earlier.svg", "Error by number of earlier sessions", _by_earlier),
    ("range_holds.svg", "How often the range holds", _range_holds),
]


def draw(info, folder):
    """Write the three charts and return ``[(file name, title)]``."""
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    with plt.rc_context(STYLE):
        for name, _, chart in CHARTS:
            chart(info, folder, name)
    return [(name, title) for name, title, _ in CHARTS]
