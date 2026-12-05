"""Attribute matched CPU group opportunity traffic without guessing logical causes."""

import argparse
import hashlib
import json
from pathlib import Path

from evaluate_advice_cadence import CADENCES, UNITS, fields, require
from evaluate_advice_credit import COHORTS, QUIET_WINDOWS, load_credit_arm

MODES = ("eager", "deferred", "scrub")
CATEGORIES = ("restore", "publish", "lookup", "cached_miss", "sample", "group",
              "catalog_reclaim", "duty", "mixed", "other")
METRICS = ("turns", "read_bytes", "read_calls", "written_bytes", "fences",
           "sampled", "reused", "lookups", "cached_misses", "matches", "restored", "checkpoints", "groups")
SUMMARY_FIELDS = ("turns", "read_bytes", "written_bytes", "fences", "reused",
                  "restored", "checkpoints", "groups")


def total(rows):
    """Sum exact nonnegative measured counters, including zero categories."""
    values = tuple(rows)
    return {key: sum(row[key] for row in values) for key in METRICS}


def reconcile_window(group, rows, allowed_categories=CATEGORIES):
    """Check one opportunity partition against the actual group summary."""
    categories = {}
    for row in rows:
        kind = row["category"]
        require(kind in allowed_categories and kind not in categories, "unknown or repeated turn category")
        require(row["window"] == group["window"] and row["turns"] > 0
                and all(isinstance(row[key], int) and row[key] >= 0 for key in METRICS),
                "wrong window or invalid category counters")
        require(row["lookups"] <= row["turns"] and row["cached_misses"] <= 4 * row["turns"],
                "lookup opportunity bound changed")
        if kind == "lookup":
            require(row["lookups"] > 0, "lookup category has no observed lookup")
        elif kind == "cached_miss":
            require(row["cached_misses"] > 0 and not row["lookups"], "cached-only category performed a lookup")
        elif kind == "restore":
            require(row["restored"] > 0, "restore category has no restored checkpoint")
        elif kind == "publish":
            require(row["checkpoints"] > 0, "publish category has no published checkpoint")
        elif kind == "sample":
            require(row["sampled"] > 0, "sample category has no sampled extent")
        elif kind == "duty":
            require(not any(row[key] for key in METRICS if key != "turns"),
                    "duty-only turn performed measured work")
        categories[kind] = {key: row[key] for key in METRICS}
    observed = total(categories.values())
    require(all(observed[key] == group[key] for key in SUMMARY_FIELDS)
            and observed["sampled"] == group["samples"], "turn partition does not reconcile to group I/O")
    return {"window": group["window"], "total": observed, "categories": categories}


def pacing_drift(uninstrumented, normalized, label="trace"):
    """Permit only the scheduler's wall-time dependent group turn count to differ."""
    require(len(normalized) == len(uninstrumented), f"{label}: tracing changed replay rows")
    drift = []
    for before, after in zip(uninstrumented, normalized):
        if before == after:
            continue
        require(before.startswith("advice_groups ") and after.startswith("advice_groups "),
                f"{label}: tracing changed a nonpacing row")
        prior, current = fields(before), fields(after)
        delta = current.pop("turns") - prior.pop("turns")
        require(delta and current == prior, f"{label}: tracing changed measured group results")
        drift.append({"window": current["window"], "turn_delta": delta})
    return drift


def load_trace(path, baseline, unit, cadence, mode):
    """Bind equal measured results; only timing-dependent duty turn counts may drift."""
    raw = path.read_bytes()
    lines = raw.decode("utf-8").splitlines(keepends=True)
    normalized = [line for line in lines if not line.startswith("catalog_turns ")]
    uninstrumented = baseline.read_bytes().decode("utf-8").splitlines(keepends=True)
    drift = pacing_drift(uninstrumented, normalized, path)
    checked = load_credit_arm(baseline, unit, cadence, mode)
    group = [fields(line) for line in lines if line.startswith("advice_groups ")]
    traced = [fields(line) for line in lines if line.startswith("catalog_turns ")]
    require([row["window"] for row in group] == list(range(1, QUIET_WINDOWS + 1))
            and all(1 <= row["window"] <= QUIET_WINDOWS for row in traced), f"{path}: wrong quiet windows")
    windows = [reconcile_window(row, [entry for entry in traced if entry["window"] == row["window"]])
               for row in group]
    for delta in drift:
        if delta["turn_delta"] > 0:
            duty = windows[delta["window"] - 1]["categories"].get("duty", {})
            require(delta["turn_delta"] <= duty.get("turns", 0),
                    f"{path}: extra pacing turns not accounted for by zero-work duty")
    return {"receipt_sha256": hashlib.sha256(raw).hexdigest(),
            "baseline_sha256": checked["receipt_sha256"], "pacing_turn_drift": drift, "windows": windows}


def evaluate(directory, baseline):
    """Reconcile all 36 arms and compare bulk-adjacent versus reused windows."""
    arms = []
    for cohort in COHORTS:
        for unit in UNITS:
            for cadence in CADENCES:
                for mode in MODES:
                    name = f"{cohort}-{unit}-{cadence}-{mode}.log"
                    result = load_trace(directory / name, baseline / name, unit, cadence, mode)
                    arms.append({"cohort": cohort, "failure_unit": unit, "owner_cadence": cadence,
                                 "mode": mode, **result})
    summary = {}
    for cadence in CADENCES:
        for mode in MODES:
            selected = [arm for arm in arms if arm["owner_cadence"] == cadence and arm["mode"] == mode]
            for phase, window_filter in (("initial", {1}), ("later", {2, 3, 4})):
                windows = [window for arm in selected for window in arm["windows"]
                           if window["window"] in window_filter]
                categories = {kind: total(window["categories"][kind] for window in windows
                                          if kind in window["categories"]) for kind in CATEGORIES}
                summary[f"{cadence}-{mode}-{phase}"] = {
                    "total": total(window["total"] for window in windows), "categories": categories}
    comparisons = {}
    for cadence in CADENCES:
        for phase in ("initial", "later"):
            eager = summary[f"{cadence}-eager-{phase}"]
            scrub = summary[f"{cadence}-scrub-{phase}"]
            comparisons[f"{cadence}-{phase}"] = {
                "scrub_minus_eager": {key: scrub["total"][key] - eager["total"][key] for key in METRICS},
                "eager_lookup_turn_reads": eager["categories"]["lookup"]["read_bytes"],
                "eager_restore_turn_reads": eager["categories"]["restore"]["read_bytes"],
                "eager_publish_turn_writes": eager["categories"]["publish"]["written_bytes"],
                "eager_lookup_matches": eager["total"]["matches"],
            }
    return {"arms": len(arms), "quiet_windows": len(arms) * QUIET_WINDOWS,
            "pacing_drift_windows": sum(len(arm["pacing_turn_drift"]) for arm in arms),
            "summary": summary, "comparisons": comparisons, "traces": arms}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="instrumented 36-arm logs")
    parser.add_argument("baseline", type=Path, help="exact uninstrumented matched logs")
    args = parser.parse_args()
    print(json.dumps(evaluate(args.directory, args.baseline), indent=2))


if __name__ == "__main__":
    main()
