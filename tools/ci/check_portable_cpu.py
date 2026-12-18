#!/usr/bin/env python3
"""Relocation/dependency qualification with synthetic NEW owned files only.

The caller must qualify fixture backing and process-tree containment; a hosting
environment variable is neither ownership nor resource evidence.
"""
import argparse
from contextlib import nullcontext
import ctypes
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time

MIB=1024**2
# Windows supplies WaitOnAddress and WakeByAddress* through this API set.
WINDOWS_OS_IMPORTS = frozenset({
    "kernel32.dll", "advapi32.dll", "bcrypt.dll", "ntdll.dll",
    "api-ms-win-core-synch-l1-2-0.dll",
})
_JOB=None
_JOB_QUERY=None

def require(condition,message):
    if not condition:
        raise RuntimeError(message)

def windows_run_report(result, evidence):
    """Read the supervisor receipt even for an expected nonzero child exit."""
    if not result.stdout.strip():
        # A refusal may precede run creation. Never relay arbitrary traceback text.
        message = f"Windows supervisor returned no receipt (exit {result.returncode})"
        if result.returncode == 1:
            last = result.stderr.rstrip("\r\n").rpartition("\n")[2]
            for reason in ("insufficient physical/commit headroom", "insufficient development-output free space"):
                if last == f"RuntimeError: {reason}":
                    message += ": " + reason
        raise RuntimeError(message)

    report = json.loads(result.stdout)
    flags = ("success", "creation_time_job", "exit_confirmed", "tree_retired", "timed_out")
    require(isinstance(report, dict) and isinstance(report.get("run"), str)
            and all(type(report.get(key)) is bool for key in flags)
            and type(report.get("residual_children")) is int
            and result.returncode == (0 if report["success"] else 1)
            and (type(report.get("exit_code")) is int
                 or ("exit_code" not in report and not report["success"] and report.get("error") is not None))
            and all(key in report and (report[key] is None or isinstance(report[key], str))
                    for key in ("stop_reason", "error")), "Malformed Windows supervisor receipt")
    run = Path(report["run"])
    require(run.parent == evidence and re.fullmatch(r"local-run-[0-9a-f]{32}", run.name),
            "Unexpected Windows supervisor receipt path")
    print(result.stdout.strip(), flush=True)
    if result.stderr:
        print(result.stderr.strip(), file=sys.stderr, flush=True)
    return report, run

def span(data,offset,size):
    require(0<=offset<=len(data) and 0<=size<=len(data)-offset,"executable range is outside file")
    return data[offset:offset+size]

def number(data,offset,fmt):
    return struct.unpack(fmt,span(data,offset,struct.calcsize(fmt)))[0]

def audit_binary(data):
    """Read the actual loader metadata; never execute ldd or inspect host PATH."""
    require(0<len(data)<=32*MIB,"portable executable size exceeds qualification budget")
    if sys.platform=="linux":
        require(span(data,0,7)==b"\x7fELF\x02\x01\x01","expected little-endian ELF64")
        require(number(data,18,"<H")==62,"expected x86-64 ELF")
        require(number(data,16,"<H")==2,"expected a static executable")
        offset=number(data,32,"<Q")
        entry_size=number(data,54,"<H")
        count=number(data,56,"<H")
        require(entry_size==56 and 0<count<=256,"ELF program-header budget differs")
        span(data,offset,entry_size*count)
        kinds=[]
        for index in range(count):
            base=offset+index*entry_size
            kind=number(data,base,"<I")
            kinds.append(kind)
            span(data,number(data,base+8,"<Q"),number(data,base+32,"<Q"))
        require(1 in kinds and not ({2,3}&set(kinds)),"ELF has a dynamic loader or dynamic dependencies")
        return {"format":"ELF64","architecture":"x86_64","dynamic_loader":False,"program_headers":count}
    require(sys.platform=="win32","unsupported portability platform")
    return audit_windows_cpu(data)

def audit_windows_cpu(data):
    """Return the bounded Windows CPU executable's loader dependencies."""
    names, delayed = pe_import_names(data)
    require(bool(names) and set(names) <= WINDOWS_OS_IMPORTS and not delayed,
            "portable PE imports a non-admitted dependency: "+repr(names))
    return {"format":"PE32+","architecture":"AMD64","os_imports":sorted(set(names)),"delay_imports":False}

def pe_import_names(data, allow_delay=False):
    """Read bounded AMD64 import and optional RVA-based delay-import tables."""
    require(span(data,0,2)==b"MZ","expected DOS/PE header")
    pe=number(data,0x3c,"<I")
    require(span(data,pe,4)==b"PE\0\0","expected PE signature")
    require(number(data,pe+4,"<H")==0x8664,"expected AMD64 PE")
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

    if not allow_delay:
        require(number(data,table+13*8,"<I")==0 and number(data,table+13*8+4,"<I")==0,
                "PE delay-load dependencies are not admitted")
    return imports(1, 20, 12), imports(13, 32, 4)

def contain():
    global _JOB,_JOB_QUERY
    if sys.platform=="linux":
        import resource
        os.nice(19)
        resource.setrlimit(resource.RLIMIT_AS,(512*MIB,512*MIB))
        resource.setrlimit(resource.RLIMIT_CPU,(30,30))
        resource.setrlimit(resource.RLIMIT_CORE,(0,0))
        resource.setrlimit(resource.RLIMIT_FSIZE,(32*MIB,32*MIB))
        return
    from ctypes import wintypes as w
    class Basic(ctypes.Structure):
        _fields_=[("process_time",ctypes.c_longlong),("job_time",ctypes.c_longlong),
            ("flags",w.DWORD),("min_ws",ctypes.c_size_t),("max_ws",ctypes.c_size_t),
            ("active",w.DWORD),("affinity",ctypes.c_size_t),("priority",w.DWORD),("scheduling",w.DWORD)]
    class Accounting(ctypes.Structure):
        _fields_=[(name,ctypes.c_longlong) for name in
            ("user","kernel","period_user","period_kernel")]+[(name,w.DWORD) for name in
            ("page_faults","total","active","terminated")]
    class IO(ctypes.Structure):
        _fields_=[(name,ctypes.c_ulonglong) for name in
            ("read_ops","write_ops","other_ops","read_bytes","write_bytes","other_bytes")]
    class Extended(ctypes.Structure):
        _fields_=[("basic",Basic),("io",IO),("process_memory",ctypes.c_size_t),
            ("job_memory",ctypes.c_size_t),("peak_process",ctypes.c_size_t),("peak_job",ctypes.c_size_t)]
    class Rate(ctypes.Structure):
        _fields_=[("flags",w.DWORD),("rate",w.DWORD)]
    api=ctypes.WinDLL("kernel32",use_last_error=True)
    api.CreateJobObjectW.argtypes=[ctypes.c_void_p,w.LPCWSTR];api.CreateJobObjectW.restype=w.HANDLE
    api.SetInformationJobObject.argtypes=[w.HANDLE,ctypes.c_int,ctypes.c_void_p,w.DWORD]
    api.SetInformationJobObject.restype=w.BOOL
    api.QueryInformationJobObject.argtypes=[w.HANDLE,ctypes.c_int,ctypes.c_void_p,w.DWORD,ctypes.POINTER(w.DWORD)]
    api.QueryInformationJobObject.restype=w.BOOL
    api.GetCurrentProcess.restype=w.HANDLE
    api.AssignProcessToJobObject.argtypes=[w.HANDLE,w.HANDLE];api.AssignProcessToJobObject.restype=w.BOOL
    _JOB=api.CreateJobObjectW(None,None)
    require(bool(_JOB),"cannot create bounded qualification job")
    limits=Extended()
    limits.basic.process_time=15*10**7
    limits.basic.flags=0x2000|0x100|0x200|0x8|0x2|0x20
    limits.basic.active=2
    limits.basic.priority=0x40 # IDLE_PRIORITY_CLASS
    limits.process_memory=512*MIB
    limits.job_memory=768*MIB
    require(bool(api.SetInformationJobObject(_JOB,9,ctypes.byref(limits),ctypes.sizeof(limits))),
            "cannot set qualification memory/process/time/priority limits")
    rate=Rate(5,2000)
    require(bool(api.SetInformationJobObject(_JOB,15,ctypes.byref(rate),ctypes.sizeof(rate))),
            "cannot set qualification CPU cap")
    require(bool(api.AssignProcessToJobObject(_JOB,api.GetCurrentProcess())),
            "cannot contain qualification process before creating files or children")
    require(ctypes.sizeof(Accounting)==48 and Accounting.active.offset==40 and ctypes.sizeof(Extended)==144,
            "unexpected AMD64 Windows job accounting ABI")
    def query():
        accounting=Accounting();current=Extended()
        for kind,value in ((1,accounting),(9,current)):
            returned=w.DWORD()
            if not api.QueryInformationJobObject(_JOB,kind,ctypes.byref(value),ctypes.sizeof(value),ctypes.byref(returned)):
                raise ctypes.WinError(ctypes.get_last_error())
            require(returned.value==ctypes.sizeof(value),"job accounting response length differs")
        require(current.basic.flags==limits.basic.flags and current.basic.active==2 and
                current.process_memory==512*MIB and current.job_memory==768*MIB,
                "qualification job limits changed")
        return dict(active=int(accounting.active),total=int(accounting.total),
                    terminated=int(accounting.terminated),peak_process_bytes=int(current.peak_process),
                    peak_job_bytes=int(current.peak_job),active_limit=2,job_memory_limit_bytes=768*MIB)
    _JOB_QUERY=query
    wait_for_job_slot()
    # Keep the handle until interpreter exit. Closing it earlier would terminate
    # this process too; OS teardown then contains every remaining descendant.


def wait_for_job_slot(*,on_busy=None):
    """Admit one launch from actual private-job accounting, never a retry."""
    if sys.platform!="win32":
        return None
    require(_JOB_QUERY is not None,"qualification job accounting unavailable")
    deadline=time.monotonic()+3
    observations=0;maximum=0;released=False
    while True:
        state=_JOB_QUERY();observations+=1
        require(type(state.get("active")) is int and 1<=state["active"]<=2,
                "qualification job membership/active-process contract lost")
        maximum=max(maximum,state["active"])
        if state["active"]==1:
            return dict(**state,observations=observations,maximum_active_observed=maximum)
        if on_busy is not None and not released:
            released=True;on_busy()
        if time.monotonic()>=deadline:
            raise RuntimeError("previous qualification child has not retired: "+json.dumps(state))
        time.sleep(0.01)

def child_limits(file_size_limit=None):
    import resource
    resource.setrlimit(resource.RLIMIT_AS,(256*MIB,256*MIB))
    resource.setrlimit(resource.RLIMIT_CPU,(5,5))
    if file_size_limit is not None:
        import signal
        signal.signal(signal.SIGXFSZ, signal.SIG_IGN)
        resource.setrlimit(resource.RLIMIT_FSIZE,(file_size_limit,file_size_limit))

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def _windows_materials(root, binary):
    """Cache-selected static inputs, not a generated link line or extracted members."""
    import stat

    def bounded_file(path, cap):
        current = root
        for component in path.relative_to(root).parts:
            current /= component
            info = current.lstat()
            if (stat.S_ISLNK(info.st_mode) or
                    getattr(info, "st_file_attributes", 0) & getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0x400)):
                raise ValueError("aliased material")
        if not stat.S_ISREG(info.st_mode) or not 0 < info.st_size <= cap:
            raise ValueError("material extent")
        return info.st_size

    def identity(path):
        remaining = bounded_file(path, 32*MIB)
        digest = hashlib.sha256()
        with path.open("rb") as file:
            while remaining:
                data = file.read(min(MIB, remaining))
                if not data:
                    raise ValueError("short material")
                remaining -= len(data)
                digest.update(data)
            if file.read(1):
                raise ValueError("changed extent")
        return {"path": str(path), "sha256": digest.hexdigest()}

    build = root / "build-portable"
    if binary.absolute() != build / "Release/flitzfs.exe":
        raise ValueError("not the Release role")
    cache = build / "CMakeCache.txt"
    size = bounded_file(cache, 2*MIB)
    with cache.open("rb") as file:
        raw = file.read(size + 1)
    if len(raw) != size:
        raise ValueError("changed cache extent")

    required = {"CMAKE_PROJECT_NAME": "FlitzFS", "CMAKE_GENERATOR_PLATFORM": "x64",
                "FLITZFS_PORTABLE_CPU": "ON", "FLITZFS_WITH_ZSTD": "ON", "FLITZFS_WITH_LZ4": "ON",
                "FLITZFS_REQUIRE_ZSTD": "ON", "FLITZFS_REQUIRE_LZ4": "ON"}
    watched = set(required) | {f"FLITZFS_{key}_{part}" for key in ("ZSTD", "LZ4")
                               for part in ("LIBRARY", "INCLUDE")}
    selected = {}
    for line in raw.decode("utf-8-sig").splitlines():
        key, assigned, value = line.partition("=")
        name, typed, kind = key.partition(":")
        if name in watched:
            if not (assigned and typed and kind and value) or name in selected:
                raise ValueError("incomplete or duplicate selection")
            selected[name] = value
    if any(selected[name] != value for name, value in required.items()):
        raise ValueError("unexpected portable target")

    deps = root / ".ci-deps"
    codecs = {}
    for name, leaf, headers in (("zstd", "zstd_static.lib", ("zstd.h", "zstd_errors.h")),
                                ("lz4", "lz4.lib", ("lz4.h",))):
        prefix = "FLITZFS_" + name.upper()
        include = deps / name / "lib"
        output = deps / (name + "-build")
        archive = Path(selected[prefix + "_LIBRARY"])
        if (Path(selected[prefix + "_INCLUDE"]) != include or
                archive not in (output / "Release" / leaf, output / "lib/Release" / leaf)):
            raise ValueError("unrecognized portable selection")
        codecs[name] = {"archive": identity(archive),
                        "headers": {h: identity(include / h) for h in headers}}
    return {"cmake_cache": {"path": str(cache), "sha256": hashlib.sha256(raw).hexdigest()},
            "codecs": codecs}


def note_windows_codecs(progress, root, binary):
    """Supplemental observations. Missing data cannot certify a match or veto a check."""
    try:
        sample = _windows_materials(root, binary)
    except (OSError, KeyError, ValueError):
        sample = None
    field = "windows_codec_materials"
    if field not in progress:
        heads = {}
        for codec in ("zstd", "lz4"):
            head = os.environ.get(f"FLITZFS_PORTABLE_{codec.upper()}_HEAD", "")
            heads[codec] = head if len(head) == 40 and all(c in "0123456789abcdef" for c in head) else None
        progress[field] = {
            "schema": "flitzfs.windows-portable-codec-materials.v1",
            "scope": "Checkout commit outputs and observed CMake selections only; not evidence of "
                     "linker membership or source-to-binary provenance. same_observations compares "
                     "only the two cache and file snapshots. Null means unavailable.",
            "source_commits": heads, "before": sample,
        }
    else:
        note = progress[field]
        note["after"] = sample
        note["same_observations"] = (None if sample is None or note["before"] is None
                                     else note["before"] == sample)


def check_native_volume_recovery(work, call):
    virtual_path = "docs/payload \u03a9 \u6f22 \U0001f680.bin"
    root_listing = b"directory\t0\tdocs"
    offset = 2 * 65536 - 7
    expected = bytearray(offset + 10337)
    expected[:4133] = bytes((37 * index + 11) & 255 for index in range(4133))
    expected[offset:] = bytes((73 * index + 19) & 255 for index in range(10337))
    arms = []
    for layout in ("linear", "dense"):
        sample = work / (layout + "-recovery.flitzfs")
        volume = work / (layout + " \u0394 volume.flitzfs")
        require(0 < sample.stat().st_size <= 2 * MIB and not volume.exists(),
                "native rescue fixture extent or destination")
        sample.rename(volume)
        prior = digest(volume)
        verified = call(["volume-verify", volume.name]).splitlines()
        require(b"Selected protection healthy" in verified and b"Selector epoch 1" in verified,
                "portable CPU verification missed the selected native checkpoint")
        packed_status = [line for line in verified if line.startswith(b"Packed allocation ")]
        require(packed_status == ([b"Packed allocation settled"] if layout == "dense" else []),
                "portable CPU verification reported the wrong packed allocation status")
        require(call(["volume-list", volume.name]).splitlines() == [root_listing],
                "portable CPU root directory differs")
        require(call(["volume-list", volume.name, "docs"]).splitlines() ==
                [b"file\t0\tdocs/empty", f"file\t{len(expected)}\t{virtual_path}".encode("utf-8")],
                "portable CPU directory bytes differ")
        output = work / (layout + " \u03a9 extracted.bin")
        call(["volume-extract", volume.name, virtual_path, output.name, "--max-mib", "1"])
        require(output.read_bytes() == expected, "portable CPU recovery changed sparse or extent bytes")
        call(["volume-extract", volume.name, virtual_path, output.name], 1)
        call(["volume-extract", volume.name, virtual_path, volume.name], 1)
        missing = work / (layout + "-refused-output.bin")
        call(["volume-extract", volume.name, "docs", missing.name], 1)
        require(not missing.exists() and output.read_bytes() == expected and digest(volume) == prior,
                "portable recovery changed a source or existing output")
        empty = work / (layout + "-empty.bin")
        call(["volume-extract", volume.name, "docs/empty", empty.name])
        require(empty.is_file() and empty.stat().st_size == 0, "portable CPU recovery lost an empty file")
        salvaged = work / (layout + "-salvaged.bin")
        report = call(["volume-salvage", volume.name, virtual_path, salvaged.name, "--max-mib", "1"])
        call(["volume-salvage", volume.name, virtual_path, salvaged.name], 1)
        require(report.splitlines()[-1:] == [b"Checked the selected file and its dependencies"] and
                salvaged.read_bytes() == expected and digest(volume) == prior,
                "portable selected-file recovery changed the source, destination or scope report")
        window = work / (layout + " \u03a9 range.bin")
        start, length = 2 * 65536 - 20, 64
        report = call(["volume-salvage", volume.name, virtual_path, window.name, "--max-mib", "1",
                       "--range", str(start), str(length)])
        require(report.splitlines()[-1:] ==
                [f"Checked the requested range at byte {start} and its dependencies".encode("ascii")]
                and window.read_bytes() == expected[start:start + length] and digest(volume) == prior,
                "range salvage changed sparse bytes, the requested window or its source")
        arms.append(dict(layout=layout, volume_bytes=volume.stat().st_size, volume_sha256=prior,
                         extracted_bytes=len(expected), extracted_sha256=digest(output),
                         selected_file_sha256=digest(salvaged),
                         selected_range=dict(offset=start, bytes=length, sha256=digest(window))))
        window.unlink()
        if sys.platform == "linux":
            listing_limit = 8
            truncated = call(["volume-list", volume.name], 1, file_size_limit=listing_limit,
                stdout_path=work / (layout + "-partial-listing.txt"),
                stderr_marker=b"cannot write native directory listing")
            require(truncated == root_listing[:listing_limit] and digest(volume) == prior,
                    "Failed directory listing lost its exact output prefix or changed its source")
            arms[-1]["failed_listing"] = dict(retained_bytes=len(truncated))
            truncated = call(["volume-verify", volume.name], 1, file_size_limit=listing_limit,
                stdout_path=work / (layout + "-partial-verification.txt"),
                stderr_marker=b"cannot write command output")
            require(truncated == verified[0][:listing_limit] and digest(volume) == prior,
                    "Failed verification report lost its exact output prefix or changed its source")
            limit = 65536
            for operation, receipt in (("volume-extract", "failed_extraction"), ("volume-salvage", "failed_salvage")):
                partial = work / (layout + "-" + operation + "-partial.bin")
                call([operation, volume.name, virtual_path, partial.name], 1, file_size_limit=limit,
                     stderr_marker=b"New output retained after 65536 bytes written. FlitzFS: output write failed")
                require(partial.read_bytes() == expected[:limit] and digest(volume) == prior,
                        "Failed extraction lost its exact partial output or changed its source")
                arms[-1][receipt] = dict(retained_bytes=limit, retained_sha256=digest(partial))
        if layout == "linear":
            degraded = work / "one selector peer.flitzfs"
            original = volume.read_bytes()
            with degraded.open("xb") as file:
                file.write(bytes(65536))
                file.write(original[65536:])
            before = digest(degraded)
            verified = call(["volume-verify", degraded.name]).splitlines()
            recovered = work / "one selector peer extracted.bin"
            call(["volume-extract", degraded.name, virtual_path, recovered.name])
            require(b"Selected protection degraded" in verified and digest(degraded) == before and
                    recovered.read_bytes() == expected,
                    "read-only recovery failed to report the missing selector peer")
            arms[-1]["degraded_selector_reported"] = True
        else:
            peer_loss = work / "one packed directory peer.flitzfs"
            original = bytearray(volume.read_bytes())
            original[2 * 65536 + 48] ^= 1
            with peer_loss.open("xb") as file:
                file.write(original)
            before = digest(peer_loss)
            verified = call(["volume-verify", peer_loss.name]).splitlines()
            recovered = work / "one packed directory peer extracted.bin"
            call(["volume-extract", peer_loss.name, virtual_path, recovered.name])
            require(b"Packed allocation recovery pending" in verified and
                    b"Selected protection healthy" in verified and digest(peer_loss) == before and
                    recovered.read_bytes() == expected,
                    "read-only recovery failed to extract through the missing packed directory peer")
            recovered.unlink()
            arms[-1]["packed_allocation_recovery_reported"] = True
    return arms

def check_native_salvage_prefix(work, call, *, check_raw_report_state=False):
    # Other consumers, including Explorer, supply their own call protocol.
    # Only the current portable CLI qualifier opts into the new state witness.
    report_check = {
        "stderr_unconfirmed": (b"[phase=source-read; output completion unconfirmed; "
                               b"byte count is not a durability claim]")
    } if check_raw_report_state else {}
    extent = 65536
    blocks = {
        block: bytes((index * multiplier + bias) & 255 for index in range(size))
        for block, size, multiplier, bias in ((0, 4133, 37, 11), (2, 5399, 109, 47),
                                             (3, 10337, 73, 19), (4, 673, 97, 5))
    }
    expected = bytearray(4 * extent + len(blocks[4]))
    for block, payload in blocks.items():
        start = block * extent
        expected[start:start+len(payload)] = payload
    volume = work / "range-recovery.flitzfs"
    before = digest(volume)
    outcomes = []
    for block in (0, 3, 4):
        name = f"salvage-{block}"
        refused = work / (f"range-recovery-refused-{block}.bin")
        call(["volume-extract", volume.name, name, refused.name], 1)
        output = work / (f"range-recovery-salvaged-{block}.bin")
        call(["volume-salvage", volume.name, name, output.name], 1,
             stderr_marker=f"New output retained after {block * extent} bytes written".encode("ascii"),
             **report_check)
        require(not refused.exists() and output.read_bytes() == expected[:block * extent] and digest(volume) == before,
                "salvage lost the verified prefix, created a whole-image output or changed its source")
        outcomes.append(dict(first_unreadable_extent=block, retained_bytes=block * extent,
                             retained_sha256=digest(output), source_sha256=before))
        if block == 3:
            suffix = work / "range-recovery-suffix.bin"
            start = 4 * extent + 7
            length = len(expected) - start
            suffix_request = ["volume-salvage", volume.name, name, suffix.name, "--range", str(start), str(length)]
            call(suffix_request)
            call(suffix_request, 1)
            require(suffix.read_bytes() == expected[start:] and digest(volume) == before,
                    "range salvage could not recover the verified suffix after damage")
            outcomes[-1]["recovered_suffix"] = dict(offset=start, bytes=length, sha256=digest(suffix))
            suffix.unlink()

            unaligned = work / "range-recovery-unaligned-prefix.bin"
            start = extent - 19
            end = 3 * extent
            request = ["volume-salvage", volume.name, name, unaligned.name,
                       "--range", str(start), str(len(expected) - start)]
            call(request, 1, stderr_marker=f"New output retained after {end - start} bytes written".encode("ascii"),
                 **report_check)
            require(unaligned.read_bytes() == expected[start:end] and digest(volume) == before,
                    "unaligned salvage wrote a prefix outside its requested range")
            outcomes[-1]["unaligned_prefix"] = dict(offset=start, bytes=end - start, sha256=digest(unaligned))
            if sys.platform == "linux":
                short = work / "range-recovery-unaligned-output-failure.bin"
                request[3] = short.name
                call(request, 1, file_size_limit=extent,
                     stderr_marker=f"New output retained after {extent} bytes written. FlitzFS: output write failed".encode("ascii"))
                require(short.read_bytes() == expected[start:start + extent] and digest(volume) == before,
                        "output failure changed the unaligned retained range")
                outcomes[-1]["unaligned_output_failure"] = dict(offset=start, bytes=extent, sha256=digest(short))
                short.unlink()
            unaligned.unlink()

            invalid = work / "range-recovery-invalid-window.bin"
            for arguments, marker in (
                    (["--range", str(len(expected)), "1"], b"native salvage range extends beyond the file"),
                    (["--range", str((1 << 64) - 1), "2"], b"native salvage range extends beyond the file"),
                    (["--range", "0", "0"], b"native salvage range length must be positive"),
                    (["--range", "0", "1", "--range", "0", "1"], b"invalid native extraction option")):
                call(["volume-salvage", volume.name, name, invalid.name, *arguments], 1, stderr_marker=marker)
                require(not invalid.exists() and digest(volume) == before,
                        "invalid range created an output or changed the source")
        if block == 3 and sys.platform == "linux":
            partial = work / "range-recovery-output-failure.bin"
            call(["volume-salvage", volume.name, name, partial.name], 1, file_size_limit=extent,
                 stderr_marker=f"New output retained after {extent} bytes written. FlitzFS: output write failed".encode("ascii"))
            require(partial.read_bytes() == expected[:extent] and digest(volume) == before,
                    "output failure during salvage changed the verified prefix or source")
    return outcomes

def output_excerpt(data):
    return (data or b"")[:512].decode("utf-8", "replace")


def retain_failure(fixture, progress, error):
    details = dict(type=type(error).__name__, message=str(error)[:2000])
    if isinstance(error, subprocess.TimeoutExpired):
        details.update(timeout_seconds=error.timeout, stdout_excerpt=output_excerpt(error.stdout),
                       stderr_excerpt=output_excerpt(error.stderr))
    if isinstance(error, OSError):
        details.update(errno=error.errno, winerror=getattr(error, "winerror", None))
    receipt = fixture / "portability-failure.json"
    with receipt.open("x", encoding="utf-8") as file:
        json.dump({**progress, "error": details, "retained_fixture_directory": str(fixture)}, file, indent=2)
        file.write("\n")
    print(json.dumps({"portable_failure_receipt": str(receipt)}), flush=True)


def qualify_fixture(fixture, args, commit, original, audit, provenance, progress):
    stage=fixture/"package staging"
    stage.mkdir()
    name="flitzfs.exe" if sys.platform=="win32" else "flitzfs"
    staged=stage/name
    with staged.open("xb") as file:
        file.write(original)
    if sys.platform=="linux":
        staged.chmod(0o700)
    relocated=fixture/"relocated \u0394 \u4e2d \U0001f680 package"
    stage.rename(relocated) # Both paths are inside this newly owned VM fixture.
    binary=relocated/name
    require(not stage.exists() and digest(binary)==progress["binary_sha256"],"relocation changed executable")
    require(list(relocated.iterdir())==[binary],"package must contain exactly the executable")
    progress["relocated_binary"] = str(binary.relative_to(fixture))
    work=fixture/"unrelated \u039b working directory"
    work.mkdir()
    ram_output_leaves=sys.platform=="linux" and work.is_relative_to(Path("/dev/shm"))
    def output_argument(path):
        # In the private tmpfs working directory, use the owned leaf without
        # passing an absolute /dev path to the product's output guard.
        return path.name if ram_output_leaves and path.parent==work else path

    for leaf in ("empty-path","home","temp"):
        (fixture/leaf).mkdir()
    env={"PATH":str(fixture/"empty-path"),"HOME":str(fixture/"home"),
         "TEMP":str(fixture/"temp"),"TMP":str(fixture/"temp"),"TMPDIR":str(fixture/"temp"),
         "LANG":"C","LC_ALL":"C"}
    if sys.platform=="win32":
        require(bool(os.environ.get("SystemRoot")),"Windows OS root identity unavailable")
        env["SystemRoot"]=os.environ["SystemRoot"]
        env["WINDIR"]=os.environ["SystemRoot"]
    checks=progress["commands"]
    job_observations=progress["windows_job_admission"]
    def call(arguments,expected=0,*,executable=None,file_size_limit=None,stderr_marker=None,
             stdout_path=None,read_only_stdout=False,stderr_unconfirmed=None):
        command = [str(argument) for argument in arguments]
        last = dict(ordinal=len(checks)+1, arguments=command, expected_returncode=expected,
                    executable="fixture generator" if executable else "relocated CLI", phase="admission")
        progress["last_command"] = last
        if stdout_path is not None:
            last.update(stdout_path=str(stdout_path.relative_to(fixture)), stdout_read_only=read_only_stdout)
        if file_size_limit is not None:
            last["output_file_size_limit"] = file_size_limit
        options={"preexec_fn":lambda: child_limits(file_size_limit)} if sys.platform=="linux" else {}
        before=wait_for_job_slot()
        last["job_before"] = before
        require(len(job_observations)<64,"job observation report budget")
        try:
            mode = "rb" if read_only_stdout else "xb"
            with stdout_path.open(mode) if stdout_path is not None else nullcontext(subprocess.PIPE) as output:
                last["phase"] = "running"
                result=subprocess.run([str(executable or binary),*command],cwd=work,env=env,
                    stdout=output,stderr=subprocess.PIPE,timeout=10,**options)
        except OSError as error:
            try:
                state=_JOB_QUERY() if _JOB_QUERY is not None else None
            except Exception as query_error:
                state={"query_error":type(query_error).__name__+": "+str(query_error)[:400]}
            last["job_after"] = state
            print(json.dumps(dict(portable_launch_failed=True,command=str(arguments[0]),
                winerror=getattr(error,"winerror",None),before=before,after=state,
                launch_retried=False)),flush=True)
            raise
        last.update(phase="checking output", returncode=result.returncode,
                    stderr_excerpt=output_excerpt(result.stderr))
        after=wait_for_job_slot()
        last["job_after"] = after
        if before is not None:
            job_observations.append(dict(command=str(arguments[0]),before=before,after=after))
        stdout=stdout_path.read_bytes() if stdout_path is not None else result.stdout
        last["stdout_excerpt"] = output_excerpt(stdout)
        require(len(stdout)+len(result.stderr)<=16384,"diagnostic output exceeded budget")
        require(result.returncode==expected,
                "relocated command failed: "+repr(arguments)+": "+result.stderr.decode("utf-8","replace"))
        require(stderr_marker is None or stderr_marker in result.stderr,
                "relocated command missed its output failure detail: "+result.stderr.decode("utf-8","replace"))
        if stderr_unconfirmed is not None:
            require(stderr_unconfirmed in result.stderr and b"Recovered " not in stdout,
                    "an incomplete native export lacked its phase or claimed recovery")
        checks.append({"command":str(arguments[0]),"returncode":result.returncode})
        last["phase"] = "completed"
        return stdout
    help_output = call(["--help"])
    require(b"filesystem" in help_output,"help output not recognized")
    if sys.platform == "linux":
        partial_help = call(["--help"], 1, file_size_limit=8, stdout_path=work / "partial-help.txt",
                            stderr_marker=b"cannot write command output")
        require(partial_help == help_output[:8], "Failed help report changed its written prefix")
    payload=(b"FlitzFS portable CPU byte-exact fixture\n"*1024+bytes(range(256))*64)*4
    require(len(payload)<MIB,"payload fixture budget exceeded")
    names=["ordinary input.bin","input \u03a9 \u4e2d \U0001f680.bin"]
    if sys.platform=="linux":
        names.append(os.fsdecode(b"native-"+bytes([255])+b" input.bin"))
    for index,leaf in enumerate(names):
        source_file=work/leaf
        with source_file.open("xb") as file:
            file.write(payload)
        image=work/("image \u03a9 \u4e2d "+str(index)+".flfs")
        output=work/("restored \u03a9 \u4e2d "+str(index)+".bin")
        before=digest(source_file)
        text=call(["pack",source_file,output_argument(image),"--chunk-kib","64","--level","3"])
        counts=[line for line in text.splitlines() if line.startswith(b"CPU Zstandard chunks: ")]
        require(len(counts)==1,"compression capability evidence missing or duplicated")
        compressed_chunks=int(counts[0].split(b": ",1)[1])
        if args.codecs=="native":
            require(compressed_chunks>0 and image.stat().st_size<len(payload)//4,
                    "native package did not actually use bundled compression")
        else:
            require(compressed_chunks==0,"raw package unexpectedly requires a codec")
        image_before=digest(image)
        call(["info",image])
        call(["verify",image])
        call(["probe",image,"65530","32"])
        call(["extract",image,output_argument(output)])
        require(output.read_bytes()==payload,"relocated decoded bytes differ")
        if sys.platform == "linux" and index == 0:
            report = work / "read-only-stdout.txt"
            with report.open("xb"):
                pass
            finished = work / "completed-extraction.bin"
            call(["extract", image, output_argument(finished)], 1, stdout_path=report, read_only_stdout=True,
                 stderr_marker=b"Extracted the archive to a new file. Cannot write command output.")
            require(finished.read_bytes() == payload and report.stat().st_size == 0,
                    "Failed extraction report changed the completed file")
        call(["pack",source_file,output_argument(image)],1)
        call(["extract",image,output_argument(source_file)],1)
        require(digest(source_file)==before and digest(image)==image_before,"refusal changed an existing file")
        manifest=work/("catalog \u03a9 "+str(index)+".flcatalog")
        with manifest.open("x",encoding="utf-8",newline="\n") as file:
            # The backing leaf is ASCII so this checks an OS Unicode parent
            # independently of the catalog's deliberately stricter name grammar.
            ascii_image=work/("catalog-backing-"+str(index)+".flfs")
            with ascii_image.open("xb") as backing:
                backing.write(image.read_bytes())
            file.write("FLITZFS-CATALOG-1\t1\nvirtual.bin\t"+ascii_image.name+"\n")
        catalog_listing = call(["catalog-list",manifest])
        if sys.platform == "linux" and index == 0:
            truncated = call(["catalog-list", manifest], 1, file_size_limit=8,
                stdout_path=work / "partial-catalog.txt", stderr_marker=b"cannot write command output")
            require(truncated == catalog_listing[:8], "Failed catalog report changed its written prefix")
        call(["catalog-verify",manifest])
        call(["catalog-probe",manifest,"virtual.bin","65530","32"])
    native_recovery = None
    if args.native_fixture_generator:
        generator = args.native_fixture_generator.resolve(strict=True)
        require(generator.is_file() and 0 < generator.stat().st_size <= 32 * MIB,
                "native recovery fixture generator extent")
        generator_digest = digest(generator)
        progress["fixture_generator_sha256"] = generator_digest
        call(["--emit-cpu-recovery-fixtures"], executable=generator)
        native_recovery = dict(generator_sha256=generator_digest,
                               fixtures=check_native_volume_recovery(work, call),
                               damaged_chunk_prefixes=check_native_salvage_prefix(
                                   work, call, check_raw_report_state=True))
    report={"experimental":True,"commit":commit,"platform":sys.platform,
        "codecs":args.codecs,"binary_sha256":digest(binary),"binary_bytes":len(original),
        "loader_audit":audit,"package_files":[name],"development_environment_inherited":False,
        "path_is_empty_directory":True,"relocated":True,"unicode_paths":True,
        "ram_output_leaves":ram_output_leaves,
        "native_non_utf8_paths":sys.platform=="linux","commands":checks,"payload_bytes":len(payload),
        "windows_job_admission":job_observations,"launch_retries":0,
        "resource_bounds":{"windows_job_memory_mib":768,"windows_cpu_percent":20,
            "linux_address_space_mib":512,"child_timeout_seconds":10,"max_fixture_bytes":8*MIB}}
    if native_recovery:
        report["native_volume_recovery"] = native_recovery
    if provenance:
        from build_linux_codecs import verify_codec_materials
        verify_codec_materials(provenance["codecs"])
    total=sum(p.stat().st_size for p in fixture.rglob("*") if p.is_file() and p!=binary)
    require(total<=8*MIB,"synthetic fixture exceeded aggregate budget")
    report["fixture_bytes_excluding_binary"]=total
    receipt=fixture/"portability.json"
    extra={"linux_build_provenance": provenance} if provenance else {}
    if "windows_codec_materials" in progress:
        note_windows_codecs(progress, Path(__file__).parent.parent.parent, args.binary)
        extra["windows_codec_materials"] = progress["windows_codec_materials"]
    with receipt.open("x",encoding="utf-8") as file:
        json.dump({**report, **extra},file,indent=2,ensure_ascii=True);file.write("\n")
    if provenance:
        report["qualification_receipt"] = str(receipt)
    print(json.dumps(report,ensure_ascii=True))


def main():
    require(sys.platform in ("linux","win32") and platform.machine().lower() in ("x86_64","amd64"),
            "unqualified OS/architecture")
    parser=argparse.ArgumentParser()
    parser.add_argument("binary",type=Path)
    parser.add_argument("--codecs",choices=("raw","native"),required=True)
    parser.add_argument("--native-fixture-generator",type=Path)
    parser.add_argument("--codec-build-receipt",type=Path,
                        help="bind a Linux native Release build to its pinned codec materials")
    parser.add_argument("--observe-windows-codecs", action="store_true",
                        help="include observational archive/header hashes in Windows native portability receipts")
    args=parser.parse_args()
    commit=os.environ.get("GITHUB_SHA") or subprocess.run(
        ["git","-C",str(Path(__file__).resolve().parents[2]),"rev-parse","HEAD"],
        check=True,capture_output=True,text=True,timeout=10).stdout.strip()
    require(len(commit)==40 and all(c in "0123456789abcdef" for c in commit),"exact source commit required")
    source=args.binary.resolve(strict=True)
    require(source.is_file() and not source.is_symlink(),"input executable must be an ordinary owned build artifact")
    require(source.stat().st_size<=32*MIB,"executable exceeds budget")
    original=source.read_bytes()
    audit=audit_binary(original)
    provenance = None
    if args.codec_build_receipt:
        require(sys.platform == "linux" and args.codecs == "native",
                "codec materials require a Linux native build")
        from build_linux_codecs import portable_build_provenance
        provenance = portable_build_provenance(source, args.codec_build_receipt.resolve(strict=True))
        require(provenance["materials_commit"] == commit, "codec materials source commit differs")
    contain()
    parent=Path(os.environ.get("RUNNER_TEMP",tempfile.gettempdir())).resolve(strict=True)
    require(shutil.disk_usage(parent).free>=2*1024**3,"qualification requires 2 GiB free headroom")
    fixture=Path(tempfile.mkdtemp(prefix="flitzfs-portable-",dir=parent))
    progress = dict(experimental=True, commit=commit, platform=sys.platform, codecs=args.codecs,
                    binary_sha256=hashlib.sha256(original).hexdigest(), binary_bytes=len(original),
                    commands=[], windows_job_admission=[], launch_retries=0)
    try:
        if sys.platform == "win32" and args.codecs == "native" and args.observe_windows_codecs:
            note_windows_codecs(progress, Path(__file__).parent.parent.parent, source)
        qualify_fixture(fixture, args, commit, original, audit, provenance, progress)
    except Exception as error:
        try:
            retain_failure(fixture, progress, error)
        except Exception as receipt_error:
            print(f"Could not retain portable qualification receipt: {receipt_error}", file=sys.stderr)
        raise


if __name__=="__main__":
    main()
