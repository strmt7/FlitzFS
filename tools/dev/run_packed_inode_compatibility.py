#!/usr/bin/env python3
"""Compare pre-feature and current CPU readers in owned memory-backed models."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import sys
from contextlib import nullcontext
import subprocess
import tempfile

if sys.platform == "linux":
    import resource
else:
    resource = None


MODEL_CAPACITY = 64 * 1024**2
SPARSE = bytes(2 * 65536 - 19) + bytes((17 * i + 9) % 251 for i in range(103))
CODED = bytes(((i // 32) ^ ((i // 4096) * 17) ^ (i % 7)) % 251 for i in range(2 * 65536 + 257))


def digest(path):
    value = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            value.update(block)
    return value.hexdigest()


def free_fixture_bytes(root):
    """Return available bytes and allocation granularity for the admitted platform."""
    if sys.platform == "win32":
        return shutil.disk_usage(root).free, 1
    space = os.statvfs(root)
    return space.f_bavail * space.f_frsize, space.f_frsize


def run_matrix(programs, root, progress=None, *, check_range=False, check_writable=False,
               job_slot=None, profile="raw"):
    """Return exact compatibility cases after bounded sequential child execution."""
    if resource is None and job_slot is None:
        raise RuntimeError("Disposable Windows compatibility requires private-job accounting")
    if profile not in ("raw", "zstd", "lz4"):
        raise ValueError("Unknown compatibility codec profile")
    if profile != "raw" and "raw_reader" not in programs:
        raise ValueError("Codec compatibility requires a same-source raw reader")
    progress = {} if progress is None else progress
    progress["completed_cases"] = 0
    initial_free, _ = free_fixture_bytes(root)
    budget = initial_free // 2
    if job_slot is not None:
        # Each emitted model is independently capped at 64 MiB. Charge the
        # maximum possible serialized outputs rather than treating disk as RAM.
        budget = min(budget, 4 * MODEL_CAPACITY)
        progress["windows_job_admission"] = []
    reserve = initial_free - budget
    original_limits = resource.getrlimit(resource.RLIMIT_FSIZE) if resource else None

    def discard(*names):
        for name in names:
            (root / name).unlink()

    def execute(reader, args, output=None):
        command = [str(programs[reader]), *map(str, args)]
        if profile != "raw" and reader in ("prepacked", "current", "raw_reader"):
            command.append(f"--profile={profile}")
        invocation = {"reader": reader, "arguments": command[1:], "output": output, "phase": "admitting"}
        progress["invocation"] = invocation
        free, block = free_fixture_bytes(root)
        retained = sum(path.stat().st_size if job_slot is not None else path.stat().st_blocks * 512
                       for path in root.iterdir())
        # Bound the next file before the child writes it, including CLI exports.
        limit = min(budget - retained, free - reserve) // block * block
        if original_limits is not None:
            soft, hard = original_limits
            if soft != resource.RLIM_INFINITY:
                limit = min(limit, soft)
        invocation["file_limit_bytes"] = limit
        if limit <= 0:
            lane = "disposable" if job_slot is not None else "RAM"
            raise RuntimeError(f"Insufficient free {lane} fixture space for {reader} {args}")
        if job_slot is not None:
            export_bytes = max(len(SPARSE), len(CODED)) if profile != "raw" else len(SPARSE)
            required = MODEL_CAPACITY if output is not None else export_bytes if reader == "cli" else 0
            if limit < required:
                raise RuntimeError(f"Insufficient disposable fixture space for {reader} {args}")
            invocation["job_before"] = job_slot()
        else:
            resource.setrlimit(resource.RLIMIT_FSIZE, (limit, hard))
        launch_failed = False
        try:
            invocation["phase"] = "running"
            with (root / output).open("xb") if output is not None else nullcontext(subprocess.PIPE) as stream:
                result = subprocess.run(command, cwd=root, stdout=stream, stderr=subprocess.PIPE, timeout=60)
        except BaseException:
            launch_failed = True
            raise
        finally:
            if job_slot is not None:
                try:
                    invocation["job_after"] = job_slot()
                except Exception as error:
                    invocation["job_retirement_error"] = str(error)[:400]
                    if not launch_failed:
                        raise
                else:
                    progress["windows_job_admission"].append({"reader": reader, "action": str(args[0]),
                        "before": invocation["job_before"], "after": invocation["job_after"]})
            else:
                resource.setrlimit(resource.RLIMIT_FSIZE, original_limits)
        if job_slot is not None and output is not None and (root / output).stat().st_size > MODEL_CAPACITY:
            raise RuntimeError(f"Serialized model exceeds its capacity: {output}")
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

    def export(name, path, member, expected, suffix, *, offset=None):
        """Check independent selected extraction without changing the source fixture."""
        leaf = name + suffix
        initial = digest(path)
        args = ["volume-extract", path, member, leaf]
        if offset is not None:
            args = ["volume-salvage", path, member, leaf, "--range", offset, len(expected)]
        execute("cli", args)
        exported = root / leaf
        if exported.read_bytes() != expected or digest(path) != initial:
            raise RuntimeError(f"CPU extraction changed the fixture or exported different bytes for {name}: {member}")
        value = digest(exported)
        discard(leaf)
        return value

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
                    observed.get("fences") != 0 or digest(path) != initial or
                    (not refusal and observed.get("files") != 25 + (profile != "raw"))):
                raise RuntimeError(f"{reader} returned a different recovery result for {name}: {observed}")
            observations[reader] = observed
        if activation == "inline" and observations["prepacked"] != observations["current"]:
            raise RuntimeError(f"Readers selected different inline checkpoints for {name}")
        export_digest = export(name, path, "Data/sparse", SPARSE, ".export")
        record = {"file": name, "sha256": initial, "physical_bytes": path.stat().st_size,
                  "activation": activation, "readers": observations, "cli_export_sha256": export_digest}
        if profile != "raw":
            result = execute("raw_reader", ["codec-refusal", unit, path]).stdout.decode().strip()
            expected = "codec_required writes=0 fences=0 attach_writes=0 attach_fences=0"
            if result != expected or digest(path) != initial:
                raise RuntimeError(f"Raw-only codec refusal did not preserve {name}: {result}")
            record["raw_reader_refusal"] = result
            record["cli_codec_export_sha256"] = export(name, path, "Data/z-coded", CODED, ".coded-export")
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
            record["cli_range_export_sha256"] = export(
                name, path, "Data/sparse", SPARSE[offset:offset + length], ".range", offset=offset)
            if profile != "raw":
                offset = 65536 - 30
                record["cli_codec_range_export_sha256"] = export(
                    name, path, "Data/z-coded", CODED[offset:offset + length], ".coded-range", offset=offset)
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
        return {**dict(zip(fields, map(int, numbers))), "migration": stop,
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
    roots = parser.add_mutually_exclusive_group()
    roots.add_argument("--ram-root", type=Path, help="parent directory on Linux tmpfs (default /dev/shm)")
    roots.add_argument("--disposable-root", type=Path, help="prequalified disposable hosted Windows fixture directory")
    parser.add_argument("--check-range", action="store_true", help="check the current CLI's selected range recovery")
    parser.add_argument("--check-writable", action="store_true", help="check writable reopen, refusal and an acknowledged edit on a RAM copy")
    parser.add_argument("--profile", choices=("raw", "zstd", "lz4"), default="raw",
                        help="raw preserves the original fixture; other profiles require both CPU codecs")
    parser.add_argument("--raw-reader", type=Path, help="same-source raw fixture required for codec profiles")
    args = parser.parse_args()
    if args.report.exists():
        raise FileExistsError(args.report)
    programs = {name: getattr(args, name).resolve(strict=True) for name in ("prepacked", "current", "cli")}
    if args.profile != "raw":
        if args.raw_reader is None:
            parser.error("--raw-reader is required for codec profiles")
        programs["raw_reader"] = args.raw_reader.resolve(strict=True)
    elif args.raw_reader is not None:
        parser.error("--raw-reader is only used for codec profiles")
    for path in programs.values():
        if not path.is_file() or not os.access(path, os.X_OK):
            raise ValueError(f"Expected a regular executable file at {path}")
    executables = {name: digest(path) for name, path in programs.items()}
    job_slot = None
    if sys.platform == "linux" and args.disposable_root is None:
        ram = (args.ram_root or Path("/dev/shm")).resolve(strict=True)
        filesystem = subprocess.check_output(["stat", "-f", "-c", "%T", ram], text=True, timeout=10).strip()
        if filesystem != "tmpfs" or not ram.is_dir():
            raise RuntimeError("Compatibility fixtures require an existing Linux tmpfs directory")
        address_cap = 6 * 1024**3
        soft, hard = resource.getrlimit(resource.RLIMIT_AS)
        limits = [limit for limit in (soft, hard, address_cap) if limit != resource.RLIM_INFINITY]
        resource.setrlimit(resource.RLIMIT_AS, (min(limits), hard))
        resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
        parent = ram
    elif sys.platform == "win32" and args.disposable_root is not None and os.environ.get("GITHUB_ACTIONS") == "true":
        # The hosted workflow explicitly supplies its new fixture parent. The
        # environment label alone does not qualify the path or contain children.
        parent = args.disposable_root.resolve(strict=True)
        runner_temp = Path(os.environ["RUNNER_TEMP"]).resolve(strict=True)
        if not parent.is_dir() or not parent.is_relative_to(runner_temp) or shutil.disk_usage(parent).free < 2 * 1024**3:
            raise RuntimeError("Compatibility fixtures require an owned disposable directory with 2 GiB free")
        sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "ci"))
        from check_portable_cpu import contain, wait_for_job_slot
        contain()
        job_slot = wait_for_job_slot
    else:
        raise RuntimeError("Use Linux tmpfs or the explicit disposable Windows hosted lane")
    root = Path(tempfile.mkdtemp(prefix="flitzfs-packed-inode-compat-", dir=parent))
    progress = {"phase": "running_matrix"}
    try:
        rows = run_matrix(programs, root, progress, check_range=args.check_range, check_writable=args.check_writable,
                          job_slot=job_slot, profile=args.profile)
        progress["phase"] = "checking_executables"
        if {name: digest(path) for name, path in programs.items()} != executables:
            raise RuntimeError("An executable changed during the compatibility run")
        progress["phase"] = "writing_report"
        with args.report.open("x", encoding="utf-8") as report:
            evidence = {"schema": 1, "executables_sha256": executables, "layouts": rows}
            if args.profile != "raw":
                evidence["codec_profile"] = args.profile
            if job_slot is not None:
                evidence["windows_job_admission"] = progress["windows_job_admission"]
            json.dump(evidence, report, indent=2)
            report.write("\n")
    except Exception as error:
        print(f"Retained fixture directory {root}", flush=True)
        write_failure_receipt(root, executables, progress, error)
        raise
    root.rmdir()


if __name__ == "__main__":
    main()
