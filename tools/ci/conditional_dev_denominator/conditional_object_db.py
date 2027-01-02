"""Pure selected original root CMake object command authority; no process or files."""
from __future__ import annotations

import collections
import hashlib
import json
import re
import shlex

MIB=1024*1024
_PART=re.compile(r"[A-Za-z0-9._+-]{1,255}")
_LEGACY=("legacy_migration_packet","legacy_migration_transport","legacy_migration_formats")
_BLOCK_CORE=("block_scsi","block_iscsi_write_bridge","block_iscsi_terminal","block_iscsi_discovery_terminal",
             "block_iscsi_fixed_read_terminal","block_iscsi_synchronize_terminal","block_iscsi_cache_query_terminal",
             "block_iscsi_cache_select_terminal","block_iscsi_local_reopen","block_capacity_budget","opaque_carrier_byte_store")
_BLOCK_DIRECT=("block_iscsi_frame","block_iscsi_controlled_login","block_iscsi_controlled_authority")

class Refuse(ValueError):
    pass

def need(ok,reason):
    if not ok:
        raise Refuse(reason)

def pin(body):
    frame=b"blob "+str(len(body)).encode("ascii")+b"\0"+body
    return [len(body),hashlib.sha256(body).hexdigest(),
            hashlib.sha1(frame,usedforsecurity=False).hexdigest(),hashlib.sha256(frame).hexdigest()]

def wire(value):
    return json.dumps(value,ensure_ascii=True,sort_keys=True,separators=(",",":"),allow_nan=False).encode("ascii")+b"\n"

def load(raw):
    def pairs(items):
        out={}
        for k,v in items:
            need(k not in out,"json-duplicate")
            out[k]=v
        return out
    def invalid(_):
        raise Refuse("json-nonfinite")
    try:
        return json.loads(raw,object_pairs_hook=pairs,parse_constant=invalid)
    except (ValueError,TypeError,UnicodeError,RecursionError) as err:
        if isinstance(err,Refuse):
            raise
        raise Refuse("db-json") from None

def abs_ok(path):
    return (type(path) is str and path.isascii() and 1<len(path)<=4096 and path.startswith("/")
            and all(_PART.fullmatch(x) is not None and x not in (".","..") for x in path[1:].split("/")))

def distinct(root,build):
    need(abs_ok(root) and abs_ok(build) and root!=build and
         not root.startswith(build+"/") and not build.startswith(root+"/"),"db-roots")

def variants(mode):
    need(type(mode) is str and mode in ("legacy","block"),"db-mode")
    result=[]
    names=_LEGACY if mode=="legacy" else _BLOCK_CORE+_BLOCK_DIRECT
    for name in names:
        target="flitzfs_"+name+"_tests"
        tu="tests/test_"+name+(".cpp" if mode=="legacy" else "_v1.cpp")
        dirs=["src","include"] if mode=="legacy" else ["src","tests","include"] if name in _BLOCK_CORE else ["src"]
        result.append({"target":target,"tu":tu,"output":"CMakeFiles/"+target+".dir/"+tu+".o",
                       "includes":dirs,"threads":mode=="block"})
    return result

def compile_db(raw,root,build,mode,cxx_paths):
    # All real root configure rows are structurally bounded and outputs unique.
    # Only the exact original predeclared selected target vectors can be used.
    distinct(root,build)
    need(type(raw) is bytes and 0<len(raw)<=32*MIB,"db-cap")
    doc=load(raw)
    need(type(doc) is list and 0<len(doc)<=20000,"db-roster")
    need(type(cxx_paths) is tuple and 1<=len(cxx_paths)<=2 and all(abs_ok(x) for x in cxx_paths)
         and len(set(cxx_paths))==len(cxx_paths),"db-compiler")
    expected=variants(mode)
    wanted={build+"/"+r["output"]:r for r in expected}
    selected_prefixes=tuple("CMakeFiles/"+r["target"]+".dir" for r in expected)
    selected_names={r["tu"].split("/")[-1] for r in expected}
    found={};all_outputs=set()
    for row in doc:
        need(type(row) is dict and set(row)=={"directory","command","file","output"}
             and all(type(x) is str and 0<len(x)<=16384 and x.isascii()
                     and not any(c in x for c in "\x00\r\n") for x in row.values()),"db-fields")
        out=row["output"]
        need(out not in all_outputs,"db-duplicate")
        all_outputs.add(out)
        if out not in wanted:
            # Unknown selected output or selected TU at another destination
            # never disappears into the unrelated original target population.
            need(not any(x in out for x in selected_prefixes)
                 and row["file"].split("/")[-1] not in selected_names,"db-foreign-selected")
            continue
        r=wanted[out];src=root+"/"+r["tu"]
        need(row["directory"]==build and row["file"]==src,"db-source")
        try:
            argv=shlex.split(row["command"],posix=True)
        except ValueError:
            raise Refuse("db-argv") from None
        need(6<=len(argv)<=64 and argv[0] in cxx_paths and
             argv[-4:]==["-o",r["output"],"-c",src] and out==build+"/"+argv[-3],"db-argv")
        flags=[];includes=[];options=argv[1:-4];i=0
        while i<len(options):
            a=options[i];i+=1
            if a=="-I":
                need(i<len(options),"db-includes")
                includes.append(options[i]);i+=1
            elif a.startswith("-I"):
                need(len(a)>2,"db-includes")
                includes.append(a[2:])
            else:
                flags.append(a)
        need(includes==[root+"/"+x for x in r["includes"]],"db-includes")
        expected_flags=["-fprofile-instr-generate","-fcoverage-mapping","-O1","-std=gnu++20"]
        if "-pthread" in flags:
            need(r["threads"] is True,"db-threads")
            expected_flags.append("-pthread")
        need(collections.Counter(flags)==collections.Counter(expected_flags),"db-flags")
        found[out]={"target":r["target"],"tu":r["tu"],"output":r["output"],
                    "argv":argv,"argvPin4":pin(wire(argv)),"flagsPin4":pin(wire(flags)),
                    "includesPin4":pin(wire(includes)),"threadsFlag":"-pthread" in flags}
    need(set(found)==set(wanted),"db-missing")
    return [found[build+"/"+r["output"]] for r in expected],len(doc)

def object_vector(entry,root,build,private,mode,cxx_paths):
    # Caller must independently create/hold the unique empty owned stage;
    # string shape alone is not a filesystem ownership assertion.
    distinct(root,build);distinct(root,private);distinct(build,private)
    need(type(cxx_paths) is tuple and 1<=len(cxx_paths)<=2 and all(abs_ok(x) for x in cxx_paths)
         and len(set(cxx_paths))==len(cxx_paths),"db-compiler")
    need(type(entry) is dict and set(entry)=={"target","tu","output","argv","argvPin4","flagsPin4","includesPin4","threadsFlag"},"vector-entry")
    matches=[r for r in variants(mode) if r["target"]==entry["target"] and r["tu"]==entry["tu"] and r["output"]==entry["output"]]
    need(len(matches)==1,"vector-role")
    r=matches[0]
    a=entry["argv"]
    need(type(a) is list and 6<=len(a)<=64 and all(type(v) is str and 0<len(v)<=16384 for v in a) and entry["argvPin4"]==pin(wire(a))
         and a and a[0] in cxx_paths and a[-4:]==["-o",r["output"],"-c",root+"/"+r["tu"]],"vector-argv")
    # Re-admit full flags/includes at the point of transform. No alternate
    # compiler flags, macros, source, output or hidden shell interpretation.
    # Full multiroster check is caller-owned; here exact single-row mode member
    # is validated by deriving and comparing the pre-admitted scalar fields.
    opts=a[1:-4];flags=[];includes=[];i=0
    while i<len(opts):
        t=opts[i];i+=1
        if t=="-I":
            need(i<len(opts),"vector-includes")
            includes.append(opts[i]);i+=1
        elif t.startswith("-I"):
            need(len(t)>2,"vector-includes")
            includes.append(t[2:])
        else:
            flags.append(t)
    need(includes==[root+"/"+p for p in r["includes"]] and entry["includesPin4"]==pin(wire(includes)),"vector-includes")
    want=["-fprofile-instr-generate","-fcoverage-mapping","-O1","-std=gnu++20"]
    th="-pthread" in flags
    need(type(entry["threadsFlag"]) is bool and entry["threadsFlag"]==th and (not th or r["threads"] is True),"vector-threads")
    if th:want.append("-pthread")
    need(collections.Counter(flags)==collections.Counter(want) and entry["flagsPin4"]==pin(wire(flags)),"vector-flags")
    obj=private+"/compiled.o";dep=private+"/compiled.d"
    return [*a[:-4],"-MMD","-MF",dep,"-MT",obj,"-o",obj,"-c",a[-1]]
