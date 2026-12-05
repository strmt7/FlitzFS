"""Apply the frozen census demand selection rule to matched training receipts."""

import argparse
import hashlib
import json
from pathlib import Path
import re

from evaluate_advice_cadence import CADENCES, UNITS, fields, require
from evaluate_advice_credit import COHORTS
from evaluate_catalog_turn_io import MODES

CANDIDATES = (2, 8, 16)
EAGER_TRAINING_SAVING = 45_869_056
TOLERANCE = EAGER_TRAINING_SAVING // 200
MINIMUM_PERCENT = 95
TRAINING_ARMS = tuple((cohort, unit, cadence, mode) for cohort in COHORTS for unit in UNITS
                      for cadence in CADENCES for mode in MODES)


def sparse_receipt(directory, threshold):
    """Reconcile all fixed public sparse positive pairs with zero additional reads."""
    logs = []
    for cohort in ("cmake", "go"):
        for mode in ("primary", "secondary"):
            path = directory / f"{threshold}-{cohort}-{mode}.log"
            raw = path.read_bytes()
            lines = raw.decode().splitlines()
            require(len(lines) == 7 and all(line.startswith("coherence_shift ") for line in lines[:6])
                    and re.fullmatch(r"PASS: \d+ automatic group maintenance checks; 0 injected publication cases; "
                                     r"model resource observations; memory CPU only", lines[-1]),
                    "missing successful sparse positive control")
            original, trial = ([fields(line) for line in lines[start:start + 3]] for start in (0, 3))
            for before, after in zip(original, trial):
                require(before["census"] == 0 and after["census"] == 1
                        and before["minimum_empty_per_step"] == after["minimum_empty_per_step"] == threshold
                        and not after["census_steps"] and not after["census_ready"] and not after["census_misses"]
                        and after["observed_empty_demand"] < threshold, "unexpected sparse census construction")
                unchanged = ("persisted", "stale", "groups", "lookups", "cached_misses", "complete_bytes", "image_bytes",
                             "catalog_bytes", "representative_returns", "alternate_collisions", "nominations",
                             "group_read_bytes", "exact_cpu_readback")
                require(all(before[key] == after[key] for key in unchanged)
                        and after["exact_cpu_readback"] == 1, "sparse positive control changed cost or output")
            logs.append({"cohort": cohort, "mode": mode, "sha256": hashlib.sha256(raw).hexdigest()})
    return logs


def choose(reports, sparse):
    """Select largest eligible threshold within the fixed byte tolerance of the best."""
    require(set(reports) == set(CANDIDATES) and set(sparse) == set(CANDIDATES), "incomplete candidate matrix")
    baseline = None
    candidates = []
    for threshold in CANDIDATES:
        report = reports[threshold]
        traces = report["traces"]
        require(report["minimum_empty_per_step"] == threshold and report["arms"] == len(traces) == 36
                and report["quiet_windows"] == 144 and all(len(arm["windows"]) == 4 for arm in traces),
                "wrong training treatment or dimensions")
        bindings = [(arm["cohort"], arm["failure_unit"], arm["owner_cadence"], arm["mode"], arm["baseline_sha256"])
                    for arm in traces]
        require(tuple(binding[:4] for binding in bindings) == TRAINING_ARMS
                and all(re.fullmatch(r"[0-9a-f]{64}", binding[4]) for binding in bindings),
                "wrong training baseline arms")
        if baseline is None:
            baseline = bindings
        require(bindings == baseline and len(set(bindings)) == 36, "candidate baseline selection differs")
        deltas = [window["delta"]["read_bytes"] for arm in traces for window in arm["windows"]]
        saving = -sum(deltas)
        require(report["aggregate"]["delta"]["read_bytes"] == -saving, "unreconciled training saving")
        losses = sum(delta > 0 for delta in deltas)
        neutral = bool(sparse[threshold])
        eligible = (not losses and neutral and saving * 100 >= EAGER_TRAINING_SAVING * MINIMUM_PERCENT)
        candidates.append({"minimum_empty_per_step": threshold, "net_read_saving": saving, "larger_read_windows": losses,
                           "sparse_positive_neutral": neutral, "eligible": eligible})
    eligible = [row for row in candidates if row["eligible"]]
    best = max((row["net_read_saving"] for row in eligible), default=None)
    selected = max((row["minimum_empty_per_step"] for row in eligible
                    if row["net_read_saving"] >= best - TOLERANCE), default=None) if best is not None else None
    return {"candidates": candidates, "minimum_retained_percent": MINIMUM_PERCENT,
            "eager_training_saving": EAGER_TRAINING_SAVING, "tolerance_bytes": TOLERANCE,
            "best_eligible_saving": best, "selected_minimum_empty_per_step": selected}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reports", type=Path)
    parser.add_argument("sparse", type=Path)
    args = parser.parse_args()
    reports, hashes, sparse = {}, {}, {}
    for threshold in CANDIDATES:
        raw = (args.reports / f"threshold-{threshold}.json").read_bytes()
        reports[threshold], hashes[threshold] = json.loads(raw), hashlib.sha256(raw).hexdigest()
        sparse[threshold] = sparse_receipt(args.sparse, threshold)
    print(json.dumps({**choose(reports, sparse), "training_report_sha256": hashes, "sparse_receipts": sparse}, indent=2))


if __name__ == "__main__":
    main()
