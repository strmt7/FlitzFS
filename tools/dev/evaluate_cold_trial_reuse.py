"""Reconcile candidate-local exact cold-trial reuse against frozen stage receipts."""

import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path

from build_frozen_corpus import ROOT
from evaluate_advice_cadence import fields, require

COUNTERS = ("cold_trials", "cold_reused")


def rows(path, prefix):
    """Read only canonical deterministic or separately timed receipt rows."""
    return [fields(line) for line in path.read_text().splitlines() if line.startswith(prefix+" ")]


def old_fields(row):
    """Remove newly added advisory counters, not any selected or provider work."""
    return {key: value for key, value in row.items() if key not in COUNTERS}


def compare_arm(previous, before, after, expected=None):
    """Require exact old receipts and reconcile actual encoder-call difference."""
    require(previous == old_fields(before) == old_fields(after), "selected or provider receipt drift")
    if not previous["ready"]:
        require(not any(k in before or k in after for k in COUNTERS), "incomplete candidate trial receipt")
        return {}
    require(before["cold_reused"] == 0 and before["cold_trials"]-after["cold_trials"] == after["cold_reused"],
            "cold trial reuse arithmetic differs")
    require(0 <= after["cold_reused"] <= before["cold_trials"] and after["cold_trials"] >= 0,
            "invalid cold trial counters")
    if expected is not None:
        require((before["cold_trials"], after["cold_reused"]) == expected, "reuse differs from exact sampled record prices")
    return dict(base_trials=before["cold_trials"], candidate_trials=after["cold_trials"], reused=after["cold_reused"])


def frozen_large_sample_references():
    """Return the actual large-stage receipts and exact selected sample records."""
    evidence = ROOT/"docs/evidence"
    prior = json.loads((evidence/"cloud-cold-protected-byte-sampling-2026-12-05.json").read_text())
    shadow = json.loads((evidence/"cloud-cold-sampling-shadow-2026-12-05.json").read_text())
    stages = {f["name"]: [a["after"] for a in f["arms"]] for f in prior["actual"]["comparison"]["reports"]}
    sections = [(v, shadow["selected_record_columns"], shadow["selected_object_domain_base"])
                for v in shadow["report"].values()]
    sections.append((prior["confirmation"], prior["selected_record_columns"], prior["selected_object_domain_base"]))
    samples = {}
    for section, columns, domain in sections:
        obj, logical, stored, cold = (columns.index(k) for k in ("object_delta", "logical", "stored", "cold"))
        for f in section["reports"]:
            for a in f["arms"]:
                records = a["record_rows"]
                indices = sorted({i for i, _ in a["policies"]["byte"]["slots"]})
                samples[(f["name"], a["summary"]["arm"])] = [
                    dict(ordinal=i, object=domain+records[i][obj], logical=records[i][logical],
                         old=records[i][stored], cold=records[i][cold]) for i in indices]
    return stages, samples


def frozen_references():
    """Recover exact previous stage fields and independent per-sample no-gain counts."""
    stages, samples = frozen_large_sample_references()
    small = json.loads((ROOT/"docs/evidence/cloud-cold-allocation-screen-2026-12-05.json").read_text())
    previous = {"large": stages, "small": {f["name"]: f["arms"] for f in small["integrated_stage_only"]["reports"]}}
    expected = {}
    for name, arms in stages.items():
        for a in arms:
            sampled = [r for r in samples[(name, a["arm"])] if r["old"] > 16]
            expected[(name, a["arm"])] = (a["data_records"]+len(sampled), sum(r["old"] == r["cold"] for r in sampled))
    return previous, expected


def evaluate(baseline, candidate):
    """Compare every frozen large/small arm and retain measured timing separately."""
    previous, expected = frozen_references()
    result = {}
    for group, reports in previous.items():
        totals, timing, receipts = Counter(), Counter(), []
        for name, prior in sorted(reports.items()):
            left, right = baseline/group/name, candidate/group/name
            before, after = rows(left, "cold_stage"), rows(right, "cold_stage")
            require(len(prior) == len(before) == len(after) == 2, "missing actual stage arms")
            clocks = [{r["arm"]: r for r in rows(p, "cold_stage_time")} for p in (left, right)]
            require(clocks[0].keys() == clocks[1].keys(), "changed timed arm inventory")
            hashes = [sha256(p.read_bytes()).hexdigest() for p in (left, right)]
            for old, b, a in zip(prior, before, after):
                counts = compare_arm(old, b, a, expected.get((name, old["arm"])) if group == "large" else None)
                totals.update(counts)
                totals.update(arms=1, funded=old["funded"], published=old["published"])
                item = dict(name=name, arm=old["arm"], hashes=hashes, **counts)
                if old["arm"] in clocks[0]:
                    x, y = [c[old["arm"]] for c in clocks]
                    require(x["ticks_per_second"] == y["ticks_per_second"] > 0, "changed process clock")
                    label = "published" if old["published"] else "declined"
                    item.update(cpu_ticks=[x["cpu_ticks"], y["cpu_ticks"]], wall_ns=[x["wall_ns"], y["wall_ns"]],
                                ticks_per_second=x["ticks_per_second"])
                    timing.update({label+"_base_cpu_ticks": x["cpu_ticks"], label+"_candidate_cpu_ticks": y["cpu_ticks"],
                                   label+"_count": 1, label+"_faster": int(y["cpu_ticks"] < x["cpu_ticks"])})
                receipts.append(item)
        result[group] = dict(totals=totals, receipts=receipts, timing=timing)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    args = parser.parse_args()
    print(json.dumps(evaluate(args.baseline, args.candidate), indent=2))


if __name__ == "__main__":
    main()
