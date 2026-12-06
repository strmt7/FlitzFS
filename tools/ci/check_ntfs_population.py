#!/usr/bin/env python3
"""Qualify common client population and frozen named corpora on disposable NTFS paths."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[2]
FILES = 1024
LIMIT = 2 * 1024 * 1024
# Independent CPU readback of the unchanged population generator in
# docs/evidence/windows-populated-client-trace-2026-11-24.json.
POPULATION_BLAKE3 = "24b7b9b2afa3ee9c8043d757ccb4229c4321e8af5352b9800d6a599b8b70faa4"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read_bounded(path, limit=LIMIT, *, allow_empty=False):
    with path.open("rb") as stream:
        data = stream.read(limit + 1)
    require((allow_empty or data) and len(data) <= limit, f"Invalid receipt length: {path.name}")
    return data


def json_rows(data):
    require(0 < len(data) <= LIMIT and data.endswith(b"\n"), "Incomplete population receipt")
    def unique(pairs):
        row = dict(pairs)
        require(len(row) == len(pairs), "Duplicate population receipt field")
        return row
    rows = [json.loads(line, object_pairs_hook=unique) for line in data.splitlines()]
    require(all(isinstance(row, dict) for row in rows), "Population receipt row is not an object")
    return rows


def name(index, edited=False):
    leaf = "retained-rename.bin" if edited and index == 13 else f"entry-{index}.bin"
    return f"Population/{leaf}"


def size(index, edited=False):
    if edited and index == 64:
        return 93
    return 65536 + 79 if index % 64 == 0 else 271 + index % 389


def operation_plan():
    """Yield the independent expected Win32 operation, path, count, status and target."""
    yield "mkdir", "Population", 0, 0, None
    for i in range(FILES):
        yield "create", name(i), 0, 0, None
        yield "write", name(i), size(i), 0, None
        yield "flush", name(i), 0, 0, None
    yield "conflicting_open", name(64), 0, 32, None
    yield "overwrite_open", name(64), 0, 0, None
    yield "write", name(64), size(64, True), 0, None
    yield "flush", name(64), 0, 0, None
    yield "flush_view", name(0), 0, 0, None
    yield "flush_mapped", name(0), 0, 0, None
    yield "create", name(13, True), 0, 0, None
    yield "write", name(13, True), 1, 0, None
    yield "flush", name(13, True), 0, 0, None
    yield "rename_replace", name(13), 0, 0, name(13, True)
    yield "flush", name(13, True), 0, 0, None
    yield "enumerate", "Population", FILES, 18, None
    for i in range(FILES):
        yield "read", name(i, True), size(i, True), 0, None


def verify_transcript(data):
    """Check the populated client operation order and return exact final file witnesses."""
    rows = json_rows(data)
    plan = list(operation_plan())
    require(len(rows) == len(plan), "Unexpected population operation count")
    writes, final = {}, {}
    for i, (row, (operation, path, count, status, target)) in enumerate(zip(rows, plan), 1):
        expected = dict(id=i, cycle=1, operation=operation, path=path, status=status,
                        offset=0, requested=count, transferred=count)
        if target is not None:
            expected["target"] = target
        fields = set(expected)
        if operation in ("write", "read"):
            fields.add("blake3")
            require(isinstance(row.get("blake3"), str) and re.fullmatch(r"[0-9a-f]{64}", row["blake3"]),
                    f"Missing byte witness at operation {i}")
        require(row.keys() == fields and all(type(row[k]) is type(v) and row[k] == v for k, v in expected.items()),
                f"Population operation differs at {i}")
        if operation == "write":
            writes[path] = row["blake3"]
        elif operation == "rename_replace":
            writes[target] = writes.pop(path)
        elif operation == "read":
            if path != name(0):  # The shared native client independently verifies the mapped patch.
                require(row["blake3"] == writes[path], f"Population read changed last written bytes: {path}")
            final[path] = (count, row["blake3"])
    require(len(final) == FILES, "Missing final population witnesses")
    return final, len(rows)


def verify_allocation(data, final, compressed, directories=("Population",)):
    """Reconcile each NTFS mode, logical length, allocation and reported stored bytes."""
    rows = json_rows(data)
    paths = [*directories, *final]
    require(len(rows) == len(paths), "Incomplete population allocation inventory")
    total = dict(files=0, logical_bytes=0, standard_allocation_bytes=0, compressed_file_size_bytes=0)
    for row, path in zip(rows, paths):
        require(row.keys() == {"path", "attributes", "format", "logical", "allocation", "stored"}
                and row["path"] == path, "Population allocation path differs")
        require(all(type(row[k]) is int and 0 <= row[k] <= 2**63 - 1 for k in row if k != "path"),
                f"Invalid population allocation fields: {path}")
        directory = path in directories
        require(row["format"] == (2 if compressed else 0)
                and bool(row["attributes"] & 0x800) == compressed
                and bool(row["attributes"] & 0x10) == directory,
                f"Unexpected native compression mode: {path}")
        if directory:
            require(row["logical"] == row["allocation"] == row["stored"] == 0, "Directory size receipt differs")
            continue
        require(row["logical"] == final[path][0], f"Allocation EOF differs from final read: {path}")
        total["files"] += 1
        total["logical_bytes"] += row["logical"]
        total["standard_allocation_bytes"] += row["allocation"]
        total["compressed_file_size_bytes"] += row["stored"]
    total["allocation_receipt_sha256"] = sha(data)
    return total


def verify_pair(plain_trace, compressed_trace, plain_allocation, compressed_allocation):
    """Return a matched pair receipt only for identical complete client transcripts."""
    require(plain_trace == compressed_trace, "NTFS arms have different operation or byte witnesses")
    final, operations = verify_transcript(plain_trace)
    return dict(operations=operations, transcript_sha256=sha(plain_trace),
                plain=verify_allocation(plain_allocation, final, False),
                compressed=verify_allocation(compressed_allocation, final, True))


def named_fixture(data, manifest, layout):
    """Decode the exact frozen publisher manifest, independently of the native client."""
    require(manifest["schema"] == 1 and layout in manifest["fixtures"], "Unknown named fixture layout")
    selected = manifest["fixtures"][layout]
    require(len(data) == selected["fixture_bytes"] and sha(data) == selected["fixture_sha256"],
            "Frozen named fixture differs from its manifest")
    names = selected["files"]
    require(12 <= len(data) <= LIMIT and data[:8] == b"FLSTREE1"
            and struct.unpack_from("<I", data, 8)[0] == len(names) and 0 < len(names) <= 32,
            "Unexpected named fixture header")
    at, final, directories = 12, {}, set()
    for name in names:
        require(at + 8 <= len(data), "Truncated named fixture record")
        name_bytes, payload_bytes = struct.unpack_from("<II", data, at)
        at += 8
        end = at + name_bytes + payload_bytes
        require(0 < payload_bytes <= 1024 * 1024 and end <= len(data) and data[at:at + name_bytes] == name.encode("ascii")
                and re.fullmatch(r"[A-Za-z0-9_./-]+", name) and name not in final,
                "Named fixture record path differs")
        payload = data[at + name_bytes:end]
        record = manifest["records"][name]
        digest = sha(payload)
        require(len(payload) == record["bytes"] and digest == record["sha256"],
                "Named fixture payload differs from publisher receipt")
        final[name] = (len(payload), digest)
        parts = name.split("/")
        directories.update("/".join(parts[:i]) for i in range(1, len(parts)))
        at = end
    require(at == len(data), "Trailing bytes in named fixture")
    return final, tuple(sorted(directories))


def verify_named_readback(root, final, directories):
    """Independently reconcile names, directory inventory, lengths and SHA-256."""
    found_files, found_dirs = set(), set()
    for path in root.rglob("*"):
        name = path.relative_to(root).as_posix()
        if path.is_dir():
            found_dirs.add(name)
        elif path.is_file():
            require(name in final, f"Unexpected named file: {name}")
            count, digest = final[name]
            data = read_bounded(path, count, allow_empty=True)
            require(len(data) == count and sha(data) == digest, f"Named file readback differs: {name}")
            found_files.add(name)
        else:
            raise ValueError(f"Unexpected named entry: {name}")
    require(found_files == final.keys() and found_dirs == set(directories),
            "Named file or directory inventory differs")


def verify_named_pair(work, artifacts, final, directories, log):
    """Join per-file NTFS accounting to exact independent named readback."""
    totals = {}
    for arm in ("plain", "compressed"):
        verify_named_readback(work / arm, final, directories)
        totals[arm] = verify_allocation(artifacts[f"{arm}-allocation.jsonl"], final, arm == "compressed", directories)
    matches = re.findall(r"^ntfs_named_reference mode=(plain|compressed) files=(\d+) directories=(\d+) "
                         r"logical_bytes=(\d+)\s*$", log, re.MULTILINE)
    require(matches == [(arm, str(len(final)), str(len(directories)), str(sum(v[0] for v in final.values())))
                        for arm in ("plain", "compressed")], "Native named summaries differ")
    return dict(files=len(final), directories=len(directories), **totals)


def verify_mounted_prefix(population, mounted):
    """Match the first populated cycle's exact common operations, not its later lifecycle."""
    _, operations = verify_transcript(population)
    require(mounted.startswith(population), "Mounted population prefix differs from NTFS")
    return dict(operations=operations, transcript_sha256=sha(population))


def verify_native_volume(log):
    volume = re.findall(r"^ntfs_population_reference volume_serial=(\d+) allocation_unit=(\d+) native_compression=1\s*$",
                        log, re.MULTILINE)
    require(len(volume) == 1 and int(volume[0][1]) > 0, "Missing native NTFS volume observation")
    return dict(volume_serial=int(volume[0][0]), allocation_unit=int(volume[0][1]))


def verify_native_summary(log, operations):
    """Bind both native summaries to the earlier independent population digest."""
    matches = re.findall(r"^ntfs_population_reference mode=(plain|compressed) files=(\d+) records=(\d+) "
                         r"blake3=([0-9a-f]{64})\s*$", log, re.MULTILINE)
    require(matches == [(arm, str(FILES), str(operations), POPULATION_BLAKE3)
                        for arm in ("plain", "compressed")], "Native population summaries differ from the frozen witness")
    return dict(**verify_native_volume(log), final_blake3=POPULATION_BLAKE3)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--harness", type=Path, required=True)
    parser.add_argument("--mounted-transcript", type=Path,
                        help="Optional full mounted client transcript to compare its population prefix")
    parser.add_argument("--named-corpus", choices=("cmake", "go", "postgresql", "sqlite"))
    parser.add_argument("--named-fixture", type=Path)
    parser.add_argument("--named-layout", default="revisions-ordered")
    args = parser.parse_args()
    require(os.name == "nt", "Native NTFS population qualification requires Windows")
    harness = args.harness.resolve(strict=True)
    commit, tree = subprocess.check_output(
        ["git", "-C", str(ROOT), "rev-parse", "HEAD", "HEAD^{tree}"], text=True).splitlines()
    require(commit == os.environ.get("GITHUB_SHA", commit), "Population harness source differs from the selected commit")
    subprocess.run(["git", "-C", str(ROOT), "diff", "--quiet", "HEAD", "--"], check=True)
    require(bool(args.named_corpus) == bool(args.named_fixture)
            and not (args.named_corpus and args.mounted_transcript), "Select either the population or a frozen named fixture")
    named = None
    if args.named_corpus:
        sys.path.insert(0, str(ROOT / "tools/dev"))
        from build_frozen_corpus import manifest_for
        args.named_fixture = args.named_fixture.resolve(strict=True)
        fixture_data = read_bounded(args.named_fixture)
        manifest, _ = manifest_for(args.named_corpus)
        named = named_fixture(fixture_data, manifest, args.named_layout)
    temporary = Path(os.environ["RUNNER_TEMP"]).resolve(strict=True)
    root = Path(tempfile.mkdtemp(prefix="flitzfs-ntfs-population-", dir=temporary))
    print(f"Population fixture: {root}", flush=True)
    work, evidence = root / "trial", root / "evidence"
    work.mkdir()
    evidence.mkdir()
    command = [sys.executable, "-B", str(ROOT / "tools/dev/windows_run.py"),
               "--output-root", str(evidence), "--timeout", "120", "--processes", "1",
               "--", str(harness)]
    command.extend(["--named-ntfs-pair-sandbox", str(args.named_fixture)] if named else ["--population-ntfs-pair-sandbox"])
    result = subprocess.run(command, cwd=work, capture_output=True, text=True, encoding="utf-8", timeout=135)
    print(result.stdout.strip(), flush=True)
    if result.stderr:
        print(result.stderr.strip(), file=sys.stderr, flush=True)
    # Retain every completed or partial transcript even on a child refusal.
    artifacts = {}
    for arm in ("plain", "compressed"):
        for kind in ("client", "allocation"):
            name = f"{arm}-{kind}.jsonl"
            if (work / name).is_file():
                data = read_bounded(work / name, allow_empty=True)
                with (evidence / name).open("xb") as output:
                    output.write(data)
                artifacts[name] = data
    report = json.loads(result.stdout)
    run = Path(report["run"])
    require(run.parent == evidence and run.name.startswith("local-run-"), "Unexpected population process receipt")
    log = read_bounded(run / "output.log", 256 * 1024).decode("utf-8")
    print(log.rstrip(), flush=True)
    require(result.returncode == 0 and report["exit_code"] == 0 and report["error"] is None
            and report["stop_reason"] is None and report["creation_time_job"] and report["exit_confirmed"]
            and report["tree_retired"] and report["residual_children"] == 0 and not report["timed_out"],
            "NTFS population client failed or did not retire")
    receipt = dict(schema=1, source_commit=commit, source_tree=tree,
                   harness_sha256=sha(read_bounded(harness, 32 * 1024**2)),
                   process_receipt=f"{run.name}/result.json",
                   scope="driver-free NTFS correctness and per-file accounting; not a latency or volume-occupancy comparison")
    if named:
        require(read_bounded(args.named_fixture) == fixture_data, "Named source fixture changed during trial")
        receipt["named_fixture"] = dict(corpus=args.named_corpus, layout=args.named_layout,
                                        bytes=len(fixture_data), sha256=sha(fixture_data))
    unavailable = re.findall(r"^ntfs_population_reference unavailable=1 ntfs=([01]) native_compression=([01])\s*$",
                             log, re.MULTILINE)
    if unavailable:
        require(len(unavailable) == 1 and unavailable[0] != ("1", "1"), "Conflicting comparator availability")
        require(not artifacts and not any(work.iterdir()), "Unsupported comparator left a partially executed trial")
        receipt.update(status="unavailable", ntfs=unavailable[0][0] == "1",
                       native_compression=unavailable[0][1] == "1")
    elif named:
        require(set(artifacts) == {"plain-allocation.jsonl", "compressed-allocation.jsonl"}, "Named NTFS receipt set differs")
        final, directories = named
        pair = verify_named_pair(work, artifacts, final, directories, log)
        receipt.update(verify_native_volume(log), status="matched", pair=pair)
        receipt["named_files"] = [{"path": path, "bytes": count, "sha256": digest}
                                  for path, (count, digest) in final.items()]
    else:
        pair = verify_pair(artifacts["plain-client.jsonl"], artifacts["compressed-client.jsonl"],
                           artifacts["plain-allocation.jsonl"], artifacts["compressed-allocation.jsonl"])
        receipt.update(verify_native_summary(log, pair["operations"]), status="matched", pair=pair)
        if args.mounted_transcript:
            mounted = read_bounded(args.mounted_transcript)
            receipt["mounted_prefix"] = verify_mounted_prefix(artifacts["plain-client.jsonl"], mounted)
            receipt["mounted_transcript_sha256"] = sha(mounted)
    with (evidence / ("ntfs-named.json" if named else "ntfs-population.json")).open("x", encoding="utf-8") as output:
        json.dump(receipt, output, indent=2)
        output.write("\n")
    print(json.dumps(receipt, sort_keys=True), flush=True)


if __name__ == "__main__":
    main()
