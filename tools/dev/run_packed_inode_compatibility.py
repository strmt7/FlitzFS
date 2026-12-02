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


def run_matrix(programs, root):
    paths = []

    def execute(reader, args, output=None):
        command = [str(programs[reader]), *map(str, args)]
        if output is None:
            result = subprocess.run(command, cwd=root, capture_output=True, timeout=60)
        else:
            path = root / output
            with path.open("xb") as stream:
                paths.append(path)
                result = subprocess.run(command, cwd=root, stdout=stream, stderr=subprocess.PIPE, timeout=60)
        if result.returncode:
            raise RuntimeError(f"{reader} {args} exited {result.returncode}: {result.stderr.decode()}")
        return result

    def inspect_both(name, unit, activation):
        path = root / name
        initial = digest(path)
        observations = {}
        for reader in ("prepacked", "current"):
            refusal = activation == "packed" and reader == "prepacked"
            expected = "refuse" if refusal else "accept"
            result = execute(reader, ["inspect", unit, path, expected]).stdout.decode().strip()
            status, *fields = result.split()
            counts = {key: int(value) for key, value in (field.split("=", 1) for field in fields)}
            expected_status = "unsupported_indexed_root" if refusal else "exact"
            if status != expected_status or counts.get("writes") != 0 or counts.get("fences") != 0 or digest(path) != initial:
                raise RuntimeError(f"{reader} returned a different recovery result for {name}: {result}")
            observations[reader] = {"status": status, **counts}
        if activation == "inline" and observations["prepacked"] != observations["current"]:
            raise RuntimeError(f"Readers selected different inline checkpoints for {name}")
        leaf = name + ".export"
        execute("cli", ["volume-extract", path, "Data/sparse", leaf])
        exported = root / leaf
        paths.append(exported)
        if exported.read_bytes() != SPARSE or digest(path) != initial:
            raise RuntimeError(f"CPU extraction changed the fixture or exported different sparse bytes for {name}")
        return {"file": name, "sha256": initial, "physical_bytes": path.stat().st_size,
                "activation": activation, "readers": observations, "cli_export_sha256": digest(exported)}

    def migrate(unit, source, name, stop):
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
            stem = f"{layout}-{unit}"
            old = f"{stem}-old.inline"
            new = f"{stem}-current.inline"
            execute("prepacked", ["make", unit, layout], old)
            execute("current", ["make", unit, layout], new)
            cases = {"prepacked_producer": inspect_both(old, unit, "inline"),
                     "current_inline_producer": inspect_both(new, unit, "inline")}
            partial = f"{stem}-partial"
            cases["partial"] = migrate(unit, old, partial, "first")
            cases["resumed"] = migrate(unit, partial, f"{stem}-resumed", "all")
            cases["continuous"] = migrate(unit, old, f"{stem}-continuous", "all")
            resumed_rows = cases["partial"]["packed_rows"] + cases["resumed"]["packed_rows"]
            if resumed_rows != 24 or cases["continuous"]["packed_rows"] != 24:
                raise RuntimeError(f"{stem} did not convert the same 24 eligible inodes")
            last = cases["partial"]["writes_and_fences"] - 1
            if last <= 0:
                raise RuntimeError(f"{stem} published without the expected write and fence sequence")
            cases["cut_at_first_write"] = migrate(unit, old, f"{stem}-first-cut", "0:0")
            cases["cut_before_final_fence"] = migrate(unit, old, f"{stem}-pre-final-cut", f"0:{last}")
            cases["cut_after_final_fence"] = migrate(unit, old, f"{stem}-post-final-cut", f"1:{last}")
            initial = cases["prepacked_producer"]["readers"]["current"]["checkpoint"]
            selected = cases["partial"]["checkpoint"]
            if selected <= initial or any(case["checkpoint"] not in (initial, selected)
                                         for name, case in cases.items() if name.startswith("cut_")):
                raise RuntimeError(f"{stem} selected an unrelated checkpoint after an interrupted activation")
            if (cases["cut_at_first_write"]["activation"] != "inline" or
                    cases["cut_after_final_fence"]["activation"] != "packed"):
                raise RuntimeError(f"{stem} did not exercise both supported activation outcomes")
            rows.append({"failure_unit": unit, "backing_layout": layout, "cases": cases})
            for path in paths:
                path.unlink()
            paths.clear()
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("prepacked", "current", "cli", "report"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    if args.report.exists():
        raise FileExistsError(args.report)
    programs = {name: getattr(args, name).resolve(strict=True) for name in ("prepacked", "current", "cli")}
    for path in programs.values():
        if not path.is_file() or not os.access(path, os.X_OK):
            raise ValueError(f"Expected a regular executable file at {path}")
    executables = {name: digest(path) for name, path in programs.items()}
    ram = Path("/dev/shm")
    filesystem = subprocess.check_output(["stat", "-f", "-c", "%T", ram], text=True, timeout=10).strip()
    space = os.statvfs(ram)
    if filesystem != "tmpfs" or space.f_bavail * space.f_frsize < 2 * 1024**3:
        raise RuntimeError("Compatibility fixtures require at least 2 GiB free on the Linux RAM filesystem")
    address_cap = 6 * 1024**3
    soft, hard = resource.getrlimit(resource.RLIMIT_AS)
    limits = [limit for limit in (soft, hard, address_cap) if limit != resource.RLIM_INFINITY]
    resource.setrlimit(resource.RLIMIT_AS, (min(limits), hard))
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    root = Path(tempfile.mkdtemp(prefix="flitzfs-packed-inode-compat-", dir=ram))
    try:
        rows = run_matrix(programs, root)
        if {name: digest(path) for name, path in programs.items()} != executables:
            raise RuntimeError("An executable changed during the compatibility run")
        with args.report.open("x", encoding="utf-8") as report:
            json.dump({"schema": 1, "executables_sha256": executables, "layouts": rows}, report, indent=2)
            report.write("\n")
    except Exception:
        print(f"Retained fixture directory {root}", flush=True)
        raise
    root.rmdir()


if __name__ == "__main__":
    main()
