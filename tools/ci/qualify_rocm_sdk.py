#!/usr/bin/env python3
"""Qualify the FlitzFS ROCm pin with the reviewed bootstrap and compiler tools."""
from __future__ import annotations
import argparse
import hashlib
import importlib.util
import json
import os
import re
from pathlib import Path
import shutil
import subprocess
import stat
import time
import sys
import zipfile
import urllib.request

SOURCE_REF="b46acb6dd7e48e1fb2dc182210495abb6a3c013f"
REPO=Path(__file__).resolve().parents[2]
GIB=1024**3
HIP_RUNTIME_UNAVAILABLE=0x46530002
HIP_INTEGRITY_FAILURE=0x46530006
KERNEL_SOURCES=(
    ("src/gpu/decode_kernel.hip","src/gpu/decode_kernel.hip"),
    ("src/gpu/decode_kernel.hpp","src/gpu/decode_kernel.hpp"),
    ("include/flitzfs/gpu_protocol.hpp","src/flitzfs/gpu_protocol.hpp"),
    ("include/flitzfs/gpu_kernel_api.hpp","src/flitzfs/gpu_kernel_api.hpp"),
    ("include/flitzfs/gpu_match_protocol.hpp","src/flitzfs/gpu_match_protocol.hpp"),
    ("include/flitzfs/gpu_match_kernel_api.hpp","src/flitzfs/gpu_match_kernel_api.hpp"),
    ("include/flitzfs/gpu_anchor_match.hpp","src/flitzfs/gpu_anchor_match.hpp"),
    ("include/flitzfs/gpu_anchor_kernel_api.hpp","src/flitzfs/gpu_anchor_kernel_api.hpp"),
)

STAGE_SDK = """
import json
from pathlib import Path
import sys

provider, lock, parent, archive, existing = sys.argv[1:]
sys.path.insert(0, provider)
from tools.bootstrap_rocm_sdk import inspect_archive, provision, read_lock

recipe = read_lock(Path(lock))
if existing:
    print(json.dumps(inspect_archive(Path(archive), recipe, existing=Path(existing))))
else:
    print(provision(recipe, Path(parent), Path(archive) if archive else None))
"""

def require(ok,why):
    if not ok:
        raise RuntimeError(why)

def digest(path):
    with path.open("rb") as file:
        return hashlib.file_digest(file,"sha256").hexdigest()

def native_git(provider,*args):
    env=os.environ.copy();env["GIT_NO_REPLACE_OBJECTS"]="1"
    result=subprocess.run(
        ["git","-c","core.longpaths=true","--no-optional-locks","-C",str(provider),*args],
        check=True,capture_output=True,text=True,timeout=15,env=env)
    require(len(result.stdout)<=1024*1024,"source identity output budget")
    return result.stdout.strip()

def load_source(name,path):
    spec=importlib.util.spec_from_file_location(name,path)
    require(spec is not None and spec.loader is not None,"reference source loader unavailable")
    module=importlib.util.module_from_spec(spec)
    sys.modules[name]=module
    spec.loader.exec_module(module)
    return module

def run(bounds,command,report,name,seconds=900,exit_code=0):
    result=bounds.run_bounded_command(command,timeout_seconds=seconds,
        memory_limit_bytes=2*GIB,response_tail_bytes=12000,response_max_characters=16000)
    report["commands"].append(dict(name=name,argv=command,**result))
    print("ROCm command: "+json.dumps(dict(name=name,**result)),flush=True)
    require(result["exit_code"]==exit_code and not result["timed_out"] and not result["output_limit_exceeded"],
        "native ROCm qualification command failed: "+name)
    return result


def check_sdk_inventory(sdk: Path, expected_members: int) -> None:
    # The distribution includes an explicit archive root directory.
    count = 1
    pending = [sdk]
    while pending:
        with os.scandir(pending.pop()) as entries:
            for entry in entries:
                info = entry.stat(follow_symlinks=False)
                require(not (getattr(info, "st_file_attributes", 0) & 0x400),
                    "existing SDK contains a reparse point")
                if stat.S_ISDIR(info.st_mode):
                    pending.append(entry.path)
                else:
                    require(stat.S_ISREG(info.st_mode), "existing SDK contains a special entry")
                count += 1
                require(count <= expected_members, "existing SDK contains unpinned entries")
    require(count == expected_members, "existing SDK inventory differs from the archive")


def stage_sdk_compiler(provider: Path, lock: Path, destination: Path, report: dict) -> Path:
    from qualify_warp_sync import regular

    scripts = ("compile_hip_object.ps1", "hip_architecture.ps1",
               "rocm_toolchain.ps1", "process_environment.ps1")
    destination.mkdir()
    inputs = [(provider / "tools" / name, provider) for name in scripts]
    inputs.append((lock, REPO))
    records = {}
    for source, root in inputs:
        data = regular(source, root, 128 * 1024)
        with (destination / source.name).open("xb") as target:
            target.write(data)
        records[source.name] = {"sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)}
    report["compiler_inputs"] = records
    return destination / scripts[0]


def stage_kernel_sources(repo: Path, destination: Path) -> list[dict]:
    from qualify_warp_sync import regular

    destination.mkdir()
    records=[]
    for original, relative in KERNEL_SOURCES:
        data=regular(repo/original,repo,1024*1024)
        target=destination/relative
        target.parent.mkdir(parents=True,exist_ok=True)
        with target.open("xb") as output:
            output.write(data)
        records.append(dict(path=original,sha256=hashlib.sha256(data).hexdigest(),bytes=len(data)))
    return records


def verify_kernel_sources(repo: Path, destination: Path, records: list[dict]) -> None:
    from qualify_warp_sync import regular

    for (original, relative), record in zip(KERNEL_SOURCES,records,strict=True):
        for root, name in ((repo, original),(destination, relative)):
            data=regular(root/name,root,record["bytes"])
            require(len(data)==record["bytes"] and hashlib.sha256(data).hexdigest()==record["sha256"],
                "ROCm kernel input changed during qualification: "+name)


def inspect_private_runtime(sdk,build,bundle):
    """Read PE bytes and license metadata only; never load the AMD runtime."""
    records=bundle["files"]
    require(isinstance(records,list) and 1<=len(records)<=32,"private runtime inventory bound")
    files=[];total=0
    for record in records:
        name=record["name"]
        require(isinstance(name,str) and re.fullmatch(r"[a-z0-9_-][a-z0-9_.-]{0,122}\.dll",name),
            "private runtime inventory name")
        path=build/"Release/hip"/name
        info=path.lstat()
        require(stat.S_ISREG(info.st_mode) and info.st_nlink==1 and
            not (getattr(info,"st_file_attributes",0)&0x400) and
            info.st_size==record["bytes"] and 0<info.st_size<=32*1024*1024,
            "private runtime inventory file type/size")
        total+=info.st_size
        require(total<=64*1024*1024,"private runtime inventory total bytes")
        data=path.read_bytes()
        require(len(data)==info.st_size and hashlib.sha256(data).hexdigest()==record["sha256"],
            "private runtime inventory identity")
        from check_portable_cpu import pe_import_names
        imports,delayed=pe_import_names(data,allow_delay=True)
        files.append(dict(**record,imports=sorted(set(imports)),delay_imports=sorted(set(delayed))))
    license_name=re.compile(r"(?:licen[cs]e|notice|copying|copyright|eula|redistribut)[a-z0-9_.-]*",re.I)
    started=time.monotonic();seen=0;licenses=[];license_bytes=0
    for directory,children,names in os.walk(sdk,followlinks=False):
        seen+=1+len(children)+len(names)
        require(seen<=50000 and time.monotonic()-started<=20,"SDK license metadata traversal budget")
        for child in children:
            path=Path(directory)/child
            require(not path.is_symlink() and not path.is_junction(),"SDK license traversal reparse directory")
        for name in names:
            if not license_name.fullmatch(name):
                continue
            path=Path(directory)/name
            info=path.lstat()
            require(stat.S_ISREG(info.st_mode) and info.st_nlink==1 and
                not (getattr(info,"st_file_attributes",0)&0x400) and 0<info.st_size<=1024*1024,
                "SDK license metadata file budget/type")
            license_bytes+=info.st_size
            require(len(licenses)<256 and license_bytes<=8*1024*1024,"SDK license metadata aggregate budget")
            data=path.read_bytes()
            require(len(data)==info.st_size,"SDK license metadata changed")
            # Identity and a bounded preview aid review; no redistribution conclusion is inferred.
            licenses.append(dict(path=path.relative_to(sdk).as_posix(),bytes=info.st_size,
                sha256=hashlib.sha256(data).hexdigest(),
                preview=data[:2048].decode("utf-8",errors="replace")))
    require(bool(licenses),"complete SDK has no discovered license metadata")
    return dict(files=files,bytes=total,licenses=sorted(licenses,key=lambda item:item["path"]),
        license_bytes=license_bytes,entries_observed=seen,loaded=False,gpu_executed=False,
        amd_binaries_exported=False,redistribution_qualified=False)

def main():
    require(os.name=="nt",
        "native Windows SDK/process support required")
    parser=argparse.ArgumentParser()
    parser.add_argument("--provider",type=Path,required=True)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--archive", type=Path, help="Reuse an AMD archive after full pin and inventory validation")
    parser.add_argument("--existing-sdk", type=Path,
        help="Verify and reuse a staged SDK under RUNNER_TEMP with --archive")
    parser.add_argument("--hipcomp-source",type=Path,help="Optional reviewed codec checkout; offline object only")
    parser.add_argument("--hipcomp-native-sync",action="store_true")
    parser.add_argument("--hipcomp-link-candidate",action="store_true")
    parser.add_argument("--lz4-runtime-fixture",action="store_true")
    parser.add_argument("--cpu-lz4-source",type=Path,
        help="Optional exact independent decoder checkout; requires the private link fixture")
    args=parser.parse_args()
    require(not args.lz4_runtime_fixture or args.cpu_lz4_source is not None,
        "isolated compression runtime fixture requires static CPU recovery")
    require(args.cpu_lz4_source is None or args.hipcomp_link_candidate,
        "CPU decoder requires the separate private typed-module fixture")
    require(not args.hipcomp_link_candidate or args.hipcomp_native_sync,
        "private link candidate requires native-sync and original candidate gates")
    require(not args.hipcomp_native_sync or args.hipcomp_source is not None,
        "native-sync candidate requires the original pinned candidate too")
    temporary = Path(os.environ["RUNNER_TEMP"]).resolve(strict=True)
    root = args.output.resolve()
    provider = args.provider.absolute()
    existing = args.existing_sdk.absolute() if args.existing_sdk is not None else None
    if existing is not None:
        require(args.archive is not None and existing != temporary and existing.is_relative_to(temporary) and
            existing.is_dir() and existing.resolve(strict=True) == existing and not root.is_relative_to(existing),
            "existing SDK requires its pinned archive and a separate physical fixture")
    require(root != temporary and root.is_relative_to(temporary) and not root.exists(),
        "qualification requires a NEW owned RUNNER_TEMP fixture")
    require(provider.is_dir() and provider.resolve(strict=True) == provider and
        not REPO.is_relative_to(provider) and not root.is_relative_to(provider) and
        (provider.is_relative_to(REPO) or provider.is_relative_to(temporary)),
        "isolated physical reference checkout required")
    require(Path(native_git(provider, "rev-parse", "--show-toplevel")).resolve(strict=True) == provider and
        native_git(provider, "rev-parse", "HEAD") == SOURCE_REF, "reference toolchain source identity changed")
    provider_status = ("status", "--porcelain", "--untracked-files=all", "--ignored=matching")
    require(not native_git(provider, *provider_status), "reference checkout must be clean before import")
    require(Path(native_git(REPO,"rev-parse","--show-toplevel")).resolve()==REPO and
        native_git(REPO,"rev-parse","HEAD")==os.environ["GITHUB_SHA"],"control checkout identity")
    previous_api="tests/rocm_compile/previous_hip_api.hpp"
    previous_info=(REPO/previous_api).lstat()
    require(stat.S_ISREG(previous_info.st_mode) and previous_info.st_nlink==1 and
        not (getattr(previous_info,"st_file_attributes",0)&0x400) and
        0<previous_info.st_size<=16*1024,"previous priority API oracle file")
    require(native_git(REPO,"rev-parse","HEAD:"+previous_api)=="e8f78c76a1b6b44759a1ea5ed6d236bdafd3384e" and
        not native_git(REPO,"status","--porcelain","--untracked-files=no","--",previous_api),
        "previous priority API oracle differs from pinned source")
    from qualify_warp_sync import probe_source, PROBE, PROBE_BLOB
    require(native_git(REPO,"rev-parse","HEAD:"+PROBE)==PROBE_BLOB and
        not native_git(REPO,"status","--porcelain","--untracked-files=no","--",PROBE),
        "warp synchronization probe source differs")
    probe_source(REPO)
    if args.hipcomp_native_sync:
        from hipcomp_lz4_entry import source_assets
        source_assets(REPO) # Reject altered control assets before SDK provisioning.
    hipcomp_source=None
    if args.hipcomp_source is not None:
        from qualify_hipcomp_candidate import verify_checkout,SOURCE_COMMIT as CODEC_SOURCE_COMMIT
        hipcomp_source=verify_checkout(args.hipcomp_source,CODEC_SOURCE_COMMIT)
    cpu_lz4_source=None
    if args.cpu_lz4_source is not None:
        from stage_lz4_worker_decoder import source_assets
        cpu_lz4_source=args.cpu_lz4_source.absolute()
        source_assets(cpu_lz4_source,REPO) # Real Git/blob/physical refusal before SDK provisioning.
    own_lock=REPO/"tools/rocm-sdk-lock.json"
    require(not native_git(REPO, "status", "--porcelain", "--", "tools/rocm-sdk-lock.json"),
        "ROCm distribution lock must match the qualification commit")
    root.mkdir()
    report=dict(commit=os.environ["GITHUB_SHA"],provider_repository="strmt7/FlitzZip",
        provider_ref=SOURCE_REF,lock_sha256=digest(own_lock),commands=[],complete=False,
        scope="Complete SDK build, kernel link, worker bundle authentication and CPU-only refusal tests")
    sys.dont_write_bytecode=True
    os.environ["PYTHONDONTWRITEBYTECODE"]="1"
    sys.path.insert(0,str(provider))
    try:
        bootstrap=load_source("flitzfs_reference_rocm",provider/"tools/bootstrap_rocm_sdk.py")
        bounds=load_source("flitzfs_reference_bounds",provider/"mcp/flitzzip_mcp.py")
        lock = bootstrap.read_lock(own_lock)
        report["distribution"] = lock
        archive = args.archive.absolute() if args.archive is not None else None
        if archive is not None:
            info = archive.lstat()
            require(stat.S_ISREG(info.st_mode) and archive.resolve(strict=True) == archive and
                info.st_size == lock["archive_bytes"], "supplied AMD archive size or path differs from the pin")
        report["archive_supplied"] = archive is not None
        report["sdk_reused"] = existing is not None
        if existing is not None:
            check_sdk_inventory(existing, lock["members"])
        reserve = 4 * GIB
        needed = reserve
        if existing is None:
            needed += lock["unpacked_bytes"]
            if archive is None:
                needed += lock["archive_bytes"]
        free = shutil.disk_usage(root).free
        report["disk_admission"] = dict(available=free, required=needed, reserve=reserve)
        require(free >= needed, "insufficient space for the complete ROCm distribution")
        run(bounds,[sys.executable,"-B",str(REPO/"tools/ci/test_hip_runtime_exports.py")],
            report,"static-runtime-export-parser-regressions",30)
        run(bounds,[sys.executable,"-B",str(REPO/"tools/ci/test_hipcomp_candidate.py")],
            report,"codec-source-admission-regressions",60)
        run(bounds,[sys.executable,"-B",str(REPO/"tools/ci/test_warp_sync_probe.py")],
            report,"warp-sync-source-admission-regressions",60)
        run(bounds,[sys.executable,"-B",str(REPO/"tools/ci/test_rocm_kernel_inputs.py")],
            report,"kernel-source-staging-regressions",30)
        run(bounds,[sys.executable,"-B",str(REPO/"tools/ci/test_lz4_worker_decoder.py")],
            report,"CPU-decoder-source-staging-regressions",60)
        run(bounds,[sys.executable,"-B",str(REPO/"tools/ci/test_lz4_runtime_bundle.py")],
            report,"private-compression-runtime-staging-regressions",30)
        if cpu_lz4_source is not None:
            from stage_lz4_worker_decoder import stage
            report["cpu_lz4_source"]=dict(repository="lz4/lz4",
                commit="aa4647fad575d01a874aaaadcdbe8e6a40e072f5",
                assets=stage(cpu_lz4_source,REPO,root/"cpu-lz4-source"),
                module_loaded=False,gpu_executed=False)
        run(bounds,[sys.executable,"-B","-m","unittest","tools.test_bootstrap_rocm_sdk"],
            report,"current-reference-bootstrap-regressions",120)
        sdk_parent = root / "sdk-cache"
        stage = run(bounds, [sys.executable, "-I", "-B", "-c", STAGE_SDK,
            str(provider), str(own_lock), str(sdk_parent),
            str(archive) if archive is not None else "", str(existing) if existing is not None else ""],
            report, "verify-existing-sdk" if existing is not None else "complete-sdk-bootstrap", 3600)
        sdk = existing if existing is not None else sdk_parent / "sdk"
        identity = bootstrap.sdk_identity(sdk, lock["version"])
        report["critical_inputs"] = identity
        if existing is not None:
            inventory = json.loads(stage["stdout"])
            require(inventory == {key: lock[key] for key in ("members", "sha256", "unpacked_bytes")},
                "existing SDK bytes differ from the distribution inventory")
            receipt = dict(inventory, version=lock["version"], critical_inputs=identity, reused=True)
        else:
            receipt = json.loads((sdk_parent / "verified-distribution.json").read_text(encoding="utf-8"))
        require(receipt["version"] == lock["version"] and receipt["sha256"] == lock["sha256"] and
            receipt["critical_inputs"] == identity, "provisioned SDK differs from the FlitzFS distribution lock")
        report["bootstrap_receipt"] = receipt
        manifest_path = sdk / "share/therock/therock_manifest.json"
        manifest_version = json.loads(manifest_path.read_text(encoding="utf-8"))["rocm_package_version"]
        require(manifest_version == lock["observed_package_version"], "ROCm component build differs from the pin")
        if hipcomp_source is not None:
            candidate=root/"hipcomp-offline"
            run(bounds,[sys.executable,"-B",str(REPO/"tools/ci/qualify_hipcomp_candidate.py"),
                "--source",str(hipcomp_source),"--provider",str(provider),"--sdk",str(sdk),
                "--output",str(candidate)],report,"reviewed-hipcomp-offline-qualification",1200)
            report["hipcomp_offline"]=json.loads((candidate/"qualification.json").read_text(encoding="utf-8"))
            require(report["hipcomp_offline"]["complete"] and report["hipcomp_offline"].get("object_inspected") is True and
                not report["hipcomp_offline"]["gpu_executed"] and
                not report["hipcomp_offline"]["module_loaded"],"candidate offline scope")

        from qualify_warp_sync import qualify as qualify_warp_sync
        compiler = stage_sdk_compiler(provider, own_lock, root / "compiler-tools", report)
        qualify_warp_sync(bounds, compiler, sdk, root, REPO, report)
        require(report["warp_sync_probe"]["complete"] and
            not report["warp_sync_probe"]["object_loaded"] and
            not report["warp_sync_probe"]["object_linked"] and
            not report["warp_sync_probe"]["gpu_executed"],"offline warp probe scope")

        if args.hipcomp_native_sync:
            run(bounds,[sys.executable,"-B",str(REPO/"tools/ci/test_hipcomp_native_sync.py"),
                "--source",str(hipcomp_source)],report,"native-sync-source-composition-regressions",60)
            candidate=root/"hipcomp-native-sync"
            run(bounds,[sys.executable,"-B",str(REPO/"tools/ci/qualify_hipcomp_candidate.py"),
                "--source",str(hipcomp_source),"--provider",str(provider),"--sdk",str(sdk),
                "--output",str(candidate),"--native-sync"],report,"native-sync-offline-qualification",1200)
            report["hipcomp_native_sync"]=json.loads((candidate/"qualification.json").read_text(encoding="utf-8"))
            require(report["hipcomp_native_sync"]["complete"] and
                report["hipcomp_native_sync"]["object_inspected"] and
                report["hipcomp_native_sync"].get("variant")=="native-wave-sync" and
                not report["hipcomp_native_sync"]["gpu_executed"] and
                not report["hipcomp_native_sync"]["module_loaded"],"native-sync offline scope")

            run(bounds,[sys.executable,"-B",str(REPO/"tools/ci/test_hipcomp_lz4_entry.py")],
                report,"bounded-entry-source-admission-regressions",60)
            checked=root/"hipcomp-bounded-entry"
            run(bounds,[sys.executable,"-B",str(REPO/"tools/ci/qualify_hipcomp_candidate.py"),
                "--source",str(hipcomp_source),"--provider",str(provider),"--sdk",str(sdk),
                "--output",str(checked),"--native-sync","--bounded-entry"],
                report,"bounded-entry-offline-qualification",1200)
            report["hipcomp_bounded_entry"]=json.loads((checked/"qualification.json").read_text(encoding="utf-8"))
            require(report["hipcomp_bounded_entry"]["complete"] and
                report["hipcomp_bounded_entry"]["object_inspected"] and
                report["hipcomp_bounded_entry"]["entry_object"]["complete"] and
                report["hipcomp_bounded_entry"].get("variant")=="bounded-native-wave-entry" and
                report["hipcomp_bounded_entry"]["physical_inputs_unchanged"] and
                not report["hipcomp_bounded_entry"]["gpu_executed"] and
                not report["hipcomp_bounded_entry"]["module_loaded"],"bounded entry offline scope")

        # Reuse the unchanged compiler helper. Its explicit include root is a
        # fresh byte-identical source fixture, never a patched upstream checkout.
        private_candidate_root=root/"hipcomp-bounded-entry"
        private_candidate_receipt=report.get("hipcomp_bounded_entry")
        if args.lz4_runtime_fixture:
            private_candidate_root=root/"hipcomp-runtime-targets"
            run(bounds,[sys.executable,"-B",str(REPO/"tools/ci/qualify_hipcomp_candidate.py"),
                "--source",str(hipcomp_source),"--provider",str(provider),"--sdk",str(sdk),
                "--output",str(private_candidate_root),"--native-sync","--bounded-entry","--runtime-targets"],
                report,"private-compression-runtime-target-qualification",1200)
            private_candidate_receipt=json.loads((private_candidate_root/"qualification.json").read_text(encoding="utf-8"))
            require(private_candidate_receipt["complete"] and
                private_candidate_receipt["runtime_target_fixture"] is True and
                private_candidate_receipt["object_inspected"] and
                private_candidate_receipt["physical_inputs_unchanged"] and
                not private_candidate_receipt["gpu_executed"] and
                not private_candidate_receipt["module_loaded"] and
                set(private_candidate_receipt["entry_objects"])==set(private_candidate_receipt["compile_targets"]) and
                all(row["complete"] for row in private_candidate_receipt["entry_objects"].values()),
                "runtime-target native object qualification")
            report["hipcomp_runtime_targets"]=private_candidate_receipt
        inputs=root/"compile-input"
        kernel_paths=[original for original, _ in KERNEL_SOURCES]
        require(not native_git(REPO,"status","--porcelain","--untracked-files=no","--",*kernel_paths),
            "ROCm kernel sources differ from the qualification commit")
        report["kernel_inputs"]=stage_kernel_sources(REPO,inputs)
        obj=root/"flitzfs_rocm_decode.obj"
        run(bounds,["powershell.exe","-NoProfile","-ExecutionPolicy","Bypass","-File",
            str(compiler),"-Source",str(inputs/"src/gpu/decode_kernel.hip"),
            "-Output",str(obj),"-DependencyFile",str(obj)+".d","-RepoRoot",str(inputs),
            "-HipPath",str(sdk),"-Arch","release"],report,"current-sdk-device-compilation",900)
        require(obj.is_file() and 0<obj.stat().st_size<=16*1024*1024,"HIP object output budget")
        report["kernel_object"]=dict(bytes=obj.stat().st_size,sha256=digest(obj))
        build=root/"build"
        cmake=shutil.which("cmake")
        require(bool(cmake),"verified job-local CMake must be prepared first")
        configure=[cmake,"-S",str(REPO/"tests/rocm_compile"),"-B",str(build),"-A","x64",
            "-DFLITZFS_ROCM_SDK="+str(sdk),"-DFLITZFS_ROCM_KERNEL_OBJECT="+str(obj)]
        if args.hipcomp_link_candidate:
            configure.extend(["-DFLITZFS_ROCM_LZ4_OBJECT="+str(private_candidate_root/"hipcomp_lz4.obj"),
                "-DFLITZFS_ROCM_LZ4_SOURCE="+str(private_candidate_root/"compile-input/src/flitzfs_lz4_module.cpp")])
        if cpu_lz4_source is not None:
            configure.append("-DFLITZFS_ROCM_LZ4_CPU_SOURCE="+str(root/"cpu-lz4-source"))
        if args.lz4_runtime_fixture:
            native_sdk=Path(os.environ.get("FLITZFS_WINFSP_SDK",""))
            require(native_sdk.is_absolute() and native_sdk.is_dir(),
                "pinned WinFsp ABI header stage required for owned write qualification")
            native_sdk=native_sdk.resolve(strict=True)
            require(native_sdk.is_relative_to(Path(os.environ["RUNNER_TEMP"]).resolve(strict=True)),
                "native ABI headers escaped the disposable runner temporary root")
            native_header=native_sdk/"include/winfsp/winfsp.h"
            require(native_header.is_file() and not native_header.is_symlink() and
                0<native_header.stat().st_size<=1024*1024,"native ABI header budget")
            report["native_write_control_headers"]=dict(header_sha256=digest(native_header),
                runtime_linked=False,runtime_loaded=False,driver_operation=False)
            license_source="14d6e0280ae15e2550c44d6dbc476be51649727f"
            license_url="https://raw.githubusercontent.com/winfsp/winfsp/"+license_source+"/License.txt"
            request=urllib.request.Request(license_url,headers={"User-Agent":"FlitzFS-qualified-source"})
            with urllib.request.urlopen(request,timeout=20) as response:
                license_bytes=response.read(65536+1)
                license_status=response.status;license_final_url=response.geturl()
            require(0<len(license_bytes)<=65536,"WinFsp license response budget")
            with (root/"winfsp-license.native").open("xb") as capture:
                capture.write(license_bytes)
            require(len(license_bytes)==36658 and hashlib.sha256(license_bytes).hexdigest()==
                "68ae2fa9d8e6110ebdc9a236beecf118e279f8a26530daf09c9e682c231f7879",
                "WinFsp source license digest")
            native_license_path=root/"winfsp-License.txt"
            with native_license_path.open("xb") as output:
                output.write(license_bytes)
            report["native_write_control_headers"]["license"]=dict(source=license_source,
                url=license_url,final_url=license_final_url,status=license_status,
                bytes=len(license_bytes),sha256=digest(native_license_path))
            configure.extend(["-DFLITZFS_ROCM_LZ4_RUNTIME_FIXTURE=ON",
                "-DFLITZFS_ROCM_LZ4_COVERAGE="+str(private_candidate_root/"qualification.json"),
                "-DFLITZFS_WINFSP_SDK="+str(native_sdk)])
        run(bounds,configure,report,"current-sdk-host-api-and-link-configure")
        run(bounds,[cmake,"--build",str(build),"--config","Release","--parallel","2"],
            report,"current-sdk-host-api-and-kernel-module-link")
        from_path=REPO/"tools/ci"
        sys.path.insert(0,str(from_path))
        from check_portable_cpu import WINDOWS_OS_IMPORTS, audit_binary, pe_import_names
        probe=build/"Release/flitzfs_rocm_header_probe.exe"
        report["probe_imports"]=audit_binary(probe.read_bytes())
        observed=run(bounds,[str(probe)],report,"header-probe-without-loading-HIP",30)
        actual_hip=re.search(r" HIP=([^\s]+)",observed["stdout"])
        require(actual_hip is not None and actual_hip.group(1)==lock["observed_hip_version"],
            "observed complete-SDK HIP identity differs from its lock record")
        from hip_runtime_exports import pe_function_exports
        binding_prefix="HIP runtime bindings: "
        binding_rows=[json.loads(line[len(binding_prefix):]) for line in observed["stdout"].splitlines()
            if line.startswith(binding_prefix)]
        require(len(binding_rows)==1 and isinstance(binding_rows[0],list) and len(binding_rows[0])==10 and
            all(isinstance(name,str) and re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]{0,127}",name)
                for name in binding_rows[0]) and len(set(binding_rows[0]))==10 and
            "hipStreamCreateWithFlags" in binding_rows[0] and
            not {"hipDeviceGetStreamPriorityRange","hipStreamCreateWithPriority"}.intersection(binding_rows[0]),
            "SDK-derived runtime binding inventory is missing or malformed")
        runtime_name=re.search(r" required_runtime=([^\s]+)",observed["stdout"])
        require(runtime_name is not None and re.fullmatch(r"amdhip64[a-z0-9_]*\.dll",runtime_name.group(1)),
            "SDK-derived runtime basename is missing or malformed")
        runtime=sdk/"bin"/runtime_name.group(1)
        require(runtime.is_file() and 0<runtime.stat().st_size<=128*1024*1024,"runtime export inspection budget")
        exports=pe_function_exports(runtime.read_bytes())
        missing=sorted(set(binding_rows[0])-exports)
        report["runtime_exports"]=dict(runtime=runtime.name,bytes=runtime.stat().st_size,sha256=digest(runtime),
            required=binding_rows[0],direct_function_count=len(exports),missing=missing,loaded=False)
        require(not missing,"SDK runtime lacks required direct function exports: "+repr(missing))
        if args.hipcomp_link_candidate:
            from hipcomp_lz4_entry import unchanged
            from qualify_warp_sync import regular_info
            private_module=build/"Release/flitzfs_rocm_lz4_candidate.dll"
            regular_info(private_module,root,32*1024*1024)
            imports,delayed=pe_import_names(private_module.read_bytes())
            expected_runtime=runtime_name.group(1)
            require(bool(imports) and not delayed and set(imports)<={expected_runtime,"kernel32.dll"},
                "private candidate module import closure")
            from hip_runtime_exports import pe_function_exports
            actual_exports=pe_function_exports(private_module.read_bytes())
            require(actual_exports=={"flitzfs_candidate_lz4_api"},"private candidate exact direct API export")
            assets=private_candidate_receipt["bounded_entry_assets"]
            unchanged(REPO,assets)
            for asset in assets:
                path=private_candidate_root/"compile-input"/asset["target"]
                regular_info(path,root,1024*1024)
                require(path.stat().st_size==asset["bytes"] and digest(path)==asset["sha256"],
                    "private link changed canonical source")
            candidate_object=private_candidate_root/"hipcomp_lz4.obj"
            require(digest(candidate_object)==private_candidate_receipt["object"]["sha256"],
                "private link changed qualified candidate object")
            report["hipcomp_link_candidate"]=dict(complete=True,bytes=private_module.stat().st_size,
                sha256=digest(private_module),imports=sorted(set(imports)),delay_imports=False,
                exports=sorted(actual_exports),loaded=False,gpu_executed=False,
                linked_into_product=False,in_worker_bundle=False,exported_as_artifact=False)
            uniform_module=build/"Release/flitzfs_rocm_uniform_lz4_candidate.dll"
            regular_info(uniform_module,root,32*1024*1024)
            uniform_imports,uniform_delay=pe_import_names(uniform_module.read_bytes())
            require(bool(uniform_imports) and not uniform_delay and
                set(uniform_imports)<={expected_runtime,"kernel32.dll"},
                "adaptive-layout module import closure")
            uniform_exports=pe_function_exports(uniform_module.read_bytes())
            require(uniform_exports=={"flitzfs_uniform_lz4_kernel_api"},
                "adaptive-layout exact direct API export")
            require(all(row.get("uniform_symbols")==[
                "flitzfs_uniform_lz4_wave32","flitzfs_uniform_lz4_wave64"] and row["complete"]
                for row in private_candidate_receipt.get("entry_objects",
                    {"selected":private_candidate_receipt["entry_object"]}).values()),
                "adaptive-layout selected native bodies absent")
            report["uniform_lz4_link_candidate"]=dict(complete=True,
                bytes=uniform_module.stat().st_size,sha256=digest(uniform_module),
                imports=sorted(set(uniform_imports)),exports=sorted(uniform_exports),
                layout_bytes=80,version=2,wave_mask=1,loaded=False,gpu_executed=False,
                linked_into_product=False,in_worker_bundle=args.lz4_runtime_fixture,
                exported_as_artifact=args.lz4_runtime_fixture)
        api_probe=build/"Release/flitzfs_rocm_api_probe.exe"
        report["api_probe"]=dict(bytes=api_probe.stat().st_size,sha256=digest(api_probe),
            imports=audit_binary(api_probe.read_bytes()))
        api_result=run(bounds,[str(api_probe)],report,"typed-device-identity-fake-runtime",30)
        api_prefix="HIP API CPU qualification: "
        api_rows=[json.loads(line[len(api_prefix):]) for line in api_result["stdout"].splitlines()
            if line.startswith(api_prefix)]
        require(len(api_rows)==1 and api_rows[0]["checks"]>=40 and
            api_rows[0]["priority_cases"]==12 and api_rows[0]["priority_query_limit"]==2 and
            api_rows[0]["identity_before_selection"] is True and
            api_rows[0]["unversioned_properties_refused"] is True and
            api_rows[0]["missing_exports_refused"]==10 and
            api_rows[0]["optional_priority_exports_verified"] is True and
            api_rows[0]["nonblocking_stream_verified"] is True and api_rows[0]["hip_runtime_loaded"] is False and
            api_rows[0]["gpu_executed"] is False and api_rows[0]["complete"] is True,
            "typed identity API evidence mismatch")
        report["api_probe"]["qualification"]=api_rows[0]
        previous_probe=build/"Release/flitzfs_rocm_previous_priority_probe.exe"
        report["previous_priority_probe"]=dict(source_repository="strmt7/FlitzFS",
            source_commit="5eaa07ae56bd360cecf5b31bcf3806f117540ab7",
            source_path="src/windows/hip_api.hpp",source_blob="e8f78c76a1b6b44759a1ea5ed6d236bdafd3384e",
            bytes=previous_probe.stat().st_size,sha256=digest(previous_probe),
            imports=audit_binary(previous_probe.read_bytes()))
        old_priority=run(bounds,[str(previous_probe),"--priority-capability-regression"],
            report,"previous-priority-capability-regression",30,exit_code=1)
        new_priority=run(bounds,[str(api_probe),"--priority-capability-regression"],
            report,"current-priority-capability-regression",30)
        priority_prefix="HIP priority regression: "
        observed=[]
        for result,category,stage,queries,complete in (
            (old_priority,0x46530005,"stream_priorities",1,False),
            (new_priority,0,"stream_create",2,True)):
            records=[json.loads(line[len(priority_prefix):]) for line in result["stdout"].splitlines()
                if line.startswith(priority_prefix)]
            require(len(records)==1 and records[0]["category"]==category and
                records[0]["stage"]==stage and records[0]["priority_queries"]==queries and
                records[0].get("nonblocking_created",False) is complete and
                records[0]["hip_runtime_loaded"] is False and records[0]["gpu_executed"] is False and
                records[0]["complete"] is complete,"priority capability regression evidence")
            observed.append(records[0])
        report["priority_capability_regression"]=dict(old=observed[0],current=observed[1],complete=True)
        module=build/"Release/flitzfs_rocm_kernels.dll"
        require(module.is_file() and module.stat().st_size<=32*1024*1024,"kernel module output budget")
        kernel_imports,kernel_delayed=pe_import_names(module.read_bytes())
        require(bool(kernel_imports) and not kernel_delayed and
            set(kernel_imports)<={runtime_name.group(1),"kernel32.dll"},
            "kernel-only route requires only the selected runtime and Windows system imports")
        report["kernel_module"]=dict(bytes=module.stat().st_size,sha256=digest(module),
            imports=sorted(set(kernel_imports)))
        worker=build/"Release/flitzfs_hip_worker.exe"
        worker_probe=build/"Release/flitzfs_hip_worker_probe.exe"
        require(worker.is_file() and 0 < worker.stat().st_size <= 32*1024*1024, "worker executable budget")
        imports, delay=pe_import_names(worker.read_bytes())
        allowed = WINDOWS_OS_IMPORTS | {"dxgi.dll", "wintrust.dll"}
        require(bool(imports) and set(imports) <= allowed and not delay, "worker has eager SDK dependencies")
        report["worker"]=dict(bytes=worker.stat().st_size,sha256=digest(worker),imports=sorted(set(imports)),
            bundle=json.loads((build/"Release/hip-bundle.json").read_text(encoding="utf-8")))
        report["private_runtime_inventory"]=inspect_private_runtime(sdk,build,report["worker"]["bundle"])
        report["worker_probe_imports"]=audit_binary(worker_probe.read_bytes())
        cpu_probe=build/"Release/flitzfs_rocm_cpu_lz4_probe.exe"
        report["cpu_lz4_worker_probe"]=dict(bytes=cpu_probe.stat().st_size,
            sha256=digest(cpu_probe),imports=audit_binary(cpu_probe.read_bytes()))
        cpu_result=run(bounds,[str(cpu_probe),str(worker),
            "--available" if cpu_lz4_source is not None else "--unavailable"],
            report,"supervised-worker-CPU-decoder-capability",30)
        cpu_prefix="HIP worker CPU decoder: "
        cpu_rows=[json.loads(line[len(cpu_prefix):]) for line in cpu_result["stdout"].splitlines()
            if line.startswith(cpu_prefix)]
        require(len(cpu_rows)==1 and cpu_rows[0]["available"] is (cpu_lz4_source is not None) and
            cpu_rows[0]["exit_confirmed"] is True and cpu_rows[0]["gpu_executed"] is False and
            cpu_rows[0]["complete"] is True,"CPU decoder worker capability mismatch")
        report["cpu_lz4_worker_probe"]["qualification"]=cpu_rows[0]
        if args.lz4_runtime_fixture:
            runtime_worker=build/"Release/flitzfs_hip_lz4_worker.exe"
            runtime_probe=build/"Release/flitzfs_lz4_runtime_probe.exe"
            runtime_records=[]
            for executable in (runtime_worker,runtime_probe):
                require(executable.is_file() and 0<executable.stat().st_size<=32*1024*1024,
                    "compression runtime fixture executable budget")
                imports,delay=pe_import_names(executable.read_bytes())
                require(bool(imports) and not delay and set(imports)<=allowed,
                    "compression runtime fixture eager SDK dependency")
                runtime_records.append(dict(name=executable.name,bytes=executable.stat().st_size,
                    sha256=digest(executable),imports=sorted(set(imports))))
            candidate_copy=build/"Release/hip-lz4/flitzfs_rocm_lz4_candidate.dll"
            require(candidate_copy.is_file() and digest(candidate_copy)==report["hipcomp_link_candidate"]["sha256"],
                "compression runtime staged module identity")
            runtime_result=run(bounds,[str(runtime_probe),str(runtime_worker),
                str(root/"lz4-runtime-admission")],report,"supervised-private-LZ4-runtime-admission",60)
            prefix="LZ4 runtime admission: "
            rows=[json.loads(line[len(prefix):]) for line in runtime_result["stdout"].splitlines()
                if line.startswith(prefix)]
            require(len(rows)==1 and rows[0]["checks"]>=30 and rows[0]["exits_confirmed"]==10 and
                all(rows[0][key] is True for key in ("complete","bundle_verified","tamper_refused","CPU_source_unchanged")) and
                rows[0]["hip_runtime_loaded"] is False and rows[0]["gpu_executed"] is False,
                "compression runtime admission evidence mismatch")
            uniform_copy=build/"Release/hip-uniform-lz4/flitzfs_rocm_uniform_lz4_candidate.dll"
            require(uniform_copy.is_file() and digest(uniform_copy)==report["uniform_lz4_link_candidate"]["sha256"],
                "uniform runtime staged module identity")
            uniform_result=run(bounds,[str(runtime_probe),"--uniform-admission",str(runtime_worker),
                str(root/"uniform-lz4-runtime-admission")],report,"supervised-uniform-LZ4-runtime-admission",60)
            uniform_prefix="Uniform LZ4 runtime admission: "
            uniform_rows=[json.loads(line[len(uniform_prefix):]) for line in uniform_result["stdout"].splitlines()
                if line.startswith(uniform_prefix)]
            require(len(uniform_rows)==1 and uniform_rows[0]["checks"]>=30 and uniform_rows[0]["exits_confirmed"]==25 and
                all(uniform_rows[0][key] is True for key in ("complete","bundle_verified","tamper_refused","CPU_source_unchanged")) and
                uniform_rows[0]["hip_runtime_loaded"] is False and uniform_rows[0]["gpu_executed"] is False,
                "uniform runtime admission evidence mismatch")
            report["uniform_lz4_runtime_fixture"]=dict(qualification=uniform_rows[0],
                bundle=json.loads((build/"Release/hip-uniform-lz4-bundle.json").read_text(encoding="utf-8")),
                product_linked=False,actual_gpu_execution=False)
            deferred_prefix="Deferred native composition: "
            for invocation,flag,name,key in (
                ("hosted_cpu","--deferred-native-cpu-fixture","owned-deferred-native-CPU-composition",
                    "deferred_native_storage_CPU"),
                ("explicit_cpu","--deferred-native-cpu-once","owned-deferred-native-explicit-CPU-composition",
                    "deferred_native_explicit_CPU")):
                deferred_result=run(bounds,[str(runtime_probe),flag],report,name,30)
                deferred_rows=[json.loads(line[len(deferred_prefix):])
                    for line in deferred_result["stdout"].splitlines() if line.startswith(deferred_prefix)]
                require(len(deferred_rows)==1,"missing owned deferred composition receipt")
                deferred=deferred_rows[0]
                require(deferred["invocation"]==invocation and
                    all(deferred[field] is True for field in ("complete","CPU_fallback_selected","owned_input",
                    "control_joined","current_CPU_readback","prior_CPU_readback","working_set_restored",
                    "transport_quiescent")) and deferred["gpu_executed"] is False and
                    deferred["gpu_requested"] is False and deferred["gpu_result_verified"] is False and
                    deferred["winfsp_runtime_loaded"] is False and deferred["mounted"] is False and
                    deferred["normal_io_route"] is False and deferred["cost_profile_qualified"] is False and
                    deferred["stored_advice_digest_matches"] is False and deferred["candidate_count"]==0 and
                    deferred["candidate_bytes"]==0 and
                    deferred["source_bytes"]==1024*1024 and deferred["response_count"]==1 and
                    0<deferred["owned_request_ns"]<15000000000 and
                    re.fullmatch(r"[0-9a-f]{64}",deferred["source_digest_blake3"]) is not None and
                    deferred["locked_peak_bytes"]==4*1024*1024 and deferred["locked_after_bytes"]==0 and
                    0<deferred["image_bytes"]<=2*1024*1024 and
                    0<deferred["active_payload_bytes"]<=deferred["image_bytes"],
                    "owned deferred CPU composition or retirement mismatch")
                report["uniform_lz4_runtime_fixture"][key]=deferred
            hosted_deferred=report["uniform_lz4_runtime_fixture"]["deferred_native_storage_CPU"]
            explicit_deferred=report["uniform_lz4_runtime_fixture"]["deferred_native_explicit_CPU"]
            require(all(hosted_deferred[key]==explicit_deferred[key]
                for key in ("source_bytes","source_digest_blake3","image_bytes","active_payload_bytes","response_count")),
                "explicit CPU mode changed the baseline storage/request shape")
            # Hosting flags are not resource/ownership evidence. The same CPU
            # memory fixture must work without either flag under real limits.
            local_deferred=run(bounds,[sys.executable,"-B","-c",
                "import os,subprocess,sys;env=os.environ.copy();env.pop('GITHUB_ACTIONS',None);env.pop('RUNNER_ENVIRONMENT',None);"
                "sys.exit(subprocess.run(sys.argv[1:],env=env,check=False).returncode)",
                str(runtime_probe),"--deferred-native-cpu-fixture"],report,
                "owned-deferred-CPU-without-hosting-flags",30)
            local_rows=[json.loads(line[len(deferred_prefix):])
                for line in local_deferred["stdout"].splitlines() if line.startswith(deferred_prefix)]
            require(len(local_rows)==1 and all(local_rows[0][key]==explicit_deferred[key]
                for key in ("source_bytes","source_digest_blake3","image_bytes","active_payload_bytes","response_count")) and
                local_rows[0]["locked_after_bytes"]==0,"local CPU fixture changed storage/retirement semantics")
            report["uniform_lz4_runtime_fixture"]["local_CPU_fixture"]=local_rows[0]
            series_result=run(bounds,[str(runtime_probe),"--deferred-native-cpu-series"],report,
                "owned-deferred-six-request-CPU-series",30)
            series_rows=[json.loads(line[len(deferred_prefix):])
                for line in series_result["stdout"].splitlines() if line.startswith(deferred_prefix)]
            series_prefix="Deferred native comparison: "
            series_summaries=[json.loads(line[len(series_prefix):])
                for line in series_result["stdout"].splitlines() if line.startswith(series_prefix)]
            require(len(series_rows)==6 and len(series_summaries)==1,"incomplete deferred CPU series")
            series=series_summaries[0]
            require(series["complete"] is True and series["trials"]==6 and series["CPU_trials"]==6 and
                series["GPU_trials"]==0 and series["source_bytes_per_trial"]==1024*1024 and
                series["wall_admission_ms"]==5000 and
                series["controller_peak_scope"]=="cumulative across series" and
                all(series[key] is False for key in ("mounted","normal_io_route","cost_profile_qualified")),
                "deferred CPU series summary mismatch")
            for row in series_rows:
                require(all(row[key]==explicit_deferred[key] for key in (
                    "complete","invocation","gpu_requested","gpu_result_verified","gpu_executed",
                    "stored_advice_digest_matches","CPU_fallback_selected","source_bytes","source_digest_blake3",
                    "candidate_count","candidate_bytes","image_bytes","active_payload_bytes",
                    "locked_peak_bytes","locked_after_bytes","response_count","owned_input","control_joined",
                    "current_CPU_readback","prior_CPU_readback","working_set_restored","transport_quiescent",
                    "winfsp_runtime_loaded","mounted","normal_io_route","cost_profile_qualified")) and
                    0<row["owned_request_ns"]<15000000000,"deferred CPU series state or retirement mismatch")
            report["uniform_lz4_runtime_fixture"]["deferred_CPU_series"]=dict(summary=series,trials=series_rows)
            uniform_native_result=run(bounds,[str(runtime_probe),"--uniform-native-cpu-fixture"],report,
                "uniform-native-LZ4-storage-CPU-composition",30)
            uniform_native_prefix="Uniform native CPU fixture: "
            uniform_native_rows=[json.loads(line[len(uniform_native_prefix):])
                for line in uniform_native_result["stdout"].splitlines() if line.startswith(uniform_native_prefix)]
            require(len(uniform_native_rows)==1,"missing uniform native CPU composition receipt")
            uniform_native=uniform_native_rows[0]
            require(all(uniform_native[key] is True for key in ("complete","candidate_stored_exactly",
                    "independent_native_readback","prior_preserved","working_set_restored")) and
                uniform_native["gpu_executed"] is False and uniform_native["mounted"] is False and
                uniform_native["source_bytes"]==131072 and uniform_native["locked_peak_bytes"]==4*1024*1024 and
                uniform_native["locked_after_bytes"]==0 and 0<uniform_native["image_bytes"]<=2*1024*1024 and
                0<uniform_native["active_payload_bytes"]<=uniform_native["image_bytes"],
                "uniform native CPU composition or retirement mismatch")
            report["uniform_lz4_runtime_fixture"]["native_storage_CPU"]=uniform_native
            sweep_native_result=run(bounds,[str(runtime_probe),"--uniform-sweep-native-cpu-fixture"],report,
                "uniform-sweep-native-LZ4-storage-CPU-composition",30)
            sweep_prefix="Uniform sweep native CPU fixture: "
            sweep_rows=[json.loads(line[len(sweep_prefix):]) for line in sweep_native_result["stdout"].splitlines()
                if line.startswith(sweep_prefix)]
            require(len(sweep_rows)==1,"missing serial sweep native CPU receipt")
            sweep_row=sweep_rows[0]
            require(all(sweep_row[key] is True for key in ("complete","candidate_stored_exactly",
                    "independent_native_readback","prior_preserved","working_set_restored")) and
                sweep_row["gpu_executed"] is False and sweep_row["mounted"] is False and
                sweep_row["source_bytes"]==1024*1024 and sweep_row["locked_peak_bytes"]==4*1024*1024 and
                sweep_row["locked_after_bytes"]==0 and 0<sweep_row["image_bytes"]<=2*1024*1024 and
                0<sweep_row["active_payload_bytes"]<=sweep_row["image_bytes"],
                "serial sweep native CPU composition/retirement mismatch")
            report["uniform_lz4_runtime_fixture"]["sweep_native_storage_CPU"]=sweep_row
            native_result=run(bounds,[str(runtime_probe),"--native-cpu-fixture"],report,
                "native-LZ4-storage-CPU-composition",30)
            prefix="LZ4 native CPU fixture: "
            native_rows=[json.loads(line[len(prefix):]) for line in native_result["stdout"].splitlines()
                if line.startswith(prefix)]
            require(len(native_rows)==1,"missing native LZ4 CPU composition receipt")
            native_row=native_rows[0]
            require(all(native_row[key] is True for key in ("complete","candidate_stored_exactly",
                    "CPU_fallback_verified","independent_native_readback","working_set_restored")) and
                all(native_row[key] is False for key in ("gpu_executed","mounted","physical_power_loss_qualified")) and
                native_row["source_bytes"]==65536 and native_row["locked_peak_bytes"]==4*1024*1024 and
                native_row["locked_after_bytes"]==0 and
                0<native_row["image_bytes"]<=2*1024*1024 and
                0<native_row["active_payload_bytes"]<=native_row["image_bytes"] and
                0<native_row["controller_job_peak_commit_bytes"]<=256*1024*1024,
                "native LZ4 CPU composition or resource retirement mismatch")
            report["lz4_runtime_fixture"]=dict(qualification=rows[0],native_storage_CPU=native_row,binaries=runtime_records,
                bundle=json.loads((build/"Release/hip-lz4-bundle.json").read_text(encoding="utf-8")),
                product_linked=False,actual_gpu_execution=False)
        def qualify_lz4_compute(directory,available,label):
            executable=directory/"Release/flitzfs_rocm_lz4_compute_probe.exe"
            require(executable.is_file() and 0<executable.stat().st_size<=32*1024*1024,
                "compute CPU probe executable budget")
            imports,delay=pe_import_names(executable.read_bytes())
            require(bool(imports) and set(imports)<=allowed and not delay,
                "compute CPU probe has eager runtime dependencies")
            result=run(bounds,[str(executable)],report,label,30)
            prefix="HIP LZ4 compute CPU qualification: "
            rows=[json.loads(line[len(prefix):]) for line in result["stdout"].splitlines()
                if line.startswith(prefix)]
            require(len(rows)==1,"missing compute CPU probe receipt")
            row=rows[0]
            require(row["decoder_available"] is available and row["complete"] is True and
                row["guarded_exit_confirmed"] is True and row["hip_runtime_loaded"] is False and
                row["gpu_executed"] is False and type(row["checks"]) is int and row["checks"]>0 and
                row["scenarios"]==row["successes"]+row["refusals"] and
                re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]{0,127}",row["attribute_symbol"]) and
                row["attribute_symbol"] in exports,"compute CPU qualification contract")
            require((available and row["successes"]==6 and row["refusals"]>=45) or
                (not available and row["successes"]==0 and row["refusals"]==1),
                "compute CPU positive/failure coverage mismatch")
            return dict(bytes=executable.stat().st_size,sha256=digest(executable),
                imports=sorted(set(imports)),qualification=row,private_module_loaded=False,
                linked_into_product=False,in_worker_bundle=False,exported_as_artifact=False)
        def qualify_uniform_compute(directory,available,label):
            executable=directory/"Release/flitzfs_rocm_uniform_lz4_compute_probe.exe"
            require(executable.is_file() and 0<executable.stat().st_size<=32*1024*1024,
                "uniform compute CPU executable budget")
            imports,delay=pe_import_names(executable.read_bytes())
            require(bool(imports) and set(imports)<=allowed and not delay,
                "uniform compute CPU has eager runtime dependencies")
            result=run(bounds,[str(executable)],report,label,30)
            prefix="HIP uniform LZ4 CPU qualification: "
            rows=[json.loads(line[len(prefix):]) for line in result["stdout"].splitlines()
                if line.startswith(prefix)]
            require(len(rows)==1,"missing uniform compute CPU receipt")
            row=rows[0]
            require(row["decoder_available"] is available and row["complete"] is True and
                row["nonblocking_sweep_verified"] is available and
                row["guarded_exit_confirmed"] is True and row["hip_runtime_loaded"] is False and
                row["gpu_executed"] is False and type(row["checks"]) is int and row["checks"]>0 and
                row["scenarios"]==row["successes"]+row["refusals"],
                "uniform compute CPU qualification contract")
            require((available and row["successes"]>=17 and row["refusals"]>=98) or
                (not available and row["successes"]==0 and row["refusals"]==2),
                "uniform compute CPU positive/failure coverage mismatch")
            return dict(bytes=executable.stat().st_size,sha256=digest(executable),
                imports=sorted(set(imports)),qualification=row,private_module_loaded=False,
                linked_into_product=False,in_worker_bundle=False,exported_as_artifact=False)
        if args.hipcomp_link_candidate:
            report["lz4_compute_CPU"]=qualify_lz4_compute(build,cpu_lz4_source is not None,
                "typed-LZ4-compute-CPU-fault-matrix")
            report["uniform_lz4_compute_CPU"]=qualify_uniform_compute(build,cpu_lz4_source is not None,
                "typed-uniform-LZ4-compute-CPU-fault-matrix")
        if cpu_lz4_source is not None:
            decoder_tests=[]
            for name,prefix,available in (
                    ("gpu_lz4_verify","GPU LZ4 CPU verification checks: ","lz4_available=1"),
                    ("lz4_worker_wire","LZ4 worker framing: ","decoder_available=1"),
                    ("gpu_lz4_slab","LZ4 slab admission: ","decoder_available=1")):
                executable=build/("Release/flitzfs_sdk_"+name+"_tests.exe")
                result=run(bounds,[str(executable)],report,"SDK-static-CPU-"+name,30)
                require(any(line.startswith(prefix) and available in line and
                    "gpu_executed=false" in line for line in result["stdout"].splitlines()),
                    "SDK static CPU decoder test did not attest expected capability")
                decoder_tests.append(dict(name=name,bytes=executable.stat().st_size,
                    sha256=digest(executable),imports=audit_binary(executable.read_bytes())))
            report["cpu_lz4_source"]["CPU_tests"]=decoder_tests
            # Same SDK/object, separate default-raw build: prove the optional
            # decoder did not turn unavailable support into implicit discovery.
            raw_build=root/"raw-cpu-control"
            run(bounds,[cmake,"-S",str(REPO/"tests/rocm_compile"),"-B",str(raw_build),"-A","x64",
                "-DFLITZFS_ROCM_SDK="+str(sdk),"-DFLITZFS_ROCM_KERNEL_OBJECT="+str(obj),
                "-DFLITZFS_ROCM_LZ4_OBJECT="+str(candidate_object),
                "-DFLITZFS_ROCM_LZ4_SOURCE="+str(root/"hipcomp-bounded-entry/compile-input/src/flitzfs_lz4_module.cpp")],
                report,"raw-worker-control-configure")
            run(bounds,[cmake,"--build",str(raw_build),"--config","Release","--target",
                "flitzfs_rocm_cpu_lz4_probe","flitzfs_hip_worker","flitzfs_rocm_lz4_compute_probe",
                "flitzfs_rocm_uniform_lz4_compute_probe","--parallel","2"],
                report,"raw-worker-control-build")
            report["lz4_compute_raw_CPU"]=qualify_lz4_compute(raw_build,False,
                "typed-LZ4-compute-raw-refusal")
            report["uniform_lz4_compute_raw_CPU"]=qualify_uniform_compute(raw_build,False,
                "typed-uniform-LZ4-compute-raw-refusal")
            raw_probe=raw_build/"Release/flitzfs_rocm_cpu_lz4_probe.exe"
            raw_worker=raw_build/"Release/flitzfs_hip_worker.exe"
            raw_result=run(bounds,[str(raw_probe),str(raw_worker),"--unavailable"],
                report,"raw-worker-control-unavailable",30)
            raw_rows=[json.loads(line[len(cpu_prefix):]) for line in raw_result["stdout"].splitlines()
                if line.startswith(cpu_prefix)]
            require(len(raw_rows)==1 and raw_rows[0]["available"] is False and
                raw_rows[0]["exit_confirmed"] is True and raw_rows[0]["gpu_executed"] is False and
                raw_rows[0]["complete"] is True,"raw control unexpectedly supplied CPU LZ4")
            raw_imports,raw_delay=pe_import_names(raw_worker.read_bytes())
            require(bool(raw_imports) and set(raw_imports)<=allowed and not raw_delay,
                "raw control eager runtime dependency")
            report["cpu_lz4_source"]["raw_control"]=dict(qualification=raw_rows[0],
                worker_sha256=digest(raw_worker),imports=sorted(set(raw_imports)),
                probe_sha256=digest(raw_probe),probe_imports=audit_binary(raw_probe.read_bytes()))
        # Same-size change in a NEW copy. Every original SDK/bundle file stays untouched.
        altered=root/"tampered-worker"
        altered.mkdir()
        (altered/"hip").mkdir()
        with worker.open("rb") as incoming, (altered/worker.name).open("xb") as outgoing:
            shutil.copyfileobj(incoming,outgoing,64*1024)
        for record in report["worker"]["bundle"]["files"]:
            filename=record["name"]
            require(Path(filename).name==filename and filename.endswith(".dll"),"unsafe staged DLL name")
            with (build/"Release/hip"/filename).open("rb") as incoming, (altered/"hip"/filename).open("xb") as outgoing:
                if filename==module.name.lower():
                    byte=incoming.read(1)
                    require(len(byte)==1,"empty staged kernel")
                    outgoing.write(bytes([byte[0]^1]))
                shutil.copyfileobj(incoming,outgoing,64*1024)
        # Own binaries only: no AMD runtime or SDK helper is copied into this fixture.
        driver_fixture=root/"driver-worker"
        bad_driver_fixture=root/"tampered-driver-worker"
        for destination,tampered_kernel in ((driver_fixture,False),(bad_driver_fixture,True)):
            destination.mkdir()
            (destination/"hip").mkdir()
            for source,target in ((worker,destination/worker.name),
                    (module,destination/"hip"/module.name.lower())):
                with source.open("rb") as incoming,target.open("xb") as outgoing:
                    if tampered_kernel and source==module:
                        byte=incoming.read(1)
                        require(len(byte)==1,"empty own kernel")
                        outgoing.write(bytes([byte[0]^1]))
                    shutil.copyfileobj(incoming,outgoing,64*1024)
        report["driver_fixture"]=dict(runtime_copied=False,files=[worker.name,"hip/"+module.name.lower()],
            scope="Explicit expected installed-runtime hash; no automatic route")
        from stage_hip_worker_bundle import system_directory
        kernel32=system_directory()/"kernel32.dll"
        require(kernel32.is_file() and 0<kernel32.stat().st_size<=32*1024*1024,
            "signed Windows metadata fixture size")
        metadata_probe=build/"Release/flitzfs_system_module_probe.exe"
        require(metadata_probe.is_file() and 0<metadata_probe.stat().st_size<=32*1024*1024,
            "metadata probe executable budget")
        metadata_imports,metadata_delayed=pe_import_names(metadata_probe.read_bytes())
        require(bool(metadata_imports) and set(metadata_imports)<=allowed-{"dxgi.dll"} and
            not metadata_delayed,"metadata probe dependency admission")
        report["metadata_probe"]=dict(bytes=metadata_probe.stat().st_size,sha256=digest(metadata_probe),
            imports=sorted(set(metadata_imports)),subject="OS kernel32.dll",subject_sha256=digest(kernel32),
            runtime_loaded=False,gpu_executed=False)
        result=run(bounds,[str(worker_probe),str(worker),str(root/"worker-probe"),str(altered/worker.name),
            str(metadata_probe),report["metadata_probe"]["subject_sha256"],
            str(driver_fixture/worker.name),str(bad_driver_fixture/worker.name)],
            report,"bounded-worker-admission-without-HIP",90)
        prefix="HIP worker admission: "
        receipts=[json.loads(line[len(prefix):]) for line in result["stdout"].splitlines() if line.startswith(prefix)]
        require(receipts==[dict(bundle_verified=True,missing_bundle_refused=True,tampered_bundle_refused=True,invalid_wire_refused=True,
            invalid_match_refused=True,missing_match_runtime_refused=True,
            compiler_environment_isolated=True,system_module_metadata_passed=True,system_runtime_bad_hash_refused=True,
            system_runtime_argument_refused=True,kernel_only_verified=True,kernel_only_full_bundle_refused=True,
            kernel_only_tamper_refused=True,driver_wire_refusals=5,profile_wire_refused=True,
            profile_argument_refused=True,profile_runtime_refused=True,exits_confirmed=20,gpu_executed=False,complete=True)],"worker admission evidence mismatch")
        report["worker_admission"]=receipts[0]
        hardware_probe=build/"Release/flitzfs_hip_hardware_probe.exe"
        hardware_imports,hardware_delayed=pe_import_names(hardware_probe.read_bytes())
        require(bool(hardware_imports) and not hardware_delayed and
            set(hardware_imports) <= WINDOWS_OS_IMPORTS | {"dxgi.dll"},
            "diagnostic OS import policy")
        report["hardware_probe"]=dict(bytes=hardware_probe.stat().st_size,sha256=digest(hardware_probe),
            imports=dict(format="PE32+",architecture="AMD64",os_imports=sorted(set(hardware_imports)),
                delay_imports=False))
        observed_adapters=run(bounds,[str(hardware_probe),"--describe-amd-adapters"],report,
            "bounded-adapter-identity-without-HIP",15)
        adapter_prefix="HIP adapter metadata: "
        adapter_rows=[json.loads(line[len(adapter_prefix):]) for line in observed_adapters["stdout"].splitlines()
            if line.startswith(adapter_prefix)]
        require(len(adapter_rows)==1,"missing bounded adapter metadata")
        adapter_row=adapter_rows[0]
        require(adapter_row["complete"] is True and adapter_row["gpu_executed"] is False and
            adapter_row["hip_initialized"] is False and type(adapter_row["adapters_seen"]) is int and
            0<=adapter_row["adapters_seen"]<64 and isinstance(adapter_row["adapters"],list) and
            len(adapter_row["adapters"])<=adapter_row["adapters_seen"] and
            0<adapter_row["controller_job_peak_commit_bytes"]<=256*1024*1024,
            "adapter metadata resource/scope mismatch")
        luids=set()
        for item in adapter_row["adapters"]:
            require(item["vendor"]==0x1002 and type(item["device"]) is int and
                0<=item["device"]<2**32 and type(item["dedicated_bytes"]) is int and
                0<item["dedicated_bytes"]<2**64 and type(item["dxgi_ordinal"]) is int and
                0<=item["dxgi_ordinal"]<adapter_row["adapters_seen"] and item["probe_node_mask"]==1 and
                isinstance(item["luid"],str) and re.fullmatch(r"[a-f0-9]{16}",item["luid"]) and
                item["luid"]!="0"*16 and item["luid"] not in luids,"invalid adapter identity")
            luids.add(item["luid"])
        report["hardware_probe"]["adapter_metadata"]=adapter_row
        budget_result=run(bounds,[str(hardware_probe),"--inspect-adapter-budget","0100000000000000"],
            report,"bounded-budget-metadata-without-HIP",15)
        budget_prefix="HIP budget metadata: "
        budget_rows=[json.loads(line[len(budget_prefix):]) for line in budget_result["stdout"].splitlines()
            if line.startswith(budget_prefix)]
        require(len(budget_rows)==1,"missing adapter budget metadata")
        budget_row=budget_rows[0]
        require(budget_row["gpu_executed"] is False and budget_row["hip_initialized"] is False and
            budget_row["snapshot_valid"] is False and budget_row["status"] in (2,3,4) and
            budget_row["gate_code"]==3 and
            type(budget_row["phase"]) is int and 1<=budget_row["phase"]<=5 and
            type(budget_row["native_status"]) is int and -2**31<=budget_row["native_status"]<2**31 and
            all(budget_row[key]==0 for key in ("dedicated_bytes","local_budget","local_usage","nonlocal_usage")) and
            0<budget_row["controller_job_peak_commit_bytes"]<=256*1024*1024,
            "fake-LUID budget query did not fail closed without HIP")
        report["hardware_probe"]["budget_metadata"]=budget_row
        for name,topology_arguments,software in (
            ("unknown_adapter",["--inspect-adapter-topology","0100000000000000"],False),
            ("warp",["--inspect-warp-topology"],True),
        ):
            topology_result=run(bounds,[str(hardware_probe),*topology_arguments],report,
                "bounded-topology-metadata-"+name,15)
            prefix="GPU topology metadata: "
            rows=[json.loads(line[len(prefix):]) for line in topology_result["stdout"].splitlines()
                if line.startswith(prefix)]
            require(len(rows)==1,"missing topology metadata")
            row=rows[0]
            require(all(row[key] is False for key in ("gpu_executed","hip_initialized",
                    "queues_requested","batch_allocations_requested","kernel_launch_requested","single_node_verified")) and
                row["software_fixture"] is software and
                0<row["controller_job_peak_commit_bytes"]<=256*1024*1024,
                "topology metadata scope/resource mismatch")
            if software:
                require(row["status"]==0 and row["phase"]==10 and row["native_status"]==0 and
                    row["luid_matches"] is True and row["amd_hardware"] is False and
                    1<=row["node_count"]<=32,"native WARP device topology proof failed")
            else:
                require(row["status"]!=0 and row["node_count"]==0 and row["luid_matches"] is False and
                    row["amd_hardware"] is False,"unknown native adapter did not fail closed")
            report["hardware_probe"]["topology_"+name]=row
        result=run(bounds,[str(hardware_probe),"--run-amd-once",str(root/"worker-probe"/worker.name),
            "0","0100000000000000"],report,"one-shot-probe-missing-runtime",15,exit_code=2)
        prefix="HIP hardware probe: "
        rows=[json.loads(line[len(prefix):]) for line in result["stdout"].splitlines() if line.startswith(prefix)]
        require(len(rows)==1 and rows[0]["gpu_result_verified"] is False and
            rows[0]["cpu_bytes_verified"]==12288 and rows[0]["worker_exit"]==HIP_RUNTIME_UNAVAILABLE and
            rows[0]["worker_category"]==HIP_RUNTIME_UNAVAILABLE and rows[0]["worker_stage"]=="none" and
            rows[0]["exit_confirmed"] is True and rows[0]["timed_out"] is False and
            rows[0]["publication_observed"] is False and
            0<rows[0]["peak_commit_bytes"]<=128*1024*1024 and
            0<rows[0]["controller_job_peak_commit_bytes"]<=256*1024*1024,
            "one-shot probe missing-runtime evidence mismatch")
        report["hardware_probe"]["missing_runtime"]=rows[0]
        refused_exits=(HIP_RUNTIME_UNAVAILABLE,HIP_INTEGRITY_FAILURE)
        diagnostic_cases=(
            ("driver_memory",["--run-amd-driver-memory-once",str(driver_fixture/worker.name),
                "0","0100000000000000","0"*64],"HIP memory observation: "),
            ("driver_identity",["--inspect-driver-adapter",str(driver_fixture/worker.name),
                "0","0100000000000000","0"*64],"HIP identity metadata: "),
            ("metadata",["--verify-driver-runtime",str(driver_fixture/worker.name),"0"*64],
                "HIP runtime metadata probe: "),
            ("driver_decode",["--run-amd-driver-once",str(driver_fixture/worker.name),
                "0","0100000000000000","0"*64],"HIP hardware probe: "),
            ("driver_profile",["--profile-amd-driver-match-once",str(driver_fixture/worker.name),
                "0","0100000000000000","0"*64],"HIP match phase profile: "),
            ("driver_match",["--run-amd-driver-match-once",str(driver_fixture/worker.name),
                "0","0100000000000000","0"*64],"HIP match hardware probe: "),
        )
        for name,arguments,prefix in diagnostic_cases:
            result=run(bounds,[str(hardware_probe),*arguments],report,"bounded-"+name+"-refusal",15,exit_code=2)
            values=[json.loads(line[len(prefix):]) for line in result["stdout"].splitlines()
                if line.startswith(prefix)]
            require(len(values)==1,"missing diagnostic refusal receipt")
            value=values[0]
            require(value["worker_exit"] in refused_exits and value["exit_confirmed"] is True and
                value["timed_out"] is False and 0<value["peak_commit_bytes"]<=128*1024*1024 and
                0<value["controller_job_peak_commit_bytes"]<=256*1024*1024,
                "diagnostic process/resource refusal evidence mismatch")
            if name=="driver_memory":
                require(value["metadata_verified"] is False and value["observation"] is None and
                    value["gpu_candidate_accepted"] is False and value["cpu_reference_bytes"]==12288,
                    "failed memory diagnostic fabricated execution metadata")
            elif name=="driver_profile":
                require(value["profile_verified"] is False and value["gpu_candidate_accepted"] is False and
                    value["phases"] is None and value["publication_observed"] is False and
                    value["input_bytes"]==4096 and value["exchange_wall_ns"]>=0,
                    "failed profile fabricated measurements or accepted data")
            elif name=="driver_identity":
                require(value["properties_verified"] is False and value["hip_initialization_confirmed"] is False and
                    value["flitzfs_kernel_load_requested"] is False and value["batch_allocations_requested"] is False and
                    value["kernel_launch_requested"] is False and value["luid"] is None and value["node_mask"] is None and
                    value["luid_matches"] is None and value["node_mask_matches"] is None and
                    value["worker_category"]==value["worker_exit"] and value["worker_stage"]=="none",
                    "identity diagnostic fabricated properties or requested compute")
            elif name=="metadata":
                require(value["verified"] is False and value["gpu_executed"] is False,
                    "metadata probe falsely accepted the runtime")
            else:
                require(value["worker_category"]==value["worker_exit"] and value["worker_stage"]=="none",
                    "pre-runtime refusal invented a diagnostic stage")
                require(value["gpu_result_verified"] is False and value["publication_observed"] is False,
                    "driver diagnostic falsely published output")
                if name=="driver_decode":
                    require(value["cpu_bytes_verified"]==12288 and value["installed_driver_route"] is True,
                        "driver decode CPU fallback mismatch")
                else:
                    require(value["source_bytes_verified"]==4096 and value["proposals"]==0,
                        "driver match CPU fallback mismatch")
            report["hardware_probe"][name+"_refusal"]=value
        actual_clang=run(bounds,[str(sdk/"lib/llvm/bin/clang.exe"),"--version"],report,"actual-AMD-compiler-version",30)
        require(lock["observed_clang_version"] in actual_clang["stdout"],
            "observed complete-SDK compiler identity differs from its lock record")
        require(not native_git(provider, *provider_status), "reference source changed during qualification")
        require(digest(own_lock) == report["lock_sha256"], "SDK lock changed during qualification")
        for name, record in report["compiler_inputs"].items():
            require(digest(compiler.parent / name) == record["sha256"],
                "staged compiler input changed during qualification: " + name)
        verify_kernel_sources(REPO,inputs,report["kernel_inputs"])
        require(bootstrap.sdk_identity(sdk,lock["version"])==identity,
            "SDK critical inputs changed during compilation")
        if cpu_lz4_source is not None:
            from stage_lz4_worker_decoder import unchanged
            unchanged(cpu_lz4_source,REPO,root/"cpu-lz4-source",
                report["cpu_lz4_source"]["assets"])
            report["cpu_lz4_source"]["physical_inputs_unchanged"]=True
        package=root/"driver-probe-package"
        package.mkdir()
        copies=(
            (worker,worker.name),
            (module,"hip/"+module.name.lower()),
            (hardware_probe,hardware_probe.name),
            (REPO/"LICENSE","LICENSE"),
            *((REPO/"third_party/blake3"/name,"licenses/blake3/"+name)
                for name in ("LICENSE_A2","LICENSE_A2LLVM","LICENSE_CC0")),
        )
        if cpu_lz4_source is not None:
            copies+=tuple((root/"cpu-lz4-source"/name,"licenses/lz4/"+name)
                for name in ("LICENSE","LICENSE-repository"))
        records=[]
        for source,relative in copies:
            size=source.stat().st_size
            require(source.is_file() and 0<size<=32*1024*1024,"own probe artifact input budget")
            target=package/relative
            target.parent.mkdir(parents=True,exist_ok=True)
            with source.open("rb") as incoming,target.open("xb") as outgoing:
                shutil.copyfileobj(incoming,outgoing,64*1024)
            require(target.stat().st_size==size and digest(target)==digest(source),"own artifact copy identity")
            records.append(dict(path=relative,bytes=size,sha256=digest(target)))
        manifest=dict(experimental=True,commit=os.environ["GITHUB_SHA"],rocm=lock["version"],
            runtime_basename=runtime_name.group(1),runtime_shipped=False,kpack_shipped=False,
            kernel_imports=sorted(set(kernel_imports)),files=records,
            controller_job_mib=256,worker_job_mib=128,cpu_rate=2000,worker_timeout_ms=5000,
            hardware_executed=False)
        with (package/"qualification-manifest.json").open("x",encoding="utf-8") as out:
            json.dump(manifest,out,indent=2);out.write("\n")
        with (package/"EXPERIMENTAL.txt").open("x",encoding="utf-8") as out:
            out.write("Experimental FlitzFS diagnostic binaries. No AMD runtime is included.\n"
                "The default filesystem never invokes these workers. Metadata verification is separate from compute.\n"
                "Use only through the qualified bounded diagnostic and the explicit owner-device safety gate.\n"
                "GPU execution and speed are not qualified by the hosted CPU/refusal tests.\n")
        files=sorted(path for path in package.rglob("*") if path.is_file())
        require(len(files)<=16 and sum(path.stat().st_size for path in files)<=8*1024*1024,
            "own artifact expanded budget")
        archive=root/"driver-probe.zip"
        with zipfile.ZipFile(archive,"x",compression=zipfile.ZIP_DEFLATED,compresslevel=6) as out:
            for path in files:
                out.write(path,path.relative_to(package).as_posix())
        require(0<archive.stat().st_size<=8*1024*1024,"own artifact compressed budget")
        report["driver_probe_artifact"]=dict(bytes=archive.stat().st_size,sha256=digest(archive),
            files=records,runtime_shipped=False,kpack_shipped=False,hardware_executed=False)
        if args.lz4_runtime_fixture:
            runtime_package=root/"lz4-runtime-package"
            runtime_package.mkdir()
            runtime_copies=[
                (runtime_worker,runtime_worker.name),
                (runtime_probe,runtime_probe.name),
                (candidate_copy,"hip-lz4/"+candidate_copy.name),
                (uniform_copy,"hip-uniform-lz4/"+uniform_copy.name),
                (REPO/"LICENSE","LICENSE"),
                (native_license_path,"licenses/winfsp/License.txt"),
                *((REPO/"third_party/blake3"/name,"licenses/blake3/"+name)
                    for name in ("LICENSE_A2","LICENSE_A2LLVM","LICENSE_CC0")),
                *((root/"cpu-lz4-source"/name,"licenses/lz4/"+name)
                    for name in ("LICENSE","LICENSE-repository")),
            ]
            from qualify_hipcomp_candidate import validate_manifest
            source_manifest=json.loads((REPO/"tests/rocm_compile/hipcomp_lz4_source.json").read_text(encoding="utf-8"))
            _,notices=validate_manifest(source_manifest)
            for notice in notices:
                source=private_candidate_root/"compile-input/notices"/notice["path"]
                require(source.stat().st_size==notice["bytes"] and digest(source)==notice["sha256"],
                    "private compression notice identity")
                runtime_copies.append((source,"licenses/hipcomp/"+notice["path"]))
            runtime_files=[]
            for source,relative in runtime_copies:
                require(source.is_file() and 0<source.stat().st_size<=32*1024*1024,
                    "compression runtime package input size")
                target=runtime_package/relative
                target.parent.mkdir(parents=True,exist_ok=True)
                with source.open("rb") as incoming,target.open("xb") as outgoing:
                    shutil.copyfileobj(incoming,outgoing,64*1024)
                require(target.stat().st_size==source.stat().st_size and digest(target)==digest(source),
                    "compression runtime package copy identity")
                runtime_files.append(dict(path=relative,bytes=target.stat().st_size,sha256=digest(target)))
            runtime_manifest=dict(experimental=True,commit=os.environ["GITHUB_SHA"],rocm=lock["version"],
                runtime_basename=runtime_name.group(1),runtime_shipped=False,kpack_shipped=False,
                files=runtime_files,coverage=report["lz4_runtime_fixture"]["bundle"]["coverage"],
                controller_job_mib=256,worker_job_mib=128,cpu_rate=2000,worker_timeout_ms=15000,
                cpu_admission_exits=report["lz4_runtime_fixture"]["qualification"]["exits_confirmed"],
                uniform_cpu_admission_exits=report["uniform_lz4_runtime_fixture"]["qualification"]["exits_confirmed"],
                uniform_sweep_profile_packaged=True,uniform_sweep_profile_envelope="FLUSP001",
                uniform_layout_version=2,uniform_runtime_packaged=True,uniform_gpu_execution=False,
                uniform_serial_sweep_packaged=True,uniform_sweep_cpu_source_bytes=1024*1024,
                native_deferred_CPU_qualified=True,native_deferred_explicit_CPU_qualified=True,
                native_deferred_CPU_series_qualified=True,native_deferred_comparison_trial_limit=6,
                native_deferred_matched_maximum_GPU_trials=3,
                native_deferred_request_ns_qualified=True,
                native_deferred_gpu_executed=False,
                native_control_winfsp_runtime_required=False,
                native_storage_CPU_qualified=True,native_gpu_worker_timeout_ms=5000,
                native_store_capacity_bytes=2*1024*1024,native_locked_peak_bytes=4*1024*1024,
                actual_gpu_execution=False,ordinary_filesystem_route=False)
            with (runtime_package/"qualification-manifest.json").open("x",encoding="utf-8") as out:
                json.dump(runtime_manifest,out,indent=2);out.write("\n")
            with (runtime_package/"EXPERIMENTAL.txt").open("x",encoding="utf-8") as out:
                out.write("Experimental FlitzFS compression runtime fixture; no AMD runtime included.\n"
                    "Not an installer, release, mounted filesystem or automatic worker route.\n"
                    "CPU/refusal qualification does not prove GPU execution, safety or speed.\n"
                    "Any owner-device trial still requires exact-source admission and fresh resource checks.\n")
            files=sorted(path for path in runtime_package.rglob("*") if path.is_file())
            require(len(files)<=32 and sum(path.stat().st_size for path in files)<=8*1024*1024,
                "compression runtime artifact expanded budget")
            runtime_archive=root/"lz4-runtime-fixture.zip"
            with zipfile.ZipFile(runtime_archive,"x",compression=zipfile.ZIP_DEFLATED,compresslevel=6) as out:
                for path in files:out.write(path,path.relative_to(runtime_package).as_posix())
            require(0<runtime_archive.stat().st_size<=8*1024*1024,"compression runtime artifact compressed budget")
            report["lz4_runtime_artifact"]=dict(bytes=runtime_archive.stat().st_size,
                sha256=digest(runtime_archive),manifest=runtime_manifest,runtime_shipped=False,actual_gpu_execution=False)
        require(native_git(REPO,"rev-parse","HEAD")==os.environ["GITHUB_SHA"] and
            not native_git(REPO,"status","--porcelain","--untracked-files=no","--",previous_api),
            "priority oracle/control source changed during qualification")
        report["complete"]=True
    except Exception as error:
        report["error"]=type(error).__name__+": "+str(error)
        raise
    finally:
        with (root/"qualification.json").open("x",encoding="utf-8") as out:
            json.dump(report,out,indent=2);out.write("\n")
    print("ROCm qualification: "+json.dumps(dict(commit=report["commit"],complete=report["complete"],
        distribution=report["distribution"]["version"],gpu_executed=False)))
if __name__=="__main__":
    main()

