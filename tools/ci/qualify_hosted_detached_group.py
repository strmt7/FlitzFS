#!/usr/bin/env python3
"""Exact owner-authorized stock Windows x64/ARM64 detached carrier CPU models only."""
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
import subprocess
import sys
import tempfile
import threading

VERSION = "4.5.2"
PROFILES = {
    "X64": ("x64",0x8664,("amd64","x86_64"),"cmake-4.5.2-windows-x86_64",
            56586402,"146cb18047db605762c0ac1297fc52236d6d03ac0b866a40bbd680534d96d01d"),
    "ARM64": ("ARM64",0xAA64,("arm64","aarch64"),"cmake-4.5.2-windows-arm64",
              54265917,"696fd67ef8458fa2884e2f04062045d042be4cd6eff7340bb1103dda5cdeca81"),
}
CODECS = {"zstd":"916e8e70b33317d469a41ee837e47317807815c8",
          "lz4":"36f36d0f3e59668936da3d2b3a48e85cd1613062"}
MARKER = (b"FLITZ_FS_FIXED_CARRIER_DETACHED_GROUP_R1 inode_count=1 related=8 grouped=8 bases=1 "
          b"source_extent=1376256 baseline=1204224 workspace=1351680 compacted=286720 groups=1 "
          b"minimum_saved=909312 authority_refusals=18 held=2 positive_cold=3 held_cold=1 fresh_writes=1 "
          b"source_unchanged=YES full_metadata=YES same_inode=YES auto_switch=NO source_deleted=NO native=NO physical=NO\n")
EXPORT_MARKER = (b"FLITZ_FS_FIXED_CARRIER_SEED_EXPORT_R1 raw_bytes=4195328 raw_writes=6 barriers=1 cold_reads=6 "
                 b"verified=1 authority_refusals=22 partial_holds=2 cold_holds=7 source_unchanged=YES "
                 b"recovery_entitlement_required=NO one_shot=YES explicit_target=YES auto_switch=NO "
                 b"source_deleted=NO native=NO physical=NO\n")
EXPORT_PHASES = (
    "prepare-bytes",
    "provision-source",
    "provision-observe",
    "constructor-zero-owner",
    "constructor-zero-owner-value",
    "constructor-zero-owner-copy",
    "constructor-zero-owner-source-ready",
    "constructor-zero-owner-enter",
    "constructor-zero-owner-rejected",
    "constructor-zero-owner-zero-reads",
    "constructor-zero-owner-source-exact",
    "constructor-same-owner",
    "constructor-same-backing",
    "constructor-zero-revision",
    "constructor-zero-digest",
    "constructor-source-capacity",
    "constructor-data-geometry",
    "missing-source",
    "missing-target",
    "same-target",
    "shared-owner",
    "active-lease-acquire",
    "active-lease-conflict",
    "active-lease-sticky",
    "alias-census",
    "nonempty-target",
    "invalid-target-contract",
    "authority-capacity",
    "provider-capacity",
    "wrong-sequence",
    "wrong-trailer",
    "wrong-logical-digest",
    "source-read-refused",
    "source-read-drift",
    "degraded-prepare",
    "degraded-observe",
    "degraded-refuse",
    "partial-write",
    "partial-barrier",
    "cold-writer-live-stage",
    "cold-writer-live-verify",
    "cold-unknown-close-stage",
    "cold-unknown-close-verify",
    "cold-wrong-owner-stage",
    "cold-wrong-owner-verify",
    "cold-wrong-backing-stage",
    "cold-wrong-backing-verify",
    "cold-wrong-revision-stage",
    "cold-wrong-revision-verify",
    "cold-corrupt-stage",
    "cold-corrupt-verify",
    "cold-source-drift-stage",
    "cold-source-drift-verify",
    "positive-stage",
    "positive-cold",
    "positive-one-shot",
    "complete-census",
)
QUALIFICATION_CASES = {
    "group": ("--group-detached", MARKER, "GROUP_FIXTURE_DIRECT", "FLITZ_FS_HOSTED_DETACHED_GROUP"),
    "seed-export": ("--export-seed", EXPORT_MARKER, "SEED_EXPORT_FIXTURE_DIRECT", "FLITZ_FS_HOSTED_DETACHED_EXPORT"),
}
MANUAL_WORKFLOW = "strmt7/FlitzFS/.github/workflows/p0-fixed-carrier-detached-group.yml@refs/heads/main"
PUSH_WORKFLOW = "strmt7/FlitzFS/.github/workflows/p0-fixed-carrier-seed-export-push.yml@refs/heads/main"
STAGE = "initial"
RESULT_ROLE = "FLITZ_FS_HOSTED_DETACHED_MODEL"
HELPER = {( 23773, "d2eb427d71c56a30e1d477da2aa3d2796be799a6716167467150554d0833cf15"),
          ( 24276, "8ba2b2cb7a8a5648033723d114fb84f27d3171cdd9f30e1b3db75876aa12691a")}
MIB = 1024**2
GIB = 1024**3

def need(ok):
    if not ok:
        raise RuntimeError("detached group hosted admission refused")

def held_bytes(path, maximum, single=True, role="helper"):
    # CPython Windows path stat and descriptor fstat need not expose the same
    # executable mode or ctime semantics. Compare one native identity domain.
    import ctypes as c
    from ctypes import wintypes as w

    def checked(ok, check, api=False):
        if not ok:
            detail = f" win32={c.get_last_error()}" if api else ""
            raise RuntimeError(f"group held role={role} check={check}{detail}")

    checked(role in ("python", "helper", "cmake", "ctest", "configure", "group-exe", "git"), "role")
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

def native_pe(path,maximum,expected_machine,single=True,role="python"):
    need(expected_machine in (0x8664,0xAA64))
    raw = held_bytes(path,maximum,single,role)
    def pe_ok(ok,check):
        if not ok:
            raise RuntimeError(f"group PE role={role} check={check}")
    pe_ok(len(raw)>=128 and raw[:2]==b"MZ","dos")
    off = struct.unpack_from("<I",raw,60)[0]
    pe_ok(64<=off<=len(raw)-26 and raw[off:off+4]==b"PE\0\0","header")
    machine,sections=struct.unpack_from("<HH",raw,off+4)
    optional=struct.unpack_from("<H",raw,off+20)[0]
    print(f"GROUP_TOOL_PE role={role} bytes={len(raw)} machine={machine:04X} sections={sections} optional={optional}",flush=True)
    pe_ok(machine==expected_machine and 1<=sections<=96 and 2<=optional<=len(raw)-off-24,"native-machine-extent")
    pe_ok(struct.unpack_from("<H",raw,off+24)[0]==0x20B,"pe32plus")
    return dict(bytes=len(raw),sha256=digest(raw),machine=f"{machine:04X}")

# Exact maintained portability observer import geometry, specialized only
# to the two admitted native machines and no delay-import mode.
def require(condition,message):
    if not condition:raise RuntimeError(message)

def span(data,offset,size):
    require(0<=offset<=len(data) and 0<=size<=len(data)-offset,"executable range is outside file")
    return data[offset:offset+size]

def number(data,offset,fmt):
    return struct.unpack(fmt,span(data,offset,struct.calcsize(fmt)))[0]

def group_import_names(data, expected_machine):
    """Retain the admitted portable PE import geometry; restrict native x64/ARM64."""
    require(span(data,0,2)==b"MZ","expected DOS/PE header")
    pe=number(data,0x3c,"<I")
    require(span(data,pe,4)==b"PE\0\0","expected PE signature")
    require(expected_machine in (0x8664,0xAA64) and number(data,pe+4,"<H")==expected_machine,"expected exact native PE")
    sections=number(data,pe+6,"<H")
    optional_size=number(data,pe+20,"<H")
    optional=pe+24
    require(1<=sections<=96 and optional_size>=240,"PE section/optional header budget differs")
    span(data,optional,optional_size)
    require(number(data,optional,"<H")==0x20b,"expected PE32+")
    require(number(data,optional+108,"<I")>=14,"PE loader directory table missing")
    section_start=optional+optional_size
    span(data,section_start,sections*40)
    def rva(value,size):
        candidates=[]
        for i in range(sections):
            base=section_start+i*40
            virtual=number(data,base+12,"<I")
            raw_size=number(data,base+16,"<I")
            raw_offset=number(data,base+20,"<I")
            if virtual<=value and value-virtual<=raw_size and size<=raw_size-(value-virtual):
                candidates.append(raw_offset+value-virtual)
        require(len(candidates)==1,"PE RVA has no unique file-backed section")
        span(data,candidates[0],size)
        return candidates[0]
    table = optional + 112

    def dll_name(name_rva):
        value = bytearray()
        for index in range(256):
            byte = span(data, rva(name_rva + index, 1), 1)[0]
            if byte == 0:
                require(bool(value), "empty PE import name")
                return bytes(value).decode("ascii").lower()
            value.append(byte)
        raise RuntimeError("PE import name exceeds budget")

    def imports(index, width, name_offset):
        table_rva = number(data, table + index * 8, "<I")
        table_size = number(data, table + index * 8 + 4, "<I")
        if not table_rva and not table_size:
            return []
        require(table_rva != 0 and width <= table_size <= 65536, "PE imports exceed budget")
        start = rva(table_rva, table_size)
        names = []
        for entry in range(min(table_size // width, 256)):
            descriptor = span(data, start + entry * width, width)
            if descriptor == bytes(width):
                return names
            if index == 13:
                require(number(descriptor, 0, "<I") == 1, "delay import must use RVAs")
            names.append(dll_name(number(descriptor, name_offset, "<I")))
        raise RuntimeError("PE import directory lacks bounded terminator")

    require(number(data,table+13*8,"<I")==0 and number(data,table+13*8+4,"<I")==0,
            "PE delay-load dependencies are not admitted")
    return imports(1, 20, 12), imports(13, 32, 4)


def group_loader(exe,expected_machine,exe_pin):
    data=held_bytes(exe,64*MIB,role="group-exe")
    need(len(data)==exe_pin["bytes"] and digest(data)==exe_pin["sha256"])
    names,delayed=group_import_names(data,expected_machine)
    os_roles={"kernel32.dll","advapi32.dll","bcrypt.dll","ntdll.dll","api-ms-win-core-synch-l1-2-0.dll"}
    need(bool(names) and set(names)<=os_roles and not delayed)
    return sorted(set(names))

def normal_directory(path):
    path=Path(path)
    need(path.is_absolute() and path.resolve(strict=True)==path)
    st=path.lstat()
    need(stat.S_ISDIR(st.st_mode) and not st.st_file_attributes&stat.FILE_ATTRIBUTE_REPARSE_POINT)
    return path

def checked_metadata(path):
    return held_bytes(path,4*MIB,role="configure").decode("utf-8","strict")

def verify_platform(directory,platform_name,cxx=False,root_flags=False):
    directory=normal_directory(directory)
    cache=checked_metadata(directory/"CMakeCache.txt")
    need(re.findall(r"(?m)^CMAKE_GENERATOR_PLATFORM:INTERNAL=([^\r\n]+)\r?$",cache)==[platform_name])
    prefix=directory/"CMakeFiles"/VERSION
    c=checked_metadata(prefix/"CMakeCCompiler.cmake")
    need(re.findall(r'(?m)^set\(CMAKE_C_COMPILER_ARCHITECTURE_ID "([^"]+)"\)\r?$',c)==[platform_name])
    if cxx:
        cpp=checked_metadata(prefix/"CMakeCXXCompiler.cmake")
        need(re.findall(r'(?m)^set\(CMAKE_CXX_COMPILER_ARCHITECTURE_ID "([^"]+)"\)\r?$',cpp)==[platform_name])
    if root_flags:
        flags={"FLITZFS_PORTABLE_CPU":"ON","FLITZFS_BUILD_TESTS":"ON","FLITZFS_BUILD_FIXED_CARRIER_RESEARCH":"ON",
               "FLITZFS_REQUIRE_ZSTD":"ON","FLITZFS_REQUIRE_LZ4":"ON","FLITZFS_WITH_ZSTD":"ON","FLITZFS_WITH_LZ4":"ON",
               "FLITZFS_BUILD_WINFSP":"OFF","FLITZFS_BUILD_VOLUME_APP":"OFF","FLITZFS_BUILD_EXPLORER_APP":"OFF",
               "FLITZFS_BUILD_MOUNT_PROBE":"OFF","FLITZFS_BUILD_WRITE_PROBE":"OFF",
               "FLITZFS_BUILD_NATIVE_WRITE_CONTROL":"OFF","FLITZFS_REGISTER_INTEGRATION_FIXTURES":"OFF",
               "FLITZFS_BUILD_HOSTED_DOKAN_CARRIER":"OFF","FLITZFS_BUILD_HIP_ROUTE_PROBE":"OFF",
               "FLITZFS_BUILD_RAM_HOST_PROBE":"OFF","FLITZFS_BUILD_GPU_RAM_PROBE":"OFF"}
        for k,value in flags.items():
            need(re.findall(r"(?m)^"+k+r":BOOL=([^\r\n]+)\r?$",cache)==[value])
        need(re.findall(r"(?m)^FLITZFS_DOKAN_SDK:PATH=([^\r\n]*)\r?$",cache)==[""])

def bounded_direct(argv,cwd,timeout,maximum):
    # Direct process only, no shell. Both drain threads retain at most the
    # fixed per-stream bound while continuing to observe EOF; no success or
    # successor follows a timeout, overflow or missing dual EOF.
    need(0<maximum<=4096 and 0<timeout<=900)
    proc=subprocess.Popen(argv,cwd=cwd,stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE,stderr=subprocess.PIPE,close_fds=True)
    rows={}
    def drain(name,stream):
        buf=bytearray();extent=0;bad=False;eof=False
        try:
            while True:
                block=stream.read(4096)
                if not block:
                    eof=True;break
                extent+=len(block)
                if extent>maximum:bad=True
                if not bad:buf.extend(block)
        except (OSError,ValueError):
            bad=True
        rows[name]=(bytes(buf),extent,bad,eof)
    threads=[threading.Thread(target=drain,args=(name,stream),daemon=True)
             for name,stream in (("stdout",proc.stdout),("stderr",proc.stderr))]
    for thread in threads:thread.start()
    try:
        rc=proc.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        print("GROUP_DIRECT state=HOLD cause=wait-timeout direct_exit=UNASSESSED dual_eof=UNASSESSED",flush=True)
        raise RuntimeError("direct retirement unconfirmed") from None
    for thread in threads:thread.join(timeout=3)
    need(all(not t.is_alive() for t in threads) and set(rows)=={"stdout","stderr"})
    stdout,out_bytes,out_bad,out_eof=rows["stdout"]
    stderr,err_bytes,err_bad,err_eof=rows["stderr"]
    proc.stdout.close();proc.stderr.close()
    need(out_eof and err_eof and not out_bad and not err_bad and out_bytes==len(stdout) and err_bytes==len(stderr))
    return rc,stdout,stderr

def direct_text(git,argv,cwd,empty=False):
    rc,stdout,stderr=bounded_direct([str(git),*argv],cwd,30,4096)
    need(rc==0 and not stderr)
    if empty:need(not stdout)
    return stdout.decode("utf-8","strict").splitlines()

def source_identity(git,checkout,head):
    need(direct_text(git,["rev-parse","HEAD"],checkout)==[head])
    direct_text(git,["diff","--quiet","HEAD","--"],checkout,True)
    for codec,commit in CODECS.items():
        path=normal_directory(checkout/".ci-deps"/codec)
        need(direct_text(git,["rev-parse","HEAD"],path)==[commit])
        direct_text(git,["diff","--quiet","HEAD","--"],path,True)
        direct_text(git,["ls-files","--others"],path,True)

def unique_library(directory,name):
    directory=normal_directory(directory)
    matches=list(directory.rglob(name))
    need(len(matches)==1 and matches[0].is_file())
    path=matches[0].resolve(strict=True)
    need(path==matches[0] and path.is_relative_to(directory))
    data=held_bytes(path,128*MIB,role="configure")
    return path,(len(data),digest(data))

def selected_case(value):
    need(type(value) is str and value in QUALIFICATION_CASES)
    return QUALIFICATION_CASES[value]

def qualification_controls():
    need(selected_case("group")==("--group-detached",MARKER,"GROUP_FIXTURE_DIRECT","FLITZ_FS_HOSTED_DETACHED_GROUP"))
    need(selected_case("seed-export")==("--export-seed",EXPORT_MARKER,"SEED_EXPORT_FIXTURE_DIRECT",
                                       "FLITZ_FS_HOSTED_DETACHED_EXPORT"))
    refused=0
    for value in (None,"","GROUP","seed_export","seed-export\n","group ","--export-seed",1):
        try:
            selected_case(value)
        except RuntimeError:
            refused+=1
        else:
            raise RuntimeError("unknown qualification case admitted")
    need(refused==8)

def export_progress(raw):
    # Literal complete phase prefixes, not an arbitrary child-log parser.
    if type(raw) is not bytes:
        return None
    for newline in (b"\n", b"\r\n"):
        prefix=b""
        if raw==prefix:
            return 0,False,False
        for index,name in enumerate(EXPORT_PHASES,1):
            prefix+=b"FLITZ_FS_SEED_EXPORT_PHASE "+name.encode("ascii")+newline
            if raw==prefix:
                return index,False,False
            if name=="constructor-zero-owner-enter":
                failure=b"FLITZ_FS_SEED_EXPORT_PHASE constructor-zero-owner-unexpected-return"+newline
                if raw==prefix+failure:
                    return index,False,True
        marker=EXPORT_MARKER.replace(b"\n",newline)
        if raw==prefix+marker:
            return len(EXPORT_PHASES),True,False
    return None

def export_progress_controls():
    need(len(EXPORT_PHASES)==57 and len(set(EXPORT_PHASES))==57)
    positives=0
    for newline in (b"\n",b"\r\n"):
        lines=[b"FLITZ_FS_SEED_EXPORT_PHASE "+name.encode("ascii")+newline for name in EXPORT_PHASES]
        for count in range(len(lines)+1):
            need(export_progress(b"".join(lines[:count]))==(count,False,False))
            positives+=1
        completed=b"".join(lines)+EXPORT_MARKER.replace(b"\n",newline)
        need(export_progress(completed)==(len(lines),True,False) and len(completed)<=4096)
        positives+=1
        branch=b"".join(lines[:8])+b"FLITZ_FS_SEED_EXPORT_PHASE constructor-zero-owner-unexpected-return"+newline
        need(export_progress(branch)==(8,False,True))
        positives+=1
    line=lambda name:b"FLITZ_FS_SEED_EXPORT_PHASE "+name.encode("ascii")+b"\n"
    first,second=line(EXPORT_PHASES[0]),line(EXPORT_PHASES[1])
    failure=line("constructor-zero-owner-unexpected-return")
    branch=b"".join(line(name) for name in EXPORT_PHASES[:8])+failure
    refused=(first[:-1],second,first+first,first+second.replace(b"\n",b"\r\n"),
             first+b"unexpected\n",EXPORT_MARKER,first+EXPORT_MARKER,first+b"\n",None,
             failure,branch+line(EXPORT_PHASES[8]),branch+EXPORT_MARKER)
    need(positives==120 and all(export_progress(value) is None for value in refused))
    print("SEED_EXPORT_PROGRESS_CONTROLS state=PASS positive=120 negative=12",flush=True)

def msvc_tlog_text(raw):
    if raw.startswith(b"\xff\xfe"):
        return raw[2:].decode("utf-16-le","strict")
    if raw.startswith(b"\xef\xbb\xbf"):
        return raw[3:].decode("utf-8","strict")
    return raw.decode("utf-8","strict")

def msvc_source_command(raw,source):
    import ntpath
    name=lambda value:ntpath.normcase(ntpath.normpath(value.strip('"')))
    matches=[];current=[]
    for line in msvc_tlog_text(raw).splitlines():
        if line.startswith("^"):
            current=[name(part) for part in line[1:].split("|")]
        elif line.strip() and name(str(source)) in current:
            matches.append(line)
    need(len(matches)==1)
    return matches[0]

def msvc_compile_axes(command):
    eh=re.findall(r'(?i)(?:^|[ \t])["]?([/-]EH[a-z-]+)["]?(?=$|[ \t])',command)
    runtime=re.findall(r'(?i)(?:^|[ \t])["]?([/-]M[TD]D?)["]?(?=$|[ \t])',command)
    eh={x[1:].upper() for x in eh};runtime={x[1:].upper() for x in runtime}
    return ("EHSC" if eh=={"EHSC"} else "ABSENT" if not eh else "OTHER",
            next(iter(runtime)) if len(runtime)==1 and runtime<= {"MT","MTD","MD","MDD"}
            else "ABSENT" if not runtime else "OTHER")

def msvc_project_axes(raw,source,build,platform):
    import ntpath
    import xml.etree.ElementTree as ET
    text=msvc_tlog_text(raw)
    need("<!DOCTYPE" not in text and "<!ENTITY" not in text)
    root=ET.fromstring(text)
    ns="{http://schemas.microsoft.com/developer/msbuild/2003}"
    need(root.tag==ns+"Project")
    cond="'$(Configuration)|$(Platform)'=='Release|"+platform+"'"
    groups=[g for g in root.findall(ns+"ItemDefinitionGroup")
            if "".join(g.attrib.get("Condition","").split())==cond]
    need(len(groups)==1)
    comp=groups[0].find(ns+"ClCompile")
    need(comp is not None)
    normalize=lambda value:ntpath.normcase(ntpath.normpath(ntpath.join(str(build),value)))
    rows=[x for x in root.findall(".//"+ns+"ClCompile") if "Include" in x.attrib
          and normalize(x.attrib["Include"])==normalize(str(source))]
    need(len(rows)==1 and all(rows[0].find(ns+k) is None for k in ("ExceptionHandling","RuntimeLibrary")))
    eh=comp.findtext(ns+"ExceptionHandling")
    runtime=comp.findtext(ns+"RuntimeLibrary")
    return ("SYNC" if eh=="Sync" else "ABSENT" if eh is None else "OTHER",
            "MT" if runtime=="MultiThreaded" else "MTD" if runtime=="MultiThreadedDebug"
            else "MD" if runtime=="MultiThreadedDLL" else "MDD" if runtime=="MultiThreadedDebugDLL"
            else "ABSENT" if runtime is None else "OTHER")

def msvc_object_axes(raw,machine):
    # Standard bounded COFF only; BigObj/LTCG/nonstandard shapes remain
    # UNASSESSED. No object execution, import or arbitrary symbol output.
    need(len(raw)>=20 and struct.unpack_from("<H",raw,0)[0]==machine)
    count=struct.unpack_from("<H",raw,2)[0]
    need(0<count<=8192 and struct.unpack_from("<H",raw,16)[0]==0 and 20+40*count<=len(raw))
    sections=[]
    for i in range(count):
        at=20+40*i
        if raw[at:at+8]==b".drectve":
            length,offset=struct.unpack_from("<II",raw,at+16)
            flags=struct.unpack_from("<I",raw,at+36)[0]
            need(flags&0x200 and 0<length<=65536 and 20+40*count<=offset<=len(raw)
                 and length<=len(raw)-offset)
            sections.append(raw[offset:offset+length].rstrip(b"\0").decode("ascii","strict"))
    need(len(sections)==1)
    text=sections[0]
    runtime=set(re.findall(r'(?i)(?:^|\s)[/-]FAILIFMISMATCH:"RuntimeLibrary=(MT_StaticRelease|MTd_StaticDebug|MD_DynamicRelease|MDd_DynamicDebug)"(?=$|\s)',text))
    defaults={x.upper().removesuffix(".LIB") for x in re.findall(
        r'(?i)(?:^|\s)[/-]DEFAULTLIB:"?(LIBCMTD?|LIBCPMTD?|MSVCRTD?|MSVCPRTD?)(?:\.LIB)?"?(?=$|\s)',text)}
    tags={"MT_STATICRELEASE":"MT","MTD_STATICDEBUG":"MTD","MD_DYNAMICRELEASE":"MD","MDD_DYNAMICDEBUG":"MDD"}
    selected={tags[x.upper()] for x in runtime}
    return (next(iter(selected)) if len(selected)==1 else "ABSENT" if not selected else "OTHER",
            ",".join(sorted(defaults)) if defaults else "NONE")

def msvc_diagnostic_controls():
    source=r"D:\owned\src\fixture.cpp"
    raw=("\ufeff^D:\\OWNED\\SRC\\FIXTURE.CPP\r\n /c /EHsc /MT\r\n").encode("utf-16-le")
    need(msvc_compile_axes(msvc_source_command(raw,source))==("EHSC","MT"))
    need(msvc_compile_axes(" /EHsc /EHa /MT /MD ")==("OTHER","OTHER"))
    need(msvc_compile_axes(" /c ")==("ABSENT","ABSENT"))
    project=('<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">'
             '<ItemDefinitionGroup Condition="\'$(Configuration)|$(Platform)\'==\'Release|x64\'">'
             '<ClCompile><ExceptionHandling>Sync</ExceptionHandling>'
             '<RuntimeLibrary>MultiThreaded</RuntimeLibrary></ClCompile></ItemDefinitionGroup>'
             '<ItemGroup><ClCompile Include="D:\\owned\\src\\fixture.cpp"/></ItemGroup></Project>').encode("utf-8")
    need(msvc_project_axes(project,source,r"D:\owned\build","x64")==("SYNC","MT"))
    directive=b' /FAILIFMISMATCH:"RuntimeLibrary=MT_StaticRelease" /DEFAULTLIB:"LIBCMT" /DEFAULTLIB:LIBCPMT '
    obj=bytearray(60+len(directive))
    struct.pack_into("<HH",obj,0,0x8664,1)
    obj[20:28]=b".drectve"
    struct.pack_into("<II",obj,36,len(directive),60)
    struct.pack_into("<I",obj,56,0x200)
    obj[60:]=directive
    need(msvc_object_axes(bytes(obj),0x8664)==("MT","LIBCMT,LIBCPMT"))
    refused=0
    for bad in (bytes(obj[:59]), bytes(obj).replace(b".drectve",b".foreign",1)):
        try:msvc_object_axes(bad,0x8664)
        except (RuntimeError,ValueError,UnicodeError,struct.error):refused+=1
        else:raise RuntimeError("unexpected COFF observation")
    try:msvc_source_command(raw,r"D:\owned\src\other.cpp")
    except RuntimeError:refused+=1
    else:raise RuntimeError("unexpected source command")
    wrong=project.replace(b'Include="D:\\owned\\src\\fixture.cpp"/>',
                          b'Include="D:\\owned\\src\\fixture.cpp"><RuntimeLibrary>MultiThreadedDLL</RuntimeLibrary></ClCompile>')
    need(wrong!=project)
    try:msvc_project_axes(wrong,source,r"D:\owned\build","x64")
    except RuntimeError:refused+=1
    else:raise RuntimeError("unexpected per-source override")
    need(refused==4)
    print("SEED_EXPORT_MSVC_DIAGNOSTIC_CONTROLS state=PASS positive=5 negative=4",flush=True)

def observe_msvc_exception_contract(build,checkout,platform,machine):
    # Bounded generated-file evidence, not an effective link or complete
    # exception-runtime claim. Unknown observations are not evidence and
    # do not change the original direct fixture disposition.
    for role,target,relative in (
        ("sender","flitzfs_core","src/fixed_file_carrier_seed.cpp"),
        ("test","flitzfs_fixed_file_carrier_tests","tests/test_fixed_file_carrier.cpp")):
        source=checkout/relative
        try:
            project=held_bytes(build/(target+".vcxproj"),4*MIB,role="configure")
            eh,rt=msvc_project_axes(project,source,build,platform)
            print(f"SEED_EXPORT_MSVC_PROJECT role={role} state=OBSERVED bytes={len(project)} sha256={digest(project)} "
                  f"exception={eh} runtime={rt}",flush=True)
        except (OSError,ValueError,RuntimeError,UnicodeError,SyntaxError):
            print(f"SEED_EXPORT_MSVC_PROJECT role={role} state=UNASSESSED",flush=True)
        try:
            folder=normal_directory(build/(target+".dir")/"Release")
            tlog_dir=normal_directory(folder/(target+".tlog"))
            tlog=held_bytes(tlog_dir/"CL.command.1.tlog",4*MIB,role="configure")
            eh,rt=msvc_compile_axes(msvc_source_command(tlog,source))
            print(f"SEED_EXPORT_MSVC_COMPILE role={role} state=OBSERVED bytes={len(tlog)} sha256={digest(tlog)} "
                  f"exception={eh} runtime={rt}",flush=True)
        except (OSError,ValueError,RuntimeError,UnicodeError):
            print(f"SEED_EXPORT_MSVC_COMPILE role={role} state=UNASSESSED",flush=True)
        try:
            folder=normal_directory(build/(target+".dir")/"Release")
            obj=held_bytes(folder/(source.stem+".obj"),64*MIB,role="configure")
            rt,libs=msvc_object_axes(obj,machine)
            print(f"SEED_EXPORT_MSVC_OBJECT role={role} state=OBSERVED bytes={len(obj)} sha256={digest(obj)} "
                  f"runtime_mismatch={rt} known_defaults={libs}",flush=True)
        except (OSError,ValueError,RuntimeError,UnicodeError,struct.error):
            print(f"SEED_EXPORT_MSVC_OBJECT role={role} state=UNASSESSED",flush=True)
    # The separately verified PE direct-import roster remains the only
    # loader evidence. No CRT compatibility or fast-fail cause inferred.
    print("SEED_EXPORT_MSVC_LINK effective_crt=UNASSESSED",flush=True)

def direct_fixture(exe,work,expected_machine,exe_pin,case):
    # One selected authored process has no mount, user file or descendant
    # authority. Natural exact direct rc=0 and dual EOF required, not a
    # process-tree claim; no late signal or successor on uncertain outcome.
    argument,expected,direct_role,_=selected_case(case)
    rc,stdout,stderr=bounded_direct([str(exe),argument],work,900,4096)
    out_bytes,err_bytes=len(stdout),len(stderr)
    print(f"{direct_role} rc={rc} dual_eof=YES stdout_bytes={out_bytes} stdout_sha256={digest(stdout)} "
          f"stderr_bytes={err_bytes} stderr_sha256={digest(stderr)} process_tree=UNASSESSED",flush=True)
    need(native_pe(exe,64*MIB,expected_machine,role="group-exe")==exe_pin)
    progress=None
    if case=="seed-export":
        progress=export_progress(stdout)
        if progress is None:
            print("SEED_EXPORT_PROGRESS state=UNASSESSED",flush=True)
        else:
            count,marker,unexpected=progress
            last=EXPORT_PHASES[count-1] if count else "none"
            following=EXPORT_PHASES[count] if count<len(EXPORT_PHASES) else "none"
            print(f"SEED_EXPORT_PROGRESS state=EXACT_PREFIX completed={count} last={last} next={following} "
                  f"complete_marker={'YES' if marker else 'NO'} unexpected_return={'YES' if unexpected else 'NO'}",flush=True)
    if rc!=0 or stderr:
        # Fixed authored runtime-error text only; no arbitrary external
        # diagnostic, path or supplier stdout is included in this receipt.
        prefix=rb"detached group " if case=="group" else rb"(?:seed export|export) "
        if len(stderr)<=256 and re.fullmatch(
                rb"(?:terminate called after throwing an instance of 'std::runtime_error'\r?\n  what\(\):  )?"
                +prefix+rb"[a-z -]+\r?\n",stderr):
            print(stderr.decode("ascii").strip(),flush=True)
        raise RuntimeError("direct fixture result HOLD")
    if case=="seed-export":
        need(progress==(len(EXPORT_PHASES),True,False) and out_bytes==len(stdout))
    else:
        need(stdout in (expected,expected.replace(b"\n",b"\r\n")) and out_bytes==len(stdout))
    print(expected.decode("ascii"),end="",flush=True)

def owner_context(environment):
    return environment.get("GITHUB_ACTOR")=="strmt7" and environment.get("GITHUB_TRIGGERING_ACTOR")=="strmt7"

def owner_controls():
    need(owner_context({"GITHUB_ACTOR":"strmt7","GITHUB_TRIGGERING_ACTOR":"strmt7"}))
    for role,trigger in ((None,None),(None,"strmt7"),("strmt7",None),
                         ("collaborator","strmt7"),("strmt7","collaborator"),
                         ("STRMT7","strmt7"),("strmt7","STRMT7"),("strmt7","strmt7\n")):
        environment={}
        if role is not None:environment["GITHUB_ACTOR"]=role
        if trigger is not None:environment["GITHUB_TRIGGERING_ACTOR"]=trigger
        need(not owner_context(environment))

def qualification_context(environment,case):
    event=environment.get("GITHUB_EVENT_NAME")
    workflow=environment.get("GITHUB_WORKFLOW_REF")
    if event=="workflow_dispatch" and workflow==MANUAL_WORKFLOW and case in ("group","seed-export"):
        return "p0-fixed-carrier-detached-group"
    if event=="push" and workflow==PUSH_WORKFLOW and case=="seed-export":
        return "p0-fixed-carrier-seed-export-push"
    return None

def qualification_context_controls():
    def context(event,workflow,case):
        return qualification_context({"GITHUB_EVENT_NAME":event,"GITHUB_WORKFLOW_REF":workflow},case)
    need(context("workflow_dispatch",MANUAL_WORKFLOW,"group")=="p0-fixed-carrier-detached-group")
    need(context("workflow_dispatch",MANUAL_WORKFLOW,"seed-export")=="p0-fixed-carrier-detached-group")
    need(context("push",PUSH_WORKFLOW,"seed-export")=="p0-fixed-carrier-seed-export-push")
    for event,workflow,case in (
            ("push",PUSH_WORKFLOW,"group"),("push",MANUAL_WORKFLOW,"seed-export"),
            ("workflow_dispatch",PUSH_WORKFLOW,"seed-export"),("workflow_dispatch",MANUAL_WORKFLOW,"foreign"),
            ("pull_request",PUSH_WORKFLOW,"seed-export"),(None,PUSH_WORKFLOW,"seed-export"),
            ("push",PUSH_WORKFLOW+"\n","seed-export"),("push",PUSH_WORKFLOW,"seed-export\n")):
        need(context(event,workflow,case) is None)

def main():
    global STAGE, RESULT_ROLE
    e=os.environ;head=e.get("FLITZ_EXPECTED_HEAD","");arch=e.get("FLITZ_GROUP_ARCH","")
    owner_controls()
    need(owner_context(e))
    qualification_controls()
    qualification_context_controls()
    case=e.get("FLITZ_QUALIFICATION_CASE","")
    RESULT_ROLE=selected_case(case)[3]
    if case=="seed-export":
        export_progress_controls()
        msvc_diagnostic_controls()
    checkout_role=qualification_context(e,case)
    need(checkout_role is not None)
    need(arch in PROFILES and e.get("RUNNER_ARCH")==arch)
    platform_name,machine,python_arches,prefix,archive_bytes,archive_sha=PROFILES[arch]
    need(sys.platform=="win32" and platform.machine().lower() in python_arches)
    need(sys.version_info[:3]==(3,15,3) and sys.flags.dont_write_bytecode and sys.flags.isolated and sys.flags.no_site)
    need(re.fullmatch(r"[a-f0-9]{40}",head) is not None and
        e.get("GITHUB_SHA")==head and e.get("GITHUB_WORKFLOW_SHA")==head and
        e.get("GITHUB_REPOSITORY")=="strmt7/FlitzFS" and e.get("GITHUB_REF")=="refs/heads/main" and
        e.get("GITHUB_RUN_ATTEMPT")=="1" and
        e.get("RUNNER_ENVIRONMENT")=="github-hosted" and e.get("FLITZ_PUBLIC_REPO")=="false")
    print("GROUP_OWNER_CONTEXT state=PASS positive=1 negative=8",flush=True)
    print(f"DETACHED_QUALIFICATION_CASE state=PASS case={case} positive=2 negative=8",flush=True)
    print(f"DETACHED_QUALIFICATION_CONTEXT state=PASS event={e['GITHUB_EVENT_NAME']} case={case} "
          "positive=3 negative=8",flush=True)
    STAGE="exact-source"
    checkout=normal_directory(Path(e["GITHUB_WORKSPACE"]).resolve(strict=True)/checkout_role)
    src=Path(__file__).resolve(strict=True)
    need(src==checkout/"tools/ci/qualify_hosted_detached_group.py" and Path.cwd().resolve()==checkout)
    python=native_pe(Path(sys.executable).resolve(strict=True),64*MIB,machine,single=False)
    # Same exact stock Git route observed in both preceding owner-hosted
    # checkout jobs. No host PATH override or complete Git loader claim.
    git=Path(r"C:\Program Files\Git\bin\git.exe")
    need(git.resolve(strict=True)==git);git_pin=held_bytes(git,64*MIB,role="git")
    source_identity(git,checkout,head)
    source_pin=held_bytes(src,MIB,role="helper")
    path=src.with_name("prepare_hosted_tools.py");raw=held_bytes(path,MIB)
    need((len(raw),digest(raw)) in HELPER)
    # The helper is an intentional execution of the specific owner-authored
    # source already strongly admitted above, not a generic dynamic loader.
    # A default source loader may read an existing .pyc even under -B.
    # Override get_code only: compile these held bytes, never load cached
    # bytecode or reopen source by path for execution.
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
    temporary=normal_directory(Path(e["RUNNER_TEMP"]).resolve(strict=True))
    need(shutil.disk_usage(temporary).free>=5*GIB)
    STAGE="exact-cmake"
    owned=Path(tempfile.mkdtemp(prefix="flitzfs-tool-group-"+arch.lower()+"-",dir=temporary)).resolve()
    need(owned.parent==temporary and not any(c in str(owned) for c in ("\r","\n")))
    url="https://github.com/Kitware/CMake/releases/download/v4.5.2/"+prefix+".zip"
    archive,download=bounded.download_with_retry(url,owned/"package.zip",archive_bytes,archive_sha)
    need((download["url"],download["bytes"],download["sha256"])==(url,archive_bytes,archive_sha))
    tools,details=bounded.extract_pinned_zip(archive,owned/"unpacked",archive_bytes,archive_sha)
    need(tools==owned/"unpacked"/prefix and details["package_prefix"]==prefix)
    binary=normal_directory(tools/"bin");selected={}
    for role in ("cmake","ctest"):
        p=binary/(role+".exe")
        before=native_pe(p,128*MIB,machine,role=role)
        banner=bounded.tool_version(p,VERSION)
        need(banner==role+" version "+VERSION and native_pe(p,128*MIB,machine,role=role)==before)
        selected[role]={**before,"banner":banner}
    need(held_bytes(path,MIB)==raw)
    cmake=binary/"cmake.exe";cmake_pin={k:v for k,v in selected["cmake"].items() if k!="banner"}
    def run_cmake(args):
        need(native_pe(cmake,128*MIB,machine,role="cmake")==cmake_pin)
        result=subprocess.run([str(cmake),*args],cwd=checkout,stdin=subprocess.DEVNULL,
            check=False,timeout=600)
        need(result.returncode==0 and native_pe(cmake,128*MIB,machine,role="cmake")==cmake_pin)
    print(json.dumps({"schema":"flitzfs.hosted-group-cmake.v1","head":head,"arch":arch,
        "pythonMachine":python["machine"],"version":VERSION,"archiveBytes":archive_bytes,"archiveSha256":archive_sha,
        "archiveEntries":details["archive_entries"],"extractedFiles":details["extracted_files"],
        "extractedBytes":details["extracted_bytes"],"inventory":details["windows_cmake_files"],
        "roles":selected,"publisherAuthentication":"not_proven_by_stock_receipt"},sort_keys=True),flush=True)
    # No existing mount/vendor directory or build target is selected. Every
    # generated directory is fresh within this exact checkout; nothing is removed.
    zbuild=checkout/".ci-deps/zstd-group-build";lbuild=checkout/".ci-deps/lz4-group-build"
    build=checkout/("build-detached-group" if case=="group" else "build-detached-seed-export")
    need(all(not os.path.lexists(p) for p in (zbuild,lbuild,build)))
    runtime=["-DCMAKE_POLICY_DEFAULT_CMP0091=NEW","-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded"]
    STAGE="static-zstd"
    run_cmake(["-S",".ci-deps/zstd/build/cmake","-B",str(zbuild),"-A",platform_name,
        "-DZSTD_BUILD_PROGRAMS=OFF","-DZSTD_BUILD_TESTS=OFF","-DZSTD_BUILD_SHARED=OFF","-DZSTD_BUILD_STATIC=ON",
        "-DZSTD_MULTITHREAD_SUPPORT=OFF","-DZSTD_LEGACY_SUPPORT=ON","-DZSTD_LEGACY_LEVEL=5",
        "-DACTIVATE_MULTITHREADED_COMPILATION=OFF","-DZSTD_USE_STATIC_RUNTIME=ON",*runtime])
    verify_platform(zbuild,platform_name)
    run_cmake(["--build",str(zbuild),"--config","Release","--parallel","2","--","/nr:false"])
    zlib,zpin=unique_library(zbuild,"zstd_static.lib")
    zh=normal_directory(checkout/".ci-deps/zstd/lib")
    STAGE="static-lz4"
    run_cmake(["-S",".ci-deps/lz4/build/cmake","-B",str(lbuild),"-A",platform_name,
        "-DBUILD_SHARED_LIBS=OFF","-DBUILD_STATIC_LIBS=ON","-DLZ4_BUILD_CLI=OFF","-DLZ4_BUILD_LEGACY_LZ4C=OFF",
        "-DLZ4_BUILD_MULTITHREAD=OFF","-DLZ4_STATIC_MULTITHREAD=OFF","-DLZ4_BUNDLED_MODE=ON",*runtime])
    verify_platform(lbuild,platform_name)
    run_cmake(["--build",str(lbuild),"--config","Release","--target","lz4_static","--parallel","2","--","/nr:false"])
    llib,lpin=unique_library(lbuild,"lz4.lib")
    lh=normal_directory(checkout/".ci-deps/lz4/lib")
    STAGE="exact-group-build" if case=="group" else "exact-seed-export-build"
    run_cmake(["-S",".","-B",str(build),"-A",platform_name,"-DFLITZFS_PORTABLE_CPU=ON",
        "-DFLITZFS_REQUIRE_LZ4=ON","-DFLITZFS_WITH_LZ4=ON","-DFLITZFS_LZ4_INCLUDE="+str(lh),"-DFLITZFS_LZ4_LIBRARY="+str(llib),
        "-DFLITZFS_REQUIRE_ZSTD=ON","-DFLITZFS_WITH_ZSTD=ON","-DFLITZFS_ZSTD_INCLUDE="+str(zh),"-DFLITZFS_ZSTD_LIBRARY="+str(zlib),
        "-DFLITZFS_BUILD_WINFSP=OFF","-DFLITZFS_BUILD_VOLUME_APP=OFF","-DFLITZFS_BUILD_EXPLORER_APP=OFF",
        "-DFLITZFS_BUILD_MOUNT_PROBE=OFF","-DFLITZFS_BUILD_WRITE_PROBE=OFF","-DFLITZFS_BUILD_NATIVE_WRITE_CONTROL=OFF",
        "-DFLITZFS_REGISTER_INTEGRATION_FIXTURES=OFF","-DFLITZFS_BUILD_TESTS=ON","-DFLITZFS_BUILD_FIXED_CARRIER_RESEARCH=ON",
        "-DFLITZFS_BUILD_HIP_ROUTE_PROBE=OFF","-DFLITZFS_BUILD_RAM_HOST_PROBE=OFF","-DFLITZFS_BUILD_GPU_RAM_PROBE=OFF",
        "-DFLITZFS_BUILD_HOSTED_DOKAN_CARRIER=OFF","-DFLITZFS_DOKAN_SDK="])
    verify_platform(build,platform_name,True,True)
    run_cmake(["--build",str(build),"--config","Release","--target","flitzfs_fixed_file_carrier_tests","--parallel","2","--","/nr:false"])
    verify_platform(build,platform_name,True,True)
    exe=build/"Release/flitzfs_fixed_file_carrier_tests.exe"
    exe_pin=native_pe(exe,64*MIB,machine,role="group-exe")
    imports=group_loader(exe,machine,exe_pin)
    print(f"GROUP_BUILD state=PASS arch={arch} native_pe={exe_pin['machine']} bytes={exe_pin['bytes']} "
          f"sha256={exe_pin['sha256']} static_zstd=YES static_lz4=YES winfsp=NO dokan=NO "
          f"direct_os_imports={','.join(imports)} delay_imports=NO complete_loader=UNASSESSED",flush=True)
    need(unique_library(zbuild,"zstd_static.lib")== (zlib,zpin) and unique_library(lbuild,"lz4.lib")== (llib,lpin))
    source_identity(git,checkout,head)
    need(held_bytes(src,MIB,role="helper")==source_pin and held_bytes(path,MIB)==raw)
    STAGE="group-model" if case=="group" else "seed-export-model"
    prefix="flitzfs-detached-group-model-" if case=="group" else "flitzfs-detached-seed-export-model-"
    fresh=Path(tempfile.mkdtemp(prefix=prefix,dir=temporary)).resolve()
    need(fresh.parent==temporary and not list(fresh.iterdir()))
    if case=="seed-export":
        observe_msvc_exception_contract(build,checkout,platform_name,machine)
    direct_fixture(exe,fresh,machine,exe_pin,case)
    need(not list(fresh.iterdir()))
    verify_platform(build,platform_name,True,True)
    need(unique_library(zbuild,"zstd_static.lib")== (zlib,zpin) and unique_library(lbuild,"lz4.lib")== (llib,lpin))
    need(native_pe(cmake,128*MIB,machine,role="cmake")==cmake_pin)
    need(group_loader(exe,machine,exe_pin)==imports and held_bytes(git,64*MIB,role="git")==git_pin)
    source_identity(git,checkout,head)
    need(held_bytes(git,64*MIB,role="git")==git_pin)
    need(held_bytes(src,MIB,role="helper")==source_pin and held_bytes(path,MIB)==raw)
    print(f"{RESULT_ROLE} state=PASS arch={arch} source=EXACT native_model=YES "
          "owner_host=NO provider=NO native_mount=NO physical=NO retail=UNASSESSED",flush=True)

if __name__=="__main__":
    try:
        main()
    except (OSError,ValueError,RuntimeError,subprocess.SubprocessError) as error:
        print(f"{RESULT_ROLE} state=HOLD stage={STAGE} type={type(error).__name__}",flush=True)
        raise SystemExit(78) from None
