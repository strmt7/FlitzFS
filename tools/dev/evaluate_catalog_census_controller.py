"""Reconcile actual controller census traffic against the exact receipt replay."""

import argparse
import json
from pathlib import Path

from evaluate_advice_cadence import CADENCES, UNITS, fields, require
from evaluate_advice_credit import COHORTS, QUIET_WINDOWS, load_credit_arm
from evaluate_catalog_turn_io import CATEGORIES, METRICS, MODES, reconcile_window

OUTCOMES = ("representatives", "empty", "alternate_collisions", "nominations")
CENSUS = ("steps", "ready", "misses", "peak_bytes", "retained_bytes")
ALLOWED = (*CATEGORIES, "census_build")
SUPPORTED_COHORTS = (*COHORTS, "cmake", "go")
TRACE_PREFIXES = ("catalog_turns ", "catalog_receipts ", "catalog_shadow ", "catalog_census ", "catalog_census_policy ")


def rows(lines, prefix):
    """Read canonical diagnostic rows of one kind."""
    return [fields(line) for line in lines if line.startswith(prefix)]


def partition(lines):
    """Verify actual counted provider turn categories and their group totals."""
    groups, turns = rows(lines, "advice_groups "), rows(lines, "catalog_turns ")
    require([row["window"] for row in groups] == list(range(1, QUIET_WINDOWS + 1))
            and all(1 <= row["window"] <= QUIET_WINDOWS for row in turns), "wrong group windows")
    return [reconcile_window(group, [turn for turn in turns if turn["window"] == group["window"]], ALLOWED)
            for group in groups]


def compare_work(baseline, trial, former, current, census):
    """Require the same selected result and checked positive queries; cost is measured."""
    window = trial["window"]
    require(window == baseline["window"] == former["window"] == current["window"] == census["window"],
            "wrong census window")
    require("census_build" not in baseline["categories"], "baseline unexpectedly built a census")
    old, new = baseline["total"], trial["total"]
    for outcome, totals in ((former, old), (current, new)):
        require(all(isinstance(outcome[key], int) and outcome[key] >= 0 for key in OUTCOMES)
                and sum(outcome[key] for key in OUTCOMES[:3]) == totals["lookups"]
                and outcome["nominations"] == totals["matches"]
                and outcome["nominations"] <= outcome["representatives"], "receipt outcomes do not reconcile")
    require(all(former[key] == current[key] for key in ("representatives", "alternate_collisions", "nominations")),
            "census changed checked positive or collided result")
    require(old["lookups"] + old["cached_misses"] == new["lookups"] + new["cached_misses"],
            "census changed the set of evaluated query keys")
    require(all(old[key] == new[key] for key in ("written_bytes", "fences", "sampled", "reused", "matches",
                                               "restored", "checkpoints", "groups")), "census changed group work")
    query_kinds = {"lookup", "cached_miss", "census_build", "duty"}
    require({k: v for k, v in baseline["categories"].items() if k not in query_kinds}
            == {k: v for k, v in trial["categories"].items() if k not in query_kinds},
            "census changed nonquery category work")
    for treatment in (baseline, trial):
        cached = treatment["categories"].get("cached_miss", {})
        require(not any(cached.get(key, 0) for key in ("read_bytes", "read_calls", "written_bytes", "fences")),
                "cached-only proof performed provider I/O")
    require(all(isinstance(census[key], int) and census[key] >= 0 for key in CENSUS)
            and census["ready"] <= census["steps"] and census["misses"] <= new["cached_misses"]
            and census["retained_bytes"] <= census["peak_bytes"] <= 65536 * 8
            and not census["retained_bytes"] % 8 and not census["peak_bytes"] % 8
            and (not (census["steps"] or census["misses"]) or census["peak_bytes"]),
            "invalid census grant or counters")
    build = trial["categories"].get("census_build", dict.fromkeys(METRICS, 0))
    require(build["turns"] == census["steps"] and not any(
        build[key] for key in METRICS if key not in ("turns", "read_bytes", "read_calls", "cached_misses")),
        "census build turn performed nonconstruction work")
    return {"window": window, "base": old, "trial": new,
            "delta": {key: new[key] - old[key] for key in METRICS},
            "baseline_lookup": baseline["categories"].get("lookup", dict.fromkeys(METRICS, 0)),
            "trial_lookup": trial["categories"].get("lookup", dict.fromkeys(METRICS, 0)),
            "build": build, "census": {key: census[key] for key in CENSUS},
            "checked_outcomes": {key: [former[key], current[key]] for key in OUTCOMES}}


def match_replay(old_lines, new_lines, windows):
    """Allow only actual group-cost changes, fully reconciled to owner read totals."""
    old = [line for line in old_lines if not line.startswith(TRACE_PREFIXES)]
    new = [line for line in new_lines if not line.startswith(TRACE_PREFIXES)]
    require(len(old) == len(new), "census changed replay rows")
    for before, after in zip(old, new):
        kind = before.split(maxsplit=1)[0] if before else ""
        require(kind == (after.split(maxsplit=1)[0] if after else ""), "census changed replay row kind")
        if kind not in ("advice_groups", "credit_window", "credit_final"):
            require(before == after, "census changed non-group replay result")
            continue
        prior, current = fields(before), fields(after)
        if kind == "credit_final":
            delta = {key: sum(w["delta"][key] for w in windows) for key in ("read_bytes", "read_calls")}
        else:
            delta = windows[prior["window"] - 1]["delta"]
        require(current.pop("read_bytes") - prior.pop("read_bytes") == delta["read_bytes"],
                "group read delta did not reconcile")
        if kind == "advice_groups":
            require(current.pop("turns") - prior.pop("turns") == delta["turns"], "group turn delta did not reconcile")
        else:
            require(current.pop("read_calls") - prior.pop("read_calls") == delta["read_calls"],
                    "owner read call delta did not reconcile")
        require(prior == current, "census changed selected or non-read group outcome")


def check_policy(lines, minimum_empty_per_step):
    """Require the declared explicit demand treatment, never infer it from results."""
    require(isinstance(minimum_empty_per_step, int) and 0 <= minimum_empty_per_step <= 65536,
            "invalid census demand threshold")
    expected = [{"minimum_empty_per_step": minimum_empty_per_step}] if minimum_empty_per_step else []
    require(rows(lines, "catalog_census_policy ") == expected, "wrong or missing census demand treatment")


def load_arm(path, baseline, unit, cadence, mode, minimum_empty_per_step=0):
    """Bind both complete, independently verified selected histories."""
    checked_base = load_credit_arm(baseline, unit, cadence, mode)
    checked_trial = load_credit_arm(path, unit, cadence, mode)
    before, after = baseline.read_text().splitlines(), path.read_text().splitlines()
    check_policy(before, 0)
    check_policy(after, minimum_empty_per_step)
    base, trial = partition(before), partition(after)
    first, second, census = (rows(source, prefix) for source, prefix in
                             ((before, "catalog_receipts "), (after, "catalog_receipts "), (after, "catalog_census ")))
    require(all([row["window"] for row in sequence] == list(range(1, QUIET_WINDOWS + 1))
                for sequence in (first, second, census)), "incomplete census receipt windows")
    windows = [compare_work(*values) for values in zip(base, trial, first, second, census)]
    ready = False
    for owner, measurement in zip(rows(after, "credit_owner "), census):
        if owner["reopened"]:
            ready = False
        ready = ready or bool(measurement["ready"])
        require(not measurement["misses"] or ready, "census proof preceded completed owner census")
        if not measurement["retained_bytes"]:
            ready = False
    match_replay(before, after, windows)
    return {"baseline_sha256": checked_base["receipt_sha256"], "receipt_sha256": checked_trial["receipt_sha256"],
            "windows": windows}


def aggregate(windows):
    """Sum actual costs and exact work, with memory peak kept as a maximum."""
    return {"delta": {key: sum(w["delta"][key] for w in windows) for key in METRICS},
            "lookup_read_bytes": [sum(w[field]["read_bytes"] for w in windows)
                                  for field in ("baseline_lookup", "trial_lookup")],
            "build_read_bytes": sum(w["build"]["read_bytes"] for w in windows),
            "steps": sum(w["census"]["steps"] for w in windows),
            "ready": sum(w["census"]["ready"] for w in windows),
            "misses": sum(w["census"]["misses"] for w in windows),
            "peak_bytes": max((w["census"]["peak_bytes"] for w in windows), default=0)}


def evaluate(directory, baseline, cohorts=COHORTS, minimum_empty_per_step=0):
    """Reconcile every matched three-policy history for explicit distinct cohorts."""
    require(cohorts and len(set(cohorts)) == len(cohorts) and set(cohorts) <= set(SUPPORTED_COHORTS),
            "cohorts must be distinct supported source distributions")
    arms = []
    for cohort in cohorts:
        for unit in UNITS:
            for cadence in CADENCES:
                for mode in MODES:
                    name = f"{cohort}-{unit}-{cadence}-{mode}.log"
                    arms.append({"cohort": cohort, "failure_unit": unit, "owner_cadence": cadence, "mode": mode,
                                 **load_arm(directory / name, baseline / name, unit, cadence, mode, minimum_empty_per_step)})
    result = {"arms": len(arms), "quiet_windows": len(arms) * QUIET_WINDOWS,
            "aggregate": aggregate([window for arm in arms for window in arm["windows"]]),
            "segments": {f"{cadence}-{mode}-{phase}": aggregate(
                [window for arm in arms if arm["owner_cadence"] == cadence and arm["mode"] == mode
                 for window in arm["windows"] if (window["window"] == 1) == (phase == "initial")])
                for cadence in CADENCES for mode in MODES for phase in ("initial", "later")},
            "traces": arms}
    if minimum_empty_per_step:
        result["minimum_empty_per_step"] = minimum_empty_per_step
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("--cohorts", nargs="+", choices=SUPPORTED_COHORTS, default=COHORTS)
    parser.add_argument("--minimum-empty-per-step", type=int, default=0)
    args = parser.parse_args()
    print(json.dumps(evaluate(args.directory, args.baseline, args.cohorts, args.minimum_empty_per_step), indent=2))


if __name__ == "__main__":
    main()
