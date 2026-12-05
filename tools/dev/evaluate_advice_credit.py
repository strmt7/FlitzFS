"""Reconcile high-credit eager/deferred owner histories and persisted advice."""

import argparse
import hashlib
import json
from pathlib import Path
import re

from evaluate_advice_cadence import CADENCES, IO, MODES, UNITS, WINDOW_BYTES, fields, require

COHORTS = ("postgres", "sqlite")
QUIET_WINDOWS = 4
BULK_PASSES = 3
NOISE_MEMBERS = 24
SCRUB_TURNS = 96
WINDOW_ROWS = ("credit_owner", "credit_scrub_probe", "advice_foreground",
               "advice_offer", "advice_groups", "advice_scrub", "credit_window")


def load_credit_arm(path, unit, cadence, mode):
    """Validate one fixed busy-import arm, all four quiet windows and durable funding."""
    raw = path.read_bytes()
    lines = raw.decode("utf-8").splitlines()
    rows = {}
    for line in lines:
        if line.startswith(("credit_", "advice_")):
            rows.setdefault(line.split()[0], []).append(fields(line))
    require(lines.count("PASS advice_credit_exact=1") == 1, f"{path}: exact readback missing")
    require(all(len(rows.get(key, [])) == 1 for key in ("credit_cadence", "credit_bulk", "credit_final")),
            f"{path}: missing/repeated phase")
    header, bulk, final = (rows[key][0] for key in ("credit_cadence", "credit_bulk", "credit_final"))
    require((header["unit"], header["cadence"], header["mode"]) == (unit, cadence, mode),
            f"{path}: wrong arm")
    require(header["quiet_windows"] == QUIET_WINDOWS and header["bulk_passes"] == BULK_PASSES
            and header["files"] >= NOISE_MEMBERS and header["physical_limit"] == 320 * 1024 * 1024
            and header["image_limit"] == 128 * 1024 * 1024, f"{path}: changed fixture geometry")
    require(mode in (*MODES, "scrub"), f"{path}: unknown policy")
    purpose = mode == "scrub"
    deferred_mode = mode != "eager"
    bulk_input = header["input_bytes"] + BULK_PASSES * NOISE_MEMBERS * 2 * WINDOW_BYTES
    require(bulk["input"] == bulk_input and bulk["pending"] == int(deferred_mode)
            and bulk["advice_bytes"] == (WINDOW_BYTES if mode == "eager" else 0),
            f"{path}: incorrect busy-import input or advice")
    require(all([entry["window"] for entry in rows.get(kind, [])] == list(range(1, QUIET_WINDOWS + 1))
                for kind in WINDOW_ROWS), f"{path}: missing/out-of-order quiet window")
    first_ready = 1 if mode == "eager" or cadence == 0 or purpose else (2 if cadence == 2 else 0)
    scrub_materializations = rows.get("advice_scrub_materialized", [])
    scrub_funded = purpose and bool(cadence)
    if scrub_funded:
        require(len(scrub_materializations) == 1, f"{path}: missing/repeated first useful scrub pair")
        initial = scrub_materializations[0]
        require(initial["window"] == 1 and initial["phase"] == "advice_scrub"
                and initial["sequence"] == 1 and initial["binding_attempts"] == 1
                and initial["settled_input"] == bulk_input + WINDOW_BYTES
                and 64 * WINDOW_BYTES <= initial["verified_bytes"] <= rows["advice_scrub"][0]["verified_bytes"]
                and rows["advice_scrub"][0]["checkpoints"] >= 1,
                f"{path}: wrong verified-only first settlement or work receipt")
    else:
        require(not scrub_materializations, f"{path}: unexpected scrub-funded initial pair")
    owners = 1 + (QUIET_WINDOWS // cadence if cadence else 0)
    require((final["windows"], final["owners"], final["first_ready"], final["input"]) ==
            (QUIET_WINDOWS, owners, first_ready, bulk_input + QUIET_WINDOWS * WINDOW_BYTES),
            f"{path}: incorrect final authority")
    require(isinstance(final["image_digest"], str) and re.fullmatch(r"[0-9a-f]{64}", final["image_digest"]),
            f"{path}: missing final digest")
    for index in range(QUIET_WINDOWS):
        window = index + 1
        owner, probe, foreground, offer, group, scrub, sampled = (rows[key][index] for key in WINDOW_ROWS)
        reopened = int(bool(cadence and index % cadence == 0))
        owner_id = index // cadence + 2 if cadence else 1
        deferred = int(deferred_mode and (not first_ready or window <= first_ready))
        ready = int(bool(first_ready and window >= first_ready))
        ready_before_offer = int(bool(ready and not (scrub_funded and window == 1)))
        funded = int(deferred_mode and window == first_ready and not scrub_funded)
        require((owner["owner"], owner["reopened"], owner["deferred"]) == (owner_id, reopened, deferred),
                f"{path}: incorrect owner transition")
        if deferred:
            floor = bulk_input + index // cadence * cadence * WINDOW_BYTES if cadence else 0
            require(owner["loss_baseline"] == floor, f"{path}: historical input reused or discarded in same owner")
        require(sampled["owner"] == owner_id and sampled["input"] == bulk_input + window * WINDOW_BYTES
                and foreground["input"] == WINDOW_BYTES, f"{path}: changed acknowledged quiet input")
        require((offer["funded"], offer["materialized"], offer["ready"], offer["deferred"], sampled["advice_bytes"]) ==
                (funded, funded, ready_before_offer, int(deferred_mode and not ready_before_offer), ready * WINDOW_BYTES),
                f"{path}: incorrect materialization")
        if funded:
            require(offer["settled_input"] == (bulk_input if cadence else 0) + 2 * WINDOW_BYTES,
                    f"{path}: incorrect funded settlement")
        else:
            require(not any(offer[key] for key in ("read_bytes", "written_bytes", "fences")),
                    f"{path}: repeated or unpaid offer performed I/O")
        require(probe["turns"] == 1 and 0 < scrub["turns"] <= SCRUB_TURNS
                and group["turns"] <= 4000, f"{path}: unbounded quiet work")
    require(final["file_bytes"] == rows["credit_window"][-1]["file_bytes"], f"{path}: final EOF")
    require(all(final[k] == bulk[k] + sum(row[k] for row in rows["credit_window"]) for k in IO),
            f"{path}: unreconciled provider counters")
    confirmed_restores = sum(owner["reopened"] and probe["matching_cursor"]
                             and probe["first_object"] > probe["saved_after"]
                             for owner, probe in zip(rows["credit_owner"], rows["credit_scrub_probe"]))
    report = {
        "receipt_sha256": hashlib.sha256(raw).hexdigest(),
        "files": header["files"], "bulk_input": bulk_input, "input_bytes": final["input"],
        "owners": owners, "first_ready": first_ready,
        "bulk_file_bytes": bulk["file_bytes"], "final_file_bytes": final["file_bytes"],
        "file_bytes_by_window": [row["file_bytes"] for row in rows["credit_window"]],
        "advice_bytes_by_window": [row["advice_bytes"] for row in rows["credit_window"]],
        "quiet_file_byte_windows": sum(row["file_bytes"] for row in rows["credit_window"]),
        **{f"bulk_{key}": bulk[key] for key in IO},
        **{f"quiet_{key}": final[key] - bulk[key] for key in IO},
        **{key: final[key] for key in IO},
        "independent_verified_reads": bulk["verified_reads"] + sum(row["verified_reads"] for row in rows["credit_window"]),
        "mapping_reads": bulk["map_reads"] + sum(row["map_reads"] for row in rows["credit_window"]),
        **{f"group_{key}": sum(row[key] for row in rows["advice_groups"])
           for key in ("turns", "samples", "reused", "groups", "restored", "checkpoints")},
        **{f"scrub_{key}": sum(row[key] for kind in ("credit_scrub_probe", "advice_scrub") for row in rows[kind])
           for key in ("turns", "records", "verified_bytes", "checkpoints", "read_bytes")},
        "confirmed_reopened_scrub_cursors": confirmed_restores,
        "image_digest": final["image_digest"],
    }
    if purpose:
        report["first_scrub_materialization"] = scrub_materializations[0] if scrub_funded else None
    return report


def evaluate(directory, include_scrub=False):
    """Compare the historical 24 arms or the extended 36-arm purpose matrix."""
    modes = (*MODES, "scrub") if include_scrub else MODES
    pairs = []
    for cohort in COHORTS:
        for unit in UNITS:
            for cadence in CADENCES:
                arms = {mode: load_credit_arm(directory / f"{cohort}-{unit}-{cadence}-{mode}.log",
                                              unit, cadence, mode) for mode in modes}
                eager, deferred = (arms[mode] for mode in MODES)
                require(all(eager[k] == arms[mode][k] for mode in modes[1:]
                            for k in ("bulk_input", "input_bytes", "files", "owners")),
                        "unmatched busy or quiet input")
                delta_keys = (
                    "bulk_file_bytes", "final_file_bytes", "quiet_file_byte_windows",
                    *IO, *(f"quiet_{key}" for key in IO), "group_turns", "group_groups",
                    "group_samples", "group_reused", "group_restored", "group_checkpoints",
                    "scrub_records", "scrub_verified_bytes", "scrub_read_bytes", "scrub_checkpoints",
                    "confirmed_reopened_scrub_cursors")
                delta = {key: deferred[key] - eager[key] for key in delta_keys}
                result = {"cohort": cohort, "failure_unit": unit, "owner_cadence": cadence,
                          **arms, "deferred_minus_eager": delta}
                if include_scrub:
                    result["scrub_minus_eager"] = {key: arms["scrub"][key] - eager[key] for key in delta_keys}
                    result["scrub_minus_deferred"] = {key: arms["scrub"][key] - deferred[key] for key in delta_keys}
                pairs.append(result)
    summary = {}
    for cadence in CADENCES:
        for unit in UNITS:
            subset = [pair for pair in pairs if pair["owner_cadence"] == cadence and pair["failure_unit"] == unit]
            summary[f"{unit}-{cadence}"] = {key: sum(row["deferred_minus_eager"][key] for row in subset)
                                             for key in subset[0]["deferred_minus_eager"]}
    result = {"arms": len(pairs) * len(modes), "matched_pairs": len(pairs), "summary": summary, "pairs": pairs}
    if include_scrub:
        result["matched_triples"] = len(pairs)
        result["purpose_summary"] = {
            f"{unit}-{cadence}": {
                comparison: {key: sum(row[comparison][key] for row in pairs
                                      if row["owner_cadence"] == cadence and row["failure_unit"] == unit)
                             for key in pairs[0][comparison]}
                for comparison in ("scrub_minus_eager", "scrub_minus_deferred")}
            for cadence in CADENCES for unit in UNITS}
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="directory of the high-credit profile logs")
    parser.add_argument("--include-scrub", action="store_true", help="require the matched third purpose-funded arm")
    args = parser.parse_args()
    print(json.dumps(evaluate(args.directory, args.include_scrub), indent=2))


if __name__ == "__main__":
    main()
