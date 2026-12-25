#!/usr/bin/env python3
"""Exact native ARM64 CMake for the isolated free hosted Windows client fixture."""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import platform
import re
import shutil
import stat
import struct
import sys
import tempfile

VERSION = "4.5.2"
URL = "https://github.com/Kitware/CMake/releases/download/v4.5.2/cmake-4.5.2-windows-arm64.zip"
ARCHIVE_BYTES = 54265917
ARCHIVE_SHA256 = "696fd67ef8458fa2884e2f04062045d042be4cd6eff7340bb1103dda5cdeca81"
HELPER = {( 23773, "d2eb427d71c56a30e1d477da2aa3d2796be799a6716167467150554d0833cf15"),
          ( 24276, "8ba2b2cb7a8a5648033723d114fb84f27d3171cdd9f30e1b3db75876aa12691a")}
MIB = 1024**2
GIB = 1024**3

def need(ok):
    if not ok:
        raise RuntimeError("ARM64 hosted CMake admission refused")

def held_bytes(path, maximum, single=True):
    path = Path(path)
    need(path.is_absolute() and path.resolve(strict=True)==path)
    a = path.lstat()
    need(stat.S_ISREG(a.st_mode) and not a.st_file_attributes&stat.FILE_ATTRIBUTE_REPARSE_POINT)
    need(0<a.st_size<=maximum and (not single or a.st_nlink==1))
    stamp = lambda x:(x.st_dev,x.st_ino,x.st_size,x.st_mtime_ns,x.st_ctime_ns,x.st_mode,x.st_nlink)
    with path.open("rb") as f:
        b = os.fstat(f.fileno())
        need(stamp(a)==stamp(b))
        raw = f.read(a.st_size+1)
        need(stamp(a)==stamp(os.fstat(f.fileno())) and len(raw)==a.st_size)
    need(stamp(a)==stamp(path.lstat()))
    return raw

def digest(raw):
    return hashlib.sha256(raw).hexdigest()

def native_pe(path, maximum, single=True):
    raw = held_bytes(path,maximum,single)
    need(len(raw)>=128 and raw[:2]==b"MZ")
    off = struct.unpack_from("<I",raw,60)[0]
    need(64<=off<=len(raw)-26 and raw[off:off+4]==b"PE\0\0")
    machine,sections=struct.unpack_from("<HH",raw,off+4)
    optional=struct.unpack_from("<H",raw,off+20)[0]
    need(machine==0xAA64 and 1<=sections<=96 and 2<=optional<=len(raw)-off-24)
    need(struct.unpack_from("<H",raw,off+24)[0]==0x20B)
    return dict(bytes=len(raw),sha256=digest(raw),machine="AA64")

def main():
    e=os.environ
    head=e.get("FLITZ_EXPECTED_HEAD","")
    need(sys.platform=="win32" and platform.machine().lower() in ("arm64","aarch64"))
    need(sys.version_info[:3]==(3,15,3) and sys.flags.dont_write_bytecode)
    need(re.fullmatch(r"[a-f0-9]{40}",head) is not None and
        e.get("GITHUB_SHA")==head and e.get("GITHUB_WORKFLOW_SHA")==head and
        e.get("GITHUB_REPOSITORY")=="strmt7/FlitzFS" and e.get("GITHUB_REF")=="refs/heads/main" and
        e.get("GITHUB_WORKFLOW_REF")=="strmt7/FlitzFS/.github/workflows/p0-dokan-fixed-vhd-arm64.yml@refs/heads/main" and
        e.get("GITHUB_EVENT_NAME")=="workflow_dispatch" and e.get("GITHUB_RUN_ATTEMPT")=="1" and
        e.get("RUNNER_ENVIRONMENT")=="github-hosted" and e.get("RUNNER_ARCH")=="ARM64" and
        e.get("FLITZ_PUBLIC_REPO")=="false" and e.get("FLITZ_P0_SUITE")=="h3")
    python=native_pe(Path(sys.executable).resolve(strict=True),64*MIB,single=False)
    checkout=Path(e["GITHUB_WORKSPACE"]).resolve(strict=True)/"p0-dokan-fixed-vhd-arm64"
    src=Path(__file__).resolve(strict=True)
    need(src==checkout/"tools/ci/prepare_hosted_arm64_cmake.py" and Path.cwd().resolve()==checkout)
    path=src.with_name("prepare_hosted_tools.py")
    raw=held_bytes(path,MIB)
    need((len(raw),digest(raw)) in HELPER)
    spec=importlib.util.spec_from_file_location("flitzfs_exact_hosted_tools",path)
    need(spec is not None and spec.loader is not None)
    bounded=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(bounded)
    need(held_bytes(path,MIB)==raw)
    temporary=Path(e["RUNNER_TEMP"]).resolve(strict=True)
    need(shutil.disk_usage(temporary).free>=5*GIB)
    root=Path(tempfile.mkdtemp(prefix="flitzfs-tool-cmake-arm64-",dir=temporary)).resolve()
    need(root.parent==temporary and not any(c in str(root) for c in ("\r","\n")))
    archive,download=bounded.download_with_retry(URL,root/"package.zip",ARCHIVE_BYTES,ARCHIVE_SHA256)
    need((download["url"],download["bytes"],download["sha256"])==(URL,ARCHIVE_BYTES,ARCHIVE_SHA256))
    tools,details=bounded.extract_pinned_zip(archive,root/"unpacked",ARCHIVE_BYTES,ARCHIVE_SHA256)
    need(tools==root/"unpacked"/"cmake-4.5.2-windows-arm64")
    need(details["package_prefix"]=="cmake-4.5.2-windows-arm64")
    binary=tools/"bin"
    selected={}
    for role in ("cmake","ctest"):
        p=binary/(role+".exe")
        before=native_pe(p,128*MIB)
        banner=bounded.tool_version(p,VERSION)
        need(banner==role+" version "+VERSION and native_pe(p,128*MIB)==before)
        selected[role]={**before,"banner":banner}
    need(held_bytes(path,MIB)==raw)
    receipt=dict(schema="flitzfs.hosted-arm64-cmake.v1",commit=head,architecture="arm64",
        python="3.15.3",pythonMachine=python["machine"],version=VERSION,
        asset="cmake-4.5.2-windows-arm64.zip",archiveBytes=ARCHIVE_BYTES,archiveSha256=ARCHIVE_SHA256,
        archiveEntries=details["archive_entries"],extractedFiles=details["extracted_files"],
        extractedBytes=details["extracted_bytes"],inventory=details["windows_cmake_files"],
        attempts=download["download_attempts"],roles=selected,
        publisherAuthentication="not_proven_by_stock_receipt")
    # Only the standard runner's existing control-file transport is written.
    cmake=binary/"cmake.exe"
    with Path(e["GITHUB_PATH"]).open("a",encoding="utf-8") as output:
        output.write(str(binary)+"\n")
    with Path(e["GITHUB_ENV"]).open("a",encoding="utf-8") as output:
        output.write("FLITZFS_CMAKE_ARM64_EXE="+str(cmake)+"\n")
        output.write("FLITZFS_CMAKE_ARM64_SHA256="+selected["cmake"]["sha256"]+"\n")
    with (temporary/"flitzfs-cmake-arm64-provision.json").open("x",encoding="utf-8") as output:
        json.dump(receipt,output,indent=2);output.write("\n")
    print(json.dumps(receipt))

if __name__=="__main__":
    main()
