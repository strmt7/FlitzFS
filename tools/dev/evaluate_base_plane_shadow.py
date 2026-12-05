"""Validate a base-plane sizing shadow without implying a compatible wire encoding."""

import argparse
import hashlib
import json
from pathlib import Path
import re

from evaluate_advice_cadence import fields, require
from evaluate_numeric_collective import ARMS, COHORTS, UNITS, keyed

NAMED = ("cmake", "go", "postgresql", "sqlite")


def read_shadow(raw, cohort, unit, relation):
    """Reconcile every hypothetical base charge against the actual protected layout."""
    lines = raw.decode("utf-8").splitlines()
    require(lines and re.fullmatch(r"PASS: \d+ automatic group maintenance checks; 0 injected publication cases; "
                                  r"model resource observations; memory CPU only", lines[-1]), "missing CPU verification")
    rows = {}
    for line in lines[:-1]:
        label = line.split()[0]
        rows.setdefault(label, []).append(fields(line))
    if relation == "named":
        header, = rows["named_base_plane"]
        require(header["unit"] == unit and header["files"] > 0, "wrong named fixture")
    else:
        header, = rows["numeric_collective"]
        require(header["unit"] == unit and header["cohort"] == cohort
                and header["related"] == int(relation == "related"), "wrong numerical fixture")
    layouts = keyed(rows["protected_layout"], ("arm",))
    shadows = keyed(rows["base_plane_shadow"], ("arm",))
    records = keyed(rows["numeric_records"], ("arm", "method"))
    trials = keyed(rows.get("base_plane_trial", []), ("arm", "object"))
    require(set(layouts) == set(shadows) == set(ARMS), "missing protected or shadow arm")
    require(all(arm in ARMS and obj > 0 for arm, obj in trials), "unknown trial scope")
    for arm, shadow in shadows.items():
        rr = [r for (a, _), r in trials.items() if a == arm]
        layout = layouts[arm]
        base = records.get((arm, "base"), {})
        require(shadow["bases"] == len(rr) == base.get("objects", 0), "incomplete base trials")
        for r in rr:
            require(r["wrapped_bytes"] == 65560 and 0 < r["original"] <= 65544
                    and 0 <= r["candidate"] < r["original"] and r["evaluated"] in (0, 1)
                    and r["exact"] in (0, 1) and bool(r["candidate"]) == bool(r["exact"]),
                    "invalid bounded wrapper trial")
            require(r["charge"] == (r["candidate"] if r["exact"] and r["codec"] in (5, 6) else r["original"]),
                    "unverified or non-plane charge substituted")
        require(shadow["wins"] == sum(r["charge"] < r["original"] for r in rr)
                and shadow["original_base_bytes"] == 2*sum(r["original"] for r in rr) == base.get("mirrored_stored_bytes", 0)
                and shadow["modeled_base_bytes"] == 2*sum(r["charge"] for r in rr), "base byte charges do not reconcile")
        require(shadow["actual_total"] == layout["image_bytes"] + layout["selector_bytes"]
                and shadow["saved"] == shadow["actual_total"]-shadow["modeled_total"] >= 0
                and shadow["modeled_total"] % unit == shadow["actual_total"] % unit == 0
                and (shadow["wins"] or shadow["saved"] == 0), "protected sizing shadow does not reconcile")
        require(relation != "unrelated" or not rr, "unexpected unrelated shared base")
    return dict(cohort=cohort, unit=unit, relation=relation, log_sha256=hashlib.sha256(raw).hexdigest(),
                shadows=shadows, trials=list(trials.values()))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path)
    args = parser.parse_args()
    profiles = [(c, u, r) for c in COHORTS for u in UNITS for r in ("related", "unrelated")]
    profiles += [(c, u, "named") for c in NAMED for u in UNITS]
    reports = [read_shadow((args.logs / f"{c}-{u}-{r}.log").read_bytes(), c, u, r) for c, u, r in profiles]
    print(json.dumps(dict(schema=1, reports=reports), indent=2))


if __name__ == "__main__":
    main()
