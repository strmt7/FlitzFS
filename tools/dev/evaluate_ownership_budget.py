#!/usr/bin/env python3
"""Score fixed ownership-budget profiles, freezing the rule before holdout."""

import argparse
from hashlib import sha256
from itertools import product
import json
from pathlib import Path
import re

COLUMNS = ("population", "unit", "packed", "operation")
POLICIES = tuple(product((1, 2, 3, 4), (0, 1)))
OPERATIONS = ("create", "overwrite", "move", "unlink")
SELECTOR_BYTES = 131072


def require(condition, message):
    """Refuse an invalid fixed-profile invariant with its diagnostic."""
    if not condition:
        raise ValueError(message)


def fields(line):
    """Parse the profile's integer counters and named operation fields."""
    return {k: int(v) if v.isdecimal() else v for k, v in re.findall(r"(\w+)=(\S+)", line)}


def parse(log, partition):
    """Validate every fixed arm and matching complete-audit reference."""
    raw = log.read_bytes()
    text = raw.decode()
    require(re.fullmatch(r"PASS: \d+ prospective ownership budget checks", text.splitlines()[-1]) is not None,
            "The profile did not finish all exact checks")
    reference, trials = {}, {}
    for line in text.splitlines():
        if line.startswith("selected_ownership "):
            row = fields(line)
            key = tuple(row[k] for k in COLUMNS)
            require(key not in reference, "Repeated complete comparison")
            reference[key] = row
        elif line.startswith("ownership_budget "):
            row = fields(line)
            key = tuple(row[k] for k in COLUMNS)
            policy = (row["quarters"], row["object_cap"])
            require(policy in POLICIES and (key, policy) not in trials, "Unexpected or repeated budget arm")
            require(row["interior_edit"] == int(partition == "holdout"), "Wrong edit geometry")
            require(row["cap_bytes"] == row["prior_full_bytes"] * policy[0] // 4, "Noncausal budget arithmetic")
            expected_fallback = 0 if row["admitted"] else row["full_total_bytes"]
            require(row["admitted"] in (0, 1) and row["fallback_read_bytes"] == expected_fallback and
                    row["total_read_bytes"] == row["comparison_read_bytes"] + expected_fallback,
                    "Unreconciled comparison and fallback")
            require(row["comparison_read_bytes"] <= row["cap_bytes"] + (SELECTOR_BYTES if row["admitted"] else 0),
                    "Read cap exceeded")
            trials[key, policy] = row
    expected = set(product((48, 256) if partition == "training" else (128,), (4096, 65536), (0, 1), OPERATIONS))
    require(set(reference) == expected and set(trials) == set(product(expected, POLICIES)), "Matrix coverage differs")
    for (key, policy), row in trials.items():
        current = reference[key]
        require(row["full_total_bytes"] == current["full_total_bytes"] and current["selector_read_bytes"] == SELECTOR_BYTES,
                "Complete-audit comparator differs")
        if row["admitted"]:
            require(row["comparison_read_bytes"] == current["image_read_bytes"] + SELECTOR_BYTES,
                    "Admitted comparison differs")
    for population, unit, packed in product((48, 256) if partition == "training" else (128,), (4096, 65536), (0, 1)):
        for earlier, later in zip(OPERATIONS, OPERATIONS[1:]):
            before = reference[population, unit, packed, earlier]
            require(all(trials[(population, unit, packed, later), p]["prior_full_bytes"] == before["full_audit_bytes"]
                        for p in POLICIES), "A later budget does not use the earlier full audit")
    return reference, trials, sha256(raw).hexdigest()


def scores(reference, trials):
    """Return comparable read totals, including actual wasted refusal reads."""
    results = []
    for quarters, object_cap in POLICIES:
        rows = [trials[key, (quarters, object_cap)] for key in reference]
        results.append({"quarters": quarters, "object_cap": object_cap,
                        "total_read_bytes": sum(r["total_read_bytes"] for r in rows),
                        "wasted_read_bytes": sum(r["comparison_read_bytes"] for r in rows if not r["admitted"]),
                        "admitted": sum(r["admitted"] for r in rows)})
    full = sum(r["full_total_bytes"] for r in reference.values())
    shadow = sum(r["image_read_bytes"] + SELECTOR_BYTES for r in reference.values())
    return results, full, shadow


def select_policy(results, full):
    """Freeze the best bounded training rule, or prefer full-only on a tie."""
    best = min(results, key=lambda r: (r["total_read_bytes"], r["wasted_read_bytes"], r["object_cap"], r["quarters"]))
    if best["total_read_bytes"] >= full:
        return {"kind": "full_only"}
    return {"kind": "bounded", "quarters": best["quarters"], "object_cap": best["object_cap"]}


def freeze_training(reference, trials, digest):
    """Bind the fixed training grid and selected policy to the exact log bytes."""
    results, full, _ = scores(reference, trials)
    return {"schema": 1, "training_log_sha256": digest, "policy": select_policy(results, full)}


def main():
    """Create an exclusive partition report and validate the training freeze."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("partition", choices=("training", "holdout"))
    parser.add_argument("log", type=Path)
    parser.add_argument("freeze", type=Path, help="new training receipt or existing frozen receipt")
    parser.add_argument("report", type=Path, help="new partition report")
    parser.add_argument("--training-log", type=Path, help="exact training log required for holdout")
    args = parser.parse_args()
    try:
        require(not args.report.exists(), "Report already exists")
        require((args.training_log is not None) == (args.partition == "holdout"),
                "Only holdout requires --training-log")
        reference, trials, digest = parse(args.log, args.partition)
        results, full, shadow = scores(reference, trials)
        if args.partition == "training":
            frozen = freeze_training(reference, trials, digest)
            with args.freeze.open("x", encoding="utf-8") as output:
                json.dump(frozen, output, indent=2)
                output.write("\n")
        else:
            frozen = json.loads(args.freeze.read_text(encoding="utf-8"))
            training = parse(args.training_log, "training")
            require(frozen == freeze_training(*training), "Frozen policy differs from the exact training log")
        policy = frozen["policy"]
        selected = full if policy["kind"] == "full_only" else next(r["total_read_bytes"] for r in results
            if (r["quarters"], r["object_cap"]) == (policy["quarters"], policy["object_cap"]))
        report = {"schema": 1, "partition": args.partition, "log_sha256": digest, "cases": len(reference),
                  "arms": len(trials), "frozen_policy": frozen, "full_only_read_bytes": full,
                  "unconstrained_shadow_read_bytes": shadow, "selected_read_bytes": selected, "policies": results,
                  "reference": list(reference.values()), "trials": list(trials.values())}
        with args.report.open("x", encoding="utf-8") as output:
            json.dump(report, output, indent=2)
            output.write("\n")
        print(f"{args.partition}: {len(reference)} cases, {len(trials)} arms; full={full}; unconstrained={shadow}; selected={selected}; frozen={policy}")
        for row in results:
            print(row)
    except (OSError, ValueError, KeyError, IndexError, StopIteration) as error:
        parser.exit(1, f"Ownership budget evaluation refused: {error}\n")


if __name__ == "__main__":
    main()
