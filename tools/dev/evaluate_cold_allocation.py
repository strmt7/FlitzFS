"""Reconcile actual funded cold-stage selection and allocation receipts."""

import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path

from evaluate_advice_cadence import fields, require

COHORTS = ("cmake", "sqlite", "go-postgresql", "gdal")
UNITS = (4096, 65536)
ARMS = ("independent", "grouped")


def validate(row):
    """Require exact selection, sample arithmetic, and write/funding boundaries."""
    require(row["exact"] == 1 and row["funded"] == 1, "unverified or unfunded named arm")
    require(row["original"] >= row["shadow"] >= row["exact_lower_end"], "invalid complete price")
    require(row["before_charge"] >= row["shadow_charge"] and
            row["rank_saved"] <= row["before_charge"] - row["shadow_charge"], "invalid sampled price")
    require(row["rank_admit"] == int(row["rank_saved"] >= (row["rank_compared"]+31)//32),
            "rank admission mismatch")
    require(row["rank_samples"] == min(row["data_records"], 2*row["data_records"].bit_length()) and
            row["grouped_records"] <= row["data_records"], "invalid selected inventory")
    require(row["phase11"] >= row["rank_samples"], "missing screening work")
    require(not row["source_writes"] and not row["source_fences"], "source modified during cold stage")
    if row["published"]:
        require(row["rank_admit"] and row["ready"] and row["selected"] == row["shadow"] < row["original"] and
                row["target_writes"] and row["head_writes"] and row["advice_writes"] and
                row["next_settlement"] > row["settled"], "invalid smaller-image publication")
    else:
        require(not row["ready"] and row["selected"] == row["original"] and
                row["next_settlement"] == row["settled"], "unproductive private copy or credit charge")
        require(all(not row[f"{area}_{metric}"] for area in ("target", "head", "advice")
                    for metric in ("writes", "fences")), "decline crossed write boundary")
        if row["rank_admit"]:
            require(row["unit"] == 65536 and row["data_records"] <= 64 and
                    row["estimated_lower_end"] >= row["original"] and
                    row["exact_lower_end"] >= row["original"] and
                    row["phase11"] > row["rank_samples"], "missing exact coarse no-gain proof")


def evaluate(directory):
    """Read the frozen named independent/grouped matrix; sum actual counters."""
    rows, totals = [], Counter()
    for cohort in COHORTS:
        for unit in UNITS:
            file = directory/f"{cohort}-{unit}.log"
            raw = file.read_bytes()
            receipts = [fields(line) for line in raw.decode().splitlines() if line.startswith("cold_stage ")]
            require(tuple(r["arm"] for r in receipts) == ARMS and all(r["unit"] == unit for r in receipts),
                    "missing matched independent/grouped arms")
            for row in receipts:
                validate(row)
                totals.update({k: row[k] for k in ("data_records", "grouped_records", "published", "source_reads",
                                                   "target_writes", "head_writes", "advice_writes", "phase11")})
                totals.update(saved=row["original"]-row["selected"], declined=not row["published"])
            rows.append(dict(name=file.name, sha256=hashlib.sha256(raw).hexdigest(), arms=receipts))
    return dict(schema=1, totals=totals, reports=rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    print(json.dumps(evaluate(parser.parse_args().directory), indent=2))


if __name__ == "__main__":
    main()
