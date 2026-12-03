#!/usr/bin/env python3
"""Compile one audited hipCOMP translation unit with qualified native Windows resources."""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import subprocess
import sys
from typing import NamedTuple

REPO=Path(__file__).resolve().parents[2]
SOURCE_REPOSITORY="ROCm/hipCOMP-core"
SOURCE_COMMIT="03df9f7369211ee15d370817165224c73fdc9a46"
SOURCE_DIGEST="8614af434e7bc2ad55587c4a4220e27df6db29962e794123bcfd63e62deb761d"
MECHANISM_COMMIT="b46acb6dd7e48e1fb2dc182210495abb6a3c013f"
ENTRY="src/lowlevel/LZ4CompressionKernels.cu"
ENTRY_DIGEST="85cbb1d61e29aafda8523073e5d03abd9c96a3d7f159520f8c79d14127d76944"
MIB=1024**2
MAX_BYTES=16*MIB
RESERVED={"CON","PRN","AUX","NUL",*(f"COM{i}" for i in range(1,10)),*(f"LPT{i}" for i in range(1,10))}

def require(value,message):
    if not value:raise RuntimeError(message)
def encoded(value):
    return (json.dumps(value,sort_keys=True,ensure_ascii=True,indent=2)+"\n").encode()
def sha(data):
    return hashlib.sha256(data).hexdigest()
def admit_path(name):
    require(isinstance(name,str) and 0<len(name)<=240 and
        re.fullmatch(r"[A-Za-z0-9_./+\-]+",name) is not None,"candidate source path")
    path=PurePosixPath(name)
    require(not path.is_absolute() and path.as_posix()==name and
        all(part not in ("",".","..") and not part.endswith(".") and
            part.split(".")[0].upper() not in RESERVED for part in path.parts),"candidate source path")
    return path
def validate_manifest(value):
    require(isinstance(value,dict) and set(value)=={"schema","repository","commit","source_sha256","files","notices"} and
        type(value["schema"]) is int and value["schema"]==1 and value["repository"]==SOURCE_REPOSITORY and
        value["commit"]==SOURCE_COMMIT and value["source_sha256"]==SOURCE_DIGEST,"candidate manifest identity")
    files=value["files"]
    require(isinstance(files,list) and 0<len(files)<=512,"candidate source count")
    total=0;names=set();previous="";mapping={};entry=None
    for record in files:
        require(isinstance(record,dict) and set(record)=={"path","bytes","sha256"},"candidate source fields")
        path=admit_path(record["path"]);name=path.as_posix()
        require(name>previous and name.casefold() not in names,"candidate source order/alias")
        require(type(record["bytes"]) is int and 0<record["bytes"]<=MIB and
            isinstance(record["sha256"],str) and re.fullmatch(r"[0-9a-f]{64}",record["sha256"]),"candidate source size/digest")
        previous=name;names.add(name.casefold());total+=record["bytes"]
        require(total<=MAX_BYTES,"candidate source aggregate")
        if name==ENTRY:entry=record
        if path.parts[0] in ("src","include"):
            target=("src/"+"/".join(path.parts[1:])) if path.parts[0]=="include" else name
            require(target.casefold() not in mapping,"candidate compiler-input alias")
            mapping[target.casefold()]=(name,target,record)
    require(sha(encoded(files))==SOURCE_DIGEST and entry is not None and
        entry["sha256"]==ENTRY_DIGEST,"candidate source inventory digest")
    notices=value["notices"]
    require(notices==[
        {"path":"LICENSE","bytes":1085,"sha256":"74e309b2672c84f53290161efaa80b59c068ddaca84842cb5e02f1d34eae29ef"},
        {"path":"CMakeLists.txt","bytes":14505,"sha256":"19c5e33cf8f3c4f3a01236d4fa1869d7f7497c84e07bb6b0ee98628692b550e7"}
    ],"candidate notices differ")
    require(len(mapping)>0,"candidate compiler inputs absent")
    return [row for _,row in sorted(mapping.items())],notices
def git(source,*arguments):
    env=os.environ.copy();env["GIT_NO_REPLACE_OBJECTS"]="1"
    result=subprocess.run(["git","-C",str(source),*arguments],capture_output=True,timeout=15,env=env,check=False)
    require(result.returncode==0 and len(result.stdout)<=MIB and len(result.stderr)<=16384,"candidate native Git command")
    return result.stdout
def verify_checkout(source,expected):
    source=source.absolute()
    require(not source.is_symlink() and not source.is_junction(),"candidate checkout link")
    require(source.is_dir() and source.resolve(strict=True)==source and
        not REPO.is_relative_to(source),"candidate checkout boundary")
    require(Path(git(source,"rev-parse","--show-toplevel").decode().strip()).resolve(strict=True)==source and
        git(source,"rev-parse","HEAD").decode().strip()==expected,"candidate checkout identity")
    require(not git(source,"status","--porcelain","--untracked-files=all").strip(),"candidate checkout changed")
    return source
def read_blob(source,name,record):
    object_name=SOURCE_COMMIT+":"+name
    size=git(source,"cat-file","-s",object_name).strip()
    require(re.fullmatch(rb"[0-9]{1,9}",size) is not None and int(size)==record["bytes"] and
        0<int(size)<=MIB,"candidate source blob size")
    data=git(source,"cat-file","blob",object_name)
    require(len(data)==record["bytes"] and sha(data)==record["sha256"] and b"\0" not in data,
        "candidate source blob identity")
    return data
def write_new(path,data):
    path.parent.mkdir(parents=True,exist_ok=True)
    with path.open("xb") as file:file.write(data)
def stage(source,output,value):
    mapping,notices=validate_manifest(value)
    entry_record=next(record for original,_,record in mapping if original==ENTRY)
    total=sum(record["bytes"]*(2 if original!=target else 1) for original,target,record in mapping)
    total+=entry_record["bytes"]+sum(notice["bytes"] for notice in notices)
    require(total<=MAX_BYTES,"candidate compiler fixture aggregate")
    require(not output.exists(),"candidate compiler fixture already exists")
    output.mkdir()
    records=[]
    for original,target,record in mapping:
        data=read_blob(source,original,record)
        write_new(output/target,data)
        records.append(dict(source=original,target=target,bytes=len(data),sha256=sha(data)))
        if original!=target:
            write_new(output/original,data)
            records.append(dict(source=original,target=original,bytes=len(data),sha256=sha(data)))
    entry=next(row for row in records if row["source"]==ENTRY)
    compiled=output/"src/lowlevel/LZ4CompressionKernels.hip"
    require(not compiled.exists(),"candidate HIP entry alias")
    write_new(compiled,(output/entry["target"]).read_bytes())
    for notice in notices:write_new(output/"notices"/notice["path"],read_blob(source,notice["path"],notice))
    require(sum(row["bytes"] for row in records)+entry["bytes"]+sum(x["bytes"] for x in notices)<=MAX_BYTES,
        "candidate compiler fixture aggregate")
    return compiled,records
class OffloadImage(NamedTuple):
    target: str
    offset: int
    size: int


def admit_offload_images(text,object_path,object_bytes,expected=("gfx1100",)):
    require(isinstance(text,str) and 0<len(text)<=16384,"candidate offload metadata size")
    require(isinstance(object_path,str) and 0<len(object_path)<=1024 and
        not any(c in object_path for c in "\r\n\t") and type(object_bytes) is int and
        0<object_bytes<=16*MIB,"candidate offload object identity")
    require(1<=len(expected)<=16 and len(set(expected))==len(expected) and
        all(re.fullmatch(r"gfx[0-9a-z]+",x) for x in expected),"expected candidate target set")
    images={};hosts=0
    location=re.compile(re.escape("file://"+object_path)+r"#offset=([0-9]{1,9})&size=([0-9]{1,9})")
    for line in text.splitlines():
        if "\tfile://" not in line:continue
        fields=line.split("\t")
        require(len(fields)==2,"candidate offload target metadata")
        target,uri=fields;match=location.fullmatch(uri)
        require(match is not None,"candidate offload target metadata")
        offset,size=map(int,match.groups())
        require(offset<=object_bytes and size<=object_bytes-offset,"candidate offload target extent")
        if target=="host-x86_64-pc-windows-msvc-":
            require(size==0,"candidate offload host placeholder")
            hosts+=1
        else:
            target_match=re.fullmatch(
                r"hip(?:v[0-9]+)?-amdgcn-amd-amdhsa--(gfx[0-9a-z]+)(?::[A-Za-z0-9_+:-]+)?",target)
            require(size>0 and target_match is not None and target_match.group(1) in expected,
                "candidate offload target metadata")
            architecture=target_match.group(1)
            require(architecture not in images,"candidate offload target count")
            require(not any(offset<other.offset+other.size and other.offset<offset+size for other in images.values()),
                "candidate offload target images overlap")
            images[architecture]=OffloadImage(target,offset,size)
    require(hosts==1 and set(images)==set(expected),"candidate offload target count")
    return images


def inspect_offload_targets(text,object_path,object_bytes,expected=("gfx1100",)):
    images=admit_offload_images(text,object_path,object_bytes,expected)
    return [image.target for image in images.values()]


def main():
    require(os.name=="nt","native Windows process/API support required")
    parser=argparse.ArgumentParser()
    for name in ("source","provider","sdk","output"):parser.add_argument("--"+name,type=Path,required=True)
    parser.add_argument("--scratch-root",type=Path,default=os.environ.get("RUNNER_TEMP"),
        help="Existing workspace for SDK and new qualification output")
    parser.add_argument("--native-sync",action="store_true",help="Explicit offline transformed AMD candidate; never a runtime route")
    parser.add_argument("--bounded-entry",action="store_true",help="Private checked byte entry; requires native-sync")
    parser.add_argument("--runtime-targets",action="store_true",help="Compile the pinned provider target set; requires bounded entry")
    args=parser.parse_args()
    require(not args.runtime_targets or args.bounded_entry,"runtime target set requires bounded entry")
    require(not args.bounded_entry or args.native_sync,"bounded entry requires native synchronization")
    source=verify_checkout(args.source,SOURCE_COMMIT);provider=verify_checkout(args.provider,MECHANISM_COMMIT)
    require(args.scratch_root is not None,"provide --scratch-root or RUNNER_TEMP")
    temporary=args.scratch_root.resolve(strict=True)
    require(not args.output.is_symlink() and not args.output.is_junction() and
        not args.sdk.is_symlink() and not args.sdk.is_junction(),"candidate SDK/output link")
    output=args.output.resolve();sdk=args.sdk.resolve(strict=True)
    require(temporary.is_dir() and output!=temporary and output.is_relative_to(temporary) and
        not output.exists() and sdk!=temporary and sdk.is_relative_to(temporary) and
        all(not output.is_relative_to(path) for path in (sdk,source,provider)),
        "candidate SDK/output boundary")
    control_commit=git(REPO,"rev-parse","HEAD").decode().strip()
    require(re.fullmatch(r"[0-9a-f]{40}",control_commit) and
        os.environ.get("GITHUB_SHA",control_commit)==control_commit,"control checkout identity")
    manifest=REPO/"tests/rocm_compile/hipcomp_lz4_source.json"
    require(manifest.stat().st_size<=256*1024,"candidate manifest byte cap")
    value=json.loads(manifest.read_text(encoding="utf-8"))
    from qualify_rocm_sdk import load_source, run, digest, native_git, stage_sdk_compiler
    own_lock=REPO/"tools/rocm-sdk-lock.json"
    require(not native_git(REPO, "status", "--porcelain", "--", "tools/rocm-sdk-lock.json"),
        "candidate ROCm lock must match the control commit")
    sys.dont_write_bytecode=True;os.environ["PYTHONDONTWRITEBYTECODE"]="1"
    sys.path.insert(0,str(provider))
    bootstrap=load_source("flitzfs_candidate_bootstrap",provider/"tools/bootstrap_rocm_sdk.py")
    bounds=load_source("flitzfs_candidate_bounds",provider/"mcp/flitzzip_mcp.py")
    lock=bootstrap.read_lock(own_lock);identity=bootstrap.sdk_identity(sdk,lock["version"])
    report=dict(experimental=True,control_commit=control_commit,source_repository=SOURCE_REPOSITORY,
        source_commit=SOURCE_COMMIT,source_inventory_sha256=SOURCE_DIGEST,distribution=lock["version"],
        synthetic_compile_target="gfx1100",commands=[],complete=False,gpu_executed=False,
        module_loaded=False,linked_into_product=False,upstream_build_scripts_executed=False,object_inspected=False)
    output.mkdir()
    try:
        compiler = stage_sdk_compiler(provider, own_lock, output / "compiler-tools", report)
        targets=["gfx1100"]
        if args.runtime_targets:
            selection=run(bounds,["powershell.exe","-NoProfile","-ExecutionPolicy","Bypass","-File",
                str(compiler.with_name("hip_architecture.ps1")),"-Architecture","release"],
                report,"pinned-provider-runtime-target-set",30)
            selected=selection["stdout"].strip()
            require(not selection["output_truncated"] and not selection["stderr"].strip() and
                len(selected)<=256 and re.fullmatch(r"gfx[0-9a-z]+(?:,gfx[0-9a-z]+)*",selected),
                "pinned provider architecture selection")
            targets=selected.split(",")
            require(1<=len(targets)<=16 and len(set(targets))==len(targets),"bounded runtime target set")
        report["compile_targets"]=targets;report["runtime_target_fixture"]=args.runtime_targets
        report["synthetic_compile_target"]=targets[0] if len(targets)==1 else None
        source_copy=output/"compile-input"
        entry,records=stage(source,source_copy,value)
        original_entry=entry
        if args.native_sync:
            import shutil
            require(shutil.disk_usage(output).free>=4*1024**3+64*MIB,"native-sync free-space reserve")
            from hipcomp_native_sync import stage_header,qualify_index_oracle
            from qualify_warp_sync import regular,regular_info,canonical_text,dependency_header,HEADER,HEADER_SHA256
            header_raw=regular(sdk/HEADER,sdk,128*1024)
            canonical_text(header_raw,HEADER_SHA256,128*1024)
            mapping,notices=validate_manifest(value)
            extra=next(record["bytes"] for original,_,record in mapping if original==ENTRY)
            extra+=sum(record["bytes"] for record in notices)+68*1024
            canonical_header=(source_copy/"src/LZ4Kernels.cuh").read_bytes()
            records,report["native_sync_transform"]=stage_header(source_copy,records,extra)
            report["source_inputs"]=records
            report["cpu_index_oracle"]=qualify_index_oracle(canonical_header,output,bounds,report)
            report["variant"]="native-wave-sync"
            if args.bounded_entry:
                from hipcomp_lz4_entry import stage_entry
                entry,records,report["bounded_entry_assets"]=stage_entry(REPO,source_copy,records,extra)
                report["variant"]="bounded-native-wave-entry"
        else:
            report["variant"]="original"
        report["source_inputs"]=records
        if args.native_sync:
            fixture_records=[(row["target"],row["bytes"],row["sha256"]) for row in records]
            fixture_records.append((original_entry.relative_to(source_copy).as_posix(),
                len(original_entry.read_bytes()),digest(original_entry)))
            fixture_records.extend(("notices/"+row["path"],row["bytes"],row["sha256"]) for row in notices)
            require(len({name for name,_,_ in fixture_records})==len(fixture_records),
                "native-sync fixture aliases")
            for name,size,expected in fixture_records:
                path=source_copy/name
                regular_info(path,source_copy,MIB)
                require(path.stat().st_size==size and digest(path)==expected,
                    "native-sync staged input differs")
        object_path=output/"hipcomp_lz4.obj";dependency=output/"hipcomp_lz4.obj.d"
        run(bounds,["powershell.exe","-NoProfile","-ExecutionPolicy","Bypass","-File",
            str(compiler),"-Source",str(entry),"-Output",str(object_path),
            "-DependencyFile",str(dependency),"-RepoRoot",str(source_copy),"-HipPath",str(sdk),"-Arch",",".join(targets)],
            report,"hipcomp-LZ4-offline-translation-unit",900)
        require(object_path.is_file() and 0<object_path.stat().st_size<=16*MIB and
            dependency.is_file() and 0<dependency.stat().st_size<=MIB,"candidate compiler outputs")
        report["object"]=dict(bytes=object_path.stat().st_size,sha256=digest(object_path))
        report["dependencies"]=dict(bytes=dependency.stat().st_size,sha256=digest(dependency))
        # Read compiler output as data with the same verified distribution's
        # native LLVM tools. Neither command links or loads the candidate.
        tools={}
        for name in ("llvm-readobj.exe",):
            tool=sdk/"lib/llvm/bin"/name
            require(tool.is_file() and 0<tool.stat().st_size<=256*MIB,"candidate object reader unavailable")
            tools[name]=tool
            report.setdefault("object_readers",{})[name]=dict(bytes=tool.stat().st_size,sha256=digest(tool))
            run(bounds,[str(tool),"--version"],report,"candidate-reader-version-"+name,30)
        headers=run(bounds,[str(tools["llvm-readobj.exe"]),"--file-header",str(object_path)],
            report,"candidate-object-headers",30)
        require(not headers["output_truncated"] and not headers["stderr"].strip() and
            "COFF-x86-64" in headers["stdout"] and
            "IMAGE_FILE_MACHINE_AMD64" in headers["stdout"],"candidate host object identity")
        fatbin=run(bounds,[str(tools["llvm-readobj.exe"]),"--offloading",str(object_path)],
            report,"candidate-offload-bundle-metadata",30)
        require(not fatbin["output_truncated"] and not fatbin["stderr"].strip(),
            "candidate offload metadata truncated or warned")
        images=admit_offload_images(fatbin["stdout"],str(object_path),object_path.stat().st_size,tuple(targets))
        report["offload_target_ids"]=[image.target for image in images.values()]
        report["object_inspected"]=True
        if args.bounded_entry:
            from hipcomp_lz4_entry import inspect_entry_object
            entry_images={}
            if args.runtime_targets:
                report["entry_objects"]=entry_images
            for target in targets:
                image=images[target]
                inspect_entry_object(bounds,tools["llvm-readobj.exe"],object_path,output,
                    (image.offset,image.size),report,architecture=target)
                entry_images[target]=report["entry_object"]
            report["entry_object"]=entry_images[targets[0]]
        require(bootstrap.sdk_identity(sdk,lock["version"])==identity,"candidate SDK inputs changed")
        if args.native_sync:
            require(regular(sdk/HEADER,sdk,128*1024)==header_raw,"native-sync SDK header changed")
            report["selected_header_dependency"]=dependency_header(
                regular(dependency,output,MIB),sdk/HEADER)
            require(report["selected_header_dependency"],"native-sync selected SDK header dependency")
            for name,size,expected in fixture_records:
                path=source_copy/name
                regular_info(path,source_copy,MIB)
                require(path.stat().st_size==size and digest(path)==expected,
                    "native-sync physical fixture input changed")
            if args.bounded_entry:
                from hipcomp_lz4_entry import unchanged
                unchanged(REPO,report["bounded_entry_assets"])
                required=[source_copy/"src/hipcomp_lz4_contract.hpp",source_copy/"src/hipcomp_lz4_api.hpp",
                    source_copy/"src/LZ4Kernels.cuh",source_copy/"src/gpu_lz4_uniform.hpp",
                    source_copy/"src/hipcomp_uniform_lz4_api.hpp",entry]
                report["bounded_entry_dependencies"]=[
                    dict(path=path.relative_to(source_copy).as_posix(),
                        observed=dependency_header(regular(dependency,output,MIB),path))
                    for path in required]
                require(all(row["observed"] for row in report["bounded_entry_dependencies"]),
                    "bounded entry actual source/header dependencies")
            report["physical_inputs_unchanged"]=True
        verify_checkout(source,SOURCE_COMMIT);verify_checkout(provider,MECHANISM_COMMIT)
        require(digest(own_lock) == report["compiler_inputs"][own_lock.name]["sha256"],
            "candidate SDK lock changed during qualification")
        for name, record in report["compiler_inputs"].items():
            require(digest(compiler.parent / name) == record["sha256"],
                "staged candidate compiler input changed: " + name)
        require(digest(object_path)==report["object"]["sha256"] and
            digest(dependency)==report["dependencies"]["sha256"],"candidate inspection changed compiler outputs")
        if args.native_sync:
            require(shutil.disk_usage(output).free>=4*1024**3,"native-sync reserve consumed")
        report["complete"]=True
    except Exception as error:
        report["error"]=type(error).__name__+": "+str(error);raise
    finally:
        with (output/"qualification.json").open("x",encoding="utf-8") as file:
            json.dump(report,file,indent=2);file.write("\n")
    print("hipCOMP offline qualification: "+json.dumps(dict(complete=True,source=SOURCE_COMMIT,
        target=",".join(targets),gpu_executed=False,module_loaded=False)))
if __name__=="__main__":main()

