"""Reconcile matched eager/deferred dense advice cadence profile receipts."""

import argparse
import hashlib
import json
from pathlib import Path
import re

COHORTS = ("cmake", "sqlite", "go", "postgresql")
UNITS = (4096, 65536)
CADENCES = (0, 1, 2)
MODES = ("eager", "deferred")
WINDOW_BYTES = 131072
IO = ("read_bytes", "read_calls", "written_bytes", "fences")
PER_WINDOW = ("advice_foreground", "advice_offer", "advice_groups",
              "advice_scrub", "advice_window")


def require(condition, message):
    """Reject an incomplete or internally inconsistent receipt."""
    if not condition:
        raise ValueError(message)


def fields(line):
    """Read a single canonical key=value row without silently overwriting keys."""
    result = {}
    for field in line.split()[1:]:
        key, value = field.split("=", 1)
        require(key not in result, f"duplicate field: {key}")
        result[key] = int(value) if key != "image_digest" and value.isdecimal() else value
    return result


def load_arm(path, unit, cadence, mode):
    """Validate one arm's exact input, owner, funding and provider counters."""
    raw = path.read_bytes()
    lines = raw.decode("utf-8").splitlines()
    rows = {}
    for line in lines:
        if line.startswith("advice_"):
            rows.setdefault(line.split()[0], []).append(fields(line))
    require(lines.count("PASS advice_cadence_exact=1") == 1, f"{path}: absent exact readback")
    require(len(rows["advice_cadence"]) == len(rows["advice_final"]) == 1,
            f"{path}: repeated header/final")
    header, final = rows["advice_cadence"][0], rows["advice_final"][0]
    require((header["unit"], header["cadence"], header["mode"]) == (unit, cadence, mode),
            f"{path}: wrong arm")
    total = header["input_bytes"]
    windows = (total + WINDOW_BYTES - 1) // WINDOW_BYTES
    owners = (windows + cadence - 1) // cadence if cadence else 1
    require(total > 0 and windows == final["windows"] and owners == final["owners"],
            f"{path}: inconsistent cadence")
    require(header["files"] > 0 and isinstance(final["image_digest"], str)
            and re.fullmatch(r"[0-9a-f]{64}", final["image_digest"]), f"{path}: missing final digest")
    require(all([entry["window"] for entry in rows.get(kind, [])] == list(range(1, windows + 1))
                for kind in PER_WINDOW), f"{path}: missing or out-of-order window")
    owner_rows = rows["advice_owner"]
    starts = [1] if not cadence else list(range(1, windows + 1, cadence))
    require([entry["window"] for entry in owner_rows] == starts, f"{path}: owner sequence")
    first_ready = 1 if mode == "eager" else (2 if cadence != 1 and total >= 2 * WINDOW_BYTES else 0)
    require(final["first_ready"] == first_ready, f"{path}: incorrect first funding window")
    for rank, row in enumerate(owner_rows, start=1):
        window = row["window"]
        expected_deferred = int(mode == "deferred" and (not first_ready or window <= first_ready))
        require(row["owner"] == rank and row["deferred"] == expected_deferred,
                f"{path}: incorrect owner state")
        if expected_deferred:
            require(row["loss_baseline"] == (window - 1) * WINDOW_BYTES,
                    f"{path}: old input reused on restart")
    for index, row in enumerate(rows["advice_window"]):
        window = index + 1
        offer = rows["advice_offer"][index]
        foreground = rows["advice_foreground"][index]
        ready = int(bool(first_ready and window >= first_ready))
        funded = int(mode == "deferred" and ready and window == first_ready)
        cumulative = min(window * WINDOW_BYTES, total)
        require(row["input"] == cumulative and
                foreground["input"] == cumulative - index * WINDOW_BYTES,
                f"{path}: changed acknowledged input")
        require(row["owner"] == ((index // cadence + 1) if cadence else 1),
                f"{path}: window owner")
        require((offer["funded"], offer["materialized"], offer["ready"], row["advice_bytes"]) ==
                (funded, funded, ready, ready * WINDOW_BYTES), f"{path}: incorrect advisory transition")
        require(offer["deferred"] == int(mode == "deferred" and not ready),
                f"{path}: inconsistent reserved area")
        if funded:
            require(offer["settled_input"] == 2 * WINDOW_BYTES, f"{path}: wrong initial settlement")
        else:
            require(not any(offer[key] for key in ("read_bytes", "written_bytes", "fences")),
                    f"{path}: unfunded/repeated offer performed I/O")
        require(0 < rows["advice_scrub"][index]["turns"] <= 8 and
                rows["advice_groups"][index]["turns"] <= 4000, f"{path}: unbounded quiet work")
    require(final["file_bytes"] == rows["advice_window"][-1]["file_bytes"], f"{path}: final EOF")
    require(all(final[key] == sum(row[key] for row in rows["advice_window"]) for key in IO),
            f"{path}: unreconciled provider counters")
    return {
        "receipt_sha256": hashlib.sha256(raw).hexdigest(),
        "input_bytes": total, "files": header["files"],
        "windows": windows, "owners": owners, "first_ready": first_ready,
        "file_bytes_by_window": [row["file_bytes"] for row in rows["advice_window"]],
        "advice_bytes_by_window": [row["advice_bytes"] for row in rows["advice_window"]],
        "file_byte_windows": sum(row["file_bytes"] for row in rows["advice_window"]),
        "peak_sampled_file_bytes": max(row["file_bytes"] for row in rows["advice_window"]),
        "final_file_bytes": final["file_bytes"],
        **{key: final[key] for key in IO},
        "independent_verified_reads": sum(row["verified_reads"] for row in rows["advice_window"]),
        "mapping_reads": sum(row["map_reads"] for row in rows["advice_window"]),
        **{f"group_{key}": sum(row[key] for row in rows["advice_groups"])
           for key in ("turns", "samples", "reused", "groups", "restored", "checkpoints")},
        **{f"scrub_{key}": sum(row[key] for row in rows["advice_scrub"])
           for key in ("turns", "records", "verified_bytes", "matching_cursor", "checkpoints")},
        "image_digest": final["image_digest"],
    }


def evaluate(directory):
    """Compare and reconcile the fixed 48-arm matrix by matched owner cadence."""
    pairs = []
    for cohort in COHORTS:
        for unit in UNITS:
            for cadence in CADENCES:
                arms = {mode: load_arm(directory / f"{cohort}-{unit}-{cadence}-{mode}.log",
                                       unit, cadence, mode) for mode in MODES}
                eager, deferred = (arms[mode] for mode in MODES)
                require(all(eager[key] == deferred[key] for key in ("input_bytes", "files", "windows", "owners")),
                        "unmatched input or owner history")
                delta = {key: deferred[key] - eager[key] for key in (
                    "file_byte_windows", "peak_sampled_file_bytes", "final_file_bytes", *IO,
                    "independent_verified_reads", "group_groups", "group_samples", "group_reused",
                    "group_restored", "group_checkpoints", "scrub_records", "scrub_verified_bytes",
                    "scrub_matching_cursor", "scrub_checkpoints")}
                pairs.append({"cohort": cohort, "failure_unit": unit, "owner_cadence": cadence,
                              **arms, "deferred_minus_eager": delta})
    summary = {}
    for cadence in CADENCES:
        subset = [pair for pair in pairs if pair["owner_cadence"] == cadence]
        for unit in UNITS:
            rows = [pair for pair in subset if pair["failure_unit"] == unit]
            summary[f"{unit}-{cadence}"] = {
                key: sum(row["deferred_minus_eager"][key] for row in rows)
                for key in rows[0]["deferred_minus_eager"]}
    return {"arms": len(pairs) * 2, "matched_pairs": len(pairs), "summary": summary, "pairs": pairs}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="directory of the 48 profile logs")
    args = parser.parse_args()
    print(json.dumps(evaluate(args.directory), indent=2))


if __name__ == "__main__":
    main()
