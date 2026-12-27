"""The range that should hold the true temperature 8 times out of 10."""

import numpy as np
import pandas as pd
import pytest

from cooling import ranges


def errors(*groups):
    """``(home, horizon, earlier, values)`` as one table of errors."""
    return pd.concat(
        [
            pd.DataFrame({"home": home, "horizon": h, "earlier": earlier, "error": values})
            for home, h, earlier, values in groups
        ],
        ignore_index=True,
    )


def test_the_width_holds_8_of_10_errors_of_one_home():
    widths = ranges.learn_widths(errors(("A", 30, "0", np.arange(1, 11) / 10)))

    assert widths["30"]["0"] == pytest.approx(0.8)


def test_every_home_counts_the_same_for_the_width():
    widths = ranges.learn_widths(
        errors(("A", 30, "0", np.arange(1, 11) / 10), ("B", 30, "0", [5.0]))
    )

    assert widths["30"]["0"] == 5.0  # home B holds half of the weight


def test_the_share_inside_is_right_where_the_answer_is_known():
    rng = np.random.default_rng(0)
    training = errors(*((f"H{n}", 30, "0", np.abs(rng.normal(0, 0.5, 2000))) for n in range(20)))

    width = ranges.learn_widths(training)["30"]["0"]
    new = np.abs(rng.normal(0, 0.5, 100_000))

    assert width == pytest.approx(1.2816 * 0.5, abs=0.01)
    assert (new <= width).mean() == pytest.approx(0.8, abs=0.01)


def test_distance_and_number_of_earlier_sessions_have_their_own_width():
    widths = ranges.learn_widths(
        errors(("A", 15, "0", [1.0]), ("A", 30, "0", [2.0]), ("A", 30, "3+", [3.0]))
    )

    assert (widths["15"]["0"], widths["30"]["0"], widths["30"]["3+"]) == (1.0, 2.0, 3.0)
    found = ranges.width_of(widths, 30, np.array(["3+", "0"]))
    assert found.tolist() == [3.0, 2.0]


def test_a_group_without_errors_takes_the_width_of_all_earlier_sessions():
    widths = ranges.learn_widths(errors(("A", 30, "0", [2.0]), ("A", 30, "3+", [3.0])))

    assert widths["30"]["1-2"] == 3.0
