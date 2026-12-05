"""Compare actual selected-image provider reads under a fixed numerical workload."""

import argparse
from collections import Counter
import json
from pathlib import Path

from evaluate_advice_cadence import fields, require
from evaluate_numeric_collective import UNITS, keyed
from evaluate_ordinal_controller import read_arm, compare

ARMS = ("cold_only", "group_then_cold")
MODES = ("direct", "batch", "retained")
TRACES = {"whole": (8, 1048576), "hot": (256, 32768),
          "same_block": (256, 32768), "interleaved": (256, 32768)}
COUNTERS = ("open_read_bytes", "open_read_calls", "open_fences",
            "range_read_bytes", "range_read_calls")


def read_traces(raw):
    """Require the complete, exact, read-only trace matrix for one image profile."""
    rows = keyed([fields(line) for line in raw.decode("utf-8").splitlines()
                  if line.startswith("read_trace ")], ("arm", "mode", "trace"))
    require(set(rows) == {(a, m, t) for a in ARMS for m in MODES for t in TRACES},
            "missing or unexpected read trace")
    for (_, _, trace), row in rows.items():
        require((row["requests"], row["logical_bytes"]) == TRACES[trace],
                "logical workload differs")
        require(row["exact"] == 1 and not any(row[k] for k in
                ("open_write_bytes", "range_write_bytes", "range_fences")),
                "read trace changed image or data")
        require(all(isinstance(row[k], int) and row[k] >= 0 for k in COUNTERS),
                "invalid provider charge")
    return rows


def evaluate(logs, baseline=None):
    """Reconcile prior image profiles, matched policy controls and measured read deltas."""
    profiles = []
    aggregate = {}
    for cohort in ("quantized", "stride8", "crossed"):
        for unit in UNITS:
            for relation in ("related", "unrelated"):
                arms, traces = [], []
                for policy in ("default", "ordinal"):
                    name = f"{cohort}-{unit}-{relation}-{policy}.log"
                    raw = (logs/name).read_bytes()
                    arm = read_arm(raw, cohort, relation, unit, policy == "ordinal")
                    if baseline:
                        prior = read_arm((baseline/name).read_bytes(), cohort, relation,
                                         unit, policy == "ordinal")
                        for obj in (arm, prior):
                            obj.pop("sha256")
                            obj["group"].pop("work_ns")
                        require(arm == prior, "read instrumentation changed prior image profile")
                    arms.append(arm)
                    traces.append(read_traces(raw))
                sizes = compare(*arms, relation)["saving"]
                rows = []
                for key, default in traces[0].items():
                    selected = traces[1][key]
                    arm, mode, trace = key
                    if arm == "cold_only" or relation == "unrelated":
                        require(default == selected, "read control changed")
                    delta = {k: selected[k]-default[k] for k in COUNTERS}
                    if relation == "related":
                        aggregate.setdefault("/".join(key), Counter()).update(delta)
                    rows.append(dict(default=default, ordinal=selected, delta=delta))
                profiles.append(dict(cohort=cohort, unit=unit, relation=relation,
                                     size_savings=sizes, rows=rows))
    return dict(schema=1, prior_profile_checked=bool(baseline),
                related_aggregate_delta=aggregate, profiles=profiles)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path)
    parser.add_argument("--baseline", type=Path)
    args = parser.parse_args()
    print(json.dumps(evaluate(args.logs, args.baseline), indent=2))


if __name__ == "__main__":
    main()
