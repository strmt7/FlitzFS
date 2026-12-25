#!/usr/bin/env python3
"""Explicit, isolated FlitzFS legacy codec cross-profile qualification.
Only independently approved project/source, compiler, static-supplier and
oracle roles in the private proof plan; never accepts a prebuilt fixture.
No default CTest activation, download, install, device, mount or provider.
"""
import argparse, contextlib, hashlib, json, os, pathlib, re, resource, shlex
import shutil, signal, stat, subprocess, sys, time, types
P=pathlib.Path
FLOOR=512*1024*1024
assert sys.flags.isolated and sys.flags.no_site and sys.flags.dont_write_bytecode and not sys.flags.optimize
assert sys.platform=="linux" and os.geteuid()!=0
os.umask(0o077)
def regular(p):
    assert isinstance(p,P) and p.is_absolute() and p.resolve(strict=True)==p
    st=p.lstat();assert stat.S_ISREG(st.st_mode)
def stamp(st):return (st.st_dev,st.st_ino,st.st_mode,st.st_uid,st.st_nlink,st.st_size,st.st_mtime_ns,st.st_ctime_ns)
def mb(b):
    return {"bytes":len(b),"sha256":hashlib.sha256(b).hexdigest(),
            "git":hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b, usedforsecurity=False).hexdigest()}
def read(p,cap=256*1024*1024):
    regular(p);a=p.lstat();assert 0<=a.st_size<=cap
    fd=os.open(p,os.O_RDONLY|os.O_NOFOLLOW)
    with os.fdopen(fd,"rb") as f:
        assert stamp(os.fstat(f.fileno()))==stamp(a);b=f.read(a.st_size+1)
        assert stamp(os.fstat(f.fileno()))==stamp(a)
    assert len(b)==a.st_size and stamp(p.lstat())==stamp(a)
    return b,{"path":str(p),**mb(b)},stamp(a)
def meta(x):return {k:x[k] for k in ("bytes","sha256","git")}
def pathinfo(p):return read(p)[1]
def pin(p,r):
    b,v,_=read(p);assert meta(v)==meta(r)
    if "path" in r:assert r["path"]==str(p)
    return b
def record(p,o):p.write_text(json.dumps(o,separators=(",",":"),sort_keys=True)+"\n",encoding="utf-8")
def relpath(s):
    assert type(s) is str and 0<len(s)<=512 and re.fullmatch(r"[A-Za-z0-9._+/-]+",s)
    p=P(s);assert not p.is_absolute() and p.as_posix()==s and ".." not in p.parts and "." not in p.parts
    return p
def package_relative(s,directory):
    # The protected exact 4.5.2 package contains doc basenames with internal
    # ASCII spaces. Keep every ordinary project/DB/source role on relpath().
    if type(s) is str and re.fullmatch(r"[A-Za-z0-9._+/-]+",s):return relpath(s)
    assert type(s) is str and 0<len(s)<=512 and re.fullmatch(r"[A-Za-z0-9._+ /-]+",s)
    p=P(s);pieces=s.split("/")
    assert not p.is_absolute() and p.as_posix()==s and len(pieces)>=2 and pieces[0]==directory
    assert all(x not in ("",".","..") and x==x.strip(" ") for x in pieces)
    assert all(" " not in x for x in pieces[:-1]) and " " in pieces[-1] and "  " not in pieces[-1]
    assert "/".join(pieces[1:-1]) in (
        "doc/cmake/html/_sources/generator","doc/cmake/html/_sources/guide/tutorial",
        "doc/cmake/html/generator","doc/cmake/html/guide/tutorial","share/cmake-4.5/Help/generator")
    return p
def ordinary_dir(p,private=False):
    assert p.is_absolute() and p.resolve(strict=True)==p and p.is_dir()
    for q in (p,*p.parents):
        assert stat.S_ISDIR(q.lstat().st_mode) and not q.is_symlink()
    if private:
        a=p.lstat();assert a.st_uid==os.geteuid() and stat.S_IMODE(a.st_mode)==0o700
def disjoint(a,b):return not a.is_relative_to(b) and not b.is_relative_to(a)
def closed_files(root):
    files={}
    for p in root.rglob("*"):
        a=p.lstat();assert p.resolve(strict=True)==p and not p.is_symlink()
        if stat.S_ISREG(a.st_mode):files[p.relative_to(root).as_posix()]=p
        else:assert stat.S_ISDIR(a.st_mode)
    return files
def unambiguous_json(b):
    def pairs(xs):
        d={}
        for k,v in xs:assert k not in d;d[k]=v
        return d
    return json.loads(b,object_pairs_hook=pairs)

arg=argparse.ArgumentParser(allow_abbrev=False)
for role in ("source","plan","work","driver-build","cmake","ctest"):arg.add_argument("--"+role,required=True,type=P)
arg.add_argument("--profile",choices=("strict","san"),required=True)
arg.add_argument("--preflight",action="store_true",help="Verify all roles/paths before CMake may write a new driver build")
args=arg.parse_args();source=args.source;profile=args.profile;work=args.work;driver=args.driver_build
planpath=args.plan;cmake=args.cmake;ctest=args.ctest
ordinary_dir(source);ordinary_dir(work,True);regular(planpath)
assert source==P(__file__).resolve().parents[2] and all(x.is_absolute() for x in (driver,cmake,ctest))
assert disjoint(source,work) and disjoint(source,driver) and disjoint(work,driver)
assert not any(planpath.is_relative_to(p) for p in (source,work,driver))
if args.preflight:
    ordinary_dir(driver.parent,True);assert driver.parent.resolve()==driver.parent and not os.path.lexists(driver) and driver.parent/driver.name==driver
else:ordinary_dir(driver,True)
out=work/profile;assert not os.path.lexists(out)
planraw,planid,_=read(planpath,8*1024*1024);plan=unambiguous_json(planraw)
assert plan["schema"]=="flitzfs-legacy-cross-plan/1" and plan["profile"]==profile
assert all(re.fullmatch(r"[a-f0-9]{40}",plan[k]) for k in ("commit","tree"))
assert plan["sourcePath"]==str(source) and plan["driverBuild"]==str(driver) and plan["workPath"]==str(work)
assert plan["floorBytes"]==FLOOR and plan["reserveBytes"]>=(256 if profile=="strict" else 1024)*1024*1024
assert shutil.disk_usage(work).free>=FLOOR+plan["reserveBytes"]
assert plan["priorSourceReview"]=="TWO_INDEPENDENT_EXACT_SOURCE_PEERS_REQUIRED"
source_pins=plan["sourceRoles"]
assert all(set(r)=={"bytes","sha256","git"} for r in source_pins.values())
assert 0<len(source_pins)<=10000 and sum(r["bytes"] for r in source_pins.values())<=64*1024*1024
def source_now():
    files=closed_files(source);assert set(files)==set(source_pins)
    identities={}
    for rel,p in files.items():
        assert p==source/relpath(rel);pin(p,source_pins[rel]);identities[rel]=pathinfo(p)
    return identities
source_before=source_now()
own=source_before["tools/ci/run_legacy_codec_cross_transfer.py"]
assert own["path"]==str(P(__file__).resolve())
observer_path=source/"tools/ci/legacy_codec_cross_observer.py"
observer_body=pin(observer_path,source_pins["tools/ci/legacy_codec_cross_observer.py"])
assert source_before["tools/dev/legacy_codec_cross/CMakeLists.txt"]
for n in ("CMakeLists.txt","tests/test_legacy_migration_compressed.cpp","tests/test_legacy_migration_formats.cpp",
          "tests/native_legacy_migration_fixture.hpp","tests/native_legacy_migration_indexed_fixture.hpp"):assert n in source_pins
# The exact trusted private plan is a qualification receipt, not executable
# configuration text. No command, shell fragment or prebuilt fixture accepted.
# The same ordinary known path/tool package identities are checked before/after.
tool_names=("/usr/bin/python3.13","/usr/bin/cc","/usr/bin/c++","/usr/bin/as","/usr/bin/ld","/usr/bin/make",
            "/usr/bin/ar","/usr/bin/ranlib","/usr/bin/readelf","/usr/libexec/gcc/x86_64-linux-gnu/14/cc1",
            "/usr/libexec/gcc/x86_64-linux-gnu/14/cc1plus","/usr/libexec/gcc/x86_64-linux-gnu/14/collect2")
def tools_now():
    assert set(plan["tools"])==set(tool_names)
    result={}
    for name in tool_names:
        p=P(name).resolve(strict=True);pin(p,plan["tools"][name]);assert not os.access(p,os.W_OK,effective_ids=True)
        result[name]=pathinfo(p)
    assert P(sys.executable).resolve(strict=True)==P("/usr/bin/python3.13")
    return result
tools_before=tools_now()
pkg=plan["cmakePackage"];pkgroot=P(pkg["root"]);package=pkgroot/relpath(pkg["directory"])
ordinary_dir(pkgroot);ordinary_dir(package);assert disjoint(source,pkgroot) and disjoint(work,pkgroot) and disjoint(driver,pkgroot)
assert cmake==package/"bin/cmake" and ctest==package/"bin/ctest"
def package_now():
    manifest=P(pkg["manifest"]["path"]);mr=unambiguous_json(pin(manifest,pkg["manifest"]))
    assert len(mr)==9118 and len({r["relative"] for r in mr})==9118
    for role in ("archive","checksum"):pin(P(pkg[role]["path"]),pkg[role])
    proof=plan["packageSpaceProof"]
    assert proof["manifest"]==pkg["manifest"] and proof["count"]==120 and proof["bytes"]==1101546
    want={r["relative"]:r for r in proof["roles"]};assert len(want)==len(proof["roles"])==120
    assert len(proof["groups"])==5 and all(v==24 for v in proof["groups"].values())
    actual=closed_files(package);seen=set();spaces=set();groups={}
    for i,r in enumerate(mr):
        rel=r["relative"];p=pkgroot/package_relative(rel,pkg["directory"]);assert p.is_relative_to(package) and p not in seen;seen.add(p)
        v=pathinfo(p);assert v["bytes"]==r["bytes"] and v["sha256"]==r["sha256"]
        assert bool(p.stat().st_mode&0o111)==r["executable"]
        if " " in rel:
            assert rel in want and rel not in spaces and not r["executable"]
            assert want[rel]=={"index0":i,"relative":rel,"bytes":v["bytes"],"sha256":v["sha256"],"git":v["git"],"executable":False}
            spaces.add(rel);parent=rel.rsplit("/",1)[0];groups[parent]=groups.get(parent,0)+1
    assert spaces==set(want) and groups==proof["groups"] and sum(want[x]["bytes"] for x in spaces)==proof["bytes"]
    assert seen==set(actual.values());assert pathinfo(cmake)==pkg["cmake"] and pathinfo(ctest)==pkg["ctest"]
package_now()
def ar_members(p):
    b=read(p)[0];assert b[:8]==b"!<arch>\n";pos=8;names=None;symbols=0;rows=[]
    while pos<len(b):
        header=b[pos:pos+60];assert len(header)==60 and header[58:]==b"\x60\n"
        n=int(header[48:58]);name=header[:16].decode("ascii").rstrip();pos+=60
        assert 0<=n<=len(b)-pos;body=b[pos:pos+n];pos+=n
        if n%2:assert b[pos:pos+1]==b"\n";pos+=1
        if name=="//":assert names is None and not rows;names=body;continue
        if name in ("/","/SYM64/"):symbols+=1;assert symbols==1 and not rows;continue
        if name.startswith("/"):
            assert names is not None;start=int(name[1:]);name=names[start:names.index(b"/\n",start)].decode("ascii")
        else:name=name.rstrip("/")
        assert name and "/" not in name
        rows.append((name,mb(body)))
    assert pos==len(b) and symbols==1 and len({n for n,_ in rows})==len(rows)
    return rows
supplier=plan["zstd"];assert supplier["profile"]==profile and supplier["version"]=="1.6.0"
zinc=P(supplier["include"]);ordinary_dir(zinc);zarchive=P(supplier["archive"]["path"]);regular(zarchive)
assert all(disjoint(p,zinc) for p in (source,work,driver)) and not any(zarchive.is_relative_to(p) for p in (source,work,driver))
assert set(supplier["headers"])=={"zstd.h","zstd_errors.h"} and len(supplier["members"])==33
def supplier_now():
    for r in supplier["provenance"]:pin(P(r["path"]),r)
    for name,r in supplier["headers"].items():pin(zinc/name,r)
    pin(zarchive,supplier["archive"])
    items=[]
    for r in supplier["members"]:
        p=P(r["path"]);pin(p,r);items.append((p.name,meta(r)))
    assert ar_members(zarchive)==items
supplier_now()
system_headers=plan["systemHeaders"];system_links=plan["systemLinks"]
config_roles=plan["configureSystemRoles"]
assert len(system_headers)<=512 and len(system_links)<=64 and len(config_roles)<=256
# Encode exact header-to-TU scope with compact immutable sorted ordinals;
# every qualified role has a nonempty actual prior context. No broad scope.
scope_rows=sorted([t,r] for t,rels in plan["selectedTargets"].items() for r in rels)
assert len(scope_rows)==58 and len({tuple(r) for r in scope_rows})==58
assert plan["systemHeaderScopeRows"]==scope_rows and set(plan["systemHeaderScopes"])==set(system_headers)
for ids in plan["systemHeaderScopes"].values():
    assert type(ids) is list and ids and all(type(i) is int and 0<=i<len(scope_rows) for i in ids) and ids==sorted(set(ids))
assert set(plan["systemLinkScopes"])==set(system_links)
assert all(v==["flitzfs_legacy_migration_compressed_tests","flitzfs_legacy_migration_formats_tests"] for v in plan["systemLinkScopes"].values())
def system_now():
    for table in (system_headers,system_links,config_roles):
        for path,row in table.items():
            p=P(path);assert str(p).startswith("/usr/") and not os.access(p,os.W_OK,effective_ids=True)
            pin(p,row)
system_now()
previous_modes=plan["oldFullModes"];assert len(previous_modes)==12
previous_direct={k:pin(P(r["path"]),r) for k,r in previous_modes.items()}
oracle=plan["oldOracleEvidence"]
assert oracle["profile"]==profile
oracle_graph=unambiguous_json(pin(P(oracle["graph"]["path"]),oracle["graph"]))
oracle_rows=unambiguous_json(pin(P(oracle["observed"]["path"]),oracle["observed"]))
assert len(oracle_rows)==42 and oracle_graph["profile"]==profile
oracle_names={}
for r in oracle_rows:
    assert r["name"] not in oracle_names and r["process_group_retired"] is True and r["wrapper_reason"] is None and not r["observer"]
    oracle_names[r["name"]]=r
    for key in ("stdout","stderr"):pin(P(r[key]["path"]),r[key])
assert sum(r["rc"]==0 for r in oracle_rows)==36 and sum(r["rc"]==1 for r in oracle_rows)==6
assert all(oracle_names[k]["stdout"]==r and oracle_names[k]["rc"]==0 for k,r in previous_modes.items())

# Exact previously executed stock CMake source/option oracle. Its real verbose
# compiler rows and whole DB determine ordered selected options. Only the
# declared Release profile options and private source/vendor roots may change.
COMPRESSED="flitzfs_legacy_migration_compressed_tests"
FORMATS="flitzfs_legacy_migration_formats_tests"
BASE_TARGETS=("flitzfs_core","flitzfs_blake3")
assert set(plan["selectedTargets"])==set(BASE_TARGETS)|{COMPRESSED,FORMATS}
assert len(plan["selectedTargets"]["flitzfs_core"])==49 and len(plan["selectedTargets"]["flitzfs_blake3"])==7
assert plan["selectedTargets"][COMPRESSED]==["tests/test_legacy_migration_compressed.cpp"]
assert plan["selectedTargets"][FORMATS]==["tests/test_legacy_migration_formats.cpp"]
def release_flags(compiler):
    assert compiler in ("/usr/bin/cc","/usr/bin/c++")
    base=["-Wall","-Wextra","-Werror","-O0","-g0"] if compiler=="/usr/bin/cc" else [
        "-Wall","-Wextra","-Wpedantic","-Wconversion","-Wshadow","-Werror","-O0","-g0"]
    if profile=="san":base+=["-fsanitize=address,undefined","-fno-omit-frame-pointer","-fno-sanitize-recover=all"]
    return base
def remove_emission(argv):
    out=[];i=0
    while i<len(argv):
        x=argv[i]
        if x=="-MD":i+=1
        elif x in ("-MT","-MF"):assert i+1<len(argv);i+=2
        else:out.append(x);i+=1
    return out
def old_compile_now():
    e=plan["oldCompileEvidence"]
    assert set(e)=={"summary","observed","configuration","sourcePath","vendorInclude","arms"}
    old_source=P(e["sourcePath"]);old_vendor=P(e["vendorInclude"])
    ordinary_dir(old_source);ordinary_dir(old_vendor)
    assert all(disjoint(q,old_source) and disjoint(q,old_vendor) for q in (source,work,driver))
    s=unambiguous_json(pin(P(e["summary"]["path"]),e["summary"]))
    assert s["commands"]==18 and s["compiled_each"]==[58,57] and s["configuration"]==e["configuration"] and s["observed"]==e["observed"]
    assert set(e["arms"])=={"off","on"} and s["graphs"]==[e["arms"][a]["graph"] for a in ("off","on")]
    configuration=unambiguous_json(pin(P(e["configuration"]["path"]),e["configuration"]))
    assert [r["label"] for r in configuration]==["raw-base","raw-enabled","safe-base","safe-enabled"]
    by_config={r["label"]:r for r in configuration}
    prior_rows=unambiguous_json(pin(P(e["observed"]["path"]),e["observed"]))
    assert len(prior_rows)==18 and sum(r["rc"]==0 for r in prior_rows)==15 and sum(r["rc"]==1 for r in prior_rows)==3
    old_raw={};prior_by_name={}
    for r in prior_rows:
        name=r["name"];assert name not in prior_by_name
        assert r["rc"]==r["expected_rc"] and r["group_retired"] is True and r["reason"] is None and not r["observer"]
        prior_by_name[name]=r;old_raw[name]={k:pin(P(r[k]["path"]),r[k]) for k in ("stdout","stderr")}
    expected={}
    for arm0,old_label,count in (("off","raw-enabled",58),("on","safe-enabled",57)):
        role=e["arms"][arm0];assert set(role)=={"build","graph","DB"}
        old_build=P(role["build"]);ordinary_dir(old_build)
        assert old_build==old_source.parent/old_label
        assert role["DB"]["path"]==str(old_build/"compile_commands.json")
        for label in ("configure-"+old_label,"build-"+old_label):
            assert prior_by_name[label]["rc"]==0 and not old_raw[label]["stderr"]
        g=unambiguous_json(pin(P(role["graph"]["path"]),role["graph"]))
        assert g["compile_commands"]==role["DB"] and g["generated_configuration"]==e["configuration"]
        raw=unambiguous_json(pin(P(role["DB"]["path"]),role["DB"]))
        db={r["output"]:r for r in raw};assert len(db)==len(raw)==(166 if arm0=="off" else 152)
        selected_names=[*BASE_TARGETS,COMPRESSED]+([FORMATS] if arm0=="off" else [])
        selected={(t,x) for t in selected_names for x in plan["selectedTargets"][t]}
        assert len(selected)==count==len(g["actual_compile"])
        assert set(g["expected_sources"])==set(selected_names)
        assert all(sorted(g["expected_sources"][t])==sorted(plan["selectedTargets"][t]) for t in selected_names)
        assert all(sorted(by_config[old_label]["selected"][t]["compiled"])==sorted(plan["selectedTargets"][t]) for t in selected_names)
        build_lines=[shlex.split(line) for line in old_raw["build-"+old_label]["stdout"].decode("utf-8","strict").splitlines()
                     if line.startswith(("/usr/bin/cc ","/usr/bin/c++ "))]
        build_compile=[x for x in build_lines if "-c" in x];assert len(build_compile)==count
        out={}
        for r in g["actual_compile"]:
            t,rel=r["target"],relpath(r["source"]).as_posix();key=(t,rel)
            assert key in selected and key not in out
            obj="CMakeFiles/"+t+".dir/"+rel+".o";row=db[obj]
            assert row==r["compile_db"] and row["directory"]==str(old_build) and row["file"]==str(old_source/rel)
            argv=shlex.split(row["command"]);assert argv[-4:]==["-o",obj,"-c",str(old_source/rel)]
            assert build_compile.count(r["actual_argv"])==1 and remove_emission(r["actual_argv"])==argv
            assert argv[0] in ("/usr/bin/cc","/usr/bin/c++") and argv.count("-O3")==argv.count("-DNDEBUG")==1
            q=argv.index("-O3");assert q>0 and argv[q+1]=="-DNDEBUG" and q+1<len(argv)-4
            prefix=argv[:q]+release_flags(argv[0])+argv[q+2:-4]
            norm=[]
            for token in prefix:
                if token.startswith("-I"):
                    p=P(token[2:]);assert p.is_absolute()
                    if p.is_relative_to(old_source):
                        mapped=source/p.relative_to(old_source);assert mapped.is_dir();norm.append("-I"+str(mapped))
                    else:
                        assert arm0=="on" and p==old_vendor;norm.append("-I"+str(zinc))
                else:
                    assert str(old_source) not in token and str(old_vendor) not in token;norm.append(token)
            norm+=["-o",obj,"-c",str(source/rel)]
            out[key]=norm
        assert set(out)==selected;expected[arm0]=out
    return expected
expected_compile=old_compile_now()

# The previous stock CMake graph is physical evidence, not today's result.
# Only the two exact published LZ4 source insertions are present in current
# CMake; LZ4 is explicitly OFF in these arms and its new standalone registered
# runtime guard has no selected target. The dated raw arm also enabled block
# research, unlike both explicit legacy-only arms. Keep its complete old
# graph and derive the exact current projection, never omit a selected role.
def graph_source_now():
    e=plan["graphEvidence"];assert set(e)=={"oldCMake","currentCMake","literalInsertions","arms","blockResearchProjection"}
    src=P(plan["oldCompileEvidence"]["sourcePath"]);old=pin(src/"CMakeLists.txt",e["oldCMake"])
    current=pin(P(e["currentCMake"]["path"]),e["currentCMake"])
    assert meta(e["currentCMake"])==source_pins["CMakeLists.txt"] and current==read(source/"CMakeLists.txt")[0]
    oldlines=old.decode("utf-8","strict").splitlines(keepends=True)
    currentlines=current.decode("utf-8","strict").splitlines(keepends=True)
    oldtext=old.decode("utf-8","strict");forward=oldtext
    inserts=e["literalInsertions"];assert len(inserts)==2
    assert [(r["oldLine0"],r["newLines"]) for r in inserts]==[(270,76),(475,2)]
    for r in inserts:
        i=r["oldLine0"];assert r["old"]==oldlines[i-1]+oldlines[i]
        assert type(r["next"]) is str and r["next"].startswith(oldlines[i-1]) and r["next"].endswith(oldlines[i])
        assert r["next"].count("\n")-r["old"].count("\n")==r["newLines"]
        assert forward.count(r["old"])==1;forward=forward.replace(r["old"],r["next"],1)
    assert forward.encode()==current
    restore=forward
    for r in reversed(inserts):
        assert restore.count(r["next"])==1;restore=restore.replace(r["next"],r["old"],1)
    assert restore==oldtext
    projection=e["blockResearchProjection"]
    assert set(projection)=={"excludedRawTargets","oldCaches","heldOff"}
    assert currentlines[42].strip()=='option(FLITZFS_BUILD_BLOCK_RESEARCH "Build isolated RAM-backed block protocol research tests (no mount)" OFF)'
    assert currentlines[48].strip()=="if(FLITZFS_BUILD_BLOCK_RESEARCH AND (FLITZFS_WITH_ZSTD OR FLITZFS_WITH_LZ4))"
    assert currentlines[682].strip()=="if(FLITZFS_BUILD_BLOCK_RESEARCH)" and currentlines[712].strip()=="endif()"
    groups=[]
    for first,last in ((685,691),(703,704)):
        m=re.fullmatch(r"foreach\(block_fixture IN ITEMS ([a-z0-9_ ]+)\)"," ".join(x.strip() for x in currentlines[first:last]))
        assert m is not None
        groups.append(m[1].split())
    assert len(groups[0])==11 and len(groups[1])==3 and len(set(groups[0]+groups[1]))==14
    assert all(currentlines[i].strip()=="add_executable(flitzfs_${block_fixture}_tests tests/test_${block_fixture}_v1.cpp)" for i in (691,704))
    excluded={"flitzfs_"+v+"_tests":["tests/test_"+v+"_v1.cpp"] for v in groups[0]+groups[1]}
    assert excluded==projection["excludedRawTargets"] and not set(excluded)&set(plan["selectedTargets"])
    assert set(projection["oldCaches"])=={"off","on"}
    def ordered_pairs(body,build0,source0,targets0):
        db0=unambiguous_json(body);pairs=[];outputs=set()
        for row in db0:
            assert P(row["directory"])==build0
            op=relpath(row["output"]);obj=build0/op
            assert obj.resolve(strict=False)==obj and obj.is_relative_to(build0) and obj not in outputs;outputs.add(obj)
            parts=obj.relative_to(build0).parts
            assert parts[0]=="CMakeFiles" and parts[1].endswith(".dir")
            name=parts[1].removesuffix(".dir");p=P(row["file"])
            assert name in targets0 and p.is_relative_to(source0) and p.resolve(strict=True)==p
            rel=p.relative_to(source0).as_posix();assert rel in targets0[name]
            av=shlex.split(row["command"]);assert av.count("-o")==av.count("-c")==1
            emission=P(av[av.index("-o")+1]);compile_input=P(av[av.index("-c")+1])
            assert (build0/emission).resolve(strict=False)==obj and emission==op and compile_input==p
            pairs.append((name,rel))
        assert len(pairs)==len(set(pairs)) and sorted(pairs)==sorted((n,r) for n,rs in targets0.items() for r in rs)
        return pairs
    prior=plan["oldCompileEvidence"];config=unambiguous_json(pin(P(prior["configuration"]["path"]),prior["configuration"]))
    assert [r["label"] for r in config]==["raw-base","raw-enabled","safe-base","safe-enabled"]
    by={r["label"]:r for r in config};result={}
    assert set(e["arms"])==set(plan["configuredTargets"])==set(plan["registeredTests"])=={"off","on"}
    for arm,label,nt,nd in (("off","raw-enabled",108,166),("on","safe-enabled",94,152)):
        role=e["arms"][arm];oldbuild=src.parent/label
        assert set(role)=={"label","targets","compileDB","oldCodemodel","oldTargetFiles","oldDB","registrationShift","currentTargets","currentCompileDB"}
        assert role["label"]==label and role["targets"]==nt and role["compileDB"]==nd and role["registrationShift"]==78
        assert role["currentTargets"]==94 and role["currentCompileDB"]==152
        oldcache=pin(oldbuild/"CMakeCache.txt",projection["oldCaches"][arm]).decode("utf-8","strict").splitlines()
        assert [x for x in oldcache if x.startswith("FLITZFS_BUILD_BLOCK_RESEARCH:")]==["FLITZFS_BUILD_BLOCK_RESEARCH:BOOL="+("ON" if arm=="off" else "OFF")]
        assert role["oldCodemodel"]==by[label]["codemodel"] and role["oldDB"]==prior["arms"][arm]["DB"]
        cpath=P(role["oldCodemodel"]["path"]);c=unambiguous_json(pin(cpath,role["oldCodemodel"]))
        assert c["paths"]=={"source":str(src),"build":str(oldbuild)} and len(c["configurations"])==1
        rs=c["configurations"][0]["targets"];assert len(rs)==len(role["oldTargetFiles"])==nt
        names={}
        for entry,fp in zip(rs,role["oldTargetFiles"],strict=True):
            f=cpath.parent/relpath(entry["jsonFile"]);j=unambiguous_json(pin(f,fp));name=entry["name"]
            assert name not in names and j["name"]==name and j["id"]==entry["id"] and j["paths"]=={"source":".","build":"."}
            selected=sorted(r["path"] for r in j.get("sources",[]) if "compileGroupIndex" in r)
            assert all(relpath(v).as_posix()==v and v in source_pins for v in selected) and len(selected)==len(set(selected))
            names[name]=selected
        assert set(names)==set(by[label]["targets"])
        oldpairs=ordered_pairs(pin(oldbuild/"compile_commands.json",role["oldDB"]),oldbuild,src,names)
        assert len(oldpairs)==nd==sum(map(len,names.values()))
        if arm=="off":
            assert {k:names[k] for k in excluded}==excluded
            retained={k:v for k,v in names.items() if k not in excluded}
            retained_pairs=[x for x in oldpairs if x[0] not in excluded]
            assert len(oldpairs)-len(retained_pairs)==len(excluded)==14
        else:
            assert not set(names)&set(excluded)
            retained=names;retained_pairs=oldpairs
        assert retained==plan["configuredTargets"][arm] and len(retained)==94 and len(retained_pairs)==152
        tf=by[label]["ctestfile"];oldtests=pin(oldbuild/"CTestTestfile.cmake",tf).decode("utf-8","strict").splitlines()
        declared=[r.replace(str(oldbuild),"$BUILD").replace(str(src),"$SOURCE") for r in oldtests if r.startswith(("add_test(","set_tests_properties("))]
        assert declared==by[label]["test_declarations"]
        final={}
        for line in declared:
            if not line.startswith("add_test("):continue
            m=re.fullmatch(r'add_test\("([^"]+)" "\$BUILD/([^"]+)"(.*)\)',line)
            if m is None:
                assert FORMATS not in line and COMPRESSED not in line
                continue
            name,target,tail=m.groups()
            if target not in (FORMATS,COMPRESSED):continue
            args0=shlex.split(tail);props=[q for q in declared if q.startswith('set_tests_properties("'+name+'" ')]
            assert len(props)==1 and len(args0)<=1
            r=re.fullmatch(r'set_tests_properties\("([^"]+)" PROPERTIES  TIMEOUT "120" _CMAKE_TEST_BUILD_DEPENDS "\$BUILD/([^"]+)" _BACKTRACE_TRIPLES "\$SOURCE/CMakeLists.txt;([1-9][0-9]*);add_test;\$SOURCE/CMakeLists.txt;0;"\)',props[0])
            assert r and r[1]==name and r[2]==target and name not in final
            oldn=int(r[3]);newhits=[i+1 for i,q in enumerate(currentlines) if "add_test(NAME "+name in q]
            assert 0<oldn<=len(oldlines) and "add_test(NAME "+name in oldlines[oldn-1] and newhits==[oldn+78]
            final[name]={"target":target,"args":args0,"timeout":120,"source_line":newhits[0]}
        assert final==plan["registeredTests"][arm] and len(final)==(8 if arm=="off" else 10)
        result[arm]={"configuredTargets":retained,"selectedRegistration":final,"compileDBExpected":len(retained_pairs),
                     "historicalTargets":nt,"historicalCompileDB":nd,"orderedPairs":retained_pairs}
    assert result["off"]["orderedPairs"]==result["on"]["orderedPairs"]
    # Preserve the actual fresh OFF configure and observer HOLD separately
    # from the historical source derivation and the next genuine run.
    hold=projection["heldOff"]
    assert set(hold)=={"stage","outer","roles","targetFiles","codemodel","DB"}
    stage0=P(hold["stage"]);outer0=P(hold["outer"]);heldbuild=stage0/"work/strict/build-off";heldsource=stage0/"source"
    assert disjoint(stage0,source) and disjoint(stage0,work) and disjoint(outer0,work)
    ordinary_dir(stage0,True);ordinary_dir(outer0,True)
    h={r["path"]:r for r in hold["roles"]};assert len(h)==len(hold["roles"])
    for q,r in h.items():pin(P(q),r)
    def held(p):return pin(p,h[str(p)])
    assert held(heldsource/"CMakeLists.txt")==current
    cache0=held(heldbuild/"CMakeCache.txt").decode("utf-8","strict").splitlines()
    assert [x for x in cache0 if x.startswith("FLITZFS_BUILD_BLOCK_RESEARCH:")]==["FLITZFS_BUILD_BLOCK_RESEARCH:BOOL=OFF"]
    assert [held(outer0/(n+".rc")) for n in ("preflight","config","show","ctest")]==[b"0\n",b"0\n",b"0\n",b"8\n"]
    assert b"line 713, in configure" in held(outer0/"ctest.stdout") and b'assert target_names==plan["configuredTargets"][arm]' in held(outer0/"ctest.stdout")
    observed=unambiguous_json(held(stage0/"work/strict/observed.json"))
    assert [r["name"] for r in observed]==["cmake-version","ctest-version","configure-off"]
    for row in observed:
        assert row["rc"]==0 and row["process_group_retired"] is True and not row["observer"] and row["wrapper_reason"] is None
        for key in ("stdout","stderr"):assert row[key]==h[row[key]["path"]]
    cp=P(hold["codemodel"]);assert cp.parent==heldbuild/".cmake/api/v1/reply"
    cm=unambiguous_json(held(cp))
    assert cm["paths"]=={"source":str(heldsource),"build":str(heldbuild)} and len(cm["configurations"])==1
    entries=cm["configurations"][0]["targets"];assert len(entries)==len(hold["targetFiles"])==94
    witnessed={}
    for entry,fp in zip(entries,hold["targetFiles"],strict=True):
        q=cp.parent/relpath(entry["jsonFile"]);j=unambiguous_json(pin(q,fp));name=entry["name"]
        assert name not in witnessed and j["name"]==name and j["id"]==entry["id"] and j["paths"]=={"source":".","build":"."}
        witnessed[name]=sorted(r["path"] for r in j.get("sources",[]) if "compileGroupIndex" in r)
    assert witnessed==result["off"]["configuredTargets"]
    assert P(hold["DB"])==heldbuild/"compile_commands.json"
    assert ordered_pairs(held(P(hold["DB"])),heldbuild,heldsource,witnessed)==result["off"]["orderedPairs"]
    assert not (stage0/"work/strict/build-on").exists() and not (stage0/"work/strict/summary.json").exists()
    assert not any(q.name.endswith((".o",".o.d",".a")) for q in closed_files(stage0/"work/strict").values())
    return result
graph_source=graph_source_now()

def qualified_probe_now(build,zstd_online,which,probe_zinc,probe_zarchive):
    assert which in ("strict","san")
    p=plan["sanitizedConfigure"];allflags=["-fsanitize=address,undefined","-fno-omit-frame-pointer","-fno-sanitize-recover=all"]
    assert p["requiredFlags"]==" ".join(allflags) and p["requiredLinkOptions"]==allflags[0]
    compileflags=allflags if which=="san" else []
    linkflags=compileflags+[p["requiredLinkOptions"]] if which=="san" else []
    assert isinstance(probe_zinc,P) and isinstance(probe_zarchive,P) and probe_zinc.is_absolute() and probe_zarchive.is_absolute()
    assert p["primary"]["commit"]=="0bca5ed0ddac81c0201c8ff9979e495cf16c7ca0" and len(p["primary"]["roles"])==5
    for r in p["primary"]["roles"]:
        q=package/"share/cmake-4.5"/relpath(r["relative"]);pin(q,r)
    path=build/"CMakeFiles/CMakeConfigureLog.yaml";raw=read(path,16*1024*1024)[0]
    assert raw.isascii() and raw.endswith(b"\n") and b'kind: "try_run-v1"' not in raw
    text=raw.decode("ascii");blocks=text.split("\n  -\n")
    expected=(["FLITZFS_ZSTD_BASE_LINKS","FLITZFS_STORE_ZSTD_LINKS","FLITZFS_STORE_SEQUENCE_API_LINKS"] if zstd_online else [])+["CMAKE_HAVE_LIBC_PTHREAD"]
    seen=[]
    for block in blocks:
        marker=re.findall(r'^      - "Performing Test ([A-Za-z0-9_]+)"$',block,re.M)
        if not marker:continue
        assert len(marker)==1 and marker[0] in expected;name=marker[0];assert name not in [r["name"] for r in seen]
        assert block.count('    kind: "try_compile-v1"')==1 and block.count('      variable: "'+name+'"')==1
        assert block.count("      exitCode: 0")==1 and block.count("      cached: true")==1 and "undefined reference" not in block
        assert not any(token in block.lower() for token in ("warning:","error:","fatal error:"))
        paths=re.findall(r'^      (?:source|binary): "([^"]+)"$',block,re.M)
        assert len(paths)==2 and paths[0]==paths[1] and P(paths[0]).parent==build/"CMakeFiles/CMakeScratch" and re.fullmatch(r"TryCompile-[A-Za-z0-9_-]+",P(paths[0]).name)
        temp=P(paths[0]);is_c=name=="CMAKE_HAVE_LIBC_PTHREAD";compiler="/usr/bin/cc" if is_c else "/usr/bin/c++"
        lines=[shlex.split(x.strip()) for x in block.splitlines() if x.strip().startswith(compiler+" ")]
        assert len(lines)==2
        compile=[a for a in lines if "-c" in a];link=[a for a in lines if "-c" not in a];assert len(compile)==len(link)==1
        a=compile[0];l=link[0];assert a.count("-c")==a.count("-o")==l.count("-o")==1 and a.count("-D"+name)==1
        # The stock CheckSourceCompiles implementation forwards CMAKE_REQUIRED_FLAGS
        # to both steps and appends the explicit required link option. Keep the
        # genuine repeated runtime argument in its exact ordered position.
        assert all(a.count(f)==1 for f in compileflags)
        assert l[1:1+len(linkflags)]==linkflags and [f for f in l if f in allflags]==linkflags
        assert [f for f in a if f in allflags]==compileflags
        src="src.c" if is_c else "src.cxx";assert a[a.index("-c")+1]==str(temp/src)
        obj=a[a.index("-o")+1];assert re.fullmatch(r"CMakeFiles/cmTC_[A-Za-z0-9_]+\.dir/"+re.escape(src)+r"\.o",obj)
        exe=l[l.index("-o")+1];assert obj in l and obj.split("/")[1]==exe+".dir" and re.fullmatch(r"cmTC_[A-Za-z0-9_]+",exe)
        expected_lib=None;include_flags=[]
        if name.startswith("FLITZFS_"):
            assert zstd_online and name.startswith("FLITZFS_") and "LZ4" not in name
            inc=probe_zinc;expected_lib=probe_zarchive
            include_flags=["-I"+str(inc)]
            assert a.count(include_flags[0])==1 and l.count(str(expected_lib))==1
        else:assert not any(f.startswith("-I") for f in a)
        assert a==[compiler,"-D"+name,*include_flags,*compileflags,"-o",obj,"-c",str(temp/src)]
        assert [x for x in l if x.endswith(".a")]==([] if expected_lib is None else [str(expected_lib)])
        assert l==[compiler,*linkflags,obj,"-o",exe]+([] if expected_lib is None else [str(expected_lib)])
        seen.append({"name":name,"compile":a,"link":l,"sameProfileArchive":str(expected_lib) if expected_lib is not None else None,"nativeTryLinkExit":0,"runtimeExecuted":False})
    assert [r["name"] for r in seen]==expected
    return {"raw":pathinfo(path),"events":seen,"requiredFlags":" ".join(compileflags),"requiredLinkOptions":p["requiredLinkOptions"] if which=="san" else ""}

# The prior current LZ4-D2 OFF arms really linked Zstd 1.6.0 with
# the identical current project CMake body, once per compiler profile.
# They are immutable positive probe evidence, not a current legacy-arm result.
def prior_probe_now():
    evidence=plan["probePrior"];assert set(evidence)=={"strict","san"}
    result={}
    for which in ("strict","san"):
        r=evidence[which]
        assert set(r)=={"summary","graph","observed","CMakeLists","build","include","archive"}
        src=P(r["CMakeLists"]["path"]);pin(src,r["CMakeLists"]);assert meta(r["CMakeLists"])==source_pins["CMakeLists.txt"]
        b=P(r["build"]);ordinary_dir(b)
        assert b.name=="build-off" and b.parent.name==which+"-off" and src==b.parent/"source/CMakeLists.txt"
        inc=P(r["include"]);ordinary_dir(inc);archive=P(r["archive"]["path"]);pin(archive,r["archive"])
        assert not any(archive.is_relative_to(q) for q in (source,work,driver)) and all(disjoint(q,inc) for q in (source,work,driver))
        if which==profile:assert inc==zinc and archive==zarchive and r["archive"]==supplier["archive"]
        summary=unambiguous_json(pin(P(r["summary"]["path"]),r["summary"]))
        graph=unambiguous_json(pin(P(r["graph"]["path"]),r["graph"]))
        observed=unambiguous_json(pin(P(r["observed"]["path"]),r["observed"]))
        assert P(r["summary"]["path"])==b.parent/"summary.json" and P(r["graph"]["path"])==b.parent/"build-off-graph.json" and P(r["observed"]["path"])==b.parent/"observed.json"
        assert summary["schema"]=="flitz-fs-lz4-phase-d2-observed/1" and summary["profile"]==which and summary["LZ4"]=="off" and summary["LZ4_runtime"]==0 and summary["Zstd"]=="1.6.0"
        assert summary["source_commit"]=="99492245fb9aa8b98fd122088053f7d5f683eef9" and summary["candidate_tree"]=="54b50b1414b29d68f860cd0a295dd3b5d1278e7e"
        assert summary["native"] is False and summary["product"] is False and summary["vendorBuild"] is False
        assert summary["source"]["CMakeLists.txt"]==r["CMakeLists"]==graph["source_identities"]["CMakeLists.txt"] and summary["actual_graph"]==r["graph"]
        assert summary["commands"]==observed and len(observed)==17 and len({x["name"] for x in observed})==17
        for row in observed:
            assert row["rc"]==0 and row["process_group_retired"] is True and row["wrapper_reason"] is None and not row["observer"]
            for key in ("stdout","stderr"):pin(b.parent/"logs"/(row["name"]+"."+key),row[key])
        row=observed[2];assert row["name"]=="configure-off" and row["argv"]==graph["configuration"]["argv"]
        assert row["stderr"]["bytes"]==0 and "-DFLITZFS_WITH_LZ4=OFF" in row["argv"] and "-DFLITZFS_WITH_ZSTD=ON" in row["argv"]
        assert "-DFLITZFS_ZSTD_INCLUDE="+str(inc) in row["argv"] and "-DFLITZFS_ZSTD_LIBRARY="+str(archive) in row["argv"]
        actual=qualified_probe_now(b,True,which,inc,archive)
        key="sanitizedProbes" if which=="san" else "qualifiedStrictProbes"
        assert graph["configuration"][key]==actual and len(actual["events"])==4
        result[which]=actual
    return result
prior_probes=prior_probe_now()

# Root must supply the independently verified exact strict result and plan
# in the sanitizer plan before even the external CMake driver preflight.
def strict_proof_now():
    if profile=="strict":
        assert plan["strictProof"] is None
        return None
    proof=plan["strictProof"];assert set(proof)=={"summary","plan"}
    prior=work/"strict";ordinary_dir(prior,True);p=prior/"summary.json"
    b,v,_=read(p,16*1024*1024);assert v==proof["summary"]
    prior_plan=P(proof["plan"]["path"]);assert not any(prior_plan.is_relative_to(q) for q in (source,work,driver))
    pinned_plan=unambiguous_json(pin(prior_plan,proof["plan"]))
    assert pinned_plan["profile"]=="strict" and pinned_plan["strictProof"] is None
    assert all(pinned_plan[k]==plan[k] for k in ("commit","tree","sourcePath","workPath","sourceRoles","oldCompileEvidence","selectedTargets","configuredTargets","registeredTests","sanitizedConfigure","probePrior","graphEvidence","systemHeaders","systemHeaderScopeRows","systemHeaderScopes"))
    pr=unambiguous_json(b)
    assert pr["schema"]=="flitzfs-legacy-cross-observed/1" and pr["profile"]=="strict" and pr["commit"]==plan["commit"] and pr["tree"]==plan["tree"]
    assert pr["source"]==source_before and pr["plan"]==proof["plan"] and pr["actor"]==own and pr["tools"]==tools_before
    assert pr["raw_pair_equal"] is True and pr["product"] is False and pr["physical"] is False and pr["native"] is False
    assert pr["counts"]=={"old_modes":12,"commands":41,"exports":6,"distinct_packets":4,"imports":8,"direct_rows":32,
                          "decoded":28,"zstd_unavailable":4,"whole_restored":6,"whole_storage_failure":2,"custody_refusals":6}
    assert pr["old_whole"]=={k:mb(raw) for k,raw in previous_direct.items()}
    assert len(pr["commands"])==41 and sum(r["rc"]==0 for r in pr["commands"])==35 and sum(r["rc"]==1 for r in pr["commands"])==6
    names=set()
    for r in pr["commands"]:
        name=r["name"];assert re.fullmatch(r"[a-z0-9_-]+",name) and name not in names;names.add(name)
        assert r["process_group_retired"] is True and r["wrapper_reason"] is None and not r["observer"]
        for key in ("stdout","stderr"):pin(prior/"logs"/(name+"."+key),r[key])
    assert len(names)==41 and set(pr["graphs"])=={"off","on"}
    for a in ("off","on"):
        build=prior/("build-"+a);g=unambiguous_json(pin(prior/("build-"+a+"-graph.json"),pr["graphs"][a]))
        sp=pinned_plan["zstd"];strict_probe=qualified_probe_now(build,a=="on","strict",P(sp["include"]),P(sp["archive"]["path"]))
        assert g["configuration"]["qualifiedProbes"]==strict_probe and len(strict_probe["events"])==(4 if a=="on" else 1)
    assert pr["priorProbeEvidence"]==prior_probes
    pin(prior/"transfer.json",pr["transfer"])
    return v,pr
strict_before=strict_proof_now()
# Pure preflight runs no product code and must precede driver CMake configure.
# The root must verify its exact result before creating the absent driver root.
if args.preflight:
    assert source_now()==source_before and pathinfo(planpath)==planid and tools_now()==tools_before
    supplier_now();package_now();system_now()
    assert old_compile_now()==expected_compile and graph_source_now()==graph_source and prior_probe_now()==prior_probes and strict_proof_now()==strict_before
    print("LEGACY_CODEC_CROSS_PREFLIGHT source=EXACT work=PRIVATE driver=ABSENT profile="+profile+" native=NO",flush=True)
    raise SystemExit(0)

assert resource.getrlimit(resource.RLIMIT_CPU)[1]==resource.RLIM_INFINITY or resource.getrlimit(resource.RLIMIT_CPU)[1]>=600
assert resource.getrlimit(resource.RLIMIT_FSIZE)[1]==resource.RLIM_INFINITY or resource.getrlimit(resource.RLIMIT_FSIZE)[1]>=256*1024*1024
out.mkdir(mode=0o700);logs=out/"logs";logs.mkdir(mode=0o700);tmp=out/"tmp";tmp.mkdir(mode=0o700);home=out/"home";home.mkdir(mode=0o700)
env={"PATH":"/usr/bin:/bin","LANG":"C","LC_ALL":"C","HOME":str(home),"TMPDIR":str(tmp)}
sanflags=["-fsanitize=address,undefined","-fno-omit-frame-pointer","-fno-sanitize-recover=all"] if profile=="san" else []
if sanflags:env.update(ASAN_OPTIONS="detect_leaks=0:halt_on_error=1",UBSAN_OPTIONS="halt_on_error=1")
# Load only exact independently reviewed first-party observer bytes in memory;
# no module search, supplied plugin, tool subprocess or mutable source import.
M=types.ModuleType("exact_legacy_codec_cross_observer")
exec(compile(observer_body,str(observer_path),"exec",dont_inherit=True,optimize=0),M.__dict__)
rows=[]
def child_limits():
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    resource.setrlimit(resource.RLIMIT_CPU,(600,600))
    resource.setrlimit(resource.RLIMIT_FSIZE,(256*1024*1024,256*1024*1024))
def cmd(name,argv,cwd=out,*,stdin_path=None,stdin_pin=None,out_cap=1048576,refusal_line=None):
    assert len(rows)<44 and shutil.disk_usage(out).free>=FLOOR
    argv=list(map(str,argv));op=logs/(name+".stdout");ep=logs/(name+".stderr")
    assert type(out_cap) is int and 0<out_cap<=16*1024*1024
    assert refusal_line is None or isinstance(refusal_line,tuple) and 1<=len(refusal_line)<=2 and all(type(x) is int and x>0 for x in refusal_line)
    if refusal_line is not None:assert tuple(range(refusal_line[0],refusal_line[-1]+1))==refusal_line
    err_cap=1048576
    why=None;rc=None;retired=None;observer=[];p=None;input_id=None;input_stamp=None
    def stamp(st):return (st.st_dev,st.st_ino,st.st_mode,st.st_size,st.st_mtime_ns,st.st_ctime_ns)
    def capture(path,cap):
        regular(path);a=path.stat()
        if a.st_size>cap:raise ValueError("retired-stream-extent")
        raw=path.read_bytes();value={"path":str(path),**mb(raw)};z=path.stat()
        if stamp(a)!=stamp(z) or value["bytes"]!=a.st_size:raise ValueError("retired-stream-unstable")
        return value,raw,stamp(a)
    def make_row():
        return {"name":name,"argv":argv,"cwd":str(cwd),"rc":rc,"pid":p.pid if p is not None else None,
            "process_group_retired":retired,"wrapper_reason":why,"observer":observer,
            "stdin":input_id,"stdin_stamp":input_stamp,"expected_refusal_call_lines":refusal_line}
    def hold(reason):
        row=make_row();row.update(wrapper_reason=reason,stdout="UNASSESSED",stderr="UNASSESSED")
        rows.append(row);record(out/"observed.json",rows);raise ValueError("original child/capture HOLD; no successor")
    with contextlib.ExitStack() as stack:
        try:
            of=stack.enter_context(op.open("xb"));ef=stack.enter_context(ep.open("xb"))
            stdin=subprocess.DEVNULL
            if stdin_path is not None:
                assert stdin_pin is not None and stdin_path.parent==logs and stdin_path!=op and stdin_path!=ep
                input_id,_,input_stamp=capture(stdin_path,16*1024*1024)
                assert input_id==stdin_pin
                fd=os.open(stdin_path,os.O_RDONLY|os.O_NOFOLLOW)
                stdin=stack.enter_context(os.fdopen(fd,"rb"))
                st=os.fstat(stdin.fileno())
                assert stat.S_ISREG(st.st_mode) and stamp(st)==input_stamp==stamp(stdin_path.stat())
            else:assert stdin_pin is None
        except (OSError,ValueError,AssertionError) as e:
            observer.append("pre-launch-input-or-stream:"+type(e).__name__);hold("pre-launch-custody")
        try:
            p=subprocess.Popen(argv,cwd=cwd,env=env,stdin=stdin,stdout=of,stderr=ef,close_fds=True,
                               start_new_session=True,preexec_fn=child_limits)
        except (OSError,subprocess.SubprocessError) as e:
            why="launch-unconfirmed";observer.append("launch:"+type(e).__name__)
        if p is not None:
            expires=time.monotonic()+300
            while True:
                try:rc=p.poll()
                except (OSError,subprocess.SubprocessError) as e:
                    why="observer-hold";observer.append("poll:"+type(e).__name__)
                else:
                    if type(rc) is int:break
                    try:
                        if not (time.monotonic()>expires or op.stat().st_size>out_cap or ep.stat().st_size>err_cap):
                            time.sleep(0.05);continue
                        why="time-or-stream-cap"
                    except OSError as e:why="observer-hold";observer.append("live-stream-stat:"+type(e).__name__)
                try:rc=p.poll()
                except (OSError,subprocess.SubprocessError) as e:rc=None;observer.append("pre-signal-poll:"+type(e).__name__)
                else:
                    if rc is None:
                        try:os.killpg(p.pid,signal.SIGKILL)
                        except ProcessLookupError:observer.append("signal-original-absent")
                        except OSError as e:observer.append("signal-unconfirmed:"+type(e).__name__)
                try:rc=p.wait(timeout=10)
                except (subprocess.SubprocessError,OSError) as e:
                    rc=None;observer.append("retirement-wait:"+type(e).__name__)
                break
        if type(rc) is int:
            try:os.killpg(p.pid,0);retired=False
            except ProcessLookupError:retired=True
            except OSError as e:retired=None;observer.append("retired-group-query:"+type(e).__name__)
        else:observer.append("direct-retirement-unknown")
        if type(rc) is not int or retired is not True:hold(why or "retirement-unconfirmed")
        try:
            outid,out_raw,out_stamp=capture(op,out_cap)
            errid,err_raw,err_stamp=capture(ep,err_cap)
            assert out_stamp[:2]!=err_stamp[:2]
            assert stamp(os.fstat(of.fileno()))==out_stamp and stamp(os.fstat(ef.fileno()))==err_stamp
            if stdin_path is not None:
                now,_,now_stamp=capture(stdin_path,16*1024*1024)
                assert now==input_id and stamp(os.fstat(stdin.fileno()))==input_stamp==now_stamp
                assert input_stamp[:2] not in (out_stamp[:2],err_stamp[:2])
        except (OSError,ValueError,AssertionError) as e:
            observer.append("retired-stream:"+type(e).__name__)
            hold(why or "stream-observation")
    row=make_row();row.update(stdout=outid,stderr=errid)
    rows.append(row);record(out/"observed.json",rows)
    print(name,rc,row["stdout"]["bytes"],row["stderr"]["bytes"],flush=True)
    assert why is None and not observer
    if refusal_line is None:
        assert rc==0 and not err_raw
    else:
        expected=rb"legacy format continuity at line ([1-9][0-9]{0,4}) column ([1-9][0-9]{0,3})\n"
        observed=re.fullmatch(expected,err_raw)
        assert rc==1 and not out_raw and observed is not None and int(observed.group(1)) in refusal_line
    return out_raw


def resolve_from(base,n,strict=True):
    p=P(n);return (p if p.is_absolute() else base/p).resolve(strict=strict)
def path_in_build(build,x):
    p=P(x);assert not p.is_absolute() and ".." not in p.parts
    actual=build/p;assert actual.resolve(strict=False)==actual and actual.is_relative_to(build)
    return actual
def dep_tokens(p):
    data=read(p,2*1024*1024)[0].decode("utf-8","strict")
    first=data.split("\n\n",1)[0].replace("\\\n"," ")
    lhs,rhs=first.split(":",1);assert lhs.strip() and rhs.strip()
    return lhs.strip(),rhs.split()
def exact_keys(obj,keys):
    assert isinstance(obj,dict) and set(obj)==set(keys)
def selected_flags(argv,arm,target,rel):
    flags=set(argv);online=arm=="on"
    assert ("-fsanitize=address,undefined" in flags)==(profile=="san")
    assert "-DNDEBUG" not in flags
    assert "-O0" in flags and "-g0" in flags and "-Werror" in flags
    assert not any(x.startswith("-DFLITZFS_HAS_LZ4") or x.startswith("-DFLITZFS_TEST_HAS_LZ4") for x in flags)
    if target=="flitzfs_core":
        for d in ("-DFLITZFS_HAS_ZSTD=1","-DFLITZFS_STORE_HAS_ZSTD=1","-DFLITZFS_STORE_HAS_SEQUENCE_API=1"):assert (d in flags)==online
    if target in (FORMATS,COMPRESSED):
        # Stock legacy fixtures link the real core without test-only codec definitions.
        assert not any(x.startswith("-DFLITZFS_TEST_HAS_ZSTD") for x in flags)
def configure(arm):
    online=arm=="on";assert arm in ("off","on")
    build=out/("build-"+arm);query=build/".cmake/api/v1/query"
    query.mkdir(parents=True,mode=0o700)
    for name in ("codemodel-v2","cache-v2","toolchains-v1","cmakeFiles-v1"):
        with (query/name).open("xb"):pass
    cxx=" ".join(release_flags("/usr/bin/c++"))
    cc=" ".join(release_flags("/usr/bin/cc"))
    argv=[cmake,"-S",source,"-B",build,"-G","Unix Makefiles",
          "-DCMAKE_C_COMPILER=/usr/bin/cc","-DCMAKE_CXX_COMPILER=/usr/bin/c++","-DCMAKE_MAKE_PROGRAM=/usr/bin/make",
          "-DCMAKE_BUILD_TYPE=Release","-DCMAKE_C_FLAGS_RELEASE="+cc,"-DCMAKE_CXX_FLAGS_RELEASE="+cxx,
          "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON","-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF","-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF",
          "-DFLITZFS_BUILD_TESTS=ON","-DFLITZFS_BUILD_LEGACY_MIGRATION_RESEARCH=ON","-DFLITZFS_BUILD_LEGACY_CODEC_RESEARCH=ON",
          "-DFLITZFS_BUILD_BLOCK_RESEARCH=OFF","-DFLITZFS_WITH_LZ4=OFF","-DFLITZFS_REQUIRE_LZ4=OFF",
          "-DFLITZFS_PORTABLE_CPU=OFF","-DFLITZFS_REGISTER_INTEGRATION_FIXTURES=OFF",
          "-DFLITZFS_BUILD_WINFSP=OFF","-DFLITZFS_BUILD_VOLUME_APP=OFF","-DFLITZFS_BUILD_EXPLORER_APP=OFF",
          "-DFLITZFS_BUILD_NATIVE_WRITE_CONTROL=OFF","-DFLITZFS_BUILD_MOUNT_PROBE=OFF","-DFLITZFS_BUILD_WRITE_PROBE=OFF",
          "-DFLITZFS_WITH_ZSTD="+("ON" if online else "OFF"),"-DFLITZFS_REQUIRE_ZSTD="+("ON" if online else "OFF")]
    if online:argv+=["-DFLITZFS_ZSTD_INCLUDE="+str(zinc),"-DFLITZFS_ZSTD_LIBRARY="+str(zarchive)]
    if profile=="san":
        p=plan["sanitizedConfigure"]
        argv+=["-DCMAKE_REQUIRED_FLAGS:STRING="+p["requiredFlags"],"-DCMAKE_REQUIRED_LINK_OPTIONS:STRING="+p["requiredLinkOptions"]]
    cmd("configure-"+arm,argv)
    reply=build/".cmake/api/v1/reply";ordinary_dir(reply)
    indexes=list(reply.glob("index-*.json"));assert len(indexes)==1
    index=unambiguous_json(read(indexes[0])[0]);assert set(index["reply"])=={"codemodel-v2","cache-v2","toolchains-v1","cmakeFiles-v1"}
    def file_record(name):
        p=reply/relpath(index["reply"][name]["jsonFile"]);return unambiguous_json(read(p)[0]),pathinfo(p)
    codemodel,codemodelid=file_record("codemodel-v2");cache,cacheid=file_record("cache-v2")
    toolchains,chainid=file_record("toolchains-v1");cmakefiles,cmakefilesid=file_record("cmakeFiles-v1")
    assert codemodel["paths"]=={"source":str(source),"build":str(build)} and len(codemodel["configurations"])==1
    configs=codemodel["configurations"][0];assert configs["name"]=="Release"
    values={r["name"]:(r["type"],r["value"]) for r in cache["entries"]};assert len(values)==len(cache["entries"])
    for key in ("FLITZFS_WITH_LZ4","FLITZFS_REQUIRE_LZ4","FLITZFS_BUILD_BLOCK_RESEARCH","FLITZFS_PORTABLE_CPU",
                "FLITZFS_REGISTER_INTEGRATION_FIXTURES","FLITZFS_BUILD_WINFSP","FLITZFS_BUILD_VOLUME_APP",
                "FLITZFS_BUILD_EXPLORER_APP","FLITZFS_BUILD_NATIVE_WRITE_CONTROL","FLITZFS_BUILD_MOUNT_PROBE","FLITZFS_BUILD_WRITE_PROBE"):
        assert values[key]==("BOOL","OFF")
    for key in ("FLITZFS_BUILD_TESTS","FLITZFS_BUILD_LEGACY_MIGRATION_RESEARCH","FLITZFS_BUILD_LEGACY_CODEC_RESEARCH"):assert values[key]==("BOOL","ON")
    for key in ("FLITZFS_WITH_ZSTD","FLITZFS_REQUIRE_ZSTD"):assert values[key]==("BOOL","ON" if online else "OFF")
    for key in ("CMAKE_FIND_USE_PACKAGE_REGISTRY","CMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY"):assert values[key][1]=="OFF"
    if profile=="san":
        p=plan["sanitizedConfigure"]
        assert values["CMAKE_REQUIRED_FLAGS"]==("STRING",p["requiredFlags"])
        assert values["CMAKE_REQUIRED_LINK_OPTIONS"]==("STRING",p["requiredLinkOptions"])
    else:assert not any(k in values for k in ("CMAKE_REQUIRED_FLAGS","CMAKE_REQUIRED_LINK_OPTIONS"))
    required=("FLITZFS_ZSTD_BASE_LINKS","FLITZFS_STORE_ZSTD_LINKS","FLITZFS_STORE_SEQUENCE_API_LINKS")
    if online:
        assert values["FLITZFS_ZSTD_INCLUDE"][1]==str(zinc) and values["FLITZFS_ZSTD_LIBRARY"][1]==str(zarchive)
        assert all(values[k]==("INTERNAL","1") for k in required)
    else:
        assert not any(k in values for k in ("FLITZFS_ZSTD_INCLUDE","FLITZFS_ZSTD_LIBRARY",*required))
    assert values["CMAKE_HAVE_LIBC_PTHREAD"]==("INTERNAL","1")
    assert not any(k in values for k in ("FLITZFS_LZ4_INCLUDE","FLITZFS_LZ4_LIBRARY","FLITZFS_LZ4_BASE_LINKS","FLITZFS_LZ4_PROBE_FINGERPRINT"))
    qualified=qualified_probe_now(build,online,profile,zinc,zarchive)
    assert len(qualified["events"])==(4 if online else 1)
    assert {t["language"]:P(t["compiler"]["path"]).resolve() for t in toolchains["toolchains"]}=={"C":P("/usr/bin/cc").resolve(),"CXX":P("/usr/bin/c++").resolve()}
    targets={};targetids={};target_names={}
    for entry in configs["targets"]:
        name=entry["name"];assert name not in targets
        f=reply/relpath(entry["jsonFile"]);target=unambiguous_json(read(f)[0])
        assert target["name"]==name and target["paths"]["build"]=="." and target["paths"]["source"]=="."
        assert entry["id"]==target["id"] and entry["id"] not in targetids
        selected=[]
        for r in target.get("sources",[]):
            if "compileGroupIndex" not in r:continue
            p=resolve_from(source,r["path"]);assert p.is_relative_to(source)
            rel=p.relative_to(source).as_posix();assert rel in source_pins
            selected.append(rel)
        assert len(selected)==len(set(selected))
        targets[name]=target;targetids[target["id"]]=name;target_names[name]=sorted(selected)
    assert target_names==plan["configuredTargets"][arm] and len(target_names)==plan["graphEvidence"]["arms"][arm]["currentTargets"]
    for name,expected in plan["selectedTargets"].items():
        assert sorted(expected)==target_names[name]
        assert targets[name]["type"]==("STATIC_LIBRARY" if name in BASE_TARGETS else "EXECUTABLE")
    expected_names=set(target_names)
    # Whole generated compile database, before compilation. Refuse an
    # external source, invented target, unconfigured output or alias.
    dbpath=build/"compile_commands.json";db=unambiguous_json(read(dbpath)[0]);outdb={};actual_pairs=[]
    for row in db:
        assert P(row["directory"])==build
        obj=path_in_build(build,row["output"]);assert obj not in outdb
        parts=obj.relative_to(build).parts
        assert parts[0]=="CMakeFiles" and parts[1].endswith(".dir")
        name=parts[1].removesuffix(".dir");p=P(row["file"])
        assert name in expected_names and p.resolve(strict=True)==p and p.is_relative_to(source)
        rel=p.relative_to(source).as_posix();assert rel in target_names[name]
        argv0=shlex.split(row["command"])
        assert argv0.count("-o")==argv0.count("-c")==1 and resolve_from(build,argv0[argv0.index("-o")+1],False)==obj
        assert resolve_from(build,argv0[argv0.index("-c")+1])==p
        assert argv0[0] in ("/usr/bin/cc","/usr/bin/c++")
        if (name,rel) in expected_compile[arm]:assert argv0==expected_compile[arm][(name,rel)]
        actual_pairs.append((name,rel));outdb[obj]=row
    assert sorted(actual_pairs)==sorted((name,rel) for name,rs in target_names.items() for rel in rs)
    assert set(expected_compile[arm])<=set(actual_pairs) and len(db)==plan["graphEvidence"]["arms"][arm]["currentCompileDB"]
    assert actual_pairs==graph_source[arm]["orderedPairs"]
    inputrows=[]
    for r in cmakefiles["inputs"]:
        q=resolve_from(source,r["path"])
        if q.is_relative_to(source):assert q.relative_to(source).as_posix() in source_pins;pin(q,source_pins[q.relative_to(source).as_posix()])
        elif q.is_relative_to(package):regular(q)
        elif q.is_relative_to(build):assert r.get("isGenerated") is True;regular(q)
        else:assert str(q) in config_roles;pin(q,config_roles[str(q)])
        inputrows.append({"input":r,"physical":pathinfo(q)})
    stock_tests=read(build/"CTestTestfile.cmake")[0].decode("utf-8","strict").splitlines()
    declared={}
    source_lines=read(source/"CMakeLists.txt")[0].decode("utf-8","strict").splitlines()
    for line in stock_tests:
        if not line.startswith("add_test("):continue
        m=re.fullmatch(r'add_test\("([^"]+)" "([^"]+)"(.*)\)',line)
        assert m is not None
        name,exe,tail=m.groups()
        target=P(exe).name
        if target not in (FORMATS,COMPRESSED):continue
        assert exe==str(build/target) and name not in declared
        args0=shlex.split(tail);assert len(args0)<=1
        props=[x for x in stock_tests if x.startswith('set_tests_properties("'+name+'" ')]
        assert len(props)==1
        descriptor=re.fullmatch(r'set_tests_properties\("([^"]+)" PROPERTIES  TIMEOUT "120" _CMAKE_TEST_BUILD_DEPENDS "([^"]+)" _BACKTRACE_TRIPLES "([^;]+);([1-9][0-9]*);add_test;([^;]+);0;"\)',props[0])
        assert descriptor and descriptor[1]==name and descriptor[2]==exe and descriptor[3]==descriptor[5]==str(source/"CMakeLists.txt")
        n=int(descriptor[4]);assert 0<n<=len(source_lines) and ('add_test(NAME '+name) in source_lines[n-1]
        declared[name]={"target":target,"args":args0,"timeout":120,"source_line":n}
    assert declared==plan["registeredTests"][arm] and len(declared)==(10 if online else 8)
    cfg={"declaredTests":declared,"CTestFile":pathinfo(build/"CTestTestfile.cmake"),"build":str(build),"argv":list(map(str,argv)),"index":pathinfo(indexes[0]),"codemodel":codemodelid,
         "cache":cacheid,"toolchains":chainid,"cmakeFiles":cmakefilesid,"inputs":inputrows,"DB":pathinfo(dbpath),
         "targets":target_names,"targetFiles":[pathinfo(reply/relpath(e["jsonFile"])) for e in configs["targets"]],"qualifiedProbes":qualified}
    record(out/("configure-"+arm+".json"),cfg)
    return build,outdb,cfg

def build_profile(arm):
    online=arm=="on";build,outdb,cfg=configure(arm)
    build_targets=[COMPRESSED] if online else [FORMATS,COMPRESSED]
    selected={k:plan["selectedTargets"][k] for k in [*BASE_TARGETS,*build_targets]}
    profile_count=57 if online else 58
    assert sum(map(len,selected.values()))==profile_count
    buildout=cmd("build-"+arm,[cmake,"--build",build,"--target",*build_targets,"--parallel","1","--verbose"])
    assert shutil.disk_usage(out).free>=FLOOR
    assert source_now()==source_before; supplier_now()
    actual_compile={};actual_lines=[]
    for line in buildout.decode("utf-8","strict").splitlines():
        if not line.startswith(("/usr/bin/cc ","/usr/bin/c++ ","/usr/bin/ar ","/usr/bin/ranlib ")):continue
        argv=shlex.split(line);actual_lines.append(argv)
        if "-c" not in argv:continue
        assert argv[0] in ("/usr/bin/cc","/usr/bin/c++") and argv.count("-o")==argv.count("-c")==1
        obj=resolve_from(build,argv[argv.index("-o")+1]);assert obj not in actual_compile
        actual_compile[obj]=argv
    assert len(actual_compile)==profile_count
    def system(p,kind,target,rel):
        table=system_links if kind=="link" else system_headers
        assert str(p) in table,("new or unqualified system role",kind,str(p))
        if kind=="header":assert [target,rel] in [scope_rows[i] for i in plan["systemHeaderScopes"][str(p)]]
        if kind=="link":assert target in plan["systemLinkScopes"][str(p)]
        pin(p,table[str(p)]);return pathinfo(p)
    records=[];actual_objects={}
    for dep in sorted(build.rglob("*.o.d")):
        regular(dep);obj=P(str(dep)[:-2]);regular(obj)
        assert obj in outdb and obj in actual_compile
        argv=actual_compile[obj];row=outdb[obj];assert remove_emission(argv)==shlex.split(row["command"])
        assert resolve_from(build,argv[argv.index("-MF")+1])==dep
        target,tokens=dep_tokens(dep);assert resolve_from(build,target)==obj
        paths=[resolve_from(build,x) for x in tokens]
        assert paths and paths[0]==P(row["file"])==resolve_from(build,argv[argv.index("-c")+1])
        rel=paths[0].relative_to(source).as_posix();target=obj.relative_to(build).parts[1].removesuffix(".dir")
        assert rel in selected[target];selected_flags(argv,arm,target,rel)
        assert remove_emission(argv)==expected_compile[arm][(target,rel)]
        roles=[]
        for p in paths:
            if p.is_relative_to(source):
                r=p.relative_to(source).as_posix();pin(p,source_pins[r]);roles.append({"kind":"project","role":r,**pathinfo(p)})
            elif p.parent==zinc:
                assert online and p.name in supplier["headers"];pin(p,supplier["headers"][p.name]);roles.append({"kind":"vendor-header",**pathinfo(p)})
            else:roles.append({"kind":"system-header",**system(p,"header",target,rel)})
        head=read(obj)[0][:18];assert head[:6]==b"\x7fELF\x02\x01" and int.from_bytes(head[16:18],"little")==1
        actual_objects[obj]=pathinfo(obj)
        records.append({"target":target,"source":rel,"object":actual_objects[obj],"dependency":pathinfo(dep),"actual_argv":argv,"compile_DB":row,"roles":roles})
    assert set(actual_objects)==set(actual_compile) and len(records)==profile_count
    for target,rels in selected.items():
        assert sorted(c["source"] for c in records if c["target"]==target)==sorted(rels)
    archives=[]
    for t in ("flitzfs_blake3","flitzfs_core"):
        ar=build/("lib"+t+".a");link=build/"CMakeFiles"/(t+".dir")/"link.txt"
        lines=[shlex.split(x) for x in read(link)[0].decode("utf-8").splitlines() if x.strip()]
        assert len(lines)==2 and lines[0][:3]==["/usr/bin/ar","qc",ar.name] and lines[1]==["/usr/bin/ranlib",ar.name]
        assert all(actual_lines.count(x)==1 for x in lines)
        members=[resolve_from(build,p) for p in lines[0][3:]]
        assert len(members)==len(selected[t]) and set(members)=={P(x["object"]["path"]) for x in records if x["target"]==t}
        assert ar_members(ar)==[(p.name,meta(actual_objects[p])) for p in members]
        archives.append({"target":t,"archive":pathinfo(ar),"link_text":pathinfo(link),"argv":lines,"ordered_members":[actual_objects[p] for p in members]})
    assert set(build.rglob("*.a"))=={P(x["archive"]["path"]) for x in archives}
    links=[]
    for t in build_targets:
        exe=build/t;lp=build/"CMakeFiles"/(t+".dir")/"link.txt";dep=lp.with_name("link.d")
        lines=[shlex.split(x) for x in read(lp)[0].decode("utf-8").splitlines() if x.strip()];assert len(lines)==1
        argv=lines[0];assert argv[0]=="/usr/bin/c++" and argv.count("-o")==1 and resolve_from(build,argv[argv.index("-o")+1])==exe
        assert actual_lines.count(argv)==1 and [x for x in argv if x.startswith("-Wl,--dependency-file=")]==["-Wl,--dependency-file="+str(dep.relative_to(build))]
        obj=[P(x["object"]["path"]) for x in records if x["target"]==t];assert len(obj)==1
        # Same actual legacy target link order as the earlier stock CMake rows;
        # the qualified Release flags must also be present on the real link.
        expected_link=["/usr/bin/c++",*release_flags("/usr/bin/c++"),"-Wl,--dependency-file="+str(dep.relative_to(build)),
                       str(obj[0].relative_to(build)),"-o",exe.name,"libflitzfs_core.a","libflitzfs_blake3.a"]+([str(zarchive)] if online else [])
        assert argv==expected_link
        inputs=obj+[build/"libflitzfs_core.a",build/"libflitzfs_blake3.a"]+([zarchive] if online else [])
        explicit=[resolve_from(build,x) for x in argv[1:] if x.endswith((".o",".a"))]
        assert explicit==inputs
        target,tokens=dep_tokens(dep);assert resolve_from(build,target)==exe
        observed=[];project=[]
        for x in tokens:
            p=resolve_from(build,x)
            if p in inputs:project.append(p);observed.append({"kind":"owned-link" if p.is_relative_to(build) else "qualified-Zstd-static",**pathinfo(p)})
            else:assert not p.is_relative_to(build);observed.append({"kind":"system-link",**system(p,"link",t,"")})
        assert project==inputs
        dyn=cmd("readelf-"+arm+"-"+t,["/usr/bin/readelf","-h","-d","-Ws",exe],out_cap=16*1024*1024)
        assert b"ELF64" in dyn and b"Dynamic section" in dyn and b"liblz4.so" not in dyn and b"libzstd.so" not in dyn
        needed=re.findall(rb"^.*\(NEEDED\)\s+Shared library: \[([^\]]+)\]$",dyn,re.M)
        san_needed=[x for x in needed if x.startswith((b"libasan.so",b"libubsan.so"))]
        assert san_needed==([b"libasan.so.8",b"libubsan.so.1"] if profile=="san" else [])
        symbols={line.split()[-1] for line in dyn.decode("utf-8","strict").splitlines()
                 if re.match(r"^\s*[0-9]+:",line) and len(line.split())>=8 and line.split()[-2]!="UND"}
        assert ("ZSTD_versionNumber" in symbols)==online and not any(x.startswith("LZ4_") for x in symbols)
        links.append({"target":t,"executable":pathinfo(exe),"link_text":pathinfo(lp),"dependency":pathinfo(dep),"actual_argv":argv,
                      "ordered_inputs":[pathinfo(p) for p in inputs],"actual_dependencies":observed})
    graph={"configuration":cfg,"actual_compile":records,"archives":archives,"links":links,
           "expected_source":selected,"source_identities":source_before}
    record(out/("build-"+arm+"-graph.json"),graph)
    return build,{r["target"]:P(r["executable"]["path"]) for r in links},graph

assert cmd("cmake-version",[cmake,"--version"]).splitlines()[0]==b"cmake version 4.5.2"
assert cmd("ctest-version",[ctest,"--version"]).splitlines()[0]==b"ctest version 4.5.2"
built={arm:build_profile(arm) for arm in ("off","on")}
assert len(rows)==9
# Own working directory per direct call. No previously produced executable is
# accepted or searched by PATH; both targets came from the true current builds.
direct_root=out/"direct";direct_root.mkdir(mode=0o700)
formats_root=direct_root/"formats";formats_root.mkdir(mode=0o700)
transfer_executables={}
for arm in ("off","on"):
    d=direct_root/arm;d.mkdir(mode=0o700)
    transfer_executables[arm]=(d,built[arm][1][COMPRESSED])
old_mode_args=((),("--read-amplification",),("--retained-read",),("--volume-session-read",),
               ("--volume-session-retained-read",),("--volume-session-compaction-rebind",))
old_whole={};raws={};parsed={};conversions={}
for j,argv0 in enumerate(old_mode_args):
    label="formats-run-"+str(j);cwd=formats_root/label;cwd.mkdir(mode=0o700)
    raw=cmd(label,[built["off"][1][FORMATS],*argv0],cwd)
    assert raw==previous_direct[label];old_whole[label]=mb(raw)
for arm,modes in (("on",("raw-on","automatic-on","convert-raw-on","convert-automatic-on")),
                  ("off",("raw-off","convert-raw-off"))):
    dest,elf=transfer_executables[arm]
    for mode in modes:
        key=arm+"-"+mode;cwd=dest/("run-"+mode);cwd.mkdir(mode=0o700)
        raw=cmd(key,[elf,"--"+mode],cwd);raws[mode]=raw
        assert raw==previous_direct[key];old_whole[key]=mb(raw)
        if mode.startswith("convert-"):conversions[mode]=M.conversion_parse(raw,"automatic" if "automatic" in mode else "raw")
        else:parsed[mode]=M.parse(raw,"automatic" if "automatic" in mode else "raw")
assert len(rows)==21 and len(old_whole)==12 and raws["raw-on"]==raws["raw-off"] and parsed["raw-on"]==parsed["raw-off"]
record(out/"parsed.json",{"same_format":parsed,"conversion":conversions})
# Bind the receipt to uniquely identified actual source call text. Explicit
# source line numbers are recovered from the current admitted source rather
# than copied from an older test layout.
fixture_text=read(source/"tests/test_legacy_migration_compressed.cpp")[0].decode("utf-8","strict")
lines=fixture_text.splitlines()
refusal_calls={
    "nibble":("    require(c>='a' && c<='f');return static_cast<unsigned>(c-'a'+10);",),
    "odd":("    const int second=std::fgetc(stdin);require(second!=EOF && second!='\\n');",),
    "trailing":("  require(!out.empty() && std::fgetc(stdin)==EOF && !std::ferror(stdin));",),
    "checksum":("  require(wire.size()>=160 && wire.size()<=transfer_packet_cap &&",
                "      detail::record_digest(wire.first(wire.size()-32))==field<32>(wire,wire.size()-32));"),
    "mode":("  require(magic(r.take(8),\"FLTZDPR1\") && r.value(4)==1 && r.value(4)==(mode.paged?1U:0U) &&",
            "      r.value(4)==(mode.automatic?1U:0U) && r.value(4)==block_numbers.size());"),
}
refusal_lines={}
for key,fragment in refusal_calls.items():
    hits=[i for i in range(len(lines)-len(fragment)+1) if tuple(lines[i:i+len(fragment)])==fragment]
    assert len(hits)==1;refusal_lines[key]=tuple(range(hits[0]+1,hits[0]+1+len(fragment)))
packet_cap=5*1024*1024
packets={};imports={};refusals={}
for policy in ("raw","automatic"):
    for origin in ("flat","paged"):
        key=policy+"-"+origin
        dest,elf=transfer_executables["on"]
        mode="export-"+key+"-on";label="on-"+mode;cwd=dest/("run-"+mode);cwd.mkdir()
        raw=cmd(label,[elf,"--"+mode],cwd,out_cap=2*packet_cap+1)
        producer=rows[-1]["stdout"];input_path=pathlib.Path(producer["path"])
        assert input_path==logs/(label+".stdout")
        packet=M.checked_packet(raw,origin,policy,conversions,parsed)
        packet["producer_on"]=producer
        if policy=="raw":
            dest,elf=transfer_executables["off"]
            mode="export-"+key+"-off";cwd=dest/("run-"+mode);cwd.mkdir()
            other=cmd("off-"+mode,[elf,"--"+mode],cwd,out_cap=2*packet_cap+1)
            assert raw==other
            assert M.checked_packet(other,origin,policy,conversions,parsed)=={k:v for k,v in packet.items() if k!="producer_on"}
            packet["producer_off"]=rows[-1]["stdout"]
        packets[key]=packet
        for arm in ("on","off"):
            dest,elf=transfer_executables[arm]
            mode="import-"+key+"-"+arm;cwd=dest/("run-"+mode);cwd.mkdir()
            result=cmd(arm+"-"+mode,[elf,"--"+mode],cwd,stdin_path=input_path,stdin_pin=producer)
            checked=M.parse_receiver(result,origin,policy,arm,packet,raws,parsed)
            checked["receipt"]=rows[-1]["stdout"];imports[key+"-"+arm]=checked
        a,b=(imports[key+"-"+arm] for arm in ("on","off"))
        assert a["whole"]["packet"]==b["whole"]["packet"]
        for x,y in zip(a["selected_rows"],b["selected_rows"],strict=True):
            for field in ("block","id","gen","logical","stored","codec","primary","peer","payload","frame"):
                assert x[field]==y[field]
            if y["status"]=="DECODED":assert x["decoded"]==y["decoded"]
        if policy=="raw":
            assert a["cold_panel"]==b["cold_panel"]
        else:assert b["cold_panel"] is None
        record(out/"transfer.json",{"packets":packets,"imports":imports,"packet_custody_refusals":refusals})
assert len(packets)==4 and len(imports)==8 and len(rows)==35

# Separate packet custody negatives, NOT malformed-codec tests. All except
# wrong-mode use exclusively owned immutable synthetic mutations of a genuine
# completed producer, no change to the original or to any selected source image.
raw_path=pathlib.Path(packets["raw-flat"]["producer_on"]["path"])
canonical=raw_path.read_bytes();assert pathinfo(raw_path)==packets["raw-flat"]["producer_on"]
negative_cases=(
    ("invalid-nibble",b"gg\n","import-raw-flat-on",refusal_lines["nibble"]),
    ("odd-nibble",b"0\n","import-raw-flat-on",refusal_lines["odd"]),
    ("trailing-byte",canonical+b"x","import-raw-flat-on",refusal_lines["trailing"]),
    ("wrong-checksum",canonical[:-2]+(b"0" if canonical[-2:-1]!=b"0" else b"1")+b"\n","import-raw-flat-on",refusal_lines["checksum"]),
    ("valid-wrong-policy",None,"import-automatic-flat-on",refusal_lines["mode"]),
    ("valid-wrong-origin",None,"import-raw-paged-on",refusal_lines["mode"]))
for label,mutated,mode,line in negative_cases:
    if mutated is None:path,input_pin=raw_path,packets["raw-flat"]["producer_on"]
    else:
        path=logs/("negative-"+label+".input")
        with path.open("xb") as file:file.write(mutated)
        input_pin=pathinfo(path);assert input_pin["bytes"]==len(mutated) and input_pin["sha256"]==mb(mutated)["sha256"]
    dest,elf=transfer_executables["on"];cwd=dest/("negative-"+label);cwd.mkdir()
    cmd("negative-"+label,[elf,"--"+mode],cwd,stdin_path=path,stdin_pin=input_pin,refusal_line=line)
    refusals[label]={"input":input_pin,"expected_fixture_source_call_lines":line,"receipt":rows[-1]["stderr"],
                     "kind":"private packet custody before lower image/decoder"}
    record(out/"transfer.json",{"packets":packets,"imports":imports,"packet_custody_refusals":refusals})
assert len(rows)==41 and len(refusals)==6
assert pathinfo(raw_path)==packets["raw-flat"]["producer_on"]
assert sum(M.decnum(v["whole"]["direct_ok"]) for v in imports.values())==28
assert sum(M.decnum(v["whole"]["direct_refused"]) for v in imports.values())==4
assert sum(v["cold_panel"] is not None for v in imports.values())==6

assert raws["convert-raw-on"]==raws["convert-raw-off"] and conversions["convert-raw-on"]==conversions["convert-raw-off"]
assert parsed["automatic-on"]["body"]==parsed["raw-on"]["body"]==conversions["convert-raw-on"]["body"]==conversions["convert-automatic-on"]["body"]
for a,b in zip(parsed["raw-on"]["rows"],parsed["automatic-on"]["rows"],strict=True):
    assert (a["storage"],a["phase"])==(b["storage"],b["phase"])
    assert [x["decoded"] for x in a["blocks"].values()]==[x["decoded"] for x in b["blocks"].values()]
for a,b in zip(conversions["convert-raw-on"]["rows"],conversions["convert-automatic-on"]["rows"],strict=True):
    assert (a["origin"],a["phase"])==(b["origin"],b["phase"])
    assert [x["decoded"] for x in a["blocks"].values()]==[x["decoded"] for x in b["blocks"].values()]

# Retain the exact complete raw and all graphs. A qualified two-profile
# result needs the independent strict actual, not a local rerun or guessed
# comparison. Only the exact original received packet and raw streams.
assert not any(tmp.iterdir()) and not any(home.iterdir())
assert source_now()==source_before and pathinfo(planpath)==planid and tools_now()==tools_before
supplier_now();package_now();system_now()
assert old_compile_now()==expected_compile and graph_source_now()==graph_source and prior_probe_now()==prior_probes and strict_proof_now()==strict_before
for k,r in previous_modes.items():assert pin(P(r["path"]),r)==previous_direct[k]
for r in oracle_rows:
    for key in ("stdout","stderr"):pin(P(r[key]["path"]),r[key])
for key in ("graph","observed"):pin(P(oracle[key]["path"]),oracle[key])
for arm,(build,_,graph) in built.items():
    assert qualified_probe_now(build,arm=="on",profile,zinc,zarchive)==graph["configuration"]["qualifiedProbes"]
    for row in graph["actual_compile"]:
        for key in ("object","dependency"):pin(P(row[key]["path"]),row[key])
    for row in graph["archives"]:
        pin(P(row["archive"]["path"]),row["archive"]);assert ar_members(P(row["archive"]["path"]))==[(P(x["path"]).name,meta(x)) for x in row["ordered_members"]]
    for row in graph["links"]:pin(P(row["executable"]["path"]),row["executable"]);pin(P(row["dependency"]["path"]),row["dependency"])
for row in rows:
    assert row["process_group_retired"] is True and row["wrapper_reason"] is None and not row["observer"]
    for key in ("stdout","stderr"):pin(P(row[key]["path"]),row[key])
assert len(rows)==41 and sum(r["rc"]==0 for r in rows)==35 and sum(r["rc"]==1 for r in rows)==6
summary={"schema":"flitzfs-legacy-cross-observed/1","scope":"Private portable actual fixture only",
         "profile":profile,"commit":plan["commit"],"tree":plan["tree"],"source":source_before,"plan":planid,
         "actor":own,"tools":tools_before,"graphs":{arm:pathinfo(out/("build-"+arm+"-graph.json")) for arm in built},
         "priorProbeEvidence":prior_probes,
         "old_whole":old_whole,"commands":rows,"transfer":pathinfo(out/"transfer.json"),
         "counts":{"old_modes":12,"commands":41,"exports":6,"distinct_packets":4,"imports":8,"direct_rows":32,
                   "decoded":28,"zstd_unavailable":4,"whole_restored":6,"whole_storage_failure":2,"custody_refusals":6},
         "raw_pair_equal":True,"product":False,"physical":False,"native":False}
if profile=="san":
    prior=work/"strict";ordinary_dir(prior,True)
    priorid,pr=strict_proof_now();assert (priorid,pr)==strict_before
    assert pr["profile"]=="strict" and pr["commit"]==plan["commit"] and pr["tree"]==plan["tree"] and pr["source"]==source_before
    assert pr["actor"]==own and pr["tools"]==tools_before and pr["counts"]==summary["counts"] and pr["raw_pair_equal"] is True
    assert pr["old_whole"]==old_whole and len(pr["commands"])==41
    old_by_name={r["name"]:r for r in pr["commands"]};assert len(old_by_name)==41 and set(old_by_name)=={r["name"] for r in rows}
    previous_outputs={}
    for name,r in old_by_name.items():
        assert r["process_group_retired"] is True and r["wrapper_reason"] is None and not r["observer"]
        for key in ("stdout","stderr"):
            p=P(r[key]["path"]);assert p==prior/"logs"/(name+"."+key);pin(p,r[key])
        previous_outputs[name]=r
    for r in rows:
        priorrow=previous_outputs[r["name"]]
        assert priorrow["rc"]==r["rc"]
        if r["name"] in old_whole or "-export-" in r["name"] or "-import-" in r["name"] or r["name"].startswith("negative-"):
            for key in ("stdout","stderr"):assert pin(P(priorrow[key]["path"]),priorrow[key])==pin(P(r[key]["path"]),r[key])
    summary["strict_pair"]={"strict_summary":priorid,"strict_plan":plan["strictProof"]["plan"],"all_twelve_old_raw":True,"all_transfer_raw_equal":True,"separate_builds":True}
record(out/"summary.json",summary)
print("LEGACY_CODEC_CROSS_ACTUAL profile="+profile+" fresh_TUs=115 commands=41 old_whole=12 export=6 packets=4 import=8 direct_rows=32 decoded=28 zstd_unavailable=4 whole_restored=6 whole_storage_failure=2 custody_refusals=6 raw_ON_OFF_exact=YES product=NO physical=NO native=NO",flush=True)
