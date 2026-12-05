"""Compare checked catalog results and exact bounded shadow reuse, without skipping I/O."""

import argparse
import hashlib
import json
from pathlib import Path

from evaluate_advice_cadence import CADENCES, UNITS, fields, require
from evaluate_advice_credit import COHORTS, QUIET_WINDOWS
from evaluate_catalog_turn_io import MODES, pacing_drift, reconcile_window

CAPACITIES = (64, 256, 512)
OUTCOMES = ("representatives", "empty", "alternate_collisions", "nominations")
SHADOW = ("hits", "lookup_turn_read_bytes", "mismatches")


def reconcile_receipts(window, receipt, shadows):
    """Bind receipt results and bounded cache hits to actual measured provider turns."""
    number = window["window"]
    require(receipt["window"] == number and all(isinstance(receipt[key], int) and receipt[key] >= 0
                                                 for key in OUTCOMES), "invalid catalog outcomes")
    observed = window["total"]
    require(sum(receipt[key] for key in OUTCOMES[:3]) == observed["lookups"]
            and receipt["nominations"] == observed["matches"]
            and receipt["nominations"] <= receipt["representatives"], "catalog outcomes do not reconcile")
    bounds = sum(window["categories"].get(kind, {}).get("read_bytes", 0) for kind in ("lookup", "mixed"))
    require(tuple(row["capacity"] for row in shadows) == CAPACITIES, "missing or duplicate shadow capacity")
    prior_hits = prior_bytes = 0
    for row in shadows:
        require(row["window"] == number and all(isinstance(row[key], int) and row[key] >= 0 for key in SHADOW),
                "invalid shadow counters")
        require(prior_hits <= row["hits"] <= observed["lookups"]
                and prior_bytes <= row["lookup_turn_read_bytes"] <= bounds
                and (row["hits"] or not row["lookup_turn_read_bytes"])
                and not row["mismatches"], "inconsistent exact shadow reuse")
        prior_hits, prior_bytes = row["hits"], row["lookup_turn_read_bytes"]
    return {"window": number, **{key: receipt[key] for key in OUTCOMES},
            "shadow": {str(row["capacity"]): {key: row[key] for key in SHADOW} for row in shadows}}


def load_arm(path, baseline):
    """Compare all non-diagnostic results and observed event I/O to the prior trace."""
    raw, prior = path.read_bytes(), baseline.read_bytes()
    lines, previous = raw.decode().splitlines(keepends=True), prior.decode().splitlines(keepends=True)
    prefixes = ("catalog_turns ", "catalog_receipts ", "catalog_shadow ")
    drift = pacing_drift([line for line in previous if not line.startswith(prefixes)],
                         [line for line in lines if not line.startswith(prefixes)], path)

    def partition(source):
        groups = [fields(line) for line in source if line.startswith("advice_groups ")]
        turns = [fields(line) for line in source if line.startswith("catalog_turns ")]
        require([row["window"] for row in groups] == list(range(1, QUIET_WINDOWS + 1))
                and all(1 <= row["window"] <= QUIET_WINDOWS for row in turns), "wrong trace windows")
        return [reconcile_window(row, [turn for turn in turns if turn["window"] == row["window"]])
                for row in groups]

    current, former = partition(lines), partition(previous)
    receipts = [fields(line) for line in lines if line.startswith("catalog_receipts ")]
    shadows = [fields(line) for line in lines if line.startswith("catalog_shadow ")]
    require([row["window"] for row in receipts] == list(range(1, QUIET_WINDOWS + 1))
            and len(shadows) == QUIET_WINDOWS * len(CAPACITIES)
            and all(1 <= row["window"] <= QUIET_WINDOWS for row in shadows), "wrong receipt windows")
    for now, before in zip(current, former):
        a, b = now["categories"], before["categories"]
        require({k: v for k, v in a.items() if k != "duty"} == {k: v for k, v in b.items() if k != "duty"},
                "diagnostics changed observed nonpacing work")
    windows = [reconcile_receipts(window, receipt, [row for row in shadows if row["window"] == window["window"]])
               for window, receipt in zip(current, receipts)]
    return {"receipt_sha256": hashlib.sha256(raw).hexdigest(),
            "baseline_sha256": hashlib.sha256(prior).hexdigest(), "pacing_turn_drift": drift, "windows": windows}


def aggregate(windows):
    """Sum checked outcomes and hypothetical reuse traffic over an explicit set of windows."""
    return {**{key: sum(row[key] for row in windows) for key in OUTCOMES},
            "shadow": {str(capacity): {key: sum(row["shadow"][str(capacity)][key] for row in windows)
                                      for key in SHADOW} for capacity in CAPACITIES}}


def evaluate(directory, baseline):
    """Require every matched arm and report all, initial, and later policy/cadence totals."""
    arms = []
    for cohort in COHORTS:
        for unit in UNITS:
            for cadence in CADENCES:
                for mode in MODES:
                    name = f"{cohort}-{unit}-{cadence}-{mode}.log"
                    arms.append({"cohort": cohort, "failure_unit": unit, "owner_cadence": cadence,
                                 "mode": mode, **load_arm(directory / name, baseline / name)})
    return {"arms": len(arms), "quiet_windows": len(arms) * QUIET_WINDOWS,
            "aggregate": aggregate([row for arm in arms for row in arm["windows"]]),
            "segments": {f"{cadence}-{mode}-{phase}": aggregate(
                [row for arm in arms if arm["owner_cadence"] == cadence and arm["mode"] == mode
                 for row in arm["windows"] if (row["window"] == 1) == (phase == "initial")])
                for cadence in CADENCES for mode in MODES for phase in ("initial", "later")},
            "traces": arms}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("baseline", type=Path)
    args = parser.parse_args()
    print(json.dumps(evaluate(args.directory, args.baseline), indent=2))


if __name__ == "__main__":
    main()
