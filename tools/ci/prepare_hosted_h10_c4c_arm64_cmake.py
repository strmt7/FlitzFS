#!/usr/bin/env python3
"""Exact native ARM64 CMake for the isolated H10 C4c synthetic local engineering app."""
# License scope: only copyrightable newly authored original expression owned
# by Efstratios Mitridis in this file is designated under
# LICENSES/Flitz-Noncommercial-1.0.txt. Existing or derived material, standard
# interfaces, dependencies, data, historical grants and combined products
# remain under their independently applicable terms. No title, distribution
# or commercial release approval is asserted.
import hashlib
import importlib.machinery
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

def held_bytes(path, maximum, single=True, role="helper"):
    # CPython Windows path stat and descriptor fstat need not expose the same
    # executable mode or ctime semantics. Compare one native identity domain.
    import ctypes as c
    from ctypes import wintypes as w

    def checked(ok, check, api=False):
        if not ok:
            detail = f" win32={c.get_last_error()}" if api else ""
            raise RuntimeError(f"ARM64 held role={role} check={check}{detail}")

    checked(role in ("python", "helper", "cmake", "ctest"), "role")
    path = Path(path)
    name = str(path)
    checked(path.is_absolute() and path.resolve(strict=True)==path
            and re.fullmatch(r"[A-Za-z]:\\[^:\x00-\x1f*?\"<>|]+", name) is not None, "path")
    old = path.lstat()
    checked(stat.S_ISREG(old.st_mode) and not old.st_file_attributes&stat.FILE_ATTRIBUTE_REPARSE_POINT
            and 0<old.st_size<=maximum and (not single or old.st_nlink==1), "path-type")

    class Basic(c.Structure):
        _fields_ = [("created",c.c_int64),("access",c.c_int64),("written",c.c_int64),
                    ("changed",c.c_int64),("attributes",w.DWORD)]

    class Standard(c.Structure):
        _fields_ = [("allocation",c.c_int64),("size",c.c_int64),("links",w.DWORD),
                    ("delete_pending",c.c_ubyte),("directory",c.c_ubyte)]

    class Id(c.Structure):
        _fields_ = [("volume",c.c_uint64),("file",c.c_ubyte*16)]

    checked((c.sizeof(Basic),c.sizeof(Standard),c.sizeof(Id))==(40,24,24), "abi")
    kernel = c.WinDLL("kernel32.dll",winmode=0x800,use_last_error=True)
    def bind(fn,args,result):
        fn.argtypes=args
        fn.restype=result
        return fn
    create = bind(kernel.CreateFileW,[w.LPCWSTR,w.DWORD,w.DWORD,c.c_void_p,w.DWORD,w.DWORD,w.HANDLE],w.HANDLE)
    close = bind(kernel.CloseHandle,[w.HANDLE],w.BOOL)
    kind = bind(kernel.GetFileType,[w.HANDLE],w.DWORD)
    info = bind(kernel.GetFileInformationByHandleEx,[w.HANDLE,c.c_int,c.c_void_p,w.DWORD],w.BOOL)
    final = bind(kernel.GetFinalPathNameByHandleW,[w.HANDLE,w.LPWSTR,w.DWORD,w.DWORD],w.DWORD)
    read = bind(kernel.ReadFile,[w.HANDLE,c.c_void_p,w.DWORD,c.POINTER(w.DWORD),c.c_void_p],w.BOOL)
    bad = c.c_void_p(-1).value

    def opened():
        # GENERIC_READ, FILE_SHARE_READ only, OPEN_EXISTING, OPEN_REPARSE_POINT.
        # Neither data mutation nor deletion/rename sharing is requested.
        handle = create(name,0x80000000,1,None,3,0x00200000,None)
        checked(handle is not None and handle != bad, "open-read-only",True)
        return handle

    def snapshot(handle):
        checked(kind(handle)==1, "disk-file")
        b, s, i = Basic(), Standard(), Id()
        for cls, buf in ((0,b),(1,s),(18,i)):
            checked(info(handle,cls,c.byref(buf),c.sizeof(buf)),f"info-{cls}",True)
        checked(not b.attributes&0x410 and not s.directory and not s.delete_pending
                and 0<s.size<=maximum and s.size==old.st_size and s.links>0
                and (not single or s.links==1) and any(i.file), "file-type-size-id")
        output = c.create_unicode_buffer(32768)
        count = final(handle,output,len(output),0)
        checked(count>0, "final-path-api",True)
        checked(count<len(output) and output.value.startswith("\\\\?\\")
                and os.path.normcase(output.value[4:])==os.path.normcase(name), "final-path")
        # Access time is not a content/namespace change. Creation, write,
        # native metadata change, attributes, exact extent/link count and the
        # full 128-bit file ID/volume stay identical on both held handles.
        return (i.volume,bytes(i.file),b.created,b.written,b.changed,b.attributes,
                s.size,s.links,s.delete_pending,s.directory)

    first = opened()
    second = None
    try:
        initial = snapshot(first)
        remaining = initial[6]
        chunks = []
        buf = c.create_string_buffer(MIB)
        got = w.DWORD()
        while remaining:
            request = min(remaining,MIB)
            checked(read(first,buf,request,c.byref(got),None), "bounded-read-api",True)
            checked(0<got.value<=request, "bounded-read")
            chunks.append(buf.raw[:got.value])
            remaining -= got.value
        checked(read(first,buf,1,c.byref(got),None), "eof-api",True)
        checked(got.value==0, "eof")
        second = opened()
        checked(snapshot(first)==snapshot(second)==initial
                and path.resolve(strict=True)==path, "repeated-native-identity")
        raw = b"".join(chunks)
        checked(len(raw)==initial[6], "exact-byte-count")
        return raw
    finally:
        closed_second = second is None or bool(close(second))
        closed_first = bool(close(first))
        checked(closed_first and closed_second, "close")

def digest(raw):
    return hashlib.sha256(raw).hexdigest()

def native_pe(path, maximum, single=True, role="python"):
    raw = held_bytes(path,maximum,single,role)
    def pe_ok(ok,check):
        if not ok:
            raise RuntimeError(f"ARM64 PE role={role} check={check}")
    pe_ok(len(raw)>=128 and raw[:2]==b"MZ","dos")
    off = struct.unpack_from("<I",raw,60)[0]
    pe_ok(64<=off<=len(raw)-26 and raw[off:off+4]==b"PE\0\0","header")
    machine,sections=struct.unpack_from("<HH",raw,off+4)
    optional=struct.unpack_from("<H",raw,off+20)[0]
    print(f"H4_TOOL_PE role={role} bytes={len(raw)} machine={machine:04X} sections={sections} optional={optional}",flush=True)
    pe_ok(machine==0xAA64 and 1<=sections<=96 and 2<=optional<=len(raw)-off-24,"native-machine-extent")
    pe_ok(struct.unpack_from("<H",raw,off+24)[0]==0x20B,"pe32plus")
    return dict(bytes=len(raw),sha256=digest(raw),machine="AA64")

def main():
    e=os.environ
    head=e.get("FLITZ_EXPECTED_HEAD","")
    need(sys.platform=="win32" and platform.machine().lower() in ("arm64","aarch64"))
    need(sys.version_info[:3]==(3,15,3) and sys.flags.dont_write_bytecode)
    need(re.fullmatch(r"[a-f0-9]{40}",head) is not None and
        e.get("GITHUB_SHA")==head and e.get("GITHUB_WORKFLOW_SHA")==head and
        e.get("GITHUB_REPOSITORY")=="strmt7/FlitzFS" and e.get("GITHUB_REF")=="refs/heads/main" and
        e.get("GITHUB_WORKFLOW_REF")=="strmt7/FlitzFS/.github/workflows/p0-h10-local-bridge-stage-c4c-arm64.yml@refs/heads/main" and
        e.get("GITHUB_EVENT_NAME")=="push" and e.get("GITHUB_ACTOR")=="strmt7" and
        e.get("GITHUB_TRIGGERING_ACTOR")=="strmt7" and e.get("GITHUB_RUN_ATTEMPT")=="1" and
        e.get("RUNNER_ENVIRONMENT")=="github-hosted" and e.get("RUNNER_ARCH")=="ARM64" and
        e.get("FLITZ_PUBLIC_REPO")=="false" and e.get("FLITZ_P0_SUITE")=="c4c")
    python=native_pe(Path(sys.executable).resolve(strict=True),64*MIB,single=False)
    checkout=Path(e["GITHUB_WORKSPACE"]).resolve(strict=True)/"p0-h10-local-bridge-stage-c4c-arm64"
    src=Path(__file__).resolve(strict=True)
    need(src==checkout/"tools/ci/prepare_hosted_h10_c4c_arm64_cmake.py" and Path.cwd().resolve()==checkout)
    path=src.with_name("prepare_hosted_tools.py")
    raw=held_bytes(path,MIB)
    need((len(raw),digest(raw)) in HELPER)
    # The reviewed source-only loader executes exactly the held helper bytes,
    # never cached bytecode or a reopened source path.
    module_name="flitzfs_exact_hosted_tools"
    cache=path.parent/"__pycache__"
    need(not os.path.lexists(cache))
    class PinnedHostedHelperLoader(importlib.machinery.SourceFileLoader):
        def get_code(self,fullname):
            need(fullname==module_name and self.name==module_name and self.path==str(path))
            return self.source_to_code(raw,self.path)
    loader=PinnedHostedHelperLoader(module_name,str(path))
    spec=importlib.util.spec_from_file_location(module_name,path,loader=loader)
    need(spec is not None and spec.loader is loader and spec.origin==str(path) and spec.name==module_name)
    bounded=importlib.util.module_from_spec(spec)
    need(bounded.__name__==module_name and bounded.__spec__ is spec and bounded.__loader__ is loader and
         bounded.__file__==str(path))
    loader.exec_module(bounded)
    need(bounded.__name__==module_name and bounded.__spec__ is spec and bounded.__loader__ is loader and
         bounded.__file__==str(path) and not os.path.lexists(cache) and held_bytes(path,MIB)==raw)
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
        before=native_pe(p,128*MIB,role=role)
        banner=bounded.tool_version(p,VERSION)
        need(banner==role+" version "+VERSION and native_pe(p,128*MIB,role=role)==before)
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
