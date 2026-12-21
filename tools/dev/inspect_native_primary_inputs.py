"""Read exact, trusted FlitzFS Windows driver-free native input evidence.

No compiler, Git, CodeQL, network, workflow or provider is invoked. This is a
prior-baseline reader: keep these tool bytes outside the separately admitted,
quiescent detached 59c97b85 source/build after its Job retired. It cannot certify
a newer or instrumented checkout or infer its exact Git identity from bytes.
This tool checks recorded primary-input consistency, not scanner or release
health, include/flag closure, process identity, or provenance of supplied logs.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import stat

HEAD = "59c97b8589ed51b8d9bcdf46574daa75e23c0988"
TREE = "2cf05e51abcb71900419ba1b8e3f99332b89b87d"
GENERATOR = "Visual Studio 18 2026"
START = ("flitzfs", "flitzfs_volume_app_core")
EXPECTED = ("flitzfs", "flitzfs_blake3", "flitzfs_core", "flitzfs_memory_volume",
            "flitzfs_volume_app_core", "flitzfs_windows_maintenance")
CONFIG_OFF = ("FLITZFS_WITH_LZ4", "FLITZFS_WITH_ZSTD", "FLITZFS_CPU_SIMD",
              "FLITZFS_BUILD_WINFSP", "FLITZFS_BUILD_EXPLORER_APP",
              "FLITZFS_BUILD_HIP_ROUTE_PROBE", "FLITZFS_BUILD_TESTS")
GOOD_ROLES = {".c": "C", ".cpp": "CXX"}
PATH_PART = re.compile(r"[A-Za-z0-9._-]{1,140}", re.ASCII)
MODE = "flitzfs-driver-free-cli-and-volume-app-core-msvc-x64-release"

class Hold(ValueError):
    """Fixed, safe reason for refusing to qualify recorded data."""

def need(value, reason):
    if not value:
        raise Hold(reason)

def h(data):
    return hashlib.sha256(data).hexdigest()

def gh(data):
    return hashlib.sha1(f"blob {len(data)}\0".encode("ascii") + data).hexdigest()

def safe_parts(value, allow_dot=False):
    if allow_dot and value == ".":
        return ()
    need(type(value) is str and 0 < len(value) <= 400, "relative-path")
    parts = value.split("/")
    need(all(p not in (".", "..") and PATH_PART.fullmatch(p) and not p.endswith(".")
             for p in parts), "relative-path")
    return tuple(parts)

def pairs(items):
    result = {}
    for key, value in items:
        need(key not in result, "duplicate-json-key")
        result[key] = value
    return result

def bad_json_constant(_):
    raise Hold("non-finite-json")

def read_json(raw):
    obj = json.loads(raw.decode("utf-8-sig"), object_pairs_hook=pairs, parse_constant=bad_json_constant)
    need(type(obj) is dict, "json-root")
    return obj

def row_list(obj, cap, reason):
    need(type(obj) is list and len(obj) <= cap and all(type(x) is dict for x in obj), reason)
    return obj

def token_width(s, n):
    return type(s) is str and len(s) == n and re.fullmatch(r"[a-f0-9]+",s) is not None

def exact_artifact(root, parts, cap):
    p = guarded(root, parts, False)
    first = p.stat(follow_symlinks=False)
    need(0 < first.st_size <= cap, "file-size")
    with p.open("rb") as stream:
        seen = os.fstat(stream.fileno())
        need(identity(first) == identity(seen), "file-changed")
        raw = stream.read(cap + 1)
        need(len(raw) == seen.st_size and identity(seen) == identity(os.fstat(stream.fileno())),
             "file-changed")
    need(identity(seen) == identity(p.stat(follow_symlinks=False)), "file-changed")
    return raw

def identity(st):
    return (st.st_dev, st.st_ino, st.st_size, st.st_mtime_ns, st.st_ctime_ns)

def observed_kind(path, directory):
    s = path.stat(follow_symlinks=False)
    need(not getattr(s, "st_file_attributes", 0) & 0x400
         and (stat.S_ISDIR(s.st_mode) if directory else stat.S_ISREG(s.st_mode)), "file-kind")
    return path

def guarded(root, parts, directory):
    # This is read-only defense in depth, not descriptor-relative race immunity.
    observed_kind(root, True)
    p = root
    for i, part in enumerate(parts):
        need(type(part) is str and part not in ("", ".", "..") and "/" not in part
             and "\\" not in part and ":" not in part, "file-name")
        p = observed_kind(p / part, directory if i == len(parts)-1 else True)
    need(parts or directory, "file-name")
    return p

def rooted(p):
    p = Path(os.path.abspath(p))
    need(p.is_absolute() and (os.name != "nt" or re.fullmatch(r"[A-Za-z]:", p.drive)),
         "absolute-fixed-role")
    for d in (*reversed(p.parents), p):
        observed_kind(d, True)
    return p

def candidates(root, parts, pattern, directories=False):
    at = guarded(root, parts, True)
    result = []
    with os.scandir(at) as children:
        for i, entry in enumerate(children, 1):
            need(i <= 512, "directory-cap")
            if re.fullmatch(pattern, entry.name, re.ASCII):
                guarded(root, (*parts, entry.name), directories)
                result.append((*parts, entry.name))
    return result

def one(items, reason):
    need(len(items) == 1, reason)
    return items[0]

def cache_check(raw):
    cache = {}
    for line in raw.decode("utf-8-sig").splitlines():
        if not line or line.startswith(("#", "//")):
            continue
        m = re.fullmatch(r"([^:=]+):([^=]+)=(.*)", line)
        need(m is not None and m[1] not in cache, "cache-shape")
        cache[m[1]] = (m[2], m[3])
    need(cache.get("CMAKE_GENERATOR") == ("INTERNAL", GENERATOR) and
         cache.get("CMAKE_GENERATOR_PLATFORM") == ("INTERNAL", "x64"), "generator-platform")
    need(all(cache.get(k) == ("BOOL","OFF") for k in CONFIG_OFF) and
         cache.get("FLITZFS_BUILD_VOLUME_APP") == ("BOOL","ON"), "profile-switches")
    need(cache.get("BUILD_SHARED_LIBS",("BOOL","OFF")) == ("BOOL","OFF"),"shared-library-profile")
    need(cache.get("FLITZFS_INSTALLED_AMD_PACKAGE_DIR") == ("PATH","") and
         cache.get("FLITZFS_WINFSP_SDK") == ("PATH",""), "extra-actor-profile")

def target_rows(index, model, source, build, expected):
    generator = index["cmake"]["generator"]
    version = index["cmake"]["version"]
    need(generator.get("name") == GENERATOR and generator.get("multiConfig") is True
         and all(type(version.get(k)) is int for k in ("major","minor","patch"))
         and tuple(version[k] for k in ("major","minor","patch")) == (4,5,2),
         "generator-identity")
    need(model.get("kind") == "codemodel" and model.get("version",{}).get("major") == 2,
         "codemodel-version")
    need(same_dir(model["paths"].get("source"),source) and same_dir(model["paths"].get("build"),build),
         "codemodel-root")
    cfg = one([c for c in row_list(model["configurations"],16,"config-roster")
               if c.get("name") == "Release"], "release-config")
    refs, by_name = {}, {}
    for ref in row_list(cfg["targets"],128,"target-roster"):
        tid, name = ref["id"], ref["name"]
        need(type(tid) is str and 0 < len(tid) <= 240 and tid not in refs and
             type(name) is str and PATH_PART.fullmatch(name) and name not in by_name,
             "target-roster")
        refs[tid] = ref
        by_name[name] = tid
    need(all(k in by_name for k in expected), "expected-target-missing")
    return refs, [by_name[k] for k in START]

def same_dir(text, expected):
    if type(text) is not str or not os.path.isabs(text):
        return False
    return (os.path.normcase(str(Path(text))) == os.path.normcase(str(expected))
            and Path(text).samefile(expected))

def reply_json(build, parent, name):
    parts = safe_parts(name)
    need(len(parts) == 1 and name.endswith(".json"), "reply-file-role")
    return read_json(exact_artifact(build, (*parent, *parts), 4*1024*1024))

def planned_units(detail):
    groups = row_list(detail.get("compileGroups",[]),64,"compile-groups")
    out = set()
    for s in row_list(detail.get("sources",[]),8192,"target-sources"):
        if "compileGroupIndex" not in s:
            continue
        idx = s["compileGroupIndex"]
        need(type(idx) is int and 0 <= idx < len(groups), "compile-group-index")
        raw = s["path"]
        parts = safe_parts(raw)
        lang = GOOD_ROLES.get(Path(raw).suffix)
        need(lang is not None and groups[idx].get("language") == lang and
             s.get("isGenerated",False) is False and raw not in out, "compiled-input-shape")
        need(parts[0] in ("src","third_party"), "input-root")
        out.add(raw)
    return out

def tlog_units(raw, source, paths):
    lookup = {os.path.normcase(str(source / p)):p for p in paths}
    need(len(lookup) == len(paths), "compiler-case-alias")
    all_files, pending = set(), False
    need(raw.startswith((b"\xff\xfe",b"\xfe\xff")), "compiler-log-encoding")
    for row in raw.decode("utf-16").splitlines():
        if not row.strip():
            continue
        if row.startswith("^"):
            need(not pending, "compiler-record-without-command")
            for text in row[1:].split("|"):
                p = Path(text)
                need(p.is_absolute() and ".." not in p.parts, "compiler-input-path")
                name = lookup.get(os.path.normcase(str(p)))
                need(name is not None and name not in all_files and
                     p.samefile(guarded(source, safe_parts(name), False)), "compiler-input-scope")
                all_files.add(name)
            pending = True
        else:
            need(pending, "compiler-log-orphan")
            # An opaque command line exists for this record; do not emit it or
            # assert any flags, environment, compiler execution or headers from it.
            pending = False
    need(not pending and all_files == set(paths), "compiler-input-mismatch")
    return all_files

def select_log(build, target):
    base = (*safe_parts(target["paths"]["build"], allow_dot=True), target["name"] + ".dir", "Release")
    logs = candidates(build, base, r"[A-Za-z0-9._-]{1,150}[.]tlog", True)
    return (*one(logs,"tracking-directory"),"CL.command.1.tlog")

def check_material(source, name, pair):
    need(type(pair) is list and len(pair) == 2 and token_width(pair[0],40)
         and token_width(pair[1],64), "expected-blob-shape")
    got = exact_artifact(source,safe_parts(name),8*1024*1024)
    need([gh(got), h(got)] == pair, "source-bytes")

def compiler_label(build):
    # Local CMake-generated identity, not artifact signature or actor proof.
    versions = []
    top = ("CMakeFiles","4.5.2")
    for lang in ("C","CXX"):
        raw=exact_artifact(build,(*top,f"CMake{lang}Compiler.cmake"),512*1024).decode("utf-8-sig")
        names=re.findall(rf'(?m)^set\(CMAKE_{lang}_COMPILER_ID "([^"]+)"\)$',raw)
        vs=re.findall(rf'(?m)^set\(CMAKE_{lang}_COMPILER_VERSION "([0-9]+(?:\.[0-9]+){{1,3}})"\)$',raw)
        need(names==["MSVC"] and len(vs)==1,"compiler-descriptor")
        versions.append(vs[0])
    need(versions[0]==versions[1],"compiler-version-mismatch")
    return versions[0]

def verify(source,build,recipe):
    source,build = rooted(source),rooted(build)
    need(not source.is_relative_to(build) and not build.is_relative_to(source),"roots-overlap")
    need(recipe.get("head") == HEAD and recipe.get("tree") == TREE and
         tuple(sorted(recipe["targets"])) == EXPECTED,"recipe-subject")
    manifests=recipe["targets"]
    need(all(type(v) is dict and v for v in manifests.values()), "recipe-targets")
    flat=[p for v in manifests.values() for p in v]
    need(len(flat)==58 and len({p.lower() for p in flat})==58,"recipe-primary-count")
    check_material(source,"CMakeLists.txt",recipe["cmake"])
    cache_check(exact_artifact(build,("CMakeCache.txt",),1024*1024))
    version=compiler_label(build)
    parent=(".cmake","api","v1","reply")
    idxpath=one(candidates(build,parent,r"index-[A-Za-z0-9_.-]{1,120}[.]json"),"single-file-api-index")
    index=read_json(exact_artifact(build,idxpath,1024*1024))
    model=reply_json(build,parent,index["reply"]["codemodel-v2"]["jsonFile"])
    refs,pending=target_rows(index,model,source,build,manifests)
    seen=set()
    counts={}
    while pending:
        tid=pending.pop()
        if tid in seen:
            continue
        seen.add(tid)
        ref=refs[tid]
        detail=reply_json(build,parent,ref["jsonFile"])
        name=ref["name"]
        need(detail.get("id")==tid and detail.get("name")==name,"target-identity")
        pending.extend(d["id"] for d in row_list(detail.get("dependencies",[]),128,"dependency-roster"))
        units=planned_units(detail)
        if name == "ZERO_CHECK":
            need(detail.get("type") == "UTILITY" and not units, "unexpected-utility")
            continue
        need(name in manifests and units==set(manifests[name]),"expected-target-source-plan")
        need(detail.get("type")==("EXECUTABLE" if name=="flitzfs" else "STATIC_LIBRARY"),
             "expected-target-type")
        for path in units:
            check_material(source,path,manifests[name][path])
        log=exact_artifact(build,select_log(build,detail),4*1024*1024)
        counts[name]=len(tlog_units(log,source,manifests[name]))
        # Full command tlog is private. Do not copy it, even as a digest in the public report.
    need(set(counts)==set(manifests),"target-closure")
    return {"schema":"flitzfs.native-primary-input-witness/1","profile":MODE,
            "baseline_commit_expectation":HEAD,"baseline_tree_expectation":TREE,
            "target_primary_counts":counts,
            "unique_primary_files":len(flat),"cmake_recorded_msvc_version":version,
            "evidence":"recorded-primary-inputs-agree",
            "source_checkout_attested":False,"compiler_job_attested":False,
            "include_flag_coverage":"unassessed","scanner":"not-run","finding_count":None,
            "release_authorized":False}

class PrivateParser(argparse.ArgumentParser):
    def error(self, _message):
        # argparse normally repeats raw values and unknown flags to stderr.
        raise Hold("invalid-arguments")

def main(argv=None):
    try:
        cli=PrivateParser(prog="native-primary-witness",description=__doc__,allow_abbrev=False)
        cli.add_argument("--source",type=Path,required=True)
        cli.add_argument("--build",type=Path,required=True)
        args=cli.parse_args(argv)
        need(os.name == "nt","windows-only")
        print(json.dumps(verify(args.source,args.build,RECIPE),sort_keys=True,separators=(",",":")))
        return 0
    except (OSError,ValueError,TypeError,KeyError,AttributeError,RecursionError) as e:
        print(json.dumps({"evidence":"held","reason":e.args[0] if type(e) is Hold else "unavailable-or-malformed",
                          "finding_count":None,"scanner":"not-run","release_authorized":False},
                         separators=(",",":")))
        return 7

RECIPE = {
  "head": "59c97b8589ed51b8d9bcdf46574daa75e23c0988",
  "tree": "2cf05e51abcb71900419ba1b8e3f99332b89b87d",
  "cmake": [
    "57aa7b5afa0f80db1e7301035db274e5747022d7",
    "74f163beeb1cc1b004baf836e6b625ef93427da2c09fd6e1c1235496f78576fd"
  ],
  "targets": {
    "flitzfs": {
      "src/cli.cpp": [
        "aac15b7adadc670512af963c654e94166d5d2e80",
        "1ed47875dead6cf4095fc45917ad675545614943456d6cadebe46f825fb33b7f"
      ]
    },
    "flitzfs_blake3": {
      "third_party/blake3/c/blake3.c": [
        "00f91f444922df7c8e7b5ff69343852cbbf4c613",
        "b118ddf7cf9e6e5ef3fded72dcb1acf9dfdc4ea923cbe4605900ad6ee9afe1af"
      ],
      "third_party/blake3/c/blake3_dispatch.c": [
        "14dfbbe0c8f385296adf691643481b87e8768522",
        "134f21550138c0af6312925c988aeee35df287e4119e8ad1d206fccdb2238fe3"
      ],
      "third_party/blake3/c/blake3_portable.c": [
        "062dd1b47fb6424f4d3db4c6edd2f90efcb92973",
        "2bc25b0dad67b4329d0b49cfa075ab2b0d04e424addbddc4e9c389c52a192524"
      ]
    },
    "flitzfs_core": {
      "src/catalog.cpp": [
        "330ca12323b1f05d72dda90dd718346b8c251d06",
        "cd07c8bf61d068f025f79ecd231b8c3616a7c926db2778a0ba3e1d4e91092801"
      ],
      "src/catalog_manifest.cpp": [
        "4e51c1130b5812c68301cc1492b7ea74c0fe3d5f",
        "3e0b003d7e9a125151461429a67ba6482892afcdc9841b11844ec55f256da127"
      ],
      "src/compression_probe.cpp": [
        "20060985c28fd898b9a2da655366d8726c728382",
        "c57e444c7a8c16bad5046c978c172338320c24566b32e4ebbbfc5c101a2051bb"
      ],
      "src/container.cpp": [
        "35aed84956090527b2033122e0a9378dfe6d5856",
        "1f363975e6c57471fdd2b1b36192d4553eb70de860e4618530ef017c5d2832af"
      ],
      "src/dense_volume_backing.cpp": [
        "b7cd04005d5ba75246db274797a6aaf5405c81c1",
        "6b54a683f69d791452f8e2ea3a33f134dc2abc542d08b2d2e905d4b9d4100792"
      ],
      "src/extent_codec.cpp": [
        "1e35a07831ad08a5ec0e10de804b2805a439fb6c",
        "2de62330f5a9ed9353f922bd77625db8814890f48f8523a748ccbdf45542ac12"
      ],
      "src/gpu_batch.cpp": [
        "1d93d84c9b3b267607ce71e06665bb2ca208469d",
        "9ce483ea0456458dbb97e1068a9431a7c0a0e535dd6a8c98122fa663ec2d7528"
      ],
      "src/gpu_lz4_slab.cpp": [
        "7d9b5eadfdcf781145f46a5f0c1f92cd268f4a25",
        "67beae3f73f6eaeba22d3792bc47d0fc4e0b521b34069e8c66cfa4b14402a538"
      ],
      "src/gpu_lz4_verify.cpp": [
        "b3c4fb7c9c486cab503b7e7665a2bb3684ffb8ed",
        "8335ef2569e836de1cea660471de310f5221675d47b4423d4c0e388f8397bb8f"
      ],
      "src/gpu_lz4_window.cpp": [
        "7fffc83f15a627cf12e862172bea268090789e87",
        "c149a4048a00c98cfaf7f4a7c200f49538959a1901f8fd10da09fe6d7421c41c"
      ],
      "src/gpu_match.cpp": [
        "79c38bcc0e4edb7e79b2d250e3805efe2e045acc",
        "4f29e57917f7e4af2ed68710b20f4f38c35ea2bc90878b1756244a495ee54cb6"
      ],
      "src/gpu_recovery.cpp": [
        "f2314d2b2d215713d8c67f3fefc908419aacf040",
        "78d94fb80b5fd021afecb7c10e97f026453deaa6a0c31f6c83c0fa5c7f90d3b1"
      ],
      "src/indexed_coherence.cpp": [
        "7548a76d25ff0425ba7e26fd6b7f2aaf82c53b7b",
        "23b8fdeb2f16aa5379ce18221a5770f1e0545f0aedf255150d7a037f140e2dc4"
      ],
      "src/indexed_names.cpp": [
        "013ad25861f96213ea55d48bfce0e7fb5945fb42",
        "41efbf790138d81d24ac18f872315e67a89389b715d321ea9536de286be417f6"
      ],
      "src/lz4_worker_wire.cpp": [
        "18d2ba5618b9cd2b1d4712f7cb9de60558be806e",
        "820813b416afe19c2d3afeceb2945ebe4f308de0aeaec933f6fe9d8d662e45b8"
      ],
      "src/match_worker_wire.cpp": [
        "eab6ea15ef007052547e64b19ac4ac762208b685",
        "b13d8e5362f1c8aa0e3f9995eaafa6c0d5fd4e45b6a31376172a6a85eb032b5b"
      ],
      "src/mount_plan.cpp": [
        "4f9c7e5840828a2eeb46f98cdd27d290b66bcacc",
        "4c05d12e1e3f0b2ce958719f9133a83cbaae90870f469e325e652213c27d0f65"
      ],
      "src/native_filesystem.cpp": [
        "83b373ef8f60960a38cb0b9a80228557e2454980",
        "d98a56e83fca117dc1f3a8d6c6be8fa112dd78e7a0ac01deee24117849de12cf"
      ],
      "src/native_group_anchor.cpp": [
        "a892fae360e7710104f40db1dbe8c6330df19526",
        "35e8c685b1f3c9fef17ea6f06e6996a6012b329ee6bb45afd8cb725ab438c68f"
      ],
      "src/native_group_codec.cpp": [
        "42cb525f7999da9a96a83f43f1438d91526ef107",
        "13df68cb81e013284ded8ffad3f9f16b4a9b6d3ea4964f18a627d666325ce6f3"
      ],
      "src/native_group_lz4.cpp": [
        "b76c17bcf928eb4b7d29b9608e04dec6685ccefd",
        "b08c979109a648a7122339a67d9e07c162c3ad8d058939ac766fe0ecfea02719"
      ],
      "src/native_group_read.cpp": [
        "bdce521ef15fc9709cdc19a2443b8208854c8067",
        "9070e35a9a1407d2c4349d1fb5680899668df3c41c04db9b4876805a3b5663c2"
      ],
      "src/native_group_read_wire.cpp": [
        "4ead6c1a14843368d6aab737c0a82a32bcd7cf1a",
        "5f8dc3659a9936c7154f4b8a258723e22a9f9a41b32849b537e8f17c3c45191b"
      ],
      "src/native_hybrid_backing.cpp": [
        "4ea82d17e4347bf05b82b63dd569ac0e6b00285c",
        "8a5c10859057574301ba8d3e9b4d0a184e2485f19a25135139df68ea3d676902"
      ],
      "src/native_indexed_volume.cpp": [
        "9464bfe483df17e459790147b4f10f24b9121399",
        "a73c0d509c0ab7f29d58f69b063e4ad61115a0a80e4b270b96ed2ea81e826774"
      ],
      "src/native_lz4_decode.cpp": [
        "87d13bf4b229791612cba08b5de6d5a121f3600e",
        "74866dbacb085a18cec7040c43752e1e6dcbc933ea9bef4b9db9b424212ae3bf"
      ],
      "src/native_lz4_decode_wire.cpp": [
        "eeea7e046cc3fe83a9e341f24059af03dc64d82b",
        "76e938084f15c574bf38b32c87cf3ec3099e9bbdef3a8373537a0eb71793e35f"
      ],
      "src/native_maintenance.cpp": [
        "b5e7bb1f09d9833c542032baa01adf1a2d339e10",
        "38acfa0dd8462a5c74727bbd70e951448dd1613755be029842b49813c4d1ed9f"
      ],
      "src/native_name_index.cpp": [
        "94ac9b3ecb9f071feb8f9a851e5fd0e4063a96df",
        "6c757dfeab1d5196c94813c61b091f33e614b2b83786c04444034aa3f510cc12"
      ],
      "src/native_security.cpp": [
        "ede78a6acc295389265566d8c53edbd988284fd1",
        "f0496976f7f6dc5a31f3d902199d81f553c55c6b59db8dabf8683ca1336f7268"
      ],
      "src/native_session.cpp": [
        "4c0336cdd7ceaf40dafdb1f7c0f0880ad99690ee",
        "e7945ca7cdb1904b0c757da35e6f285f865e3a7a4647a6edd299212c19ba0f01"
      ],
      "src/native_volume_file.cpp": [
        "5eb78fb2dc42dc6474eb5e76877687bd9908a124",
        "a83638736dee24c4dccbb787215b181cfffd6a67260927b77eec30e96cb52e02"
      ],
      "src/new_file_writer.cpp": [
        "afdd1573a437cea8dc506838a8d81e1eeace8758",
        "806b946d8d282c34d34cba9f19254e43927c533bb63b569bf2a44967d2d26a88"
      ],
      "src/object_store.cpp": [
        "6fe43ff29d69f66b651697db7121ad088d6f55fd",
        "557a00a085297dbbcda5fdd1db61e2ab4efe24743d837fed572a1eeba1f473f7"
      ],
      "src/optimization_state.cpp": [
        "9abd77d183abb1c6118080ee4dee44f5b54b14ed",
        "1a4865c04333ade62bc7f486c3f3ba4e012735cd6af4b9c67e9d06f04d51a585"
      ],
      "src/ordinary_inspection.cpp": [
        "0a5297d9c754da0f47a138c931bd2349c48f5823",
        "21f339a21d4eae987984b55fcdd2fff0b8a6f3ddd089f6182cd45ce497436aa1"
      ],
      "src/paged_store.cpp": [
        "4687b63bfd7db853c7aab9822bf5227d93c77f61",
        "b4c3900c4105635ad93bed31184c6b9493f6927df3c6d1033a7e5ff1a34bcc22"
      ],
      "src/process_budget.cpp": [
        "6aad50d29389d0abcb8dffcdc0634c80e40e36bb",
        "591a878760b9bbad3809249d5ff18ddf9ba64d3378618272309bc5daae314c28"
      ],
      "src/projection.cpp": [
        "10a01a764ab0353f61b2d981e61ffee49ea3cf06",
        "1872292a04bc6ed5b8b07f055b9dd13effe319b325d75c35d155e5bc628c47bb"
      ],
      "src/protected_stripe_image.cpp": [
        "8175b4f9a34feb5525e63bb868fc1196b9804e75",
        "891b93065dd8f5e850b3e90deabdd554a80ae698125b4c2aff5522ac959afbc9"
      ],
      "src/read_only_file.cpp": [
        "b1bb91e63645a0d4590e4d61e183c552da22f22e",
        "07db0db8a0ecd0b599e793d9e0d21d8573b019ce5960522b23f5f4bdbe1208f8"
      ],
      "src/record_digest.cpp": [
        "a526d4b1444c6f44e9e64c71ca7dedb81e9aa1f6",
        "b68ca2a3b9da77944069f9f93deb553d6b5dadbe91c5f07cdf19599249c3c238"
      ],
      "src/store_codec.cpp": [
        "e26f19350a0da493b48ee15f262f88359880e619",
        "f9a260c6871dc6e9982d2c1a9ab294e8ce7585760ae706b54945f46862e50943"
      ],
      "src/store_file.cpp": [
        "fb808034e81e8b88a5daa0e00770077801607824",
        "6220f9f7b5048109e06b03a5dbc1c39e8bdde1513773cd5d4ea749dc73b92dd6"
      ],
      "src/uniform_lz4_batch.cpp": [
        "1ecd8e141838c6ae7ffd8907f085469e532d517f",
        "04741a7f5fbfb0cfc7c6386e3fd174d9c39dbf6dc843155737cdf1dc9d159970"
      ],
      "src/uniform_lz4_wire.cpp": [
        "c8933023dd73a56083c9ec471814550e72ab32be",
        "a62f8494444153e65e2b634beeddc4c9048db9b0fb29047e35f86bc9088ee8f7"
      ],
      "src/volume_head.cpp": [
        "af4fd1948b7893bb98803667e616552f74bd87c1",
        "b2fc649d1a50567c946a1999eeed250f8e0519e56b10f2ba273f4a4e1934619e"
      ],
      "src/windows_path.cpp": [
        "5ed71596126937c1f1012296916f21f8d30055d9",
        "88238686bd2cab543ddb823ecd0b2bac1b5cc6a1616ac655ac8d4e9c8746ac81"
      ],
      "src/worker_wire.cpp": [
        "5f28bd81f75322630459bd2072de6142387e283f",
        "ecca198b2eb318a67089b173d5b6f0865bd3eb197db3c85250f5d4f45fc22dfe"
      ]
    },
    "flitzfs_memory_volume": {
      "src/windows/memory_volume.cpp": [
        "a0b9f9ead8d4e71860eb02023455a2e8b8c9ecef",
        "f30c5580d287b13bb648710509c00fe43ba4841cce5a3a9ce54dd4d7d88b2b7e"
      ],
      "src/windows/memory_volume_factory.cpp": [
        "a1dcad7c6337cb53f372f6b6b5090c1e645f76e4",
        "b98bd1bf6c29aed6cc7be07c8076f77634b8f10ddd8d733e4475f5e55f674a71"
      ]
    },
    "flitzfs_volume_app_core": {
      "src/windows/volume_controller.cpp": [
        "374b719125345dea0750a3193656c25e4f7f85ad",
        "97d7de97fe9ffbe5e290e8aacd2bdfb642abd74215c26021527dcd19b09eb9d7"
      ],
      "src/windows/volume_model.cpp": [
        "ef9548d3d0caf4f3db3590237f365747ae7a31b8",
        "f767d5988046c06f4a2a0f6457c60e135f6701afbdc928e871b334183fe60131"
      ]
    },
    "flitzfs_windows_maintenance": {
      "src/windows/maintenance_host.cpp": [
        "84f1fbbd712f11784897e5462a3ac49ef1cd9254",
        "32cfd90b45143fe1d3cffba23549bb232e2b27f2977714a7b71b5daaa3f26cc3"
      ]
    }
  }
}

if __name__=="__main__":
    raise SystemExit(main())
