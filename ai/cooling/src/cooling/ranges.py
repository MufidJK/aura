"""A range that should hold the true temperature 8 times out of 10.

The range is the prediction plus and minus a width. The width is learned from the errors
on training homes, for each distance ahead and number of earlier sessions.
"""

import numpy as np
import pandas as pd

from .baselines import EARLIER_GROUPS
from .models import home_weights

COVERAGE = 0.8


def weighted_quantile(values, weights, share):
    """The smallest value at which the weights reach ``share`` of their total."""
    order = np.argsort(values, kind="stable")
    reached = np.cumsum(np.asarray(weights)[order]) / np.sum(weights)
    return float(np.asarray(values)[order][np.searchsorted(reached, share - 1e-9)])


def _width(errors, coverage):
    return round(
        weighted_quantile(errors["error"].to_numpy(), home_weights(errors["home"]), coverage), 6
    )


def learn_widths(errors, coverage=COVERAGE):
    """``{distance: {earlier sessions: width}}`` from ``home``, ``horizon``, ``earlier``, ``error``.

    ``coverage`` is the share of the errors the width should hold. Every home counts the
    same. A group with no error takes the width of all groups.
    """
    widths = {}
    for horizon, at in errors.dropna(subset=["error"]).groupby("horizon"):
        groups = {name: part for name, part in at.groupby("earlier")}
        everyone = _width(at, coverage)
        widths[str(horizon)] = {
            name: _width(groups[name], coverage) if name in groups else everyone
            for name in EARLIER_GROUPS
        }
    return widths


def width_of(widths, horizon, earlier):
    """The width for each row, by its group of earlier sessions."""
    return pd.Series(earlier).map(widths[str(horizon)]).to_numpy(dtype=float)
