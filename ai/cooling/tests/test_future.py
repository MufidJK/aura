"""The future test of stage 2, on the complete prediction of all three models.

Every raw value after "now" is changed, then cleaned and searched again. The inputs now
and the earlier sessions of the room come from that changed data. Every row of the current
and of later sessions is scrambled too, answers included. No prediction may move.
"""

import os
from pathlib import Path

import numpy as np
import pandas as pd
import pytest
from conftest import garble_after, inputs_as_aura_would, sessions_of
from made_up import random_homes
from test_examples import future_room

from cooling import models, prepare, readers
from cooling.clean import clean_room
from cooling.examples import COLUMNS, INPUT_COLUMNS, ROOM_COLUMNS, build_examples

KINDS = ["M1", "M2", "M3"]
SETTINGS = {
    "M1": {},
    "M2": {"alpha": 0.01},
    "M3": {"loss": "squared_error", "max_leaf_nodes": 8, "max_iter": 100},
}
SCRAMBLED = [*INPUT_COLUMNS, *ROOM_COLUMNS, "ahead_15", "ahead_30", "ahead_60"]
IDENTITY = ["dataset", "home", "room", "session_id"]


def fit_all(rows, lines):
    return {kind: models.fit(kind, SETTINGS[kind], rows, lines) for kind in KINDS}


def ended_before(lines, room, on_time):
    end = pd.to_datetime(lines["start"]) + pd.to_timedelta(lines["minutes_on"].astype(float), unit="min")
    return lines[(lines["room"] == room) & (end < on_time)]


def predict_again(fitted, e, built, lines, table, log, rng):
    """The predictions at example ``e`` when the data after it is ``table`` and ``log``."""
    on_time = lines.set_index("session_id").loc[e["session_id"], "on_time"]
    found = sessions_of(table, ac_log=log, bridge=prepare.BRIDGE_MIN[e["dataset"]])
    found = found.reindex(columns=prepare.SESSION_COLUMNS)

    past_lines = ended_before(found, e["room"], on_time)
    past = build_examples(table, past_lines)[0] if len(past_lines) else built.iloc[:0]

    known = ended_before(lines, e["room"], on_time)["session_id"]
    rest_lines = lines[(lines["room"] == e["room"]) & ~lines["session_id"].isin(known)]
    rest = built[
        built["session_id"].isin(rest_lines["session_id"])
        & ~((built["session_id"] == e["session_id"]) & (built["time"] == e["time"]))
    ].copy()
    rest[SCRAMBLED] = rng.uniform(-9, 40, (len(rest), len(SCRAMBLED)))

    start = lines.set_index("session_id").loc[e["session_id"], "start"]
    inputs = inputs_as_aura_would(table, past_lines, start, e["time"], ac_log=log)
    assert inputs is not None, f"no inputs any more for {e['session_id']} at {e['time']}"
    now = {key: e[key] for key in [*IDENTITY, "time"]} | inputs
    now |= dict.fromkeys(("ahead_15", "ahead_30", "ahead_60"), 7.0)

    rows = pd.concat([past, rest, pd.DataFrame([now], columns=COLUMNS)], ignore_index=True)
    together = pd.concat([past_lines, rest_lines], ignore_index=True)
    return {kind: model.predict(rows, together)[-1] for kind, model in fitted.items()}


def moved(fitted, before, again):
    return {
        kind for kind in fitted if not np.allclose(again[kind], before[kind], rtol=0, atol=1e-3)
    }


def test_changing_the_future_changes_no_prediction():
    table, log = future_room()
    lines = sessions_of(table, ac_log=log)
    built, _ = build_examples(table, lines)
    fitted = fit_all(*random_homes())
    all_before = {kind: model.predict(built, lines) for kind, model in fitted.items()}
    rng = np.random.default_rng(1)

    changed = set()
    for i, e in built.iterrows():
        future = garble_after(table, e["time"], rng)
        future_log = log.copy()
        later = log.index > e["time"]
        future_log[later] = rng.choice([0.0, 1.0], int(later.sum()))
        again = predict_again(fitted, e, built, lines, future, future_log, rng)
        changed |= moved(fitted, {k: all_before[k][i] for k in fitted}, again)

    assert changed == set()
    assert (built["earlier_count"] > 0).sum() > 20, "the room correction was never tested"


@pytest.fixture(scope="module")
def real():
    """Both datasets prepared once, and the three models trained on all of Hanoi."""
    sources = readers.find_sources(Path(os.environ["AURA_AI_DATA"]))
    found = {}
    for dataset in ("hanoi", "hyderabad"):
        rooms = {r.room: r for r in prepare.READERS[dataset](sources[dataset])[0]}
        data = prepare._prepare_dataset(dataset, sources[dataset])
        built, _ = build_examples(data["table"], data["sessions"])
        found[dataset] = rooms, data["sessions"], built
    _, lines, built = found["hanoi"]
    return found, fit_all(built, lines)


@pytest.mark.realdata
@pytest.mark.skipif("AURA_AI_DATA" not in os.environ, reason="AURA_AI_DATA is not set")
@pytest.mark.parametrize("dataset", ["hanoi", "hyderabad"])
def test_real_data_changing_the_future_changes_no_prediction(real, dataset):
    found, fitted = real
    rooms, lines, built = found[dataset]
    chosen = built.sample(200, random_state=11)
    before = {}
    for room in chosen["room"].unique():
        mine = built[built["room"] == room]
        for kind, model in fitted.items():
            for index, value in zip(mine.index, model.predict(mine.reset_index(drop=True), lines)):
                before[kind, index] = value
    rng = np.random.default_rng(11)

    changed, corrected = set(), 0
    for i, e in chosen.iterrows():
        source = rooms[e["room"]]
        raw = garble_after(source.raw, e["time"], rng)
        log = source.ac_log
        if log is not None:
            log = log.copy()
            later = log.index > e["time"]
            log[later] = rng.choice([0.0, 1.0], int(later.sum()))
        table, _ = clean_room(
            raw, source.step_min, ac_log=log, ac_from_climate=source.ac_from_climate
        )
        table = table.assign(
            dataset=dataset, home=source.home, room=source.room, step_min=source.step_min
        )
        room_built = built[built["room"] == e["room"]]
        again = predict_again(fitted, e, room_built, lines, table, log, rng)
        changed |= moved(fitted, {k: before[k, i] for k in fitted}, again)
        corrected += e["earlier_count"] > 0

    assert changed == set()
    assert corrected > 100, "the room correction was hardly tested"
