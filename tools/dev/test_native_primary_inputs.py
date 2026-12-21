"""Independent-shaped offline fixture; only Git source bytes are genuine.

Synthetic CMake/tlog data exercises the real artifact readers. No compiler,
CodeQL, source modifications outside owned temp, network, or provider activity.
The caller supplies immutable Git blob bytes; Git itself runs only in the test
harness around this file, not in the production witness.
"""
import contextlib
import copy
import json
from pathlib import Path
import tempfile
from io import StringIO

def suite(module, parent, get_blob):
    checked=[]
    def ok(name,cond):
        if not cond:
            raise AssertionError(name)
        checked.append(name)
    for argv in (["--out-of-scope","DO-NOT-REPEAT-FIXTURE"],["--source","DO-NOT-REPEAT-FIXTURE"],
                 ["--bui","DO-NOT-REPEAT-FIXTURE","--source","fixture"]):
        stdout,stderr=StringIO(),StringIO()
        with contextlib.redirect_stdout(stdout),contextlib.redirect_stderr(stderr):
            result=module.main(argv)
        msg=json.loads(stdout.getvalue())
        ok("sanitized-command-line-"+str(len(checked)),result==7 and not stderr.getvalue()
           and "DO-NOT-REPEAT-FIXTURE" not in stdout.getvalue() and msg["reason"]=="invalid-arguments"
           and msg["finding_count"] is None and msg["release_authorized"] is False)
    with tempfile.TemporaryDirectory(dir=parent,prefix="witness-shape-") as raw:
        base=Path(raw)
        source,build=base/"source",base/"build"
        source.mkdir(); build.mkdir()
        reply=build/".cmake"/"api"/"v1"/"reply"
        reply.mkdir(parents=True)
        recipe=module.RECIPE
        targets=recipe["targets"]
        def mk(path,data):
            path.parent.mkdir(parents=True,exist_ok=True)
            path.write_bytes(data)
        def js(path,value):
            mk(path,json.dumps(value,sort_keys=True).encode("utf-8"))
        for path, pair in {
            "CMakeLists.txt":recipe["cmake"],
            **{name:pair for paths in targets.values() for name,pair in paths.items()}
        }.items():
            mk(source/path,get_blob(pair[0]))
        ids={k:k+"::fixture-id" for k in (*targets,"ZERO_CHECK")}
        chain={"flitzfs":["flitzfs_core"],"flitzfs_volume_app_core":["flitzfs_memory_volume","flitzfs_windows_maintenance"],
               "flitzfs_core":["flitzfs_blake3"],"flitzfs_memory_volume":["flitzfs_core"],
               "flitzfs_windows_maintenance":["flitzfs_core"],"flitzfs_blake3":[]}
        detail_paths={}
        detail_docs={}
        log_paths={}
        def log(name, rows):
            mk(log_paths[name],("\r\n".join(rows)+"\r\n").encode("utf-16"))
        for name,source_paths in targets.items():
            body={"id":ids[name],"name":name,"type":"EXECUTABLE" if name=="flitzfs" else "STATIC_LIBRARY",
                  "paths":{"build":"."},"dependencies":[{"id":ids[x]} for x in (*chain[name],"ZERO_CHECK")],
                  "compileGroups":[{"language":"C"},{"language":"CXX"}],
                  "sources":[{"path":p,"compileGroupIndex":0 if p.endswith(".c") else 1} for p in source_paths]}
            detail_paths[name]=reply/("target-"+name+".json")
            detail_docs[name]=body
            js(detail_paths[name],body)
            log_paths[name]=build/(name+".dir")/"Release"/(name+".tlog")/"CL.command.1.tlog"
            log(name,[l for p in source_paths for l in ("^"+str(source/p),"/c /O2 <fixture command>")])
        zero=reply/"target-ZERO_CHECK.json"
        js(zero,{"id":ids["ZERO_CHECK"],"name":"ZERO_CHECK","type":"UTILITY"})
        cache=build/"CMakeCache.txt"
        cache_lines=["CMAKE_GENERATOR:INTERNAL="+module.GENERATOR,"CMAKE_GENERATOR_PLATFORM:INTERNAL=x64",
                     "FLITZFS_BUILD_VOLUME_APP:BOOL=ON","FLITZFS_INSTALLED_AMD_PACKAGE_DIR:PATH=",
                     "FLITZFS_WINFSP_SDK:PATH=",*(k+":BOOL=OFF" for k in module.CONFIG_OFF)]
        mk(cache,("\r\n".join(cache_lines)+"\r\n").encode())
        def cc(lang,compiler,version):
            return ('set(CMAKE_'+lang+'_COMPILER_ID "'+compiler+'")\n'
                    'set(CMAKE_'+lang+'_COMPILER_VERSION "'+version+'")\n').encode()
        desc=build/"CMakeFiles"/"4.5.2"
        mk(desc/"CMakeCCompiler.cmake",cc("C","MSVC","19.52.37032.0"))
        mk(desc/"CMakeCXXCompiler.cmake",cc("CXX","MSVC","19.52.37032.0"))
        idx=reply/"index-ordinary.json"
        ix={"reply":{"codemodel-v2":{"jsonFile":"codemodel-exact.json"}},
            "cmake":{"generator":{"name":module.GENERATOR,"multiConfig":True},"version":{"major":4,"minor":5,"patch":2}}}
        js(idx,ix)
        model=reply/"codemodel-exact.json"
        cm={"kind":"codemodel","version":{"major":2,"minor":9},"paths":{"source":str(source),"build":str(build)},
            "configurations":[{"name":"Release","targets":[{"id":v,"name":k,"jsonFile":"target-"+k+".json"} for k,v in ids.items()]}]}
        js(model,cm)
        def valid():
            return module.verify(source,build,recipe)
        first=valid()
        ok("full-exact-58-byte-corpus",first["target_primary_counts"]=={k:len(v) for k,v in targets.items()}
           and first["unique_primary_files"]==58 and first["baseline_commit_expectation"]==module.HEAD)
        ok("not-codeql-or-release",first["scanner"]=="not-run" and first["finding_count"] is None
           and first["include_flag_coverage"]=="unassessed" and not first["compiler_job_attested"]
           and not first["source_checkout_attested"] and not first["release_authorized"])
        ok("no-host-path-or-command",str(base) not in json.dumps(first) and "fixture command" not in json.dumps(first))
        def failure(name, reason):
            try:
                valid()
            except module.Hold as err:
                ok(name,str(err)==reason)
            else:
                raise AssertionError(name)
        @contextlib.contextmanager
        def replaced(path, data):
            old=path.read_bytes()
            try:
                path.write_bytes(data)
                yield
            finally:
                path.write_bytes(old)
        def json_replace(path,val):
            return replaced(path,json.dumps(val).encode())
        wrong=copy.deepcopy(ix);wrong["cmake"]["version"]["patch"]=1
        with json_replace(idx,wrong): failure("wrong-cmake-patch","generator-identity")
        wrong=copy.deepcopy(ix);wrong["reply"]["codemodel-v2"]["jsonFile"]="../codemodel-exact.json"
        with json_replace(idx,wrong): failure("reply-traversal","relative-path")
        text=cache.read_bytes()
        with replaced(cache,text.replace(b"INTERNAL=x64",b"INTERNAL=Win32")):
            failure("wrong-target-platform","generator-platform")
        with replaced(cache,text.replace(b"FLITZFS_WITH_ZSTD:BOOL=OFF",b"FLITZFS_WITH_ZSTD:BOOL=ON")):
            failure("unsupported-optional-codec","profile-switches")
        with replaced(cache,text+b"FLITZFS_BUILD_TESTS:BOOL=OFF\n"):
            failure("duplicate-cache-key","cache-shape")
        with replaced(desc/"CMakeCCompiler.cmake",cc("C","Clang","19.52.37032.0")):
            failure("wrong-C-compiler","compiler-descriptor")
        with replaced(desc/"CMakeCXXCompiler.cmake",cc("CXX","MSVC","19.51.0.0")):
            failure("mismatched-C-and-CXX","compiler-version-mismatch")
        wrong=copy.deepcopy(cm);wrong["paths"]["source"]=str(build)
        with json_replace(model,wrong): failure("wrong-owned-source-root","codemodel-root")
        with replaced(model,b'{"kind":"c","kind":"codemodel"}'): failure("duplicate-json-key","duplicate-json-key")
        k="flitzfs_core"
        for label, fn, reason in [
            ("missing-new-primary",lambda y:y["sources"].remove(next(x for x in y["sources"]
                 if x["path"]=="src/ordinary_inspection.cpp")),"expected-target-source-plan"),
            ("extra-primary",lambda y:y["sources"].append({"path":"src/unexpected.cpp","compileGroupIndex":1}),
                 "expected-target-source-plan"),
            ("duplicate-planned-primary",lambda y:y["sources"].append(y["sources"][0]),"compiled-input-shape"),
            ("negative-group-index",lambda y:y["sources"][0].update(compileGroupIndex=-1),"compile-group-index"),
            ("boolean-group-index",lambda y:y["sources"][0].update(compileGroupIndex=True),"compile-group-index"),
            ("generated-primary",lambda y:y["sources"][0].update(isGenerated=True),"compiled-input-shape"),
            ("wrong-CXX-group",lambda y:y["sources"][0].update(compileGroupIndex=0),"compiled-input-shape")]:
            altered=copy.deepcopy(detail_docs[k]);fn(altered)
            with json_replace(detail_paths[k],altered):failure(label,reason)
        altered=copy.deepcopy(detail_docs["flitzfs"])
        altered["type"]="UTILITY"
        with json_replace(detail_paths["flitzfs"],altered):
            failure("non-executable-cli-target","expected-target-type")
        with replaced(cache,text+b"BUILD_SHARED_LIBS:BOOL=ON\n"):
            failure("unknown-shared-library-profile","shared-library-profile")
        altered=copy.deepcopy(detail_docs["flitzfs_volume_app_core"])
        altered["dependencies"]=[x for x in altered["dependencies"] if "maintenance" not in x["id"]]
        with json_replace(detail_paths["flitzfs_volume_app_core"],altered):
            failure("required-role-not-in-closure","target-closure")
        with json_replace(zero,{"id":ids["ZERO_CHECK"],"name":"ZERO_CHECK","type":"EXECUTABLE"}):
            failure("unexpected-utility-type","unexpected-utility")
        material=source/"src"/"ordinary_inspection.cpp"
        with replaced(material,material.read_bytes()+b"\n"):failure("altered-tracked-source-bytes","source-bytes")
        lp=log_paths["flitzfs"]
        full=lp.read_bytes()
        p=source/next(iter(targets["flitzfs"]))
        for label, txt, reason in [
            ("foreign-compiler-primary","^"+str(base/"manifest.txt")+"\n/c\n","compiler-input-scope"),
            ("duplicate-native-replay",full.decode("utf-16")*2,"compiler-input-scope"),
            ("orphan-native-command","/c <fixture>\n","compiler-log-orphan"),
            ("truncated-native-record","^"+str(p)+"\n","compiler-input-mismatch")]:
            with replaced(lp,txt.encode("utf-16")):failure(label,reason)
        with replaced(lp,b"^ascii\n/c\n"):failure("unknown-tlog-encoding","compiler-log-encoding")
        lp.unlink();lp.symlink_to(material)
        failure("reparse-or-symlink-rejected","file-kind")
        lp.unlink();mk(lp,full)
        ok("recovered-is-same-data-evidence",valid()==first)
    ok("only-owned-fixture-gone",not base.exists())
    return checked

def fixture_main(argv=None):
    """Run only the synthetic compile-metadata fixture on POSIX."""
    import argparse
    import hashlib
    import os
    import stat
    import sys
    import types

    class PrivateParser(argparse.ArgumentParser):
        def error(self, _message):
            raise ValueError("fixture-arguments")

    try:
        parser=PrivateParser(prog="test-native-primary-inputs",allow_abbrev=False,description=fixture_main.__doc__)
        parser.add_argument("--source-fixture",type=Path,required=True)
        parser.add_argument("--scratch-parent",type=Path,required=True)
        args=parser.parse_args(argv)
        if os.name!="posix":
            raise ValueError("posix-fixture-only")
        script=Path(__file__).absolute().with_name("inspect_native_primary_inputs.py")
        with script.open("rb") as stream:
            claimed=script.stat(follow_symlinks=False)
            held=os.fstat(stream.fileno())
            if not (stat.S_ISREG(claimed.st_mode) and stat.S_ISREG(held.st_mode)
                    and (claimed.st_dev,claimed.st_ino)==(held.st_dev,held.st_ino)
                    and 0<held.st_size<=131072):
                raise ValueError("fixture-tool-role")
            code=stream.read(131073)
        if hashlib.sha256(code).hexdigest()!=PIN:
            raise ValueError("fixture-tool-pin")
        module=types.ModuleType("native_primary_witness_fixture_module")
        sys.modules[module.__name__]=module
        exec(compile(code,"verified witness bytes","exec"),module.__dict__)
        physical=module.rooted(args.source_fixture)
        scratch=module.rooted(args.scratch_parent)
        module.need(not scratch.is_relative_to(physical) and not physical.is_relative_to(scratch),
                    "fixture-roots-overlap")
        items={g:(p,sha) for p,(g,sha) in {"CMakeLists.txt":module.RECIPE["cmake"],
                **{path:pair for paths in module.RECIPE["targets"].values() for path,pair in paths.items()}}.items()}
        module.need(len(items)==59,"fixture-material-roster")
        def get_blob(g):
            path,sha=items[g]
            raw=module.exact_artifact(physical,module.safe_parts(path),8*1024*1024)
            module.need(module.h(raw)==sha and module.gh(raw)==g,"fixture-source-material")
            return raw
        passed=suite(module,scratch,get_blob)
        if len(passed)!=35:
            raise ValueError("fixture-control-count")
        print(json.dumps({"controls":len(passed),"pass":True,"provenance":"real-source/synthetic-cmake-and-msvc-records",
                          "native_build":False,"scanner_run":False},separators=(",",":")))
        return 0
    except (OSError,ValueError,TypeError,KeyError,AttributeError,RuntimeError,AssertionError,RecursionError):
        print('{"controls":null,"pass":false,"evidence":"fixture-held","native_build":false,"scanner_run":false}')
        return 7

PIN = "29bd354b611310c85afe1460e53cc86ddaf61581c7d6761cfeaed454a9a08df4"

if __name__=="__main__":
    raise SystemExit(fixture_main())
