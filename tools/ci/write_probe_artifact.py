"""Transfer the native writable probe between jobs in one hosted workflow run."""

import argparse
import hashlib
import json
import os
import re
import stat
import subprocess
from pathlib import Path

from volume_app_notices import EXPLORER_NOTICE_NAMES, WINFSP_COMMIT, ZSTD_COMMIT, capture_notices


BUNDLE_DIRECTORY = "flitzfs-writable-bundle"
PROBE = "flitzfs_write_probe.exe"
WINFSP = "winfsp-x64.dll"
RECEIPT = "receipt.json"
NOTICE_NAMES = EXPLORER_NOTICE_NAMES
# Transport the original probe, not the SDK runtime. Each consumer independently
# stages the same pinned upstream SDK and reconstructs the local side-by-side DLL.
PAYLOADS = (PROBE, *NOTICE_NAMES)
MAX_PAYLOAD_BYTES = 64 * 1024 * 1024
MAX_NOTICE_BYTES = 65536
MAX_RECEIPT_BYTES = 8192
BUILD_OPTIONS = {
    "CMAKE_GENERATOR_PLATFORM": "x64",
    "FLITZFS_BUILD_MOUNT_PROBE": "OFF",
    "FLITZFS_BUILD_WINFSP": "ON",
    "FLITZFS_BUILD_WRITE_PROBE": "ON",
    "FLITZFS_PORTABLE_CPU": "OFF",
    "FLITZFS_REGISTER_INTEGRATION_FIXTURES": "OFF",
    "FLITZFS_REQUIRE_LZ4": "ON",
    "FLITZFS_REQUIRE_ZSTD": "ON",
}


def positive_id(name):
    value = os.environ[name]
    if not re.fullmatch(r"[1-9][0-9]{0,15}", value) or int(value) > 2**53 - 1:
        raise ValueError(f"Invalid workflow identifier in {name}")
    return value


def consumer_inputs():
    positive_id("FLITZFS_WRITE_PROBE_ARTIFACT_ID")
    attempt = positive_id("FLITZFS_WRITE_PROBE_BUILD_ATTEMPT")
    if int(attempt) > int(positive_id("GITHUB_RUN_ATTEMPT")):
        raise ValueError("Writable probe build attempt is newer than this attempt")
    digest = os.environ["FLITZFS_WRITE_PROBE_RECEIPT_SHA256"]
    if not re.fullmatch(r"[0-9a-f]{64}", digest):
        raise ValueError("Missing exact writable probe receipt digest")
    return attempt, digest


def plain_stat(path, expected_type):
    info = path.lstat()
    if (stat.S_IFMT(info.st_mode) != expected_type or
            getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT):
        raise ValueError(f"Unexpected file type for {path.name}")
    return info


def file_size(path, limit):
    size = plain_stat(path, stat.S_IFREG).st_size
    if not 0 < size <= limit:
        raise ValueError(f"Unexpected byte length for {path.name}")
    return size


def fingerprint(path, limit=MAX_PAYLOAD_BYTES):
    size = file_size(path, limit)
    digest = hashlib.sha256()
    remaining = size
    with path.open("rb") as stream:
        while remaining:
            block = stream.read(min(remaining, 65536))
            if not block:
                raise ValueError(f"Short file while hashing {path.name}")
            digest.update(block)
            remaining -= len(block)
        if stream.read(1):
            raise ValueError(f"File grew while hashing {path.name}")
    return {"bytes": size, "sha256": digest.hexdigest()}


def copy_exact(source, destination, expected):
    if fingerprint(source) != expected:
        raise ValueError(f"Source differs from expected bytes for {source.name}")
    digest = hashlib.sha256()
    remaining = expected["bytes"]
    with source.open("rb") as incoming, destination.open("xb") as outgoing:
        while remaining:
            block = incoming.read(min(remaining, 65536))
            if not block:
                raise ValueError(f"Short copy for {source.name}")
            if outgoing.write(block) != len(block):
                raise OSError(f"Short write for {destination.name}")
            digest.update(block)
            remaining -= len(block)
        if incoming.read(1) or digest.hexdigest() != expected["sha256"]:
            raise ValueError(f"Source changed while copying {source.name}")
    if fingerprint(destination) != expected:
        raise ValueError(f"Copied bytes differ for {destination.name}")


def sdk_runtime():
    return Path(os.environ["FLITZFS_WINFSP_SDK"]) / "bin" / WINFSP


def source_notice(commit):
    # This is the write-probe profile, not the Explorer/VolumeApp build profile.
    return (
        "EXPERIMENTAL DEVELOPMENT ARTIFACT; NOT A RELEASE\n"
        "FlitzFS source and build scripts: https://github.com/strmt7/FlitzFS/tree/" + commit + "\n"
        "Build: tools/ci/build_windows_native.ps1 -BuildWriteProbe\n"
        "Exact build configuration is recorded in receipt.json. Corresponding source,\n"
        "dependency pins, and build scripts are available at the indicated revisions.\n"
        "BLAKE3 source and licenses: third_party/blake3/provenance.json at the FlitzFS revision above.\n"
        "Zstandard source: https://github.com/meta/zstd/tree/" + ZSTD_COMMIT + "\n"
        "LZ4 source: https://github.com/lz4/lz4/tree/36f36d0f3e59668936da3d2b3a48e85cd1613062\n"
        "WinFsp - Windows File System Proxy, Copyright (C) Bill Zissimopoulos\n"
        "WinFsp source: https://github.com/winfsp/winfsp/tree/" + WINFSP_COMMIT + "\n"
        "The pinned upstream installer is obtained independently by each disposable consumer.\n"
        "The SDK runtime fingerprint is bound by receipt.json; no WinFsp DLL, installer,\n"
        "driver, or HIP runtime is distributed in this artifact.\n"
    ).encode("utf-8")


def source_commit():
    commit = os.environ["GITHUB_SHA"]
    actual = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True, timeout=30).strip()
    if not re.fullmatch(r"[0-9a-f]{40}", commit) or commit != actual:
        raise ValueError("Checkout differs from the exact workflow source commit")
    subprocess.run(["git", "diff", "--quiet", "HEAD", "--"], check=True, timeout=30)
    return commit


def check_build_options(cache):
    observed = {}
    for line in cache.read_text(encoding="utf-8").splitlines():
        declaration, separator, value = line.partition("=")
        key = declaration.partition(":")[0]
        if separator and key in BUILD_OPTIONS:
            observed[key] = value
    if observed != BUILD_OPTIONS:
        raise ValueError("Configured target differs from the x64 writable probe build profile")


def bundle_receipt(bundle, attempt, runtime, commit):
    files = {name: fingerprint(bundle / name, MAX_PAYLOAD_BYTES if name == PROBE else MAX_NOTICE_BYTES)
             for name in PAYLOADS}
    expected_source = source_notice(commit)
    if files["SOURCE.txt"] != {"bytes": len(expected_source), "sha256": hashlib.sha256(expected_source).hexdigest()}:
        raise ValueError("Writable probe source notice differs from the expected build")
    receipt = {
        "schema": 2,
        "repository": os.environ["GITHUB_REPOSITORY"],
        "source_commit": commit,
        "sdk_runtime": {"file": WINFSP, **runtime},
        "run_id": positive_id("GITHUB_RUN_ID"),
        "run_attempt": attempt,
        "build_job": "windows-native",
        "configuration": "Release",
        "configure_options": BUILD_OPTIONS,
        "files": files,
    }
    return (json.dumps(receipt, indent=2, sort_keys=True) + "\n").encode("utf-8")


def stage(bundle):
    if os.environ["GITHUB_JOB"] != "windows-native":
        raise ValueError("Writable probe must come from the native compile-only job")
    attempt = positive_id("GITHUB_RUN_ATTEMPT")
    build = Path("build-native")
    check_build_options(build / "CMakeCache.txt")
    commit = source_commit()
    runtime = fingerprint(sdk_runtime())
    if fingerprint(build / "Release" / WINFSP) != runtime:
        raise ValueError("Writable probe runtime differs from the staged WinFsp SDK")
    original = build / "Release" / PROBE
    probe = fingerprint(original)
    notices, _ = capture_notices(Path("."), commit, explorer=True)
    if set(notices) != set(NOTICE_NAMES):
        raise ValueError("Writable probe source notice roster differs from the selected profile")
    notices["SOURCE.txt"] = source_notice(commit)
    if any(type(data) is not bytes or not 0 < len(data) <= MAX_NOTICE_BYTES for data in notices.values()):
        raise ValueError("Writable probe source notice extent")
    bundle.mkdir()
    copy_exact(original, bundle / PROBE, probe)
    for name in NOTICE_NAMES:
        data = notices[name]
        with (bundle / name).open("xb") as destination:
            if destination.write(data) != len(data):
                raise OSError("Short write for source notice")
    if set(entry.name for entry in bundle.iterdir()) != set(PAYLOADS):
        raise ValueError("Writable probe artifact has missing or extra entries")
    if (source_commit() != commit or fingerprint(sdk_runtime()) != runtime
            or fingerprint(build / "Release" / WINFSP) != runtime
            or fingerprint(original) != probe or fingerprint(bundle / PROBE) != probe):
        raise ValueError("Writable probe source, probe or SDK changed during staging")
    receipt = bundle_receipt(bundle, attempt, runtime, commit)
    if not 0 < len(receipt) <= MAX_RECEIPT_BYTES:
        raise ValueError("Writable probe receipt size")
    for name, data in notices.items():
        if fingerprint(bundle / name, MAX_NOTICE_BYTES) != {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()}:
            raise ValueError("Writable probe source notice differs from captured bytes")
    with (bundle / RECEIPT).open("xb") as destination:
        destination.write(receipt)
    digest = hashlib.sha256(receipt).hexdigest()
    with Path(os.environ["GITHUB_OUTPUT"]).open("a", encoding="utf-8") as outputs:
        outputs.write(f"receipt_sha256={digest}\nbuild_attempt={attempt}\n")
    print(receipt.decode("utf-8"), end="")
    print(f"Writable probe receipt SHA-256 {digest}")


def verify(bundle):
    attempt, expected_digest = consumer_inputs()
    plain_stat(bundle, stat.S_IFDIR)
    if {entry.name for entry in bundle.iterdir()} != {*PAYLOADS, RECEIPT}:
        raise ValueError("Writable probe artifact has missing or extra entries")
    path = bundle / RECEIPT
    file_size(path, MAX_RECEIPT_BYTES)
    with path.open("rb") as stream:
        supplied = stream.read(MAX_RECEIPT_BYTES + 1)
    if hashlib.sha256(supplied).hexdigest() != expected_digest:
        raise ValueError("Writable probe receipt digest differs from the producer output")
    # Reconstruct the receipt using this checkout, this run and the actual bytes.
    commit = source_commit()
    runtime_path = sdk_runtime()
    runtime = fingerprint(runtime_path)
    if supplied != bundle_receipt(bundle, attempt, runtime, commit):
        raise ValueError("Writable probe receipt differs from the expected build identity or payload digests")
    # No vendor bytes were received via the artifact. Only now materialize the
    # independently staged exact pinned SDK runtime for the existing probe.
    copy_exact(runtime_path, bundle / WINFSP, runtime)
    if (set(entry.name for entry in bundle.iterdir()) != {*PAYLOADS, RECEIPT, WINFSP}
            or fingerprint(bundle / WINFSP) != runtime or fingerprint(runtime_path) != runtime
            or source_commit() != commit
            or supplied != bundle_receipt(bundle, attempt, runtime, commit)):
        raise ValueError("Writable probe local reconstruction differs from the verified receipt")
    print(f"Verified writable probe receipt SHA-256 {expected_digest} from attempt {attempt}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("stage", "prepare", "verify"))
    action = parser.parse_args().action
    try:
        bundle = Path(os.environ["RUNNER_TEMP"]) / BUNDLE_DIRECTORY
        if action == "stage":
            stage(bundle)
        elif action == "prepare":
            # Empty artifact IDs would make the action download all artifacts.
            consumer_inputs()
            bundle.mkdir()
        else:
            verify(bundle)
    except (KeyError, OSError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Writable probe artifact check failed: {error}\n")


if __name__ == "__main__":
    main()
