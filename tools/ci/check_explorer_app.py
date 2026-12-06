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
from check_portable_cpu import audit_windows_cpu, check_native_salvage_prefix, check_native_volume_recovery, require
from stage_volume_app import APP, RECOVERY, WINFSP, checkout_binding, digest, inspect_binary
from volume_app_notices import EXPLORER_NOTICE_NAMES, capture_notices


TOOLS = Path(__file__).resolve().parents[1]
ATTACHMENTS = "flitzfs_volume_attachment_tests.exe"
RECOVERY_FIXTURES = "flitzfs_native_volume_file_tests.exe"
SDK_BUILD_INPUTS = {
    "winfsp_header": "include/winfsp/winfsp.h",
    "winfsp_fsctl_header": "include/winfsp/fsctl.h",
    "winfsp_library": "lib/winfsp-x64.lib",
}
BUILD_INPUTS = {
    "cmake", "cxx", "linker", "lz4_library", "lz4_header", "zstd_library", "zstd_header", "zstd_errors_header",
} | SDK_BUILD_INPUTS.keys()


def owned_directory(path):
    state = path.lstat()
    require(stat.S_ISDIR(state.st_mode) and not getattr(state, "st_file_attributes", 0) & 0x400,
            f"Expected ordinary qualification directory: {path}")
    return path


def write_new(path, data):
    with path.open("xb") as output:
        output.write(data)


def check_build_inputs(record, sdk_payloads):
    require(record["configuration"] == "Release" and record["generator"].startswith("Visual Studio ")
            and re.fullmatch(r"[0-9]+(?:\.[0-9]+)+", record["compiler_version"]),
            "Expected the configured Visual Studio Release toolchain")
    inputs = record["inputs"]
    require(inputs.keys() == BUILD_INPUTS, "Incomplete Explorer build input inventory")
    for role, file in inputs.items():
        require(file["name"] and type(file["bytes"]) is int and file["bytes"] > 0
                and re.fullmatch(r"[0-9a-f]{64}", file["sha256"]), f"Incomplete build input identity: {role}")
    for role, path in SDK_BUILD_INPUTS.items():
        selected = inputs[role]
        require(selected["name"] == Path(path).name and [row for row in sdk_payloads if row["path"] == path] == [
            dict(path=path, bytes=selected["bytes"], sha256=selected["sha256"]),
        ], f"Configured WinFsp input differs from the SDK payload: {role}")


def explorer_component_paths(manifest):
    """Return the closed component order for the optional notice-bearing CPU profile."""
    paths = (APP, WINFSP, RECOVERY)
    if "notices" in manifest:
        require([row["file"] for row in manifest["notices"]] == list(EXPLORER_NOTICE_NAMES),
                "Unexpected Explorer notice inventory")
        paths += tuple("notices/" + name for name in EXPLORER_NOTICE_NAMES)
    return paths


def capture_explorer_bundle(bundle, source):
    """Read one complete CPU Explorer bundle and reconcile its manifest and components."""
    bundle = owned_directory(bundle)
    manifest_data = bounded_file(bundle / "bundle.json", 64 * 1024)
    manifest = json.loads(manifest_data, object_pairs_hook=unique_object)
    require(manifest["schema"] == 1 and manifest["development_artifact"] is True
            and manifest["architecture"] == "AMD64" and manifest["entry_point"] == APP
            and manifest["application_delay_imports"] == [WINFSP]
            and manifest["recovery_entry_point"] == RECOVERY
            and manifest["approved_amd_manifest_sha256"] is None,
            "Expected CPU-only Explorer stage with a private WinFsp runtime and recovery executable")
    require(manifest.get("source") == source, "Explorer bundle differs from the checkout revision")
    paths = explorer_component_paths(manifest)
    top = {APP, WINFSP, RECOVERY, "bundle.json"}
    if "notices" in manifest:
        top.add("notices")
        directory = owned_directory(bundle / "notices")
        require({path.name for path in directory.iterdir()} == set(EXPLORER_NOTICE_NAMES),
                "Unexpected files in the Explorer notices")
    require({path.name for path in bundle.iterdir()} == top,
            "Unexpected files in the Explorer bundle")
    maximum = {APP: 32 * 1024**2, WINFSP: 8 * 1024**2, RECOVERY: 32 * 1024**2}
    payloads = {name: bounded_file(bundle / name, maximum.get(name, 65536)) for name in paths}
    require(manifest["files"] == [
        dict(path=name, bytes=len(data), sha256=digest(data)) for name, data in payloads.items()
    ], "Explorer bundle bytes differ from the manifest")
    if "notices" in manifest:
        for record in manifest["notices"]:
            data = payloads["notices/" + record["file"]]
            require(record.keys() == {"file", "bytes", "sha256", "source_repository", "source_revision"}
                    and record["bytes"] == len(data) and record["sha256"] == digest(data)
                    and record["source_repository"] and record["source_revision"],
                    f"Explorer notice differs from the manifest: {record['file']}")
    require(inspect_binary(payloads[APP], [WINFSP]) == manifest["application_os_imports"]
            and inspect_binary(payloads[WINFSP], []) == manifest["winfsp_os_imports"],
            "Helper or WinFsp imports differ from the bundle manifest")
    require(audit_windows_cpu(payloads[RECOVERY])["os_imports"] == manifest["recovery_os_imports"],
            "Staged recovery imports differ from the bundle manifest")
    return manifest_data, manifest, payloads


def capture_stage(build, provenance, source, *, require_notices=False):
    """Bind the complete staged bundle to its actual configured build and SDK."""
    staged = list(build.glob("flitzfs-volume-*"))
    require(len(staged) == 1, "Expected one freshly staged Explorer bundle")
    manifest_data, manifest, payloads = capture_explorer_bundle(staged[0], source)
    require(not require_notices or "notices" in manifest, "Source-bound Explorer qualification requires notices")
    if "notices" in manifest:
        notices, records = capture_notices(TOOLS.parent, source["commit"], explorer=True)
        require(manifest["notices"] == records
                and all(payloads["notices/" + name] == data for name, data in notices.items()),
                "Staged Explorer notices differ from the selected source")
    for name in (APP, RECOVERY):
        require(payloads[name] == bounded_file(build / "Release" / name, 32 * 1024**2),
                f"Staged {name} differs from the selected build")

    sdk_record = json.loads(provenance, object_pairs_hook=unique_object)
    lock = json.loads(bounded_file(TOOLS / "winfsp-sdk-lock.json", 16 * 1024))
    require(sdk_record["commit"] == source["commit"] and sdk_record["profile"] == "Stable"
            and sdk_record["dependency"] == lock and sdk_record["msi_bytes"] == lock["bytes"]
            and all(sdk_record[key] is False for key in ("driver_evidence", "driver_installed", "driver_loaded")),
            "WinFsp provenance differs from the exact-source user-mode SDK profile")
    require([row for row in sdk_record["payloads"] if row["path"] == f"bin/{WINFSP}"] == [
        dict(path=f"bin/{WINFSP}", bytes=len(payloads[WINFSP]), sha256=digest(payloads[WINFSP])),
    ], "Staged WinFsp runtime differs from the pinned SDK payload")
    check_build_inputs(manifest["build"], sdk_record["payloads"])
    return manifest_data, payloads


def materialize_explorer_bundle(owned, leaf, manifest, payloads, source):
    """Create a fresh side-by-side copy, publishing its manifest last and rechecking all bytes."""
    require(Path(leaf).name == leaf and leaf not in ("", ".", ".."), "Expected an owned package leaf")
    paths = explorer_component_paths(json.loads(manifest, object_pairs_hook=unique_object))
    require(tuple(payloads) == paths, "Expected captured CPU Explorer component inventory")
    destination = owned_directory(owned) / leaf
    destination.mkdir()
    if len(paths) > 3:
        (destination / "notices").mkdir()
    for name, data in payloads.items():
        write_new(destination / name, data)
    write_new(destination / "bundle.json", manifest)
    observed, _, components = capture_explorer_bundle(destination, source)
    require(observed == manifest and components == payloads, "Relocated bundle differs from its source")
    return destination


def retire_explorer_bundle(owned, leaf, manifest, payloads, source):
    """Remove only an independently rechecked, disposable package copy owned by this fixture."""
    require(Path(leaf).name == leaf and leaf not in ("", ".", ".."), "Expected an owned package leaf")
    destination = owned_directory(owned) / leaf
    observed, _, components = capture_explorer_bundle(destination, source)
    require(observed == manifest and components == payloads, "Package copy changed before retirement")
    # Remove the completeness marker first. Never recurse into a directory or
    # delete an unrecognized child; an interrupted retirement stays incomplete.
    (destination / "bundle.json").unlink()
    for name in components:
        (destination / name).unlink()
    if len(components) > 3:
        (destination / "notices").rmdir()
    destination.rmdir()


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


def check_bundled_recovery(owned, evidence, staged, generator):
    """Run the exact packaged recovery executable in a private directory by itself."""
    recovery_dir = owned / "Standalone recovery"
    recovery_dir.mkdir()
    recovery = recovery_dir / RECOVERY
    recovery_bytes = bounded_file(staged, 32 * 1024**2)
    write_new(recovery, recovery_bytes)
    require(bounded_file(recovery, 32 * 1024**2) == recovery_bytes and list(recovery_dir.iterdir()) == [recovery],
            "Recovery-only relocation differs from the bundled bytes")
    generator_digest = digest(bounded_file(generator, 32 * 1024**2))
    work = owned / "Recovery inputs and outputs"
    work.mkdir()
    cases = [run_case(evidence, "emit recovery fixtures", work, generator, ["--emit-cpu-recovery-fixtures"], 0)]

    def call(arguments, expected=0, *, stderr_marker=None):
        case = run_case(evidence, arguments[0], work, recovery, [str(value) for value in arguments], expected)
        cases.append(case)
        log = (evidence / case["receipt"]).with_name("output.log")
        output = bounded_file(log, 16 * 1024) if log.stat().st_size else b""
        require(stderr_marker is None or stderr_marker in output, "Missing recovery failure detail")
        return output

    return dict(binary_sha256=digest(recovery_bytes), fixture_generator_sha256=generator_digest,
                fixtures=check_native_volume_recovery(work, call),
                damaged_chunk_prefixes=check_native_salvage_prefix(work, call), cases=cases)


def check_package_lifecycle(owned, evidence, prior, manifest, payloads, source):
    """Exercise explicit side-by-side selection, partial refusal and owned retirement, not installation."""
    unrelated = owned / "User data"
    unrelated.mkdir()
    sentinel = unrelated / "unrelated-volume.flfs"
    retained = b"independent user-data fixture\n"
    write_new(sentinel, retained)
    incomplete = owned / "Incomplete replacement"
    incomplete.mkdir()
    write_new(incomplete / APP, payloads[APP])
    try:
        capture_explorer_bundle(incomplete, source)
    except FileNotFoundError:
        require(not (incomplete / "bundle.json").exists() and list(incomplete.iterdir()) == [incomplete / APP],
                "Incomplete package ownership changed")
    else:
        raise RuntimeError("Incomplete package was accepted for selection")

    replacement = materialize_explorer_bundle(owned, "Replacement Explorer helper", manifest, payloads, source)
    cases = [run_case(evidence, "side-by-side replacement", owned, replacement / APP, ["--check-installation"], 0),
             run_case(evidence, "previous package reselection", owned, prior / APP, ["--check-installation"], 0)]
    retire_explorer_bundle(owned, replacement.name, manifest, payloads, source)
    observed, _, components = capture_explorer_bundle(prior, source)
    require(not replacement.exists() and observed == manifest and components == payloads
            and bounded_file(sentinel, len(retained)) == retained
            and bounded_file(incomplete / APP, 32 * 1024**2) == payloads[APP],
            "Side-by-side retirement changed a retained package or unrelated data")
    return dict(scope="same-source disposable side-by-side package lifecycle; no installed update",
                prior=prior.name, replacement=replacement.name, incomplete=incomplete.name,
                bundle_sha256=digest(manifest), partial_refused=True, replacement_retired=True,
                prior_preserved=True, unrelated_sha256=digest(retained), cases=cases)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, required=True)
    args = parser.parse_args()
    require(os.name == "nt", "Explorer qualification requires Windows")
    source_commit = os.environ["GITHUB_SHA"]
    source = checkout_binding(TOOLS.parent, source_commit)
    build = owned_directory(args.build_dir.absolute()).resolve(strict=True)
    sdk_provenance = bounded_file(Path(os.environ["FLITZFS_WINFSP_PROVENANCE"]), 64 * 1024)
    manifest, payloads = capture_stage(build, sdk_provenance, source, require_notices=True)
    harness = build / "Release" / ATTACHMENTS
    harness_digest = digest(bounded_file(harness, 32 * 1024**2))

    temporary = Path(os.environ["RUNNER_TEMP"]).resolve(strict=True)
    owned = Path(tempfile.mkdtemp(prefix="flitzfs-explorer-", dir=temporary))
    evidence = owned / "evidence"
    evidence.mkdir()
    write_new(evidence / "bundle.json", manifest)
    notice_dir = evidence / "notices"
    notice_dir.mkdir()
    for name in EXPLORER_NOTICE_NAMES:
        write_new(notice_dir / name, payloads["notices/" + name])
    cases = [
        run_case(evidence, "memory attachment", owned, harness, [], 0, "attachment_lifecycle "),
        run_case(evidence, "file attachment backed by memory", owned, harness,
                 ["--memory-volume-file"], 0, "selected_volume_file "),
        run_case(evidence, "ordinary directory retirement", owned, harness,
                 ["--mount-retirement-witness", str(owned)], 0, "attachment_retirement_recheck "),
    ]
    matching = materialize_explorer_bundle(owned, "Relocated Explorer helper", manifest, payloads, source)
    cases.append(run_case(evidence, "matching private DLL", owned, matching / APP, ["--check-installation"], 0))

    # Keep a verified runtime in the working directory. Only the executable's
    # private directory can supply the bound runtime.
    sdk = payloads[WINFSP]
    for label, contents in (("missing", None), ("changed", sdk[:-1] + bytes([sdk[-1] ^ 1]))):
        negative = owned / label
        negative.mkdir()
        write_new(negative / APP, payloads[APP])
        if contents is not None:
            write_new(negative / WINFSP, contents)
        cases.append(run_case(evidence, f"{label} private DLL", matching, negative / APP,
                              ["--check-installation"], 5))

    lifecycle = check_package_lifecycle(owned, evidence, matching, manifest, payloads, source)
    recovery = check_bundled_recovery(owned, evidence, matching / RECOVERY, build / "Release" / RECOVERY_FIXTURES)
    receipt = dict(source_commit=source_commit, source_tree=source["tree"],
                   profile="Explorer helper, callbacks, directory retirement and CPU recovery",
                   bundle_sha256=digest(manifest), sdk_provenance_sha256=digest(sdk_provenance),
                   attachment_harness_sha256=harness_digest, cases=cases, recovery=recovery, package_lifecycle=lifecycle)
    write_new(evidence / "explorer-qualification.json", (json.dumps(receipt, indent=2) + "\n").encode("utf-8"))
    print(json.dumps(receipt, sort_keys=True), flush=True)


if __name__ == "__main__":
    main()
