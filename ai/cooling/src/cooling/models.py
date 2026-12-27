"""The three models. Each predicts the temperature change 15, 30 and 60 minutes ahead.

M1, adaptive curve: the average curve of the training homes, moved towards this room
after every session of it (Bayesian updating).
M2, adaptive linear model: ridge regression on the inputs, then the same room correction
on what it still gets wrong.
M3, boosted trees: a small gradient boosting model on the same inputs.

Rows are examples from ``cooling.examples``. A prediction for a row may use the answers of
the rows of the same room whose session ended before the row's session started, and of no
other row.
"""

import numpy as np
import pandas as pd
from sklearn.ensemble import HistGradientBoostingRegressor

from .baselines import learn_curve, read_curve
from .examples import HORIZONS_MIN, INPUT_COLUMNS

SEED = 2026
STEP = 15.0
NODES = np.arange(0.0, 61.0, STEP)  # minutes since the AC turned on that are corrected
ROOM_BEFORE = [f"room_before_{h}" for h in HORIZONS_MIN]
FLAGGED = [name for name in INPUT_COLUMNS if name.startswith("earlier_drop_")]

# The settings that are tried, written before the first run on the data. No others.
SETTINGS = {
    "M1": [{}],
    "M2": [{"alpha": alpha} for alpha in (0.0001, 0.001, 0.01, 0.1, 0.3, 1.0)],
    "M3": [
        {"loss": loss, "max_leaf_nodes": leaves, "max_iter": rounds}
        for loss in ("squared_error", "absolute_error")
        for leaves in (4, 8, 15)
        for rounds in (100, 200)
    ],
}
M3_FIXED = {
    "learning_rate": 0.05,
    "min_samples_leaf": 100,
    "early_stopping": False,  # "auto" would hold out random rows, across homes
    "random_state": SEED,
}


def home_weights(homes):
    """Weights that sum to 1 and give every home the same total."""
    homes = pd.Series(np.asarray(homes))
    weights = 1.0 / homes.map(homes.value_counts()).to_numpy(dtype=float)
    return weights / weights.sum()


def room_before(rows, curve):
    """The guess "this room before": the average curve where no earlier session reaches."""
    columns = []
    for h in HORIZONS_MIN:
        room = rows[f"room_ahead_{h}"].to_numpy(dtype=float)
        columns.append(np.where(np.isnan(room), read_curve(curve, h, rows["minutes_since_on"]), room))
    return np.column_stack(columns)


def _answers(rows, horizons):
    return rows[[f"ahead_{h}" for h in horizons]].to_numpy(dtype=float)


# Room correction -------------------------------------------------------------------------


def _node(minutes):
    """The corrected minute nearest to each row."""
    return np.clip(np.floor(np.asarray(minutes, dtype=float) / STEP + 0.5), 0, len(NODES) - 1)


def _session_means(rows, residual):
    """One row per session: its average residual at each node, missing where it has none."""
    known = pd.DataFrame(
        {
            "session_id": rows["session_id"].to_numpy(),
            "node": _node(rows["minutes_since_on"]).astype(int),
            "residual": residual,
        }
    ).dropna()
    means = known.groupby(["session_id", "node"])["residual"].mean().unstack("node")
    return means.reindex(columns=range(len(NODES)))


def learn_variances(rows, residuals):
    """How much rooms differ and how much sessions of one room differ, at each node.

    Returns ``(tau2, sigma2)``, each shaped (distances, nodes). Every home counts the same.
    """
    info = rows.drop_duplicates("session_id").set_index("session_id")[["home", "room"]]
    tau2 = np.zeros((residuals.shape[1], len(NODES)))
    sigma2 = np.zeros_like(tau2)
    for k in range(residuals.shape[1]):
        means = _session_means(rows, residuals[:, k])
        for node in range(len(NODES)):
            known = info.join(means[node].rename("mean"), how="inner").dropna()
            rooms = known.groupby(["home", "room"])["mean"].agg(["mean", "var", "count"])
            repeated = rooms[rooms["count"] >= 2]
            if not len(repeated):
                continue
            sigma2[k, node] = repeated["var"].groupby("home").mean().mean()
            weights = home_weights(rooms.index.get_level_values("home"))
            left = 1.0 - (weights**2).sum()
            if left <= 0:
                continue
            values = rooms["mean"].to_numpy()
            spread = (weights * (values - weights @ values) ** 2).sum() / left
            noise = (weights * sigma2[k, node] / rooms["count"].to_numpy()).sum()
            tau2[k, node] = max(0.0, spread - noise)
    return tau2, sigma2


def session_times(rows, sessions):
    """``room``, ``on_time`` and ``end`` of every session that has a row."""
    ids = rows.drop_duplicates("session_id").set_index("session_id")["room"]
    lines = sessions.set_index("session_id").reindex(ids.index)
    if lines["on_time"].isna().any():
        raise ValueError("a row belongs to a session that is not in the sessions table")
    return pd.DataFrame(
        {
            "room": ids,
            "on_time": pd.to_datetime(lines["on_time"]),
            "end": pd.to_datetime(lines["start"])
            + pd.to_timedelta(lines["minutes_on"].astype(float), unit="min"),
        }
    )


def correction(rows, residuals, sessions, tau2, sigma2):
    """How far each row is moved towards its room, shaped like ``residuals``.

    After n earlier sessions the room's estimate is their average residual, shrunk by
    n * tau2 / (n * tau2 + sigma2). Without an earlier session it is 0.
    """
    times = session_times(rows, sessions)
    session_of = times.index.get_indexer(rows["session_id"])
    on_time, end = times["on_time"].to_numpy(), times["end"].to_numpy()
    by_room = list(times.groupby("room", sort=False).indices.values())

    position = np.clip(rows["minutes_since_on"].to_numpy(dtype=float) / STEP, 0, len(NODES) - 1)
    low = np.floor(position).astype(int)
    high = np.minimum(low + 1, len(NODES) - 1)
    share = position - low

    result = np.zeros_like(residuals)
    for k in range(residuals.shape[1]):
        means = _session_means(rows, residuals[:, k]).reindex(times.index).to_numpy(dtype=float)
        known = ~np.isnan(means)
        moved = np.zeros_like(means)
        for mine in by_room:
            before = (end[mine][None, :] < on_time[mine][:, None]).astype(float)
            n = before @ known[mine].astype(float)
            total = before @ np.where(known[mine], means[mine], 0.0)
            weight = n * tau2[k]
            shrink = np.divide(weight, weight + sigma2[k], out=np.zeros_like(n), where=weight > 0)
            moved[mine] = shrink * total / np.maximum(n, 1)
        result[:, k] = (
            moved[session_of, low] * (1 - share) + moved[session_of, high] * share
        )
    return result


# Saved weights ---------------------------------------------------------------------------


def _round(values):
    return np.round(np.asarray(values, dtype=float), 8).tolist()


def _save_curve(curve):
    return {str(h): [nodes.tolist(), _round(values)] for h, (nodes, values) in curve.items()}


def _load_curve(saved):
    return {int(h): (np.asarray(nodes), np.asarray(values)) for h, (nodes, values) in saved.items()}


# Models ----------------------------------------------------------------------------------


class _Corrected:
    """A base prediction for every home, plus the room correction."""

    def __init__(self, setting, horizons, curve, tau2, sigma2):
        self.setting, self.horizons = setting, tuple(horizons)
        self.curve, self.tau2, self.sigma2 = curve, tau2, sigma2

    def _learn_correction(self, rows):
        residuals = _answers(rows, self.horizons) - self.base(rows)
        self.tau2, self.sigma2 = learn_variances(rows, residuals)
        return self

    def predict(self, rows, sessions):
        base = self.base(rows)
        residuals = _answers(rows, self.horizons) - base
        return base + correction(rows, residuals, sessions, self.tau2, self.sigma2)

    def weights(self):
        return {
            "model": self.name,
            "setting": self.setting,
            "horizons": list(self.horizons),
            "curve": _save_curve(self.curve),
            "tau2": _round(self.tau2),
            "sigma2": _round(self.sigma2),
        }


class AdaptiveCurve(_Corrected):
    name = "M1"

    @classmethod
    def fit(cls, setting, rows, horizons):
        model = cls(setting, horizons, learn_curve(rows), None, None)
        return model._learn_correction(rows)

    def base(self, rows):
        minutes = rows["minutes_since_on"]
        return np.column_stack([read_curve(self.curve, h, minutes) for h in self.horizons])

    @classmethod
    def load(cls, saved):
        return cls(
            saved["setting"], saved["horizons"], _load_curve(saved["curve"]),
            np.asarray(saved["tau2"]), np.asarray(saved["sigma2"]),
        )  # fmt: skip


class AdaptiveLinear(_Corrected):
    name = "M2"
    features = [*INPUT_COLUMNS, *ROOM_BEFORE, *(f"no_{name}" for name in FLAGGED)]

    def __init__(self, setting, horizons, curve, tau2=None, sigma2=None):
        super().__init__(setting, horizons, curve, tau2, sigma2)

    def _matrix(self, rows):
        return np.column_stack(
            [
                rows[INPUT_COLUMNS].to_numpy(dtype=float),
                room_before(rows, self.curve),
                rows[FLAGGED].isna().to_numpy(dtype=float),
            ]
        )

    def _standard(self, rows):
        matrix = self._matrix(rows)
        matrix = np.where(np.isnan(matrix), self.fill, matrix)
        return (matrix - self.mean) / self.std

    @classmethod
    def fit(cls, setting, rows, horizons):
        model = cls(setting, horizons, learn_curve(rows))
        matrix = model._matrix(rows)
        weights = home_weights(rows["home"])
        known = ~np.isnan(matrix)
        total = weights @ known
        model.fill = np.divide(
            weights @ np.where(known, matrix, 0.0), total, out=np.zeros_like(total), where=total > 0
        )
        matrix = np.where(known, matrix, model.fill)
        model.mean = weights @ matrix
        spread = np.sqrt(weights @ (matrix - model.mean) ** 2)
        model.std = np.where(spread > 1e-9, spread, 1.0)

        standard = (matrix - model.mean) / model.std
        model.coef = np.zeros((len(horizons), matrix.shape[1]))
        model.intercept = np.zeros(len(horizons))
        for k, answer in enumerate(_answers(rows, horizons).T):
            have = ~np.isnan(answer)
            w = home_weights(rows["home"][have])
            x, y = standard[have], answer[have]
            x_mean, y_mean = w @ x, w @ y
            centred = x - x_mean
            left = centred.T @ (centred * w[:, None]) + setting["alpha"] * np.eye(x.shape[1])
            model.coef[k] = np.linalg.solve(left, centred.T @ (w * (y - y_mean)))
            model.intercept[k] = y_mean - x_mean @ model.coef[k]
        return model._learn_correction(rows)

    def base(self, rows):
        return self._standard(rows) @ self.coef.T + self.intercept

    def weights(self):
        return super().weights() | {
            "features": self.features,
            "fill": _round(self.fill),
            "mean": _round(self.mean),
            "std": _round(self.std),
            "coef": _round(self.coef),
            "intercept": _round(self.intercept),
        }

    @classmethod
    def load(cls, saved):
        model = cls(
            saved["setting"], saved["horizons"], _load_curve(saved["curve"]),
            np.asarray(saved["tau2"]), np.asarray(saved["sigma2"]),
        )  # fmt: skip
        for name in ("fill", "mean", "std", "coef", "intercept"):
            setattr(model, name, np.asarray(saved[name]))
        return model


class BoostedTrees:
    name = "M3"
    features = [*INPUT_COLUMNS, *ROOM_BEFORE]

    def __init__(self, setting, horizons, curve, estimators=None, trees=None):
        self.setting, self.horizons, self.curve = setting, tuple(horizons), curve
        self.estimators, self.trees = estimators, trees

    def _matrix(self, rows):
        return np.column_stack(
            [rows[INPUT_COLUMNS].to_numpy(dtype=float), room_before(rows, self.curve)]
        )

    @classmethod
    def fit(cls, setting, rows, horizons):
        model = cls(setting, horizons, learn_curve(rows), estimators=[])
        matrix = model._matrix(rows)
        for answer in _answers(rows, horizons).T:
            have = ~np.isnan(answer)
            weights = home_weights(rows["home"][have]) * have.sum()  # mean weight 1
            estimator = HistGradientBoostingRegressor(**setting, **M3_FIXED)
            estimator.fit(matrix[have], answer[have], sample_weight=weights)
            model.estimators.append(estimator)
        return model

    def predict(self, rows, sessions):
        matrix = self._matrix(rows)
        if self.estimators is not None:
            return np.column_stack([e.predict(matrix) for e in self.estimators])
        return np.column_stack([_walk(forest, matrix) for forest in self.trees])

    def weights(self):
        trees = self.trees or [_forest(estimator) for estimator in self.estimators]
        return {
            "model": self.name,
            "setting": self.setting,
            "horizons": list(self.horizons),
            "curve": _save_curve(self.curve),
            "features": self.features,
            "trees": trees,
        }

    @classmethod
    def load(cls, saved):
        return cls(
            saved["setting"], saved["horizons"], _load_curve(saved["curve"]), trees=saved["trees"]
        )


def _forest(estimator):
    """The fitted trees as plain lists.

    A leaf is ``[value]``. A split is ``[feature, threshold, missing_left, left, right]``:
    a value at or below the threshold goes left, a missing one where ``missing_left`` says,
    and a threshold of null sends every value that exists to the left. scikit-learn has no
    public way to read this; the pinned version and a test guard it.
    """
    trees = []
    for (predictor,) in estimator._predictors:
        nodes = []
        for node in predictor.nodes:
            if node["is_leaf"]:
                nodes.append([round(float(node["value"]), 8)])
                continue
            threshold = float(node["num_threshold"])
            nodes.append(
                [
                    int(node["feature_idx"]),
                    threshold if np.isfinite(threshold) else None,
                    int(node["missing_go_to_left"]),
                    int(node["left"]),
                    int(node["right"]),
                ]
            )
        trees.append(nodes)
    start = float(np.ravel(estimator._baseline_prediction)[0])
    return {"start": round(start, 8), "trees": trees}


def _walk(forest, matrix):
    """The prediction of saved trees: the start value plus one leaf of every tree."""
    total = np.full(len(matrix), forest["start"])
    for nodes in forest["trees"]:
        at = np.zeros(len(matrix), dtype=int)
        for i, node in enumerate(nodes):  # a child always comes after its parent
            here = at == i
            if len(node) == 1:
                continue
            feature, threshold, missing_left, left, right = node
            value = matrix[here, feature]
            below = value <= (np.inf if threshold is None else threshold)
            goes_left = np.where(np.isnan(value), bool(missing_left), below)
            at[here] = np.where(goes_left, left, right)
        total += np.array([node[0] for node in nodes])[at]
    return total


CLASSES = {cls.name: cls for cls in (AdaptiveCurve, AdaptiveLinear, BoostedTrees)}


def fit(kind, setting, rows, sessions, horizons=HORIZONS_MIN):
    """Train one model on the rows of the training homes. ``sessions`` is not learned from."""
    return CLASSES[kind].fit(setting, rows.reset_index(drop=True), horizons)


def load(saved):
    """The model from ``weights()``."""
    return CLASSES[saved["model"]].load(saved)
