#!/usr/bin/env python3
"""Validate the client-side transcript from a populated Windows mount trial."""
import argparse
from collections import Counter
from dataclasses import dataclass
import hashlib
import json
from pathlib import Path
import re


def require(condition, message):
    if not condition:
        raise ValueError(message)


def validate(path):
    with path.open("rb") as stream:
        data = stream.read(2 * 1024 * 1024 + 1)
    return validate_transcript(data)


@dataclass
class FileWitness:
    size: int = 0
    written_range: tuple[int, int, str] | None = None


def validate_transcript(data):
    require(0 < len(data) <= 2 * 1024 * 1024 and data.endswith(b"\n"), "Invalid transcript size or end")
    rows = [json.loads(line) for line in data.splitlines()]
    files = {}
    phase = 0
    population = None
    counts = Counter()
    cycle_counts = Counter()
    recovered = []
    pending_views = set()
    flushed_views = set()
    cached_patch_pending = False
    statuses = {"enumerate": 18, "conflicting_open": 32, "lookup_deleted": 2}
    for number, row in enumerate(rows, 1):
        operation = row["operation"]
        name = row["path"]
        locus = f"record {number} ({operation}, {name})"
        require(isinstance(operation, str) and isinstance(name, str) and name and
                all(type(row[key]) is int for key in ("id", "cycle", "status")),
                f"Invalid record fields at {locus}")
        require(row["id"] == number, f"Missing or repeated ID at {locus}")
        if row["cycle"] != phase:
            require(row["cycle"] == phase + 1 and len(recovered) == phase, f"Unfinished cycle at {locus}")
            phase += 1
        require(len(recovered) < phase, f"Unexpected operation after CPU verification at {locus}")
        require(row["status"] == statuses.get(operation, 0), f"Unexpected Win32 status at {locus}")
        counts[operation] += 1
        cycle_counts[operation] += 1
        offset, requested, transferred = (row[key] for key in ("offset", "requested", "transferred"))
        require(all(type(v) is int and v >= 0 for v in (offset, requested, transferred)) and
                transferred <= requested, f"Invalid range at {locus}")
        reads = operation in ("read", "held_read", "range_read")
        digest = row.get("blake3", "")
        if reads or operation in ("write", "cpu_verified") or (operation == "flush_view" and requested):
            require(requested == transferred and re.fullmatch(r"[0-9a-f]{64}", digest),
                    f"Missing complete byte witness at {locus}")
        match operation:
            case "mkdir":
                require(phase == 1 and name == "Population" and population is None,
                        f"Invalid population creation at {locus}")
                population = name + "/"
            case "create":
                require(name not in files, f"Duplicate create at {locus}")
                if phase > 1 and name == "payload.bin":
                    require(cycle_counts["lookup_deleted"] == 1, f"Payload regrew before deletion was observed at {locus}")
                files[name] = FileWitness()
            case "rename_replace":
                target = row["target"]
                require(name != target and name in files and target in files, f"Rename missed a file at {locus}")
                files[target] = files.pop(name)
            case "unlink":
                require(name == "payload.bin" and name in files, f"Unlink missed the churn payload at {locus}")
                del files[name]
            case "lookup_deleted":
                require(name == "payload.bin" and name not in files and cycle_counts["unlink"] == 1,
                        f"Missing matching payload unlink at {locus}")
            case "enumerate" | "cpu_verified":
                require(population == name + "/" and
                        requested == transferred == sum(file.startswith(population) for file in files),
                        f"Population count differs at {locus}")
                if operation == "cpu_verified":
                    initial = int(phase == 1)
                    expected = dict(enumerate=1, range_read=1, held_read=1, flush_cached=1,
                                    flush_view=1 + initial, flush_mapped=1 + initial,
                                    rename_replace=initial, conflicting_open=initial,
                                    unlink=1 - initial, lookup_deleted=1 - initial)
                    wrong = [key for key, count in expected.items() if cycle_counts[key] != count]
                    require(not wrong, f"Cycle {phase} is missing required operations or has duplicates"
                            f" ({', '.join(wrong)})")
                    require(not pending_views and not cached_patch_pending and "payload.bin" in flushed_views,
                            f"Cycle {phase} has unmatched flushes at {locus}")
                    recovered.append(row["blake3"])
                    cycle_counts.clear()
                    flushed_views.clear()
            case "overwrite_open" | "write" | "read" | "held_read" | "range_read" | "flush_view" | \
                 "flush" | "flush_mapped" | "flush_cached" | "conflicting_open":
                require(name in files, f"Operation used a missing file at {locus}")
                file = files[name]
                if operation == "overwrite_open":
                    files[name] = FileWitness()
                elif operation == "write":
                    if transferred:
                        if name == "cached.bin" and 0 < offset and offset + transferred <= file.size:
                            cached_patch_pending = True
                        file.size = max(file.size, offset + transferred)
                        file.written_range = (offset, transferred, digest)
                        flushed_views.discard(name)
                else:
                    require(offset + requested <= file.size, f"Range exceeds file at {locus}")
                    if operation == "flush_view":
                        require(name == "payload.bin" or (phase == 1 and population and name.startswith(population)),
                                f"Unexpected mapped file at {locus}")
                        require(name not in pending_views and name not in flushed_views,
                                f"Duplicate view flush at {locus}")
                        pending_views.add(name)
                        # Earlier fixture rows indicate mapped changes without a byte range.
                        file.written_range = (offset, transferred, digest) if transferred else None
                    elif operation == "flush_mapped":
                        require(name in pending_views, f"No preceding view flush for the mapped file at {locus}")
                        pending_views.remove(name)
                        flushed_views.add(name)
                    elif operation == "flush_cached":
                        require(name == "cached.bin" and cached_patch_pending, f"No matching cached write at {locus}")
                        cached_patch_pending = False
                    elif reads:
                        written = file.written_range
                        if operation == "range_read":
                            require(name == "payload.bin" and name in flushed_views and written and requested > 0 and
                                    written[0] <= offset and offset + requested <= written[0] + written[1],
                                    f"Range read missed the flushed view bytes at {locus}")
                        if operation == "held_read":
                            require(name == "witness.bin" and written and requested > 0 and
                                    (offset, requested) == (0, file.size) == written[:2],
                                    f"Held read missed the complete written file at {locus}")
                        if written and written[:2] == (offset, requested):
                            require(written[2] == digest, f"Read differs from the written bytes at {locus}")
            case _:
                raise ValueError(f"Unknown operation at {locus}")
    require(phase == len(recovered) == 3 and len(set(recovered)) == 1, "Population changed or incomplete")
    return {
        "sha256": hashlib.sha256(data).hexdigest(),
        "bytes": len(data),
        "records": len(rows),
        "files": len(files),
        "logical_bytes": sum(file.size for file in files.values()),
        "cycles": phase,
        "independent_population_blake3": recovered[0],
        "counts": dict(sorted(counts.items())),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("transcripts", type=Path, nargs="+", help="Identical workload arms")
    args = parser.parse_args()
    try:
        reports = [validate(path) for path in args.transcripts]
        require(all(report == reports[0] for report in reports), "Client transcripts differ across workload arms")
    except (ValueError, KeyError, TypeError, OSError) as failure:
        parser.exit(1, f"{failure}\n")
    print(json.dumps(reports[0], sort_keys=True))


if __name__ == "__main__":
    main()
