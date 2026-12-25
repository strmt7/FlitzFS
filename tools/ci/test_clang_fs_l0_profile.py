"""Synthetic configured-row composition plus actual retained source-data qualification.
No CMake, compiler, scanner or application execution.
"""
import copy
import hashlib
import pathlib
import sys
import types

GATE_BYTES = 16919
GATE_SHA = "f564b4097a61015a42c4620106d1ac3caf7ff8277f1c42f8ec4fe5d51bbed072"


def need(ok):
    if not ok:
        raise AssertionError("L0 profile fixture")


def load_gate(path):
    raw = path.read_bytes()
    need(len(raw) == GATE_BYTES and hashlib.sha256(raw).hexdigest() == GATE_SHA)
    mod = types.ModuleType("flitz_clang_fs_l0_gate")
    exec(compile(raw, str(path), "exec", dont_inherit=True, optimize=0), mod.__dict__)
    return mod


def synthetic_capture(doc):
    src, build, reports = "/owned/source", "/owned/source/build-portable", "/owned/reports"
    compiler = {"c": "/qualified/llvm/bin/clang", "cxx": "/qualified/llvm/bin/clang++"}
    subject = {"source_root": src, "build_root": build, "report_root": reports,
               "compiler": compiler, "include_roots": [src + "/" + x for x in doc["includes"]],
               "expected": []}
    rows = []
    for number, (target, path, lang, obj, flags) in enumerate(sorted(doc["configured"], key=lambda r:r[3])):
        source, output = src + "/" + path, build + "/" + obj
        report = reports + f"/unit-{number:05d}.sarif"
        subject["expected"].append({"source": source, "output": output, "language": lang, "target": target})
        argv = [compiler[lang], *[x.replace("@SOURCE@", src) for x in flags],
                "--analyze", "-Xanalyzer", "-analyzer-output=sarif", "-o", report, source]
        rows.append({"source": source, "target": target, "object": output, "directory": build,
                     "report": report, "argv": argv})
    cfg = {"state": "SELECTED_CMAKE_CONFIGURATION_CONSISTENCY_ONLY",
           "complete_repository_coverage": "UNASSESSED", "selected_targets": 107,
           "selected_units": 165, "all_configured_targets": 107, "subject": subject,
           "admission": {"state": "ADMISSION_CONSISTENCY_ONLY_NO_EXECUTION",
                         "whole_repository_coverage": "UNASSESSED", "selected_units": 165,
                         "rows": rows}}
    cap = {"state": "SELECTED_FS_CONFIGURATION_SOURCE_CUSTODY_ONLY",
           "repository_coverage": "UNASSESSED", "configuration": cfg}
    cache = {name: ("BOOL", value) for name, value in doc["options"].items()}
    cache.update({"FLITZFS_DOKAN_SDK": ("PATH", ""),
                  "CMAKE_EXPORT_COMPILE_COMMANDS": ("BOOL", "ON"),
                  "CMAKE_BUILD_TYPE": ("STRING", "Release"),
                  "CMAKE_GENERATOR": ("INTERNAL", "Unix Makefiles"),
                  "CMAKE_HOME_DIRECTORY": ("INTERNAL", src),
                  "CMAKE_CACHEFILE_DIR": ("INTERNAL", build),
                  "CMAKE_C_COMPILER": ("FILEPATH", compiler["c"]),
                  "CMAKE_CXX_COMPILER": ("FILEPATH", compiler["cxx"])})
    raw_cache = "".join(name + ":" + kind + "=" + value + "\n" for name,(kind,value) in cache.items()).encode()
    return cap, raw_cache


def main():
    need(len(sys.argv) == 4 and not sys.flags.optimize)
    module, policy, source = map(pathlib.Path, sys.argv[1:])
    gate = load_gate(module)
    raw = policy.read_bytes()
    doc = gate.load_policy(raw)
    need(source.is_absolute() and source.resolve(strict=True) == source and source.is_dir())
    material = {}
    for path, count, sha, git in doc["material"]:
        p = source / path
        # The path is an exact immutable enrolled public source role, not
        # arbitrary exception text or a dynamic local path.
        try:
            if not (p.resolve(strict=True) == p and p.is_file() and not p.is_symlink()
                    and p.stat().st_size == count):
                raise ValueError("extent-or-kind")
            with p.open("rb") as f:
                body = f.read(count + 1)
            if (len(body) != count or hashlib.sha256(body).hexdigest() != sha
                    or gate.native_blob(body) != git):
                raise ValueError("body-identity")
        except (OSError, ValueError):
            print("CLANG_FS_L0_SOURCE state=HOLD phase=exact-material role=" + path
                  + " repository_coverage=UNASSESSED")
            raise SystemExit(78) from None
        material[path] = body
    capture, cache = synthetic_capture(doc)
    result = gate.verify_configured(capture, raw, cache, material)
    need(result["selected_rows"] == 165 and result["selected_targets"] == 107
         and result["source_material_bytes"] == 9814688 and result["selected_distinct_tu"] == 157
         and result["not_configured_tu"] == 88 and result["headers_dependency_coverage_unassessed"] == 204
         and result["actors_executed_by_this_gate"] is False
         and result["repository_coverage"] == result["analyzer_coverage"] == "UNASSESSED")
    refused = 0

    def reject(c=capture, p=raw, x=cache, m=material):
        nonlocal refused
        try:
            gate.verify_configured(c, p, x, m)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible profile")

    def change(parts, value):
        c = copy.deepcopy(capture)
        row = c
        for key in parts[:-1]:
            row = row[key]
        row[parts[-1]] = value
        reject(c=c)

    cfg = capture["configuration"]
    subj = cfg["subject"]
    a = cfg["admission"]["rows"]
    reject(p=raw[:-1] + b" ")
    reject(m={k:v for k,v in material.items() if k != "CMakeLists.txt"})
    reject(m={k:v for k,v in material.items() if k != "tests/test_legacy_migration_compressed.cpp"})
    reject(m={k:v for k,v in material.items() if k != "src/block_iscsi_controlled_authority_v1.hpp"})
    reject(m={k:v for k,v in material.items() if k != "tests/test_block_iscsi_controlled_authority_v1.cpp"})
    reject(m={**material, "CMakeLists.txt": material["CMakeLists.txt"] + b"\n"})
    reject(m={**material, "extra.cpp": b"x"})
    reject(x=cache.replace(b"FLITZFS_WITH_ZSTD:BOOL=OFF", b"FLITZFS_WITH_ZSTD:BOOL=ON"))
    reject(x=cache.replace(b"FLITZFS_BUILD_LEGACY_CODEC_RESEARCH:BOOL=OFF",
                           b"FLITZFS_BUILD_LEGACY_CODEC_RESEARCH:BOOL=ON"))
    reject(x=cache + b"CMAKE_TOOLCHAIN_FILE:FILEPATH=/foreign\n")
    reject(x=cache + b"CMAKE_BUILD_TYPE:STRING=Release\n")
    reject(x=cache.replace(b"CMAKE_CXX_COMPILER:FILEPATH=/qualified/llvm/bin/clang++",
                           b"CMAKE_CXX_COMPILER:FILEPATH=/foreign/clang++"))
    reject(x=cache.replace(b"CMAKE_EXPORT_COMPILE_COMMANDS:BOOL=ON", b"CMAKE_EXPORT_COMPILE_COMMANDS:BOOL=OFF"))
    change(("state",), "OBSERVED")
    change(("configuration", "selected_units"), True)
    change(("configuration", "selected_targets"), 103)
    change(("configuration", "subject", "include_roots"), subj["include_roots"][:-1])
    change(("configuration", "subject", "expected"), subj["expected"][:-1] + [subj["expected"][0]])
    change(("configuration", "admission", "rows"), a[:-1])
    change(("configuration", "admission", "rows", 0, "target"), "foreign")
    change(("configuration", "admission", "rows", 0, "object"), a[1]["object"])
    change(("configuration", "admission", "rows", 0, "directory"), "/outside")
    change(("configuration", "admission", "rows", 0, "report"), a[1]["report"])
    change(("configuration", "admission", "rows", 0, "argv"), [*a[0]["argv"][:1], "-Wno-everything", *a[0]["argv"][1:]])
    change(("configuration", "admission", "rows", 0, "argv"), [*a[0]["argv"][:-6], "-c", *a[0]["argv"][-5:]])
    reject(x=cache.replace(b"FLITZFS_BUILD_FIXED_CARRIER_RESEARCH:BOOL=OFF",
                           b"FLITZFS_BUILD_FIXED_CARRIER_RESEARCH:BOOL=ON"))
    reject(x=cache.replace(b"FLITZFS_BUILD_HOSTED_DOKAN_CARRIER:BOOL=OFF",
                           b"FLITZFS_BUILD_HOSTED_DOKAN_CARRIER:BOOL=ON"))
    reject(x=cache.replace(b"FLITZFS_DOKAN_SDK:PATH=", b"FLITZFS_DOKAN_SDK:PATH=/foreign"))
    need(refused == 28)

    # Fabricated tracked-tree records use actual independently enrolled source
    # identities. This tests the metadata join, not a live Git process.
    roles = {path: (count, oid) for path, count, sha, oid in doc["material"]}
    roles.update({path: (count, oid) for path, kind, count, oid in doc["sourceCensus"]})
    roles.update({path: (count, oid) for path, count, oid in doc["cmakeCensus"]})
    rows = {path: ("100644 blob " + oid + "\t" + path + "\0").encode()
            for path, (count, oid) in roles.items()}
    tracked = b"".join(rows[path] for path in sorted(rows))
    got = gate.verify_tracked_tree(tracked, doc)
    need(got["conventional"] == 449 and got["cmake"] == 7 and got["material"] == 468
         and got["repository_coverage"] == "UNASSESSED")
    fixture = "tests/test_legacy_migration_compressed.cpp"
    bad = [tracked[:-1], tracked + rows[fixture],
           tracked + b"100644 blob " + b"0"*40 + b"\tforeign/new.cxx\0",
           tracked.replace(rows[fixture], b"", 1),
           tracked.replace(rows["src/block_iscsi_controlled_authority_v1.hpp"], b"", 1),
           tracked.replace(rows[fixture], rows[fixture].replace(b"100644 ", b"120000 ", 1), 1),
           tracked.replace(rows["CMakeLists.txt"], rows["CMakeLists.txt"].replace(
               roles["CMakeLists.txt"][1].encode(), b"0"*40, 1), 1)]
    for candidate in bad:
        try:
            gate.verify_tracked_tree(candidate, doc)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible tracked tree")
    need(refused == 35)
    print("CLANG_FS_L0_R7 actual_source_roles=468 synthetic_rows=165 synthetic_targets=107 "
          "not_configured_tu=88 tracked_synthetic_source_roles=449 refused=35 configure=NO analysis=NO coverage=UNASSESSED")


if __name__ == "__main__":
    main()
