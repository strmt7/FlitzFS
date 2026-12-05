"""Reconcile fixed ordinal-lane nomination shadows and exact pair-cost receipts."""

import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path

from evaluate_advice_cadence import fields, require
from evaluate_numeric_collective import COHORTS, keyed
from evaluate_base_plane_shadow import NAMED

TRAINING = tuple((c, r) for c in COHORTS for r in ("related", "unrelated"))
HOLDOUT = tuple((c, r) for c in ("stride8", "crossed") for r in ("related", "unrelated"))
HOLDOUT += (("degenerate", "unrelated"), ("reordered", "unrelated"))
PUBLIC = tuple((c, "named") for c in NAMED)


def read_profile(raw, cohort, relation):
    """Validate the complete unordered pair matrix, excluding exact duplicates from recall."""
    lines = raw.decode("utf-8").splitlines()
    require(lines and lines[0].startswith("lane_shadow "), "missing frozen lane profile header")
    header = fields(lines[0])
    n = header["extents"]
    require(header == dict(cohort=cohort, relation=relation, extents=n, grid=1)
            and (2 <= n <= 64 if relation == "named" else n == 16), "incorrect frozen scope")
    require(lines[-1] == f"PASS lane_shadow extents={n} pairs={n*(n-1)//2} exact=1", "missing checked pair receipt")
    rows = {}
    for line in lines[1:-1]:
        rows.setdefault(line.split()[0], []).append(fields(line))
    require(set(rows) == {"lane_extent", "lane_pair"}, "unexpected profile rows")
    extents = keyed(rows["lane_extent"], ("index",))
    pairs = keyed(rows["lane_pair"], ("a", "b"))
    require(set(extents) == set(range(n)) and set(pairs) == {(a, b) for a in range(n) for b in range(a+1, n)},
            "incomplete unordered pair matrix")
    require(all(0 <= r["accepted"] <= 24 and 0 < r["independent"] <= 65560
                and 0 < r["base"] <= 65544 and 0 < r["representative"] <= 152
                for r in extents.values()), "invalid extent record charges")
    counts = Counter()
    new_fanout, lane_fanout = Counter(), Counter()
    for (a, b), r in pairs.items():
        r["saving4"], r["saving64"] = int(r["saving4"]), int(r["saving64"])
        require(all(r[k] in (0, 1) for k in ("intended", "duplicate", "exact"))
                and 0 <= r["modular"] <= 4 and 0 <= r["positional"] <= 8
                and 0 <= r["lane"] <= min(extents[a]["accepted"], extents[b]["accepted"])
                and 0 <= r["lane_pairs"] <= min(36, r["lane"]*(r["lane"]-1)//2)
                and 0 <= r["delta_frame"] < 65536 and bool(r["delta_frame"]) == bool(r["exact"])
                and 0 <= r["delta_stored"] <= r["delta_frame"]+24
                and bool(r["delta_stored"]) == bool(r["exact"]), "invalid checked pair fields")
        require(r["independent4"] > 0 and r["independent64"] > 0 and r["independent4"] % 4096 == 0
                and r["independent64"] % 65536 == 0 and r["saving4"] % 4096 == 0 and r["saving64"] % 65536 == 0
                and (r["exact"] or r["saving4"] == r["saving64"] == 0), "inconsistent protected pair price")
        counts["pairs"] += 1
        counts["duplicates"] += r["duplicate"]
        if r["duplicate"]:
            continue
        old = bool(r["modular"] or r["shifted"] or r["positional"])
        lane = bool(r["lane_pairs"])
        profitable = r["saving4"] > 0 or r["saving64"] > 0
        counts["intended"] += r["intended"]
        counts["profitable"] += profitable
        counts["old_profitable"] += old and profitable
        counts["lane_profitable"] += lane and profitable
        counts["new_profitable"] += lane and not old and profitable
        counts["new_unprofitable"] += lane and not old and not profitable
        counts["lane_nonintent"] += lane and not r["intended"]
        counts["new_profitable4"] += lane and not old and r["saving4"] > 0
        counts["new_profitable64"] += lane and not old and r["saving64"] > 0
        if lane:
            lane_fanout.update((a, b))
            if not old:
                new_fanout.update((a, b))
    return dict(cohort=cohort, relation=relation, extents=n, log_sha256=hashlib.sha256(raw).hexdigest(),
                counts=dict(counts), maximum_new_fanout=max(new_fanout.values(), default=0),
                maximum_lane_fanout=max(lane_fanout.values(), default=0))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path)
    args = parser.parse_args()
    groups = {}
    for name, matrix in (("training", TRAINING), ("holdout", HOLDOUT), ("public", PUBLIC)):
        reports = [read_profile((args.logs/f"{c}-{r}.log").read_bytes(), c, r) for c, r in matrix]
        total = Counter()
        for report in reports:
            total.update(report["counts"])
        groups[name] = dict(total=dict(total), reports=reports)
    require(groups["training"]["total"]["new_profitable"] == 46, "frozen training selection changed")
    # This remains a shadow, not product adoption. Keep unfavorable results.
    print(json.dumps(dict(schema=1, groups=groups), indent=2))


if __name__ == "__main__":
    main()
