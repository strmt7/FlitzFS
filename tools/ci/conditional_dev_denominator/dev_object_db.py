"""Original development target DB selector; no compiler/filesystem/runtime/provider."""
import collections
import hashlib
import json
import re
import shlex
MIB=1024*1024
_PART=re.compile(r"[A-Za-z0-9._-]{1,200}\Z")
class Refuse(ValueError):
    pass
def need(ok,why):
    if not ok:
        raise Refuse(why)
def pin(b):
    frame=b"blob "+str(len(b)).encode("ascii")+b"\0"+b
    return [len(b),hashlib.sha256(b).hexdigest(),hashlib.sha1(frame,usedforsecurity=False).hexdigest(),hashlib.sha256(frame).hexdigest()]
def wire(v):
    return json.dumps(v,ensure_ascii=True,sort_keys=True,separators=(",",":"),allow_nan=False).encode("ascii")+b"\n"
def load(raw):
    def pairs(xs):
        out={}
        for k,v in xs:
            need(k not in out,"json-duplicate")
            out[k]=v
        return out
    def invalid(_):
        raise Refuse("json-nonfinite")
    try:return json.loads(raw,object_pairs_hook=pairs,parse_constant=invalid)
    except (ValueError,TypeError,UnicodeError,RecursionError) as err:
        if isinstance(err,Refuse):raise
        raise Refuse("db-json") from None
def abs_ok(path):
    return (type(path) is str and path.isascii() and 1<len(path)<=4096 and path.startswith("/")
            and all(_PART.fullmatch(x) is not None and x not in (".","..") for x in path[1:].split("/")))
def compiler_path_ok(path):
    # Only the two original C++ driver basenames may contain '+'. The
    # remainder still uses the strict unchanged ordinary absolute grammar.
    if abs_ok(path):
        return True
    if type(path) is not str or len(path)>4096 or not path.isascii():
        return False
    parent,sep,basename=path.rpartition("/")
    return sep=="/" and basename in ("clang++","clang++-22") and abs_ok(parent)
def distinct(root,build):
    need(abs_ok(root) and abs_ok(build) and root!=build and
         not root.startswith(build+"/") and not build.startswith(root+"/"),"db-roots")
def selected(mode,root,build):
    distinct(root,build)
    need(type(mode) is str and mode in ("clean-dev","compat-read","compat-migrate"),"db-mode")
    if mode=="clean-dev":
        target="flitzfs_clean_file_dev";tu="src/clean_file_dev_linux.cpp";source_dir=root+"/clean_product"
        includes=[root+"/src"];flags=["-std=c++20","-Wall","-Wextra","-Wpedantic","-Werror","-Wconversion","-Wsign-conversion","-Wshadow"]
    else:
        target="flitzfs_compat_fixture";tu="tools/dev/packed_inode_compatibility.cpp";source_dir=root+"/tools/dev/compatibility"
        includes=[root+"/tests",root+"/include"];flags=["-std=gnu++20"]
        if mode=="compat-migrate":flags.insert(0,"-DFLITZFS_COMPAT_MIGRATE")
    flags+=["-fprofile-instr-generate","-fcoverage-mapping","-O1"]
    src=root+"/"+tu
    need(not src.startswith(source_dir+"/") and not src.startswith(build+"/"),"db-external-source")
    # CMake v4.5.[12] identical primary GetRelativeSourceFileName returns
    # absolute for a source outside top-level source/build. SafeObjectFileName
    # strips leading slash, replaces ../, colon and spaces; none latter admitted.
    out="CMakeFiles/"+target+".dir/"+src[1:]+".o"
    need(len(build+"/"+out)<=512,"db-output-cap")
    return {"target":target,"tu":tu,"src":src,"output":out,"source_dir":source_dir,"includes":includes,"flags":flags}
def vectors(argv,r,cxx_paths,build):
    need(type(cxx_paths) is tuple and 1<=len(cxx_paths)<=2 and all(compiler_path_ok(x) for x in cxx_paths)
         and len(set(cxx_paths))==len(cxx_paths),"db-compiler")
    need(type(argv) is list and 6<=len(argv)<=64 and all(type(x) is str and 0<len(x)<=16384 for x in argv) and
         argv[0] in cxx_paths and argv[-4:]==["-o",r["output"],"-c",r["src"]],"db-argv")
    flags=[];includes=[];opts=argv[1:-4];i=0
    while i<len(opts):
        t=opts[i];i+=1
        if t=="-I":
            need(i<len(opts),"db-includes");includes.append(opts[i]);i+=1
        elif t.startswith("-I"):
            need(len(t)>2,"db-includes");includes.append(t[2:])
        else:flags.append(t)
    need(includes==r["includes"],"db-includes")
    need(collections.Counter(flags)==collections.Counter(r["flags"]),"db-flags")
    return {"target":r["target"],"tu":r["tu"],"output":r["output"],"argv":argv,"argvPin4":pin(wire(argv)),
            "flagsPin4":pin(wire(flags)),"includesPin4":pin(wire(includes))}
def compile_db(raw,root,build,mode,cxx_paths):
    r=selected(mode,root,build);need(type(raw)is bytes and 0<len(raw)<=32*MIB,"db-cap")
    doc=load(raw);need(type(doc)is list and 0<len(doc)<=20000,"db-roster")
    want=build+"/"+r["output"];found=None;outputs=set()
    for row in doc:
        need(type(row)is dict and set(row)=={"directory","command","file","output"} and
            all(type(x)is str and 0<len(x)<=16384 and x.isascii() and not any(c in x for c in "\x00\r\n")for x in row.values()),"db-fields")
        out=row["output"];need(out not in outputs,"db-duplicate");outputs.add(out)
        if out!=want:
            need(("CMakeFiles/"+r["target"]+".dir")not in out and row["file"].split("/")[-1]!=r["tu"].split("/")[-1],"db-foreign-selected")
            continue
        need(row["directory"]==build and row["file"]==r["src"],"db-source")
        try:argv=shlex.split(row["command"],posix=True)
        except ValueError:raise Refuse("db-argv") from None
        found=vectors(argv,r,cxx_paths,build)
        need(out==build+"/"+argv[-3],"db-output")
    need(found is not None,"db-missing")
    return found,len(doc)
def object_vector(entry,root,build,private,mode,cxx_paths):
    distinct(root,private);distinct(build,private)
    r=selected(mode,root,build)
    need(type(entry)is dict and "argv"in entry,"vector-fields")
    fresh=vectors(entry["argv"],r,cxx_paths,build)
    need(type(entry)is dict and wire(entry)==wire(fresh),"vector-rejoin")
    a=entry["argv"];obj=private+"/compiled.o";dep=private+"/compiled.d"
    return [*a[:-4],"-MMD","-MF",dep,"-MT",obj,"-o",obj,"-c",a[-1]]
