#!/usr/bin/env python3
"""Offline HIP -> AMDGPU code-object qualification; never load/execute the module.

Inputs are trusted LLVM tools, private AMD HIP headers and device bitcode,
and a new output directory. The Linux qualifier writes an object, a linked
gfx1201 module and source-bound evidence without loading a runtime.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import resource
import shutil
import signal
import struct
import subprocess
import sys

MAX_FILE = 4 * 1024 * 1024
REQUIRED_KERNELS = ("flitzfs_decode_v1", "flitzfs_match_v1", "flitzfs_anchor_index_v1")


def bounded() -> None:
    """Limit compiler address space, output file size, CPU time and core dumps."""
    resource.setrlimit(resource.RLIMIT_AS, (2 * 1024**3, 2 * 1024**3))
    resource.setrlimit(resource.RLIMIT_FSIZE, (MAX_FILE, MAX_FILE))
    resource.setrlimit(resource.RLIMIT_CPU, (40, 40))
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))


def run(command: list[str], output: Path, label: str) -> str:
    stdout_path, stderr_path = output / f"{label}.stdout.log", output / f"{label}.stderr.log"
    with stdout_path.open("xb") as stdout, stderr_path.open("xb") as stderr:
        child = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=stdout, stderr=stderr,
                                 start_new_session=True, preexec_fn=bounded)
        try:
            status = child.wait(timeout=45)
        except BaseException:
            try:
                os.killpg(child.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            child.wait(timeout=5)
            raise
    if status:
        detail = stderr_path.read_bytes()[-6000:] or stdout_path.read_bytes()[-6000:]
        raise RuntimeError(f"{Path(command[0]).name} failed: {detail.decode('utf-8', 'replace')}")
    return stdout_path.read_text(encoding="utf-8")


def read_bounded(path: Path) -> bytes:
    """Read a small generated artifact only after checking its byte count."""
    if not 0 < path.stat().st_size <= MAX_FILE:
        raise ValueError("generated artifact exceeds admitted size")
    with path.open("rb") as f:
        data = f.read(MAX_FILE + 1)
    if len(data) > MAX_FILE:
        raise ValueError("artifact grew past its budget")
    return data


def fingerprints(root: Path, files: list[Path]) -> dict[str, str]:
    return {path.relative_to(root).as_posix(): hashlib.sha256(read_bounded(path)).hexdigest()
            for path in sorted(files)}


def main() -> None:
    """Compile and record exact artifacts in a fresh directory; no device use."""
    parser = argparse.ArgumentParser()
    parser.add_argument("--clang", required=True)
    parser.add_argument("--lld", required=True)
    parser.add_argument("--hip-include", type=Path, required=True, help="AMD SDK include directory")
    parser.add_argument("--device-libs", type=Path, required=True, help="AMD SDK amdgcn bitcode directory")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if sys.platform != "linux":
        raise ValueError("offline qualifier currently requires Linux resource limits")
    compiler = shutil.which(args.clang)
    linker = shutil.which(args.lld)
    if not compiler or not linker:
        raise ValueError("explicit LLVM compiler and linker are required")
    hip_include = args.hip_include.resolve(strict=True)
    device_libs = args.device_libs.resolve(strict=True)
    if not (hip_include / "hip/hip_runtime.h").is_file() or not (device_libs / "ockl.bc").is_file():
        raise ValueError("explicit AMD SDK headers and device libraries are required")
    root = Path(__file__).resolve().parents[2]
    output = args.output.resolve()
    if shutil.disk_usage(output.parent).free < 1024**3:
        raise ValueError("offline compiler requires 1 GiB free storage reserve")
    output.mkdir(exist_ok=False)
    files = [root / "src/gpu/decode_kernel.hip", root / "src/gpu/decode_kernel.hpp"]
    files.extend(root / "include/flitzfs" / name for name in (
        "gpu_protocol.hpp", "gpu_kernel_api.hpp", "gpu_match_protocol.hpp",
        "gpu_match_kernel_api.hpp", "gpu_anchor_kernel_api.hpp", "gpu_anchor_match.hpp"))

    def materials() -> dict[str, dict[str, str]]:
        return {"source": fingerprints(root, files),
                "hip_headers": fingerprints(hip_include, [p for p in (hip_include / "hip").rglob("*") if p.is_file()]),
                "device_libs": fingerprints(device_libs, list(device_libs.glob("*.bc")))}

    before = materials()
    version = run([compiler, "--version"], output, "compiler-version").splitlines()[0]
    linker_version = run([linker, "--version"], output, "linker-version").splitlines()[0]
    common = [compiler, "-x", "hip", "--cuda-device-only", "--offload-arch=gfx1201",
              "-fhip-emit-relocatable", "--no-offload-new-driver",
              "-nogpuinc", f"--hip-device-lib-path={device_libs}", "-D__HIP_PLATFORM_AMD__",
              "-isystem", str(hip_include), "-std=c++20", "-O2", "-fno-exceptions", "-fno-rtti",
              "-Wall", "-Wextra", "-Werror", "-I", str(root / "include"), str(files[0])]
    obj = output / "decode-gfx1201.o"
    module = output / "decode-gfx1201.hsaco"
    run([*common, "-c", "-o", str(obj)], output, "compile")
    # HIP -c alone produces a linked/bundled code object. Explicit relocatable
    # emission is covered by the pinned LLVM 23.1.5 hip-device-compile.hip tests.
    relocatable = read_bounded(obj)
    if (len(relocatable) < 64 or relocatable[:7] != b"\x7fELF\x02\x01\x01"
            or struct.unpack_from("<HH", relocatable, 16) != (1, 224)):
        raise ValueError("HIP compiler did not emit an AMDGPU relocatable object")
    run([linker, "-shared", "--no-undefined", str(obj), "-o", str(module)], output, "link")
    data = read_bounded(module)
    # ELF64 little-endian shared AMDGPU, GFX1201 low-byte machine flag (0x4e).
    if len(data) < 64 or data[:7] != b"\x7fELF\x02\x01\x01":
        raise ValueError("compiler did not emit a little-endian ELF64 code object")
    etype, machine = struct.unpack_from("<HH", data, 16)
    flags = struct.unpack_from("<I", data, 48)[0]
    if etype != 3 or machine != 224 or flags & 0xff != 0x4e:
        raise ValueError(f"unexpected device object identity: {etype}, {machine}, {flags}")
    if any(kernel.encode() + b"\0" not in data for kernel in REQUIRED_KERNELS) or b"amdhsa.kernels" not in data:
        raise ValueError("kernel symbol or AMDHSA metadata missing")
    if materials() != before:
        raise ValueError("kernel or SDK inputs changed during compilation")
    receipt = {"schema": 1, "target": "gfx1201", "kernel": "flitzfs_decode_v1",
               "required_kernels": REQUIRED_KERNELS, "compiler": version, "linker": linker_version,
               "source_sha256": before["source"], "hip_headers_sha256": before["hip_headers"],
               "device_libs_sha256": before["device_libs"],
               "code_object_sha256": hashlib.sha256(data).hexdigest(), "code_object_bytes": len(data),
               "gpu_runtime_loaded": False, "gpu_executed": False,
               "scope": "offline Linux LLVM HIP compilation and code-object identity only"}
    with (output / "qualification.json").open("x", encoding="utf-8") as f:
        json.dump(receipt, f, indent=2)
        f.write("\n")
    print(json.dumps({key: receipt[key] for key in ("target", "required_kernels", "code_object_bytes",
                                                   "code_object_sha256", "gpu_executed")}))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.TimeoutExpired) as e:
        print(f"Offline HIP qualification failed: {e}", file=sys.stderr)
        raise SystemExit(1) from e
