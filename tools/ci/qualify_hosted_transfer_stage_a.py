#!/usr/bin/env python3
"""Exact owner-authorized stock Windows x64/ARM64 H10 synthetic transfer only."""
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
WORKFLOW="strmt7/FlitzFS/.github/workflows/p0-fixed-carrier-transfer-stage-a.yml@refs/heads/main"
CHECKOUT="p0-fixed-carrier-transfer-stage-a"
HELPER={(23773,"d2eb427d71c56a30e1d477da2aa3d2796be799a6716167467150554d0833cf15"),
        (24276,"8ba2b2cb7a8a5648033723d114fb84f27d3171cdd9f30e1b3db75876aa12691a")}
MIB=1024**2
GIB=1024**3
STAGE="initial"
CONTROL_MARKER=(b"FLITZ_H10_STAGE_A_CONTROLS state=PASS authority=15 held_mismatch=4 response=8 "
                b"page=4 ready_occupancy=3 terminal_model=7 inherited_shape=5 synthetic_only=YES native_io=NO\n")
PASS_MARKER=(b"FLITZ_H10_STAGE_A state=PASS synthetic_only=YES raw_bytes=131075 "
             b"parent_reads=3 child_reads=6 cold_reads=3 parent_writes=3 child_writes=1 "
             b"flushes=2 inherited=8 share_conflict=1 writer_refusals=4 duplicate_refusal=1 "
             b"known_backing_closes=4 natural_worker_exit=0 independent_cold=YES "
             b"raw_initial_sha256=cab9aebc267ebe2c8eab40b57252c6d34c61462a00b51f1bab436582b05e587f "
             b"raw_final_sha256=47192bcf45f9f2a7feee042f47470e68bb2cd51b3f579791e1a1595c4288b698 "
             b"synthetic_backing_unlinked=NO provider=NO mount=NO checkpoint=UNASSESSED\n")
ROLE_PINS=(
    ("LICENSING.md",43588,"11e24b1112f0cfa9480005dfb90de2432736517ec3c727e230d274e9859f3a74",44221,"0c0b8ad84a0db8cedb427bda65c3494e0dfbb66d375c8d2a79feaf5d47a01e6d"),
    ("src/record_digest.cpp",561,"b68ca2a3b9da77944069f9f93deb553d6b5dadbe91c5f07cdf19599249c3c238",575,"94890dd139f77e01bdaebcd59fe8ec7f71239e4c6103e412de0c09231590b134"),
    ("src/record_digest.hpp",344,"dbde2f3e8f2618a066ae352a61c1f30e5c3f8abf5731cc083740119177866dfe",355,"56d0004bec8ceb5829218a2c7858029d8b05d59967dad038009af8096f8b4686"),
    ("src/windows/fixed_carrier_worker_transport.hpp",38103,"c37299a884ede50c89968e3aa23540df7abb742dac1cca9ccb8b33f589eaf288",38846,"8fe630a206f4c5adb9afa4ea6c9ff1d2bbf5f6ff174ee223e92c86790f32cf44"),
    ("tests/blake3_vectors.hpp",2840,"84e2f578b1a057d94e4c9abe0c6e0eeb565c22c3d3e1901045e49bfec78bf3bd",2883,"8cb071deb3a601ecfb193461502684ce1b6700ece4d0a5cc4f273b7806e92f2c"),
    ("tests/h10/CMakeLists.txt",1912,"28b14d11987b62949c29002f74f94a3bcf659447f19c4005e7a2e95febc78d57",1953,"aa6f8496f0c7fa9234a835aadf4954ec96f88128901f605ebe1b807f6f59a698"),
    ("tests/h10_transfer_stage_a.hpp",30207,"e995bf0cf96fe8b400c7c761640d8ce74766710b7f92821da98cbc64aac557d4",30826,"5b413aa381515e93ef0fac4559211861496f82e1d2175a0c785325cc89a6531a"),
    ("tests/h10_transfer_stage_a_fixture.cpp",21761,"f1abb43f00f968b3f38664c2ef18847e43282cdce51842f587babea6ae9110b3",22143,"db9f4dee1d8f9bd38c8bb7561c17d8d37da0e811b8b80c3c9ee7215be7a66cbd"),
    ("third_party/blake3/LICENSE_A2",11361,"00fcc7a934ddbc9ece2a7cc063ac788e284b703b1d705ccbba72d462aa97921e",11563,"3da8137480af96e14b27ac9474c6a76a0102596493e5ab075ba98c7ffc64d552"),
    ("third_party/blake3/LICENSE_A2LLVM",12267,"a5695f57ea0c221e0e8b7d784ff774c35e88c3d3270353646a925880bb3492cc",12486,"b944109ea368e9bf114cb87a21a7ccf11edb6621fe0bd8357ae51dced0afbbb3"),
    ("third_party/blake3/LICENSE_CC0",7048,"a2010f343487d3f7618affe54f789f5487602331c0a8d03f49e9a7c547cf0499",7169,"f4e7f373b9b996950337e8d41a4a2939c2d90b7725e9baf3d5084a22717ad328"),
    ("third_party/blake3/c/blake3.c",28945,"b118ddf7cf9e6e5ef3fded72dcb1acf9dfdc4ea923cbe4605900ad6ee9afe1af",29596,"8d5332f5a6d6f8b50c9598d7ce3bea3fa57f4f831258164df4a6c5f72f0b1004"),
    ("third_party/blake3/c/blake3.h",2923,"46d19744aa113945880479fbbb7405e60f0be6ab6a64cc9a7f516206a97bbeea",3009,"7fb4f9019658f1bfe9b9151081f1fbbe3efd27c8135b902963f837cbdd081430"),
    ("third_party/blake3/c/blake3_dispatch.c",9189,"134f21550138c0af6312925c988aeee35df287e4119e8ad1d206fccdb2238fe3",9521,"848e6405067c7036a07963174dbca69702f689c8011bb2589f48bcc5c0605246"),
    ("third_party/blake3/c/blake3_impl.h",12054,"d388dca3574602c8849805ea3c8c0a12d082ac0e428756f305e111942f099af4",12387,"984691acb6d9f09f491baee57e8f89f66931e5aa27e76c8023056f33589f5fad"),
    ("third_party/blake3/c/blake3_portable.c",5889,"2bc25b0dad67b4329d0b49cfa075ab2b0d04e424addbddc4e9c389c52a192524",6049,"abddd44072ff36b41766ebc42bfac9c19d5c304fa6420e0e418d419dd67a4971"),
    ("third_party/blake3/provenance.json",3286,"2c15297cf25f3374c0f8d49efc420e4df6a9e8d6073d67c3e2e966e59d1ed82e",3380,"f1d4b71797c34f9a5710ceaaf7d06427ee257eed0ff1eab26281a3c05a22f4dd"),
    ("third_party/blake3/test_vectors/test_vectors.json",31922,"dcb91ea8accc77e6d6e632af7cdc1a99a9f3ae78cf648da595c7d064db32f624",32139,"a44da60f3b729087c08fb13e1edfbe84d2dbbdc225bfa8c0467bec45ab349a29"),
    ("tools/ci/prepare_hosted_tools.py",23773,"d2eb427d71c56a30e1d477da2aa3d2796be799a6716167467150554d0833cf15",24276,"8ba2b2cb7a8a5648033723d114fb84f27d3171cdd9f30e1b3db75876aa12691a"),
    ("tools/ci/verify_blake3_sources.py",2065,"1da2e518eb639cc6a9b2d58c32027fd4a48d0ac788faaf18641a2ff4bd68bf0c",2096,"d559a3e497390b3eee526bdf16156d9a3f530322030e6333711db6450ed73be2"),
)

def need(ok):
    if not ok:
        raise RuntimeError("H10 Stage A hosted admission refused")

def held_bytes(path, maximum, single=True, role="helper"):
    # CPython Windows path stat and descriptor fstat need not expose the same
    # executable mode or ctime semantics. Compare one native identity domain.
    import ctypes as c
    from ctypes import wintypes as w

    def checked(ok, check, api=False):
        if not ok:
            detail = f" win32={c.get_last_error()}" if api else ""
            raise RuntimeError(f"H10 held role={role} check={check}{detail}")

    checked(role in ("python", "helper", "cmake", "ctest", "configure", "transfer-exe", "git"), "role")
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
            raise RuntimeError(f"H10 PE role={role} check={check}")
    pe_ok(len(raw)>=128 and raw[:2]==b"MZ","dos")
    off = struct.unpack_from("<I",raw,60)[0]
    pe_ok(64<=off<=len(raw)-26 and raw[off:off+4]==b"PE\0\0","header")
    machine,sections=struct.unpack_from("<HH",raw,off+4)
    optional=struct.unpack_from("<H",raw,off+20)[0]
    print(f"H10_TOOL_PE role={role} bytes={len(raw)} machine={machine:04X} sections={sections} optional={optional}",flush=True)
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

def transfer_import_names(data, expected_machine):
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


def transfer_loader(exe,expected_machine,exe_pin):
    data=held_bytes(exe,64*MIB,role="transfer-exe")
    need(len(data)==exe_pin["bytes"] and digest(data)==exe_pin["sha256"])
    names,delayed=transfer_import_names(data,expected_machine)
    os_roles={"kernel32.dll","advapi32.dll","bcrypt.dll","ntdll.dll","api-ms-win-core-synch-l1-2-0.dll"}
    need({"kernel32.dll","bcrypt.dll"}<=set(names)<=os_roles and not delayed)
    return sorted(set(names))

def normal_directory(path):
    path=Path(path)
    need(path.is_absolute() and path.resolve(strict=True)==path)
    st=path.lstat()
    need(stat.S_ISDIR(st.st_mode) and not st.st_file_attributes&stat.FILE_ATTRIBUTE_REPARSE_POINT)
    return path

def checked_metadata(path):
    return held_bytes(path,4*MIB,role="configure").decode("utf-8","strict")

def verify_platform(directory,platform_name):
    directory=normal_directory(directory)
    cache=checked_metadata(directory/"CMakeCache.txt")
    need(re.findall(r"(?m)^CMAKE_GENERATOR_PLATFORM:INTERNAL=([^\r\n]+)\r?$",cache)==[platform_name])
    prefix=directory/"CMakeFiles"/VERSION
    c=checked_metadata(prefix/"CMakeCCompiler.cmake")
    cpp=checked_metadata(prefix/"CMakeCXXCompiler.cmake")
    need(re.findall(r'(?m)^set\(CMAKE_C_COMPILER_ARCHITECTURE_ID "([^"]+)"\)\r?$',c)==[platform_name])
    need(re.findall(r'(?m)^set\(CMAKE_CXX_COMPILER_ARCHITECTURE_ID "([^"]+)"\)\r?$',cpp)==[platform_name])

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
        print("H10_DIRECT state=HOLD cause=wait-timeout direct_exit=UNASSESSED dual_eof=UNASSESSED",flush=True)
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
    direct_text(git,["ls-files","--others"],checkout,True)

def source_roles(checkout):
    observed={}
    previous=None
    for name,lf_bytes,lf_sha,crlf_bytes,crlf_sha in ROLE_PINS:
        need(previous is None or previous<name)
        previous=name
        path=checkout/Path(name)
        raw=held_bytes(path,MIB)
        selected=(len(raw),digest(raw))
        need(selected in ((lf_bytes,lf_sha),(crlf_bytes,crlf_sha)))
        observed[name]=selected
    return observed

def context(e):
    head=e.get("FLITZ_EXPECTED_HEAD","");arch=e.get("FLITZ_H10_ARCH","")
    return (re.fullmatch(r"[a-f0-9]{40}",head) is not None and arch in PROFILES and
        e.get("GITHUB_SHA")==head and e.get("GITHUB_WORKFLOW_SHA")==head and
        e.get("GITHUB_ACTIONS")=="true" and e.get("GITHUB_REPOSITORY")=="strmt7/FlitzFS" and
        e.get("GITHUB_REF")=="refs/heads/main" and e.get("GITHUB_EVENT_NAME")=="push" and
        e.get("GITHUB_WORKFLOW_REF")==WORKFLOW and e.get("GITHUB_ACTOR")=="strmt7" and
        e.get("GITHUB_TRIGGERING_ACTOR")=="strmt7" and e.get("GITHUB_RUN_ATTEMPT")=="1" and
        e.get("RUNNER_ENVIRONMENT")=="github-hosted" and e.get("RUNNER_OS")=="Windows" and
        e.get("RUNNER_ARCH")==arch and e.get("FLITZ_PUBLIC_REPO")=="false")

def context_controls():
    head="a"*40
    base=dict(FLITZ_EXPECTED_HEAD=head,FLITZ_H10_ARCH="X64",GITHUB_SHA=head,GITHUB_WORKFLOW_SHA=head,
        GITHUB_ACTIONS="true",GITHUB_REPOSITORY="strmt7/FlitzFS",GITHUB_REF="refs/heads/main",
        GITHUB_EVENT_NAME="push",GITHUB_WORKFLOW_REF=WORKFLOW,GITHUB_ACTOR="strmt7",
        GITHUB_TRIGGERING_ACTOR="strmt7",GITHUB_RUN_ATTEMPT="1",RUNNER_ENVIRONMENT="github-hosted",
        RUNNER_OS="Windows",RUNNER_ARCH="X64",FLITZ_PUBLIC_REPO="false")
    need(context(base) and context(dict(base,FLITZ_H10_ARCH="ARM64",RUNNER_ARCH="ARM64")))
    for name,bad in (("GITHUB_ACTOR","collaborator"),("GITHUB_TRIGGERING_ACTOR","STRMT7"),
        ("GITHUB_EVENT_NAME","workflow_dispatch"),("GITHUB_WORKFLOW_REF",WORKFLOW+"\n"),
        ("GITHUB_SHA","b"*40),("GITHUB_WORKFLOW_SHA","b"*40),("FLITZ_EXPECTED_HEAD","A"*40),
        ("GITHUB_RUN_ATTEMPT","2"),("RUNNER_ENVIRONMENT","self-hosted"),("RUNNER_OS","Linux"),
        ("FLITZ_PUBLIC_REPO","true"),("RUNNER_ARCH","ARM64")):
        need(not context(dict(base,**{name:bad})))

def direct_fixture(exe,work,machine,exe_pin,argument,expected,timeout):
    need((argument,expected,timeout) in (
        ("--h10-stage-a-controls",CONTROL_MARKER,30),("--h10-stage-a",PASS_MARKER,120)))
    need(native_pe(exe,64*MIB,machine,role="transfer-exe")==exe_pin)
    rc,stdout,stderr=bounded_direct([str(exe),argument],work,timeout,4096)
    print(f"H10_DIRECT argument={argument} rc={rc} dual_eof=YES stdout_bytes={len(stdout)} "
          f"stdout_sha256={digest(stdout)} stderr_bytes={len(stderr)} stderr_sha256={digest(stderr)} "
          "process_tree=UNASSESSED",flush=True)
    need(native_pe(exe,64*MIB,machine,role="transfer-exe")==exe_pin)
    if rc!=0 or stderr:
        if rc==78 and not stderr and re.fullmatch(
                rb"FLITZ_H10_STAGE_A state=HOLD phase=(?:host|stage-admission|initial-writer|"
                rb"initial-independent-bytes|ipc-admission|exclusive-duplicate|exact-child-launch|"
                rb"parent-backing-retirement|hello-ready|stop-natural-exit|complete-terminal|"
                rb"independent-cold|complete) retirement=UNASSESSED provider=NO mount=NO\r?\n",stdout):
            print(stdout.decode("ascii").strip(),flush=True)
        raise RuntimeError("H10 direct fixture result HOLD")
    need(stdout in (expected,expected.replace(b"\n",b"\r\n")) and not stderr)
    print(expected.decode("ascii"),end="",flush=True)

def main():
    global STAGE
    e=os.environ;context_controls();need(context(e))
    head=e["FLITZ_EXPECTED_HEAD"];arch=e["FLITZ_H10_ARCH"]
    platform_name,machine,python_arches,prefix,archive_bytes,archive_sha=PROFILES[arch]
    need(sys.platform=="win32" and platform.machine().lower() in python_arches)
    need(sys.version_info[:3]==(3,15,3) and sys.flags.dont_write_bytecode and sys.flags.isolated and sys.flags.no_site)
    print("H10_HOST_CONTEXT state=PASS positive=2 negative=12",flush=True)
    STAGE="exact-source"
    checkout=normal_directory(Path(e["GITHUB_WORKSPACE"]).resolve(strict=True)/CHECKOUT)
    src=Path(__file__).resolve(strict=True)
    need(src==checkout/"tools/ci/qualify_hosted_transfer_stage_a.py" and Path.cwd().resolve()==checkout)
    python=native_pe(Path(sys.executable).resolve(strict=True),64*MIB,machine,single=False)
    git=Path(r"C:\Program Files\Git\bin\git.exe")
    need(git.resolve(strict=True)==git);git_pin=held_bytes(git,64*MIB,role="git")
    source_identity(git,checkout,head)
    source_pin=held_bytes(src,MIB,role="helper")
    exact_roles=source_roles(checkout)
    path=src.with_name("prepare_hosted_tools.py");raw=held_bytes(path,MIB)
    need((len(raw),digest(raw)) in HELPER)
    # Exact existing reviewed owner-authored helper source only. No cached
    # bytecode or source reopen for execution.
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
    owned=Path(tempfile.mkdtemp(prefix="flitzfs-tool-h10-"+arch.lower()+"-",dir=temporary)).resolve()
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
    print(json.dumps({"schema":"flitzfs.hosted-h10-stage-a-cmake.v1","head":head,"arch":arch,
        "pythonMachine":python["machine"],"version":VERSION,"archiveBytes":archive_bytes,"archiveSha256":archive_sha,
        "archiveEntries":details["archive_entries"],"extractedFiles":details["extracted_files"],
        "extractedBytes":details["extracted_bytes"],"inventory":details["windows_cmake_files"],
        "roles":selected,"publisherAuthentication":"not_proven_by_stock_receipt"},sort_keys=True),flush=True)
    # Standalone source only. No root build graph, provider, driver,
    # supplier source fetch, package installation or top-level project.
    STAGE="exact-standalone-build"
    build=owned/"build";work=owned/"run";source=normal_directory(checkout/"tests/h10")
    need(not os.path.lexists(build) and not os.path.lexists(work))
    run_cmake(["-S",str(source),"-B",str(build),"-A",platform_name,
        "-DCMAKE_POLICY_DEFAULT_CMP0091=NEW","-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded"])
    verify_platform(build,platform_name)
    run_cmake(["--build",str(build),"--config","Release","--target","flitzfs_h10_transfer_fixture",
        "--parallel","2","--","/nr:false"])
    verify_platform(build,platform_name)
    exe=normal_directory(build/"Release")/"flitzfs_h10_transfer_fixture.exe"
    exe_pin=native_pe(exe,64*MIB,machine,role="transfer-exe")
    names=transfer_loader(exe,machine,exe_pin)
    print(json.dumps(dict(schema="flitzfs.hosted-h10-stage-a-exe.v1",head=head,arch=arch,exe=exe_pin,
        normal_imports=names,delay_imports=[],loader_closure="UNASSESSED",provider="NO",mount="NO"),
        sort_keys=True),flush=True)
    work.mkdir(exist_ok=False);normal_directory(work)
    STAGE="pure-controls"
    direct_fixture(exe,work,machine,exe_pin,"--h10-stage-a-controls",CONTROL_MARKER,30)
    STAGE="synthetic-transfer"
    direct_fixture(exe,work,machine,exe_pin,"--h10-stage-a",PASS_MARKER,120)
    STAGE="source-repeat"
    source_identity(git,checkout,head)
    need(source_roles(checkout)==exact_roles and held_bytes(src,MIB)==source_pin and
         held_bytes(path,MIB)==raw and held_bytes(git,64*MIB,role="git")==git_pin and
         not os.path.lexists(cache) and native_pe(exe,64*MIB,machine,role="transfer-exe")==exe_pin)
    print(f"FLITZ_FS_HOSTED_H10_STAGE_A state=PASS source=EXACT roles={len(exact_roles)} "
          "synthetic_transfer=YES native_worker_mount=NO checkpoint=UNASSESSED retail=UNASSESSED "
          "no_owner_host=YES",flush=True)

if __name__=="__main__":
    try:
        main()
    except Exception:
        print(f"FLITZ_FS_HOSTED_H10_STAGE_A state=HOLD stage={STAGE}",flush=True)
        raise
