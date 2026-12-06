"""Validate actual fixed-membership prefix recoding and matched read receipts."""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path

from build_frozen_corpus import ROOT
from evaluate_advice_cadence import fields, require


def validate_arm(summary, reads, timing, prior=None):
    """Check exact allocation, unchanged membership, and complete read pairs."""
    wins = summary["wins"]
    require(summary["exact"] == 1 and summary["unit"] in (4096, 65536) and
            0 <= wins <= summary["trials"] <= summary["members"] and
            0 < summary["actual"] == summary["predicted"] <= summary["baseline"] and
            bool(summary["stored_saved"]) == bool(wins), "settled prefix price differs")
    expected_capability = max(summary["capability_before"], 8) if wins else summary["capability_before"]
    require(summary["capability_after"] == expected_capability and
            bool(summary["private_writes"]) == bool(wins) == bool(summary["private_fences"]),
            "settled prefix capability or private write receipt differs")
    if not wins:
        require(summary["actual"] == summary["baseline"], "unchanged image repriced")
    if prior:
        for a, b in (("arm", "arm"), ("unit", "unit"), ("bases", "groups"), ("packed", "packed"),
                     ("members", "members"), ("packed_members", "packed_members"), ("baseline", "actual_end"),
                     ("actual", "control_end"), ("wins", "control_wins")):
            require(summary[a] == prior[b], f"prior selected {a} differs")
        require(summary["stored_saved"] == prior["actual_stored"] - prior["control_stored"],
                "prior same-base control stored saving differs")
    expected = {(arm, mode, trace) for arm in ("baseline", "recoded") for mode in ("direct", "batch")
                for trace in ("whole", "short")} if wins else set()
    require(len(reads) == len(expected) and {(r["arm"], r["mode"], r["trace"]) for r in reads} == expected,
            "incomplete read pairs")
    for r in reads:
        require(r["exact"] == 1 and r["requests"] == wins * (8 if r["trace"] == "short" else 1) and
                r["ticks"] >= 0 and r["ticks_per_second"] > 0 and r["read_bytes"] > 0 and r["read_calls"] > 0,
                "invalid read receipt")
    require(0 <= timing["trial_ticks"] <= timing["total_ticks"] and timing["ticks_per_second"] > 0,
            "invalid process clock")


def evaluate(directory, expected):
    """Load exact profile set, two arms and read measurements with independent timing."""
    require({p.name for p in directory.glob("*.log")} == set(expected), "settled prefix profile inventory differs")
    reports = []; totals = {str(u): Counter() for u in (4096, 65536)}
    reads_total = {}
    for name, prior in sorted(expected.items()):
        p = directory / name; lines = p.read_text().splitlines()
        require(lines and lines[-1].startswith("settled_prefix_complete retained_exact=1 selected_exact=1 ") and
                sum(l.startswith("settled_prefix_complete ") for l in lines) == 1, "retained readback missing")
        arms = []; reads = []; summary = None
        for line in lines[:-1]:
            if line.startswith("settled_prefix_read "):
                require(summary is None, "read receipt out of order"); reads.append(fields(line))
            elif line.startswith("settled_prefix arm="):
                require(summary is None and len(arms) < 2, "duplicate selected arm"); summary = fields(line)
            elif line.startswith("settled_prefix_cpu "):
                require(summary is not None, "orphan timing")
                timing = fields(line)
                require(summary["arm"] == ("independent", "grouped")[len(arms)] and
                        summary["unit"] == int(name.removesuffix(".log").rsplit("-", 1)[1]),
                        "selected arm identity differs")
                validate_arm(summary, reads, timing, prior[len(arms)] if prior else None)
                if summary["arm"] == "grouped":
                    totals[str(summary["unit"])].update({k: summary[k] for k in
                        ("bases", "packed", "members", "packed_members", "trials", "wins", "stored_saved",
                         "baseline", "actual", "private_writes", "private_fences")})
                    for r in reads:
                        key = "/".join(str(v) for v in (summary["unit"], r["arm"], r["mode"], r["trace"]))
                        reads_total.setdefault(key, Counter()).update({k:r[k] for k in ("requests", "read_bytes", "read_calls", "ticks")})
                arms.append(dict(summary=summary, reads=reads, timing=timing)); summary = None; reads = []
            else:
                raise ValueError("unrecognized settled prefix receipt")
        require(len(arms) == 2 and summary is None and not reads, "incomplete selected arms")
        reports.append(dict(name=name, sha256=sha256(p.read_bytes()).hexdigest(), arms=arms))
    return dict(totals=totals, reads_total=reads_total, reports=reports)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path); parser.add_argument("holdout", type=Path); args = parser.parse_args()
    source = json.loads((ROOT / "docs/evidence/cloud-group-outer-price-2026-12-06.json").read_text())
    expected = {r["name"]: [a["summary"] for a in r["arms"]] for category in source["report"].values() for r in category["reports"]}
    holdout = {f"{order}-{unit}.log": None for order in ("version-major", "family-major") for unit in (4096, 65536)}
    print(json.dumps(dict(prior=evaluate(args.prior, expected), holdout=evaluate(args.holdout, holdout)), indent=2))


if __name__ == "__main__":
    main()
