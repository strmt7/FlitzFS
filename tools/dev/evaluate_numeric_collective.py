"""Reconcile the frozen numerical collective profile with actual protected layout receipts."""

import argparse
import hashlib
import json
from pathlib import Path
import re

from evaluate_advice_cadence import fields, require

COHORTS = ("calibrated", "sparse", "quantized", "mixed")
UNITS = (4096, 65536)
INDEPENDENT = ("independent_preserved", "independent_level_3", "independent_level_9", "cold_only")
COLLECTIVE = ("group_only", "cold_then_group", "group_then_cold")
ARMS = INDEPENDENT + COLLECTIVE
PAIR_METHODS = ("aligned", "xor", "sparse_xor", "delta", "prefix")
RECORD_METHODS = ("ordinary", "aligned", "anchor", "xor", "delta", "sparse_xor", "prefix", "slice", "base")


def keyed(rows, key):
    """Index complete rows without silently merging duplicate keys."""
    result = {}
    for row in rows:
        label = tuple(row[k] for k in key) if len(key) > 1 else row[key[0]]
        require(label not in result, f"duplicate profile key {label}")
        result[label] = row
    return result


def read_profile(raw, cohort, unit, related):
    """Return one checked receipt; all sizes include the actual selected head."""
    lines = raw.decode("utf-8").splitlines()
    require(lines and re.fullmatch(r"PASS: \d+ automatic group maintenance checks; 0 injected publication cases; "
                                  r"model resource observations; memory CPU only", lines[-1]), "missing successful CPU verification")
    rows = {}
    for line in lines[:-1]:
        label = line.split()[0]
        rows.setdefault(label, []).append(fields(line))
    header, = rows["numeric_collective"]
    require(header == dict(cohort=cohort, unit=unit, related=int(related), files=8, extents_per_file=2,
                           seed_version=1, cold_planes=1), "incorrect frozen fixture")
    layout = keyed(rows["protected_layout"], ("arm",))
    require(set(layout) == set(ARMS), "missing protected layout arm")
    records = keyed(rows["numeric_records"], ("arm", "method"))
    require(all(a in ARMS and m in RECORD_METHODS for a, m in records), "unknown selected record type")
    record_mix = {}
    for arm, row in layout.items():
        mix = {m: records[arm, m] for m in RECORD_METHODS if (arm, m) in records}
        require(all(r["objects"] > 0 and r["mirrored_stored_bytes"] >= 0 for r in mix.values()),
                "invalid record count or stored size")
        require(sum(r["mirrored_stored_bytes"] for r in mix.values()) == row["mirrored_data_object_bytes"],
                "data record charges do not reconcile")
        require(sum(r["objects"] for r in mix.values()) <= row["objects"], "data object counts exceed full image")
        require(row["image_bytes"] == row["mirrored_data_object_bytes"] + row["mirrored_metadata_object_bytes"]
                + row["record_index_and_padding_bytes"], "protected image total does not reconcile")
        require(row["image_bytes"] % unit == row["selector_bytes"] % unit == 0, "misaligned complete allocation")
        member_count = sum(r["objects"] for m, r in mix.items() if m not in ("ordinary", "base"))
        require(member_count + mix.get("ordinary", {}).get("objects", 0) == 16, "lost logical extents")
        require(bool(member_count) == (related and arm in COLLECTIVE) and bool(member_count) == ("base" in mix),
                "unexpected group selection or missing base")
        record_mix[arm] = {m: [r["objects"], r["mirrored_stored_bytes"]] for m, r in mix.items()}
    pairs = keyed(rows["numeric_pair"], ("file", "block", "method"))
    expected = {(i, b, m) for i in range(1, 8) if cohort != "mixed" or i != 4
                for b in range(2) for m in PAIR_METHODS}
    require(set(pairs) == expected, "incomplete fixed pair portfolio")
    require(all(0 <= r["frame_bytes"] < 65536 and r["exact"] in (0, 1) and bool(r["frame_bytes"]) == bool(r["exact"])
                for r in pairs.values()), "inconsistent pair decode or size")
    trials = {m: [r["frame_bytes"] for key, r in sorted(pairs.items()) if key[2] == m] for m in PAIR_METHODS}
    cold = keyed(rows["cold_order"], ("arm",))
    require(set(cold) == {"cold_only", "cold_then_group", "group_then_cold"}, "missing order comparison")
    for arm, r in cold.items():
        require(r["cpu_exact"] == 1 and r["settled"] == layout[arm]["image_bytes"]
                and r["selector"] == layout[arm]["selector_bytes"], "cold arm did not verify or reconcile")
        if arm != "cold_then_group":
            require(r["selected"] == 1, "cold image not selected")
    reencode = keyed(rows["independent_reencode"], ("level",))
    require(set(reencode) == {3, 9}, "missing strong independent controls")
    for level, r in reencode.items():
        arm = f"independent_level_{level}"
        require(r["cpu_exact"] == 1 and r["image_bytes"] == layout[arm]["image_bytes"]
                and r["selector_bytes"] == layout[arm]["selector_bytes"], "independent image mismatch")
    group, = rows["similarity_packing"]
    require(group["cpu_exact"] == group["retained_snapshot_exact"] == 1 and group["idle_io"] == 0
            and group["input_bytes"] == 8 * 2 * 65536 and group["files"] == 8, "unverified group profile")
    require(group["after_compacted"] == layout["group_only"]["image_bytes"]
            and group["before_compacted"] == layout["independent_preserved"]["image_bytes"]
            and group["selector_bytes"] == layout["group_only"]["selector_bytes"], "group layout mismatch")
    require(group["members"] == sum(r[0] for m, r in record_mix["group_only"].items() if m not in ("ordinary", "base")),
            "group member accounting mismatch")
    totals = {arm: r["image_bytes"] + r["selector_bytes"] for arm, r in layout.items()}
    baseline = min(totals[k] for k in INDEPENDENT)
    best = min(totals[k] for k in COLLECTIVE)
    require(best < baseline if related else best == baseline, "collective quality regression")
    return dict(cohort=cohort, unit=unit, related=related, source_sha256=hashlib.sha256(raw).hexdigest(),
                total_bytes=totals, independent_best=baseline, collective_best=best, saving=baseline-best,
                records=record_mix, pair_frames=trials, cold_order=cold, group=group,
                independent_reencode=reencode, layout=layout)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path)
    args = parser.parse_args()
    reports = [read_profile((args.logs / f"{cohort}-{unit}-{'related' if related else 'unrelated'}.log").read_bytes(),
                            cohort, unit, related)
               for cohort in COHORTS for unit in UNITS for related in (True, False)]
    print(json.dumps(dict(schema=1, reports=reports), indent=2))


if __name__ == "__main__":
    main()
