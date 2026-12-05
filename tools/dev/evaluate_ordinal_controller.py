"""Check the explicit ordinal current-window policy against the complete default controller."""

import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re

from evaluate_advice_cadence import fields, require
from evaluate_numeric_collective import ARMS, INDEPENDENT, COLLECTIVE, RECORD_METHODS, UNITS, keyed
from evaluate_numeric_lane import TRAINING, HOLDOUT, PUBLIC


def read_arm(raw, cohort, relation, unit, enabled):
    """Reconcile one selected image/profile, with its actual optional grant."""
    lines = raw.decode("utf-8").splitlines()
    require(lines and re.fullmatch(r"PASS: \d+ automatic group maintenance checks; 0 injected publication cases; "
                                  r"model resource observations; memory CPU only", lines[-1]), "missing CPU verification")
    rows = {}
    for line in lines[:-1]:
        rows.setdefault(line.split()[0], []).append(fields(line))
    if relation == "named":
        header, = rows["named_ordinal"]
        require(header["unit"] == unit and header["files"] > 0, "incorrect named scope")
    else:
        header, = rows["numeric_collective"]
        require(header["cohort"] == cohort and header["unit"] == unit
                and header["related"] == int(relation == "related"), "incorrect numeric scope")
    layout = keyed(rows["protected_layout"], ("arm",))
    require(set(layout) == set(ARMS), "incomplete protected layout")
    records = keyed(rows["numeric_records"], ("arm", "method"))
    require(all(a in ARMS and m in RECORD_METHODS for a, m in records), "unknown record method")
    totals = {}
    for arm, r in layout.items():
        mix = [v for (a, _), v in records.items() if a == arm]
        require(sum(v["mirrored_stored_bytes"] for v in mix) == r["mirrored_data_object_bytes"]
                and r["image_bytes"] == r["mirrored_data_object_bytes"] + r["mirrored_metadata_object_bytes"]
                + r["record_index_and_padding_bytes"], "record and protected totals do not reconcile")
        totals[arm] = r["image_bytes"] + r["selector_bytes"]
        require(totals[arm] % unit == 0, "inconsistent protected geometry")
    ordinal = keyed(rows["ordinal_controller"], ("arm",))
    require(set(ordinal) == {"cold_then_group", "group_only"}, "incomplete controller grant receipt")
    for r in ordinal.values():
        require(r["enabled"] == int(enabled) and 0 <= r["peak_samples"] <= r["peak_grant"] <= 128
                and bool(r["peak_grant"]) == bool(r["peak_granted_bytes"])
                and r["published"] <= r["attempted"], "incorrect ordinal grant")
        if not enabled:
            require(not any(r[k] for k in ("samples", "postings", "nominations", "peak_samples",
                                           "peak_grant", "peak_granted_bytes")), "default admitted lane hints")
    group, = rows["similarity_packing"]
    require(group["cpu_exact"] == group["retained_snapshot_exact"] == 1 and group["idle_io"] == 0
            and group["after_compacted"] == layout["group_only"]["image_bytes"]
            and group["before_compacted"] == layout["independent_preserved"]["image_bytes"]
            and group["attempts"] == ordinal["group_only"]["attempted"], "incorrect group result")
    require(group["members"] == sum(r["objects"] for (a, m), r in records.items()
            if a == "group_only" and m not in ("ordinary", "base")), "group member charge mismatch")
    cold = keyed(rows["cold_order"], ("arm",))
    require(set(cold) == {"cold_only", "cold_then_group", "group_then_cold"}, "incomplete verified cold order")
    for arm, r in cold.items():
        require(r["cpu_exact"] == 1 and r["settled"] == layout[arm]["image_bytes"]
                and r["selector"] == layout[arm]["selector_bytes"], "cold order mismatch")
        if arm == "cold_then_group":
            require(r["groups"] == ordinal[arm]["published"], "cold group count differs")
        else:
            require(r["selected"] == 1, "cold rewrite not selected")
    independent = keyed(rows["independent_reencode"], ("level",))
    require(set(independent) == {3, 9} and all(r["cpu_exact"] == 1 for r in independent.values()),
            "missing verified independent reencoding")
    return dict(sha256=hashlib.sha256(raw).hexdigest(), header=header, totals=totals, layout=layout,
                records=rows["numeric_records"], ordinal=ordinal, group=group, cold=cold,
                independent=rows["independent_reencode"], pairs=rows.get("numeric_pair", []))


def compare(default, selected, relation):
    """Preserve controls and report complete size, work and range differences."""
    require(default["header"] == selected["header"] and default["pairs"] == selected["pairs"],
            "different underlying cohort or pair data")
    require(all(default["layout"][a] == selected["layout"][a] for a in INDEPENDENT)
            and default["independent"] == selected["independent"]
            and default["cold"]["cold_only"] == selected["cold"]["cold_only"], "changed independent control")
    saving = {a: default["totals"][a]-selected["totals"][a] for a in COLLECTIVE}
    require(all(v >= 0 for v in saving.values()), "collective order size regression")
    work = {k: selected["group"][k]-default["group"][k] for k in
            ("maintenance_read_bytes", "maintenance_read_calls", "maintenance_write_bytes", "attempts", "members")}
    range_delta = {a: selected["cold"][a]["range_read_bytes"]-default["cold"][a]["range_read_bytes"]
                   for a in ("cold_then_group", "group_then_cold")}
    if relation != "related":
        require(default["layout"] == selected["layout"] and default["records"] == selected["records"]
                and default["cold"] == selected["cold"]
                and {k: v for k, v in default["group"].items() if k != "work_ns"}
                == {k: v for k, v in selected["group"].items() if k != "work_ns"}
                and all(r["nominations"] == 0 for r in selected["ordinal"].values()),
                "unrelated/public control changed selected bytes or provider work")
    return dict(saving=saving, group_work_delta=work, short_range_read_delta=range_delta)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path)
    args = parser.parse_args()
    reports = []
    for split, matrix in (("training", TRAINING), ("holdout", HOLDOUT), ("public", PUBLIC)):
        for cohort, relation in matrix:
            for unit in UNITS:
                arms = [read_arm((args.logs/f"{cohort}-{unit}-{relation}-{name}.log").read_bytes(),
                                 cohort, relation, unit, enabled)
                        for name, enabled in (("default", False), ("ordinal", True))]
                delta = compare(*arms, relation)
                for arm in arms:
                    del arm["pairs"]  # Exact pair rows were compared; hashes bind the full logs.
                reports.append(dict(split=split, cohort=cohort, relation=relation, unit=unit,
                                    default=arms[0], ordinal=arms[1], delta=delta))
    totals = Counter()
    for report in reports:
        totals.update(report["delta"]["saving"])
    print(json.dumps(dict(schema=1, aggregate_savings=dict(totals), reports=reports), indent=2))


if __name__ == "__main__":
    main()
