#!/usr/bin/env python3
"""Build exact Zstandard/LZ4 sources in bounded private Linux fixtures."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import resource
import shlex
import shutil
import subprocess
import sys

PINS={"zstd":"916e8e70b33317d469a41ee837e47317807815c8",
      "lz4":"36f36d0f3e59668936da3d2b3a48e85cd1613062"}
HEADERS = {"zstd": ("zstd.h", "zstd_errors.h"), "lz4": ("lz4.h",)}
MATERIALS_SCHEMA = "flitzfs.linux-codec-materials.v1"

def sha256(path):
    digest = hashlib.sha256()
    with path.open("rb") as file:
        for block in iter(lambda: file.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()

def file_identity(path):
    return {"path": str(path), "sha256": sha256(path)}

def read_cmake_cache(build):
    cache = {}
    for line in (build / "CMakeCache.txt").read_text(encoding="utf-8").splitlines():
        if not line or line.startswith(("#", "//")):
            continue
        key, separator, value = line.partition("=")
        name, typed, _ = key.partition(":")
        if separator and typed:
            cache[name] = value
    return cache

def read_cmake_reply(build, kind):
    reply_dir = build / ".cmake/api/v1/reply"
    indexes = list(reply_dir.glob("index-*.json"))
    if len(indexes) != 1:
        raise RuntimeError(f"expected a current CMake File API index in {build}")
    index = json.loads(indexes[0].read_text(encoding="utf-8"))
    return reply_dir, json.loads((reply_dir / index["reply"][kind]["jsonFile"]).read_text(encoding="utf-8"))

def cmake_identity(build, cache, options):
    _, reply = read_cmake_reply(build, "toolchains-v1")
    compilers = {}
    for toolchain in reply["toolchains"]:
        compiler = toolchain["compiler"]
        identity = {key: compiler[key] for key in ("id", "version", "target", "commandFragment") if key in compiler}
        identity.update(file_identity(Path(compiler["path"])))
        compilers[toolchain["language"]] = identity
    tools = {}
    for key in ("CMAKE_COMMAND", "CMAKE_MAKE_PROGRAM", "CMAKE_AR", "CMAKE_RANLIB", "CMAKE_LINKER"):
        if cache.get(key):
            tools[key] = file_identity(Path(cache[key]))
    config = cache["CMAKE_BUILD_TYPE"]
    flag_keys = ("CMAKE_C_FLAGS", "CMAKE_CXX_FLAGS", "CMAKE_ASM_FLAGS",
                 "CMAKE_EXE_LINKER_FLAGS", "CMAKE_STATIC_LINKER_FLAGS")
    keys = ("CMAKE_BUILD_TYPE", "CMAKE_GENERATOR", "CMAKE_TOOLCHAIN_FILE", "CMAKE_SYSROOT",
            "CMAKE_C_COMPILER_LAUNCHER", "CMAKE_CXX_COMPILER_LAUNCHER", "CMAKE_ASM_COMPILER_LAUNCHER",
            *flag_keys, *(key + "_" + config.upper() for key in flag_keys), *options)
    return {"cache": file_identity(build / "CMakeCache.txt"),
            "selections": {key: cache[key] for key in keys if key in cache},
            "compilers": compilers, "tools": tools}

def verify_codec_materials(codecs):
    for codec, headers in HEADERS.items():
        material = codecs[codec]
        for item in (material["archive"], *(material["headers"][header] for header in headers)):
            path = Path(item["path"])
            if sha256(path) != item["sha256"]:
                raise RuntimeError(f"codec material SHA-256 differs: {path}")

def portable_build_provenance(binary, receipt):
    receipt_bytes = receipt.read_bytes()
    materials = json.loads(receipt_bytes)
    if (materials.get("schema") != MATERIALS_SCHEMA or materials.get("source_commits") != PINS
            or materials.get("sanitized") is not False):
        raise RuntimeError("expected a pinned Release Linux codec materials receipt")
    codecs = materials["codecs"]
    verify_codec_materials(codecs)

    build = binary.parent
    cache = read_cmake_cache(build)
    required = ("FLITZFS_PORTABLE_CPU", "FLITZFS_WITH_ZSTD", "FLITZFS_WITH_LZ4",
                "FLITZFS_REQUIRE_ZSTD", "FLITZFS_REQUIRE_LZ4")
    if (cache.get("CMAKE_PROJECT_NAME") != "FlitzFS" or cache.get("CMAKE_BUILD_TYPE") != "Release"
            or any(cache.get(key) != "ON" for key in required)
            or cache.get("FLITZFS_LZ4_BASE_LINKS") != "1"):
        raise RuntimeError("expected a native-codec portable FlitzFS Release configuration")
    reply_dir, model = read_cmake_reply(build, "codemodel-v2")
    config, = model["configurations"]
    targets = {target["name"]: target["jsonFile"] for target in config["targets"]}
    cli_json = reply_dir / targets["flitzfs"]
    cli = json.loads(cli_json.read_text(encoding="utf-8"))
    core_json = reply_dir / targets["flitzfs_core"]
    core = json.loads(core_json.read_text(encoding="utf-8"))
    if cli["type"] != "EXECUTABLE" or config["name"] != "Release" or not any(
        (build / entry["path"]).resolve() == binary for entry in cli["artifacts"]
    ):
        raise RuntimeError("CMake Release executable selection differs")
    fragments = cli["link"]["commandFragments"]
    libraries = {(build / word).resolve() for entry in fragments if entry["role"] == "libraries"
                 for word in shlex.split(entry["fragment"]) if not word.startswith("-")}
    include_dirs = {Path(item["path"]).resolve() for group in core["compileGroups"]
                    for item in group.get("includes", ())}
    selections = list(required)
    for codec, header_names in HEADERS.items():
        material = codecs[codec]
        archive_key = f"FLITZFS_{codec.upper()}_LIBRARY"
        include_key = f"FLITZFS_{codec.upper()}_INCLUDE"
        archive = Path(cache[archive_key]).resolve()
        include = Path(cache[include_key]).resolve()
        if (archive != Path(material["archive"]["path"]).resolve() or archive not in libraries
                or include not in include_dirs or any(
                    (include / header).resolve() != Path(material["headers"][header]["path"]).resolve()
                    for header in header_names
                )):
            raise RuntimeError(f"effective CMake inputs differ for {codec}")
        selections.extend((archive_key, include_key))
    selections.extend(("FLITZFS_CPU_SIMD", "FLITZFS_BUILD_TESTS", "FLITZFS_REGISTER_INTEGRATION_FIXTURES",
                       "FLITZFS_STORE_ZSTD_LINKS", "FLITZFS_STORE_SEQUENCE_API_LINKS",
                       "FLITZFS_LZ4_BASE_LINKS", "FLITZFS_LZ4_PROBE_FINGERPRINT", "BUILD_SHARED_LIBS"))
    return {
        "materials_receipt": {"path": str(receipt), "sha256": hashlib.sha256(receipt_bytes).hexdigest()},
        "materials_commit": materials["commit"],
        "source_commits": materials["source_commits"],
        "codecs": codecs,
        "flitzfs_cmake": cmake_identity(build, cache, selections),
        "generated_link": {"language": cli["link"]["language"], "fragments": fragments,
                           "cli_target": file_identity(cli_json), "core_target": file_identity(core_json)},
        "scope": "CMake-generated link and include selections, with archive and selected header bytes "
                 "checked before and after the runtime checks. Linker member extraction was not traced.",
    }

def run(args,seconds=60):
    return subprocess.run(args,check=True,timeout=seconds,capture_output=False)

def revision(source):
    return subprocess.run(["git","-C",str(source),"rev-parse","HEAD"],check=True,
        capture_output=True,text=True,timeout=5).stdout.strip()

def source_clean(source,pin):
    head=revision(source)
    if head!=pin:
        raise RuntimeError("native codec source identity differs")
    subprocess.run(["git","-C",str(source),"diff","--exit-code","HEAD","--"],
        check=True,timeout=5,capture_output=True)
    # Both upstream builds glob source files, including untracked files.
    if subprocess.check_output(["git", "-C", str(source), "ls-files", "--others"], timeout=5):
        raise RuntimeError("native codec source has files outside the pinned commit")
    return head

def cap_resource(kind,budget):
    for limit in resource.getrlimit(kind):
        if limit!=resource.RLIM_INFINITY:
            budget=min(budget,limit)
    resource.setrlimit(kind,(budget,budget))

def main():
    if sys.platform!="linux":
        raise RuntimeError("native source codec build uses Linux-specific tooling")
    cap_resource(resource.RLIMIT_AS,4*1024**3)
    cap_resource(resource.RLIMIT_CPU,300)
    cap_resource(resource.RLIMIT_CORE,0)
    cap_resource(resource.RLIMIT_FSIZE,512*1024**2)
    parser=argparse.ArgumentParser();parser.add_argument("--sanitize",action="store_true");args=parser.parse_args()
    root=Path(__file__).resolve().parents[2];output=root/".ci-deps/linux-codecs"
    commit=revision(root)
    if shutil.disk_usage(root).free<3*1024**3:
        raise RuntimeError("native codec build requires 3 GiB free headroom")
    output.mkdir(exist_ok=False)
    build_type="Debug" if args.sanitize else "Release"
    flags=["-DCMAKE_BUILD_TYPE="+build_type]
    if args.sanitize:
        flags+=["-DCMAKE_C_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer -O1 -g",
                "-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer -O1 -g",
                "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined"]
    libraries={}
    materials={}
    for codec in ("zstd","lz4"):
        source=root/".ci-deps"/codec;source_clean(source,PINS[codec])
        build=output/(codec+"-build")
        options=(["-DZSTD_BUILD_PROGRAMS=OFF","-DZSTD_BUILD_TESTS=OFF","-DZSTD_BUILD_SHARED=OFF",
                  "-DZSTD_BUILD_STATIC=ON","-DZSTD_MULTITHREAD_SUPPORT=OFF",
                  "-DZSTD_LEGACY_SUPPORT=ON","-DZSTD_LEGACY_LEVEL=5"] if codec=="zstd" else
                 ["-DBUILD_SHARED_LIBS=OFF","-DBUILD_STATIC_LIBS=ON","-DLZ4_BUILD_CLI=OFF",
                  "-DLZ4_BUILD_LEGACY_LZ4C=OFF","-DLZ4_BUILD_MULTITHREAD=OFF",
                  "-DLZ4_STATIC_MULTITHREAD=OFF","-DLZ4_BUNDLED_MODE=ON"])
        target="libzstd_static" if codec=="zstd" else "lz4_static"
        library="libzstd.a" if codec=="zstd" else "liblz4.a"
        query = build / ".cmake/api/v1/query"
        query.mkdir(parents=True)
        (query / "toolchains-v1").touch(exist_ok=False)
        run(["cmake","-S",str(source/"build/cmake"),"-B",str(build),*flags,*options])
        run(["cmake","--build",str(build),"--config",build_type,"--target",target,"--parallel","2"],180)
        found=list(build.rglob(library))
        if len(found)!=1:
            raise RuntimeError("expected one source-pinned static codec library")
        libraries[codec]=str(found[0]);source_clean(source,PINS[codec])
        options_used = [option[2:].split("=", 1)[0] for option in options]
        materials[codec] = {
            "archive": file_identity(found[0]),
            "headers": {name: file_identity(source / "lib" / name) for name in HEADERS[codec]},
            "cmake": cmake_identity(build, read_cmake_cache(build), options_used),
        }
    cache=output/"codec-cache.cmake"
    with cache.open("x",encoding="utf-8") as file:
        for codec,variable in (("zstd","ZSTD"),("lz4","LZ4")):
            for suffix,path,typ in (("INCLUDE",str(root/".ci-deps"/codec/"lib"),"PATH"),
                                    ("LIBRARY",libraries[codec],"FILEPATH")):
                if "]==]" in path or "\n" in path:
                    raise RuntimeError("invalid cache path")
                file.write("set(FLITZFS_"+variable+"_"+suffix+" [==["+path+"]==] CACHE "+typ+" \"\" FORCE)\n")
    if github_env:=os.environ.get("GITHUB_ENV"):
        with Path(github_env).open("a",encoding="utf-8") as file:
            file.write("FLITZFS_CODEC_CACHE="+str(cache)+"\n")
    summary=dict(experimental=True,commit=commit,source_commits=PINS,
        libraries=libraries,sanitized=args.sanitize,cache=str(cache),parallel_workers=2)
    receipt=output/"build-receipt.json"
    with receipt.open("x",encoding="utf-8") as file:
        json.dump({**summary, "schema": MATERIALS_SCHEMA, "codecs": materials},file,indent=2)
        file.write("\n")
    print(json.dumps({**summary, "materials_receipt": str(receipt)}))
if __name__=="__main__":
    main()
