#!/usr/bin/env python3
"""Stage a relocatable Windows volume helper in a newly owned directory."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

from bind_installed_amd_package import bind, bounded_file
from check_portable_cpu import WINDOWS_OS_IMPORTS, audit_windows_cpu, number, pe_import_names, require
from volume_app_notices import capture_notices


APP = "flitzfs_volume_app.exe"
RECOVERY = "flitzfs.exe"
WINFSP = "winfsp-x64.dll"
AMD_MANIFEST = "qualification-manifest.json"
SYSTEM_IMPORTS = WINDOWS_OS_IMPORTS | {
    "shell32.dll", "user32.dll", "gdi32.dll", "ole32.dll", "pdh.dll",
    "dxgi.dll", "cfgmgr32.dll", "wintrust.dll", "credui.dll", "netapi32.dll",
    "rpcrt4.dll", "secur32.dll", "version.dll", "wldap32.dll",
}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def inspect_binary(data, expected_delayed):
    imports, delayed = pe_import_names(data, allow_delay=True)
    unsupported = set(imports) - SYSTEM_IMPORTS
    require(imports and not unsupported, f"Unbundled Windows imports: {sorted(unsupported)}")
    require(delayed == expected_delayed, f"Unexpected delay-loaded imports: {delayed}")
    return sorted(set(imports))


def checkout_binding(root, expected_commit):
    """Return the commit and tree of a clean, exact checkout at root."""
    require(re.fullmatch(r"[0-9a-f]{40}", expected_commit), "Expected a full source commit")
    root = root.resolve(strict=True)
    git = ["git", "-C", str(root)]
    checkout = subprocess.run([*git, "rev-parse", "--show-toplevel"], check=True,
                              capture_output=True, text=True, encoding="utf-8", timeout=5)
    require(Path(checkout.stdout.removesuffix("\n")).resolve(strict=True) == root,
            "Expected the root of the source checkout")
    head = subprocess.run([*git, "rev-parse", "HEAD", "HEAD^{tree}"], check=True,
                          capture_output=True, text=True, encoding="ascii", timeout=5)
    commit, tree = head.stdout.splitlines()
    require(commit == expected_commit and re.fullmatch(r"[0-9a-f]{40}", tree),
            "Checkout differs from the selected source revision")
    comparison = subprocess.run([*git, "diff", "--quiet", commit, "--"], timeout=5)
    require(comparison.returncode == 0, "Bundle binding requires unmodified tracked source")
    return dict(commit=commit, tree=tree)


def build_binding(configuration, generator, compiler_version, inputs):
    """Recheck the named CMake inputs and describe their bytes in the bundle."""
    if not inputs and configuration is None and generator is None and compiler_version is None:
        return None
    require(all((configuration, generator, compiler_version, inputs)), "Incomplete configured build inputs")
    files = {}
    for role, filename, expected in inputs:
        require(role not in files and re.fullmatch(r"[a-z0-9_]+", role), "Duplicate or invalid build input role")
        path = Path(filename)
        checked = hashlib.sha256()
        size = 0
        with path.open("rb") as material:
            for block in iter(lambda: material.read(1024 * 1024), b""):
                checked.update(block)
                size += len(block)
        require(size and checked.hexdigest() == expected, f"Configured build input changed: {role}")
        files[role] = dict(name=path.name, bytes=size, sha256=expected)
    require({"cmake", "cxx", "linker"} <= files.keys(), "Missing configured compiler or linker input")
    return dict(configuration=configuration, generator=generator, compiler_version=compiler_version, inputs=files)


def stage(app, parent, winfsp=None, winfsp_sha256=None, amd_package=None, amd_sha256=None, *,
          recovery=None, source_root=None, source_commit=None, build=None, include_notices=False):
    require(os.name == "nt", "Native Windows bundle required")
    require((winfsp is None) == (winfsp_sha256 is None), "WinFsp DLL and build digest must be supplied together")
    require((amd_package is None) == (amd_sha256 is None), "AMD package and approved digest must be supplied together")
    require(amd_package is None or winfsp is not None, "Installed AMD routing requires the Explorer helper")
    require((source_root is None) == (source_commit is None), "Source root and commit must be supplied together")
    source = checkout_binding(source_root, source_commit) if source_root is not None else None
    require(build is None or source is not None, "Build inputs require a source binding")
    notice_payloads, notice_records = {}, []
    if include_notices:
        require(source is not None and amd_package is None, "Notices require a source-bound CPU bundle")
        notice_payloads, notice_records = capture_notices(source_root, source_commit, explorer=winfsp is not None)

    application = bounded_file(app, 32 * 1024**2)
    expected_delayed = [WINFSP] if winfsp else []
    app_imports = inspect_binary(application, expected_delayed)
    optional_header = number(application, 0x3c, "<I") + 24
    require(number(application, optional_header + 68, "<H") == 2, "Expected Windows GUI helper")

    sdk = None
    sdk_imports = []
    if winfsp:
        sdk = bounded_file(winfsp, 8 * 1024**2)
        require(digest(sdk) == winfsp_sha256, "WinFsp DLL differs from the helper's bound runtime")
        sdk_imports = inspect_binary(sdk, [])

    recovery_bytes = None
    if recovery is not None:
        recovery_bytes = bounded_file(recovery, 32 * 1024**2)
        recovery_audit = audit_windows_cpu(recovery_bytes)
        recovery_header = number(recovery_bytes, 0x3c, "<I") + 24
        require(number(recovery_bytes, recovery_header + 68, "<H") == 3, "Expected Windows console recovery executable")

    amd_names = []
    amd_manifest = None
    if amd_package:
        _, amd_names = bind(amd_package, amd_sha256)
        amd_manifest = bounded_file(amd_package / AMD_MANIFEST, 64 * 1024)
        require(digest(amd_manifest) == amd_sha256, "AMD manifest changed during bundle preparation")

    root = Path(tempfile.mkdtemp(prefix="flitzfs-volume-", dir=parent.resolve(strict=True)))
    records = []

    def stage_file(name, data):
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open("xb") as stream:
            stream.write(data)
        records.append(dict(path=name, bytes=len(data), sha256=digest(data)))

    stage_file(APP, application)
    if sdk is not None:
        stage_file(WINFSP, sdk)
    if recovery_bytes is not None:
        stage_file(RECOVERY, recovery_bytes)
    for name, data in notice_payloads.items():
        stage_file("notices/" + name, data)
    if amd_package:
        inventory = {item["path"]: item for item in json.loads(amd_manifest)["files"]}
        inventory[AMD_MANIFEST] = {"bytes": len(amd_manifest), "sha256": amd_sha256}
        for name in amd_names:
            expected = inventory[name]
            data = bounded_file(amd_package / name, expected["bytes"])
            require(len(data) == expected["bytes"] and digest(data) == expected["sha256"],
                    f"Approved AMD artifact changed during staging: {name}")
            stage_file("amd/" + name, data)

    manifest = {
        "schema": 1,
        "development_artifact": True,
        "architecture": "AMD64",
        "entry_point": APP,
        "application_os_imports": app_imports,
        "application_delay_imports": expected_delayed,
        "winfsp_os_imports": sdk_imports,
        "approved_amd_manifest_sha256": amd_sha256,
        "files": records,
    }
    if recovery_bytes is not None:
        manifest["recovery_entry_point"] = RECOVERY
        manifest["recovery_os_imports"] = recovery_audit["os_imports"]
    if source is not None:
        manifest["source"] = source
    if build is not None:
        manifest["build"] = build
    if include_notices:
        manifest["notices"] = notice_records
    with (root / "bundle.json").open("x", encoding="utf-8", newline="\n") as report:
        json.dump(manifest, report, indent=2)
        report.write("\n")
    return root


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--app", type=Path, required=True)
    parser.add_argument("--parent", type=Path, required=True)
    parser.add_argument("--recovery", type=Path)
    parser.add_argument("--winfsp", type=Path)
    parser.add_argument("--winfsp-sha256")
    parser.add_argument("--amd-package", type=Path)
    parser.add_argument("--amd-manifest-sha256")
    parser.add_argument("--source-root", type=Path)
    parser.add_argument("--source-commit")
    parser.add_argument("--include-notices", action="store_true")
    parser.add_argument("--configuration")
    parser.add_argument("--generator")
    parser.add_argument("--compiler-version")
    parser.add_argument("--build-input", nargs=3, action="append", metavar=("ROLE", "FILE", "SHA256"))
    args = parser.parse_args()
    output = stage(args.app, args.parent, args.winfsp, args.winfsp_sha256,
                   args.amd_package, args.amd_manifest_sha256, recovery=args.recovery,
                   source_root=args.source_root, source_commit=args.source_commit,
                   build=build_binding(args.configuration, args.generator, args.compiler_version, args.build_input),
                   include_notices=args.include_notices)
    print(f"Volume helper bundle: {output}")


if __name__ == "__main__":
    main()
