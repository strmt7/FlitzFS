#!/usr/bin/env python3
"""Qualify the relocated Windows Explorer helper and RAM-backed callbacks."""

import argparse
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import sys
import tempfile

from bind_installed_amd_package import bounded_file, unique_object
from check_portable_cpu import require
from stage_volume_app import APP, WINFSP, digest


TOOLS = Path(__file__).resolve().parents[1]
ATTACHMENTS = "flitzfs_volume_attachment_tests.exe"


def owned_directory(path):
    state = path.lstat()
    require(stat.S_ISDIR(state.st_mode) and not getattr(state, "st_file_attributes", 0) & 0x400,
            f"Expected ordinary qualification directory: {path}")
    return path


def write_new(path, data):
    with path.open("xb") as output:
        output.write(data)


def capture_stage(build, provenance, source_commit):
    staged = list(build.glob("flitzfs-volume-*"))
    require(len(staged) == 1, "Expected one freshly staged Explorer bundle")
    bundle = owned_directory(staged[0])
    manifest_data = bounded_file(bundle / "bundle.json", 64 * 1024)
    manifest = json.loads(manifest_data, object_pairs_hook=unique_object)
    require(manifest["schema"] == 1 and manifest["development_artifact"] is True
            and manifest["architecture"] == "AMD64" and manifest["entry_point"] == APP
            and manifest["application_delay_imports"] == [WINFSP]
            and manifest["approved_amd_manifest_sha256"] is None,
            "Expected CPU-only Explorer stage with a private WinFsp delay import")
    require({path.name for path in bundle.iterdir()} == {APP, WINFSP, "bundle.json"},
            "Unexpected files in the Explorer bundle")
    application = bounded_file(bundle / APP, 32 * 1024**2)
    sdk = bounded_file(bundle / WINFSP, 8 * 1024**2)
    require(manifest["files"] == [
        dict(path=APP, bytes=len(application), sha256=digest(application)),
        dict(path=WINFSP, bytes=len(sdk), sha256=digest(sdk)),
    ], "Explorer bundle bytes differ from the manifest")
    require(application == bounded_file(build / "Release" / APP, 32 * 1024**2),
            "Staged application differs from the selected build")

    sdk_record = json.loads(provenance, object_pairs_hook=unique_object)
    lock = json.loads(bounded_file(TOOLS / "winfsp-sdk-lock.json", 16 * 1024))
    require(sdk_record["commit"] == source_commit and sdk_record["profile"] == "Stable"
            and sdk_record["dependency"] == lock and sdk_record["msi_bytes"] == lock["bytes"]
            and all(sdk_record[key] is False for key in ("driver_evidence", "driver_installed", "driver_loaded")),
            "WinFsp provenance differs from the exact-source user-mode SDK profile")
    require([row for row in sdk_record["payloads"] if row["path"] == f"bin/{WINFSP}"] == [
        dict(path=f"bin/{WINFSP}", bytes=len(sdk), sha256=digest(sdk)),
    ], "Staged WinFsp runtime differs from the pinned SDK payload")
    return manifest_data, application, sdk


def run_case(evidence, label, directory, executable, arguments, expected, marker=None):
    result = subprocess.run(
        [sys.executable, "-B", str(TOOLS / "dev" / "windows_run.py"),
         "--output-root", str(evidence), "--timeout", "60", "--processes", "2",
         "--", str(executable), *arguments],
        cwd=directory, capture_output=True, text=True, encoding="utf-8", timeout=75,
    )
    print(result.stdout.strip(), flush=True)
    if result.stderr:
        print(result.stderr.strip(), file=sys.stderr, flush=True)
    report = json.loads(result.stdout)
    run = Path(report["run"])
    require(run.parent == evidence and run.name.startswith("local-run-"),
            f"Unexpected process evidence location for {label}")
    if marker:
        log = bounded_file(run / "output.log", 256 * 1024).decode("utf-8", errors="replace")
        print(log.rstrip(), flush=True)
        require("attachment_sdk_binding delay_loaded=1 verified_exports=1" in log and marker in log,
                f"Missing verified WinFsp callback evidence for {label}")
    require(result.returncode == (0 if expected == 0 else 1) and report["exit_code"] == expected
            and report["error"] is None and report["stop_reason"] is None
            and report["creation_time_job"] and report["exit_confirmed"] and report["tree_retired"]
            and report["residual_children"] == 0 and not report["timed_out"],
            f"Unexpected exit or incomplete retirement for {label}")
    return dict(case=label, exit_code=expected, tree_retired=True,
                receipt=f"{run.name}/result.json")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, required=True)
    args = parser.parse_args()
    require(os.name == "nt", "Explorer qualification requires Windows")
    source_commit = os.environ["GITHUB_SHA"]
    require(re.fullmatch(r"[a-f0-9]{40}", source_commit), "Exact source commit is required")
    build = owned_directory(args.build_dir.absolute()).resolve(strict=True)
    sdk_provenance = bounded_file(Path(os.environ["FLITZFS_WINFSP_PROVENANCE"]), 64 * 1024)
    manifest, application, sdk = capture_stage(build, sdk_provenance, source_commit)
    harness = build / "Release" / ATTACHMENTS
    harness_digest = digest(bounded_file(harness, 32 * 1024**2))

    temporary = Path(os.environ["RUNNER_TEMP"]).resolve(strict=True)
    owned = Path(tempfile.mkdtemp(prefix="flitzfs-explorer-", dir=temporary))
    evidence = owned / "evidence"
    evidence.mkdir()
    write_new(evidence / "bundle.json", manifest)
    cases = [
        run_case(evidence, "memory attachment", owned, harness, [], 0, "attachment_lifecycle "),
        run_case(evidence, "file attachment backed by memory", owned, harness,
                 ["--memory-volume-file"], 0, "selected_volume_file "),
        run_case(evidence, "ordinary directory retirement", owned, harness,
                 ["--mount-retirement-witness", str(owned)], 0, "mount_retirement_witness observer=1 "),
    ]
    matching = owned / "Relocated Explorer helper"
    matching.mkdir()
    write_new(matching / APP, application)
    write_new(matching / WINFSP, sdk)
    write_new(matching / "bundle.json", manifest)
    cases.append(run_case(evidence, "matching private DLL", owned, matching / APP, ["--check-installation"], 0))

    # Keep a verified runtime in the working directory. Only the executable's
    # private directory can supply the bound runtime.
    for label, contents in (("missing", None), ("changed", sdk[:-1] + bytes([sdk[-1] ^ 1]))):
        negative = owned / label
        negative.mkdir()
        write_new(negative / APP, application)
        if contents is not None:
            write_new(negative / WINFSP, contents)
        cases.append(run_case(evidence, f"{label} private DLL", matching, negative / APP,
                              ["--check-installation"], 5))

    receipt = dict(source_commit=source_commit, profile="Explorer helper, in-memory callbacks and ordinary directory retirement",
                   bundle_sha256=digest(manifest), sdk_provenance_sha256=digest(sdk_provenance),
                   attachment_harness_sha256=harness_digest, cases=cases)
    write_new(evidence / "explorer-qualification.json", (json.dumps(receipt, indent=2) + "\n").encode("utf-8"))
    print(json.dumps(receipt, sort_keys=True), flush=True)


if __name__ == "__main__":
    main()
