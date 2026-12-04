#!/usr/bin/env python3
"""Compare pre-feature and current CPU readers on owned RAM volume images."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import resource
import subprocess
import tempfile


SPARSE = bytes(2 * 65536 - 19) + bytes((17 * i + 9) % 251 for i in range(103))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def free_fixture_bytes(root):
    space = os.statvfs(root)
    return space.f_bavail * space.f_frsize, space.f_frsize


def run_matrix(programs, root, progress=None, *, check_range=False, check_writable=False):
    progress = {} if progress is None else progress
    progress["completed_cases"] = 0
    initial_free, _ = free_fixture_bytes(root)
    budget = initial_free // 2
    reserve = initial_free - budget
    original_limits = resource.getrlimit(resource.RLIMIT_FSIZE)

    def discard(*names):
        for name in names:
            (root / name).unlink()

    def execute(reader, args, output=None):
        command = [str(programs[reader]), *map(str, args)]
        invocation = {"reader": reader, "arguments": command[1:], "output": output, "phase": "admitting"}
        progress["invocation"] = invocation
        free, block = free_fixture_bytes(root)
        retained = sum(path.stat().st_blocks * 512 for path in root.iterdir())
        # Bound the next file before the child writes it, including CLI exports.
        limit = min(budget - retained, free - reserve) // block * block
        soft, hard = original_limits
        if soft != resource.RLIM_INFINITY:
            limit = min(limit, soft)
        invocation["file_limit_bytes"] = limit
        if limit <= 0:
            raise RuntimeError(f"Insufficient free RAM fixture space for {reader} {args}")
        resource.setrlimit(resource.RLIMIT_FSIZE, (limit, hard))
        try:
            invocation["phase"] = "running"
            if output is None:
                result = subprocess.run(command, cwd=root, capture_output=True, timeout=60)
            else:
                with (root / output).open("xb") as stream:
                    result = subprocess.run(command, cwd=root, stdout=stream, stderr=subprocess.PIPE, timeout=60)
        finally:
            resource.setrlimit(resource.RLIMIT_FSIZE, original_limits)
        invocation.update(phase="exited", returncode=result.returncode)
        if result.returncode:
            raise RuntimeError(f"{reader} {args} exited {result.returncode}: {result.stderr.decode()}")
        return result

    def observe(reader, action, unit, path, refusal):
        expected = "refuse" if refusal else "accept"
        result = execute(reader, [action, unit, path, expected]).stdout.decode().strip()
        status, *fields = result.split()
        counts = {key: int(value) for key, value in (field.split("=", 1) for field in fields)}
        return {"status": status, **counts}

    def inspect_both(name, unit, activation):
        progress["fixture"] = name
        path = root / name
        initial = digest(path)
        observations = {}
        for reader in ("prepacked", "current"):
            refusal = activation == "packed" and reader == "prepacked"
            observed = observe(reader, "inspect", unit, path, refusal)
            expected_status = "unsupported_indexed_root" if refusal else "exact"
            if (observed["status"] != expected_status or observed.get("writes") != 0 or
                    observed.get("fences") != 0 or digest(path) != initial):
                raise RuntimeError(f"{reader} returned a different recovery result for {name}: {observed}")
            observations[reader] = observed
        if activation == "inline" and observations["prepacked"] != observations["current"]:
            raise RuntimeError(f"Readers selected different inline checkpoints for {name}")
        leaf = name + ".export"
        execute("cli", ["volume-extract", path, "Data/sparse", leaf])
        exported = root / leaf
        if exported.read_bytes() != SPARSE or digest(path) != initial:
            raise RuntimeError(f"CPU extraction changed the fixture or exported different sparse bytes for {name}")
        export_digest = digest(exported)
        discard(leaf)
        record = {"file": name, "sha256": initial, "physical_bytes": path.stat().st_size,
                  "activation": activation, "readers": observations, "cli_export_sha256": export_digest}
        if check_writable:
            writers = {}
            for reader, inspected in observations.items():
                refusal = inspected["status"] == "unsupported_indexed_root"
                observed = observe(reader, "writable", unit, path, refusal)
                expected = "unsupported_indexed_root" if refusal else "writable_exact"
                if observed["status"] != expected or digest(path) != initial:
                    raise RuntimeError(f"{reader} returned an inconsistent writable result for {name}: {observed}")
                if refusal:
                    valid = all(observed.get(key) == 0 for key in
                                ("attach_writes", "attach_fences", "mutation_writes", "mutation_fences"))
                else:
                    valid = (observed["attach_checkpoint"] >= inspected["checkpoint"] and
                             (observed["attach_writes"] == 0 or observed["degraded_input"] == 1) and
                             observed["mutation_writes"] > 0 and observed["mutation_fences"] > 0 and
                             observed["checkpoint"] > observed["attach_checkpoint"] and
                             observed["sequence"] > inspected["sequence"])
                if not valid:
                    raise RuntimeError(f"{reader} did not confirm the writable compatibility result for {name}: {observed}")
                writers[reader] = observed
            record["writable_readers"] = writers
        if check_range:
            offset, length = 2 * 65536 - 30, 96
            leaf = name + ".range"
            execute("cli", ["volume-salvage", path, "Data/sparse", leaf, "--range", offset, length])
            exported = root / leaf
            if exported.read_bytes() != SPARSE[offset:offset + length] or digest(path) != initial:
                raise RuntimeError(f"CPU range recovery changed the fixture or exported different sparse bytes for {name}")
            record["cli_range_export_sha256"] = digest(exported)
            discard(leaf)
        progress["completed_cases"] += 1
        return record

    def migrate(unit, source, name, stop):
        progress["fixture"] = name
        path = root / source
        initial = digest(path)
        message = execute("current", ["migrate", unit, path, stop], name).stderr.decode().strip()
        match = re.fullmatch(r"verified activation=(inline|packed) packed_rows=(\d+) calls=(\d+) steps=(\d+) "
                             r"generation=(\d+) checkpoint=(\d+) sequence=(\d+)", message)
        if not match or digest(path) != initial:
            raise RuntimeError(f"migration changed its input or returned invalid evidence: {message}")
        activation, *numbers = match.groups()
        fields = ("packed_rows", "writes_and_fences", "steps", "generation", "checkpoint", "sequence")
        return {**dict(zip(fields, map(int, numbers), strict=True)), "migration": stop,
                **inspect_both(name, unit, activation)}

    rows = []
    for unit in (4096, 65536):
        for layout in ("linear", "packed"):
            progress.update(failure_unit=unit, backing_layout=layout)
            stem = f"{layout}-{unit}"
            old = f"{stem}-old.inline"
            new = f"{stem}-current.inline"
            progress["fixture"] = old
            execute("prepacked", ["make", unit, layout], old)
            progress["fixture"] = new
            execute("current", ["make", unit, layout], new)
            cases = {"prepacked_producer": inspect_both(old, unit, "inline"),
                     "current_inline_producer": inspect_both(new, unit, "inline")}
            discard(new)
            partial = f"{stem}-partial"
            resumed = f"{stem}-resumed"
            continuous = f"{stem}-continuous"
            cases["partial"] = migrate(unit, old, partial, "first")
            cases["resumed"] = migrate(unit, partial, resumed, "all")
            initial = cases["prepacked_producer"]["readers"]["current"]["checkpoint"]
            selected = cases["partial"]["checkpoint"]
            last = cases["partial"]["writes_and_fences"] - 1
            if selected <= initial or last <= 0:
                raise RuntimeError(f"{stem} published without the expected checkpoint and fence sequence")
            if cases["partial"]["packed_rows"] + cases["resumed"]["packed_rows"] != 24:
                raise RuntimeError(f"{stem} resumed without converting all 24 eligible inodes")
            discard(partial, resumed)
            cases["continuous"] = migrate(unit, old, continuous, "all")
            if cases["continuous"]["packed_rows"] != 24:
                raise RuntimeError(f"{stem} ran continuously without converting all 24 eligible inodes")
            discard(continuous)
            cuts = (("cut_at_first_write", "first-cut", "0:0", "inline"),
                    ("cut_before_final_fence", "pre-final-cut", f"0:{last}", None),
                    ("cut_after_final_fence", "post-final-cut", f"1:{last}", "packed"))
            for label, suffix, stop, activation in cuts:
                name = f"{stem}-{suffix}"
                case = migrate(unit, old, name, stop)
                if case["checkpoint"] not in (initial, selected) or (activation and case["activation"] != activation):
                    raise RuntimeError(f"{stem} selected an unexpected activation for {label}")
                cases[label] = case
                discard(name)
            discard(old)
            rows.append({"failure_unit": unit, "backing_layout": layout, "cases": cases})
    return rows


def write_failure_receipt(root, executables, progress, error):
    failure = {"type": type(error).__name__, "message": str(error)[:2000]}
    if isinstance(error, subprocess.TimeoutExpired):
        failure["timeout_seconds"] = error.timeout
    receipt = root / "compatibility-failure.json"
    try:
        retained = [{"name": path.name, "bytes": path.lstat().st_size} for path in sorted(root.iterdir())]
        with receipt.open("x", encoding="utf-8") as output:
            json.dump({"schema": 1, "executables_sha256": executables, "progress": progress,
                       "error": failure, "retained_files": retained}, output, indent=2)
            output.write("\n")
    except OSError as write_error:
        print(f"Could not write compatibility failure receipt: {write_error}", flush=True)
    else:
        print(f"Compatibility failure receipt {receipt}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("prepacked", "current", "cli", "report"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--ram-root", type=Path, default=Path("/dev/shm"), help="parent directory on Linux tmpfs")
    parser.add_argument("--check-range", action="store_true", help="check the current CLI's selected range recovery")
    parser.add_argument("--check-writable", action="store_true", help="check writable reopen, refusal and an acknowledged edit on a RAM copy")
    args = parser.parse_args()
    if args.report.exists():
        raise FileExistsError(args.report)
    programs = {name: getattr(args, name).resolve(strict=True) for name in ("prepacked", "current", "cli")}
    for path in programs.values():
        if not path.is_file() or not os.access(path, os.X_OK):
            raise ValueError(f"Expected a regular executable file at {path}")
    executables = {name: digest(path) for name, path in programs.items()}
    ram = args.ram_root.resolve(strict=True)
    filesystem = subprocess.check_output(["stat", "-f", "-c", "%T", ram], text=True, timeout=10).strip()
    if filesystem != "tmpfs" or not ram.is_dir():
        raise RuntimeError("Compatibility fixtures require an existing Linux tmpfs directory")
    address_cap = 6 * 1024**3
    soft, hard = resource.getrlimit(resource.RLIMIT_AS)
    limits = [limit for limit in (soft, hard, address_cap) if limit != resource.RLIM_INFINITY]
    resource.setrlimit(resource.RLIMIT_AS, (min(limits), hard))
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    root = Path(tempfile.mkdtemp(prefix="flitzfs-packed-inode-compat-", dir=ram))
    progress = {"phase": "running_matrix"}
    try:
        rows = run_matrix(programs, root, progress, check_range=args.check_range, check_writable=args.check_writable)
        progress["phase"] = "checking_executables"
        if {name: digest(path) for name, path in programs.items()} != executables:
            raise RuntimeError("An executable changed during the compatibility run")
        progress["phase"] = "writing_report"
        with args.report.open("x", encoding="utf-8") as report:
            json.dump({"schema": 1, "executables_sha256": executables, "layouts": rows}, report, indent=2)
            report.write("\n")
    except Exception as error:
        print(f"Retained fixture directory {root}", flush=True)
        write_failure_receipt(root, executables, progress, error)
        raise
    root.rmdir()


if __name__ == "__main__":
    main()
