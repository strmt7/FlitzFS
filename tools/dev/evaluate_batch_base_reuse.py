"""Reconcile output-funded batch base reuse with identical selected images."""

import argparse
from collections import Counter
import json
from pathlib import Path

from evaluate_advice_cadence import require
from evaluate_numeric_collective import UNITS
from evaluate_ordinal_controller import read_arm
from evaluate_ordinal_read_trace import read_traces

RANGE_COUNTERS = ("range_read_bytes", "range_read_calls")


def compare_traces(before, after, relation):
    """Only an admitted related batch can reduce provider range work."""
    require(before.keys() == after.keys(), "changed read trace matrix")
    savings = {}
    for key, old in before.items():
        new = after[key]
        arm, mode, trace = key
        if mode != "batch" or arm == "cold_only" or relation == "unrelated":
            require(old == new, f"changed independent or non-batch control {key}")
        else:
            require(old.keys() == new.keys()
                    and all(old[k] == new[k] for k in old if k not in RANGE_COUNTERS),
                    f"changed batch scope or admission {key}")
            require(all(old[k] >= new[k] for k in RANGE_COUNTERS),
                    f"batch provider regression {key}")
        savings["/".join(key)] = {k: old[k]-new[k] for k in RANGE_COUNTERS}
    return savings


def evaluate(before, after):
    """Compare the complete frozen trace matrix and its actual selected images."""
    reports = []
    aggregate = {}
    for cohort in ("quantized", "stride8", "crossed"):
        for unit in UNITS:
            for relation in ("related", "unrelated"):
                for policy in ("default", "ordinal"):
                    name = f"{cohort}-{unit}-{relation}-{policy}.log"
                    raws = [(directory/name).read_bytes() for directory in (before, after)]
                    profiles = [read_arm(raw, cohort, relation, unit, policy == "ordinal")
                                for raw in raws]
                    hashes = [p.pop("sha256") for p in profiles]
                    for profile in profiles:
                        profile["group"].pop("work_ns")
                    require(profiles[0] == profiles[1], f"changed selected image profile {name}")
                    delta = compare_traces(*(read_traces(raw) for raw in raws), relation)
                    if relation == "related":
                        for key, value in delta.items():
                            aggregate.setdefault(policy+"/"+key, Counter()).update(value)
                    reports.append(dict(cohort=cohort, unit=unit, relation=relation,
                                        policy=policy, hashes=hashes, savings=delta))
    return dict(schema=1, profiles=reports, related_savings=aggregate)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    args = parser.parse_args()
    print(json.dumps(evaluate(args.before, args.after), indent=2))


if __name__ == "__main__":
    main()
