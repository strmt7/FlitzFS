"""Reconcile actual sampled winning-frame capacities and bounded retention models."""

import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path

from evaluate_advice_cadence import fields, require
from evaluate_cold_trial_reuse import frozen_large_sample_references

CAPS = (65536, 131072, 262144)
SLOTS = (8, 16)


def price_cache(wins, slots, cap, slot_bytes):
    """First-fit exact vector capacity plus fixed slot-control charge."""
    require(slots > 0 and slot_bytes > 0 and cap > 0 and all(r["actual_capacity"] > 0 for r in wins),
            "invalid capacity model")
    charge, kept = slots*slot_bytes, []
    require(charge <= cap, "control alone exceeds the memory grant")
    for r in wins:
        if len(kept) < slots and charge+r["actual_capacity"] <= cap:
            kept.append(r)
            charge += r["actual_capacity"]
    return kept, dict(retained=len(kept), logical=sum(r["logical"] for r in kept),
                      capacity=charge-slots*slot_bytes, peak=charge)


def validate_arm(summary, complete, records, selected, expected):
    """Require exact source/sample price closure and actual bounded cache readback."""
    for key in ("arm", "unit", "original", "shadow", "data_records", "grouped_records", "rank_samples", "byte_admit"):
        require(summary[key] == selected[key], f"selected capacity source drift: {key}")
    require(summary["exact"] == complete["exact"] == 1 and
            len(records) == len(expected) == selected["byte_unique"] == complete["unique"], "incomplete sample inventory")
    wins = []
    for row, old in zip(records, expected):
        require(all(row[k] == old[k] for k in old), "selected sample identity or price drift")
        if row["cold"] < row["old"]:
            require(row["winning_payload"] == row["cold"] <= row["actual_capacity"], "invalid winning frame capacity")
            wins.append(row)
        else:
            require(not row["actual_capacity"] and not row["winning_payload"] and not row["retained"],
                    "no-gain sample retained payload")
    require((complete["wins"], complete["payload"], complete["capacity"]) ==
            (len(wins), sum(r["winning_payload"] for r in wins), sum(r["actual_capacity"] for r in wins)),
            "winning sample totals differ")
    require(summary["control_bytes"] == 8*summary["slot_bytes"] and summary["cap"] == 131072 and
            0 <= complete["encoder_peak"] <= 16*1024*1024 and 0 <= complete["decoder_peak"] <= 2*1024*1024,
            "unexpected actual test-only memory cap")
    models = {}
    for slots in SLOTS:
        for cap in CAPS:
            kept, priced = price_cache(wins, slots, cap, summary["slot_bytes"])
            if (slots, cap) == (8, summary["cap"]):
                require(kept == [r for r in wins if r["retained"]] and
                        (complete["retained"], complete["retained_logical"], complete["peak"]) ==
                        (priced["retained"], priced["logical"], priced["peak"]), "actual cache receipt differs")
            models[f"{cap}/{slots}"] = priced
    return wins, models


def evaluate(directory):
    """Bind the 76 published selections; report actual capacity and finite models."""
    stages, samples = frozen_large_sample_references()
    names = [name for name, arms in stages.items() if any(r["published"] for r in arms)]
    require({p.name for p in directory.glob("*.log")} == set(names), "capacity profile inventory differs")
    totals, models, reports = Counter(), {}, []
    for name in sorted(names):
        path = directory/name
        lines = path.read_text().splitlines()
        require(lines and lines[-1].startswith("cold_success_profile_complete retained_exact=1 selected_exact=1 ") and
                sum(l.startswith("cold_success_profile_complete ") for l in lines) == 1,
                "missing or repeated retained/selected verification")
        require(fields(lines[-1])["published"] == stages[name][1]["groups"], "ordinary grouping receipt differs")
        arms, summary, records = [], None, []
        for line in lines:
            if line.startswith("cold_success_shadow "):
                require(summary is None and len(arms) < 2, "unexpected sample header")
                summary, records = fields(line), []
            elif line.startswith("cold_success_sample "):
                require(summary is not None, "sample without header")
                records.append(fields(line))
            elif line.startswith("cold_success_complete "):
                require(summary is not None and len(arms) < 2, "unexpected sample completion")
                complete = fields(line)
                selected = stages[name][len(arms)]
                wins, priced = validate_arm(summary, complete, records, selected, samples[(name, summary["arm"])])
                if selected["published"]:
                    totals.update(published=1, wins=len(wins), logical=sum(r["logical"] for r in wins),
                                  payload=complete["payload"], capacity=complete["capacity"])
                    for key, value in priced.items():
                        aggregate = models.setdefault(key, Counter())
                        aggregate.update({k: value[k] for k in ("retained", "logical", "capacity")})
                        aggregate["peak_max"] = max(aggregate["peak_max"], value["peak"])
                arms.append(dict(summary=summary, complete=complete, samples=records,
                                 actual_published=selected["published"], models=priced))
                summary = None
        require(summary is None and len(arms) == 2, "missing independent/grouped capacity arms")
        reports.append(dict(name=name, sha256=sha256(path.read_bytes()).hexdigest(), arms=arms))
    return dict(schema=1, totals=totals, models=models, reports=reports)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    print(json.dumps(evaluate(parser.parse_args().directory), indent=2))


if __name__ == "__main__":
    main()
