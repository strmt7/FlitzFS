"""Transfer the native writable probe between jobs in one hosted workflow run."""

import argparse
import hashlib
import json
import os
import re
import shutil
import stat
import subprocess
from pathlib import Path


BUNDLE_DIRECTORY = "flitzfs-writable-bundle"
PROBE = "flitzfs_write_probe.exe"
WINFSP = "winfsp-x64.dll"
RECEIPT = "receipt.json"
PAYLOADS = (PROBE, WINFSP)
MAX_PAYLOAD_BYTES = 64 * 1024 * 1024
MAX_RECEIPT_BYTES = 4096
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


def fingerprint(path):
    size = file_size(path, MAX_PAYLOAD_BYTES)
    with path.open("rb") as stream:
        digest = hashlib.file_digest(stream, "sha256").hexdigest()
    return {"bytes": size, "sha256": digest}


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


def bundle_receipt(bundle, attempt):
    files = {name: fingerprint(bundle / name) for name in PAYLOADS}
    sdk_runtime = Path(os.environ["FLITZFS_WINFSP_SDK"]) / "bin" / WINFSP
    if files[WINFSP] != fingerprint(sdk_runtime):
        raise ValueError("Writable probe runtime differs from the staged WinFsp SDK")
    receipt = {
        "schema": 1,
        "repository": os.environ["GITHUB_REPOSITORY"],
        "source_commit": source_commit(),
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
    bundle.mkdir()
    for name in PAYLOADS:
        original = build / "Release" / name
        file_size(original, MAX_PAYLOAD_BYTES)
        with original.open("rb") as source, (bundle / name).open("xb") as destination:
            shutil.copyfileobj(source, destination)
    receipt = bundle_receipt(bundle, attempt)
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
    if supplied != bundle_receipt(bundle, attempt):
        raise ValueError("Writable probe receipt differs from the expected build identity or payload digests")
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
    except (KeyError, OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Writable probe artifact check failed: {error}\n")


if __name__ == "__main__":
    main()
