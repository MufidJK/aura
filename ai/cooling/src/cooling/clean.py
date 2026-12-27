"""Cleaning rules for one room.

Input: a table with ``time``, ``temp_c``, ``humidity_pct`` and, unless an AC log is
given, ``ac_on`` (1 = on, 0 = off, missing = unknown). Times are local, as published.
"""

from collections import Counter

import numpy as np
import pandas as pd

TEMP_RANGE_C = (10.0, 45.0)
HUMIDITY_RANGE_PCT = (1.0, 100.0)
MAX_FILL_MIN = 10
VALUES = ["temp_c", "humidity_pct"]


def clean_room(raw, step_min, ac_log=None, ac_from_climate=False):
    """Clean one room and return ``(table, counts)``.

    ac_log: AC status by time, from a separate logger. It is read at the exact time of
        each row, after missing time slots were added.
    ac_from_climate: the published status was computed from temperature and humidity,
        so a row without both has no status.
    """
    counts = Counter()
    table = raw.drop_duplicates()
    counts["exact_duplicates"] = len(raw) - len(table)
    table = table.copy()

    for column, (low, high), name in (
        ("temp_c", TEMP_RANGE_C, "temp_out_of_range"),
        ("humidity_pct", HUMIDITY_RANGE_PCT, "humidity_out_of_range"),
    ):
        bad = table[column].notna() & ~table[column].between(low, high)
        counts[name] = int(bad.sum())
        table.loc[bad, column] = np.nan

    if ac_log is not None:
        table["ac_on"] = np.nan
    table = _merge_same_time(table, counts)
    table = _add_missing_slots(table, step_min, counts)

    if ac_log is not None:
        table["ac_on"] = _read_log(ac_log, table["time"])
    if ac_from_climate:
        blind = table[VALUES].isna().all(axis=1) & table["ac_on"].notna()
        counts["ac_unknown_no_climate"] = int(blind.sum())
        table.loc[blind, "ac_on"] = np.nan

    for column, mark in (("temp_c", "temp_filled"), ("humidity_pct", "humidity_filled")):
        table[column], table[mark] = _fill_short_gaps(table["time"], table[column], step_min)
        counts[mark] = int(table[mark].sum())

    counts["temp_missing"] = int(table["temp_c"].isna().sum())
    counts["humidity_missing"] = int(table["humidity_pct"].isna().sum())
    counts["ac_unknown"] = int(table["ac_on"].isna().sum())
    return table, counts


def _merge_same_time(table, counts):
    """One row per time: the mean of the values; the AC status only if the rows agree."""
    table = table.sort_values("time", kind="stable")
    repeated = table["time"].duplicated(keep=False)
    counts["conflicting_times"] = int(table.loc[repeated, "time"].nunique())
    counts["rows_merged"] = int(table["time"].duplicated().sum())
    if not counts["rows_merged"]:
        return table.reset_index(drop=True)
    groups = table.groupby("time", sort=True)
    merged = groups[VALUES].mean()
    agrees = groups["ac_on"].nunique() == 1
    merged["ac_on"] = groups["ac_on"].first().where(agrees)
    return merged.reset_index()


def _add_missing_slots(table, step_min, counts):
    """Add an empty row for each time step with no reading.

    Loggers can drift by a minute, so the slots are counted between neighbouring rows
    instead of on a fixed grid.
    """
    step = pd.Timedelta(minutes=step_min)
    slots = (table["time"].diff() / step).round()
    added = []
    for i in np.flatnonzero(slots.to_numpy() > 1):
        previous = table["time"].iloc[i - 1]
        added += [previous + k * step for k in range(1, int(slots.iloc[i]))]
    counts["rows_added"] = len(added)
    if added:
        empty = pd.DataFrame({"time": added}).astype({"time": table["time"].dtype})
        table = pd.concat([table, empty], ignore_index=True).sort_values("time")
    return table.reset_index(drop=True)


def _read_log(log, times):
    """Status at exactly these times. Disagreeing records for one time give unknown."""
    groups = log.groupby(level=0)
    status = groups.first().where(groups.nunique() == 1)
    return status.reindex(pd.DatetimeIndex(times)).to_numpy(dtype=float)


def _fill_short_gaps(times, values, step_min):
    """Straight line across gaps of at most MAX_FILL_MIN with a value on both sides."""
    filled = values.to_numpy(dtype=float, copy=True)
    marks = np.zeros(len(filled), dtype=bool)
    minutes = ((times - times.iloc[0]) / pd.Timedelta(minutes=1)).to_numpy()
    known = np.flatnonzero(~np.isnan(filled))
    for left, right in zip(known[:-1], known[1:]):
        missing = right - left - 1
        if missing and missing * step_min <= MAX_FILL_MIN:
            inside = slice(left + 1, right)
            filled[inside] = np.interp(
                minutes[inside], minutes[[left, right]], filled[[left, right]]
            )
            marks[inside] = True
    return filled, marks
