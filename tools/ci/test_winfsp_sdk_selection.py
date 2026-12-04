#!/usr/bin/env python3
"""Exercise SDK reconfiguration without compiling, loading or installing WinFsp."""

import argparse
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cmake", default="cmake")
    args = parser.parse_args()
    source = Path(__file__).resolve().parents[2]
    work = Path(tempfile.mkdtemp(prefix="flitzfs-sdk-selection-", dir=os.environ.get("RUNNER_TEMP")))
    windows = os.name == "nt"
    platform = ["-A", "x64"] if windows else [
        "-DCMAKE_SYSTEM_NAME=Windows", "-DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY"
    ]
    library = "winfsp-x64.lib" if windows else "libwinfsp-x64.a"
    components = {
        "INCLUDE": Path("include/winfsp/winfsp.h"),
        "FSCTL": Path("include/winfsp/fsctl.h"),
        "LIBRARY": Path("lib") / library,
        "DLL": Path("bin/winfsp-x64.dll"),
    }

    def stage(name, suffixes):
        root = work / name
        for suffix in suffixes:
            path = root / components[suffix]
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open("xb") as fixture:
                fixture.write(f"{name} {suffix}\n".encode("ascii"))
        return root

    def configure(root, *, headers_only=False, missing=None, timeout_seconds=45):
        sdk = root.name if root else "empty SDK root"
        mode = "write-control" if headers_only else "WinFsp callbacks"
        print(f"Configure {mode} with {sdk} ({timeout_seconds}s deadline)", flush=True)
        command = [args.cmake, "-S", str(source), "-B", str(work / "build"), *platform,
                   f"-DFLITZFS_WINFSP_SDK={root}",
                   f"-DFLITZFS_BUILD_WINFSP={'OFF' if headers_only else 'ON'}",
                   f"-DFLITZFS_BUILD_NATIVE_WRITE_CONTROL={'ON' if headers_only else 'OFF'}",
                   "-DFLITZFS_BUILD_TESTS=OFF", "-DFLITZFS_WITH_ZSTD=OFF", "-DFLITZFS_WITH_LZ4=OFF"]
        try:
            result = subprocess.run(command, capture_output=True, encoding="utf-8", errors="replace",
                                    timeout=timeout_seconds, check=False)
        except subprocess.TimeoutExpired as failure:
            # TimeoutExpired carries bytes even when subprocess text mode is enabled.
            partial = b"\n".join(stream for stream in (failure.stdout, failure.stderr) if stream)
            raise RuntimeError(f"Configure exceeded {timeout_seconds}s for {root!s} in {work}\n"
                               f"{partial.decode('utf-8', errors='replace')}") from failure
        output = result.stdout + result.stderr
        if missing is not None:
            if result.returncode == 0 or missing not in output:
                raise RuntimeError(f"Expected refusal for {root!s} in {work}: {missing}\n{output}")
            return
        if result.returncode:
            raise RuntimeError(f"Configure failed for {root!s} in {work}\n{output}")
        cache = (work / "build" / "CMakeCache.txt").read_text(encoding="utf-8")
        entries = dict(line.split("=", 1) for line in cache.splitlines() if line.startswith("FLITZFS_WINFSP_"))
        expected = {"FLITZFS_WINFSP_INCLUDE:PATH": root / "include"}
        if not headers_only:
            expected["FLITZFS_WINFSP_LIBRARY:FILEPATH"] = root / components["LIBRARY"]
            expected["FLITZFS_WINFSP_DLL:FILEPATH"] = root / components["DLL"]
        for key, path in expected.items():
            if key not in entries or Path(entries[key]) != path:
                raise RuntimeError(f"{key} in {work} is {entries.get(key)!r}, expected {path}")

    first = stage("first sdk", components)
    second = stage("second sdk", components)
    partial = stage("headers only", ("INCLUDE", "FSCTL"))
    # This configure also discovers and tests the compiler in a fresh build tree.
    configure(first, timeout_seconds=90)
    configure(second)
    (second / components["DLL"]).rename(second / "winfsp-x64.dll.held")
    configure(second, missing="Could not find FLITZFS_WINFSP_DLL")
    configure(partial, missing="Could not find FLITZFS_WINFSP_LIBRARY")
    configure(partial, headers_only=True)
    (partial / components["FSCTL"]).rename(partial / "fsctl.h.held")
    configure(partial, headers_only=True, missing="selected WinFsp SDK is missing include/winfsp/fsctl.h")
    configure(first)
    configure("", missing="Set FLITZFS_WINFSP_SDK to the explicit WinFsp SDK root")
    print(f"Eight WinFsp SDK configuration checks passed in {work}")


if __name__ == "__main__":
    main()
