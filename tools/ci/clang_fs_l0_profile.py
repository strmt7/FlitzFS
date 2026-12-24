"""First-party exact FS Linux L0 selected configuration/source roster gate.
No process, file access, configure, compiler analysis, upload or scanner claim.
The outer holder must independently bind actual CMake/compiler/material custody.
"""
from pathlib import PurePosixPath
import hashlib
import json
import re

POLICY_BYTES = 162939
POLICY_SHA = "cf292211a94bfa1296ac3c8d9b2a8392a2c1bef2ea65d6de40f33a51c2f6608d"
POLICY_ROOT = "25db59b43ad9eba9545f58eafb26705670492420"
SOURCE_LEAF = re.compile(r"[A-Za-z0-9._+-]+(?:/[A-Za-z0-9._+-]+)*\Z")
SHA256 = re.compile(r"[0-9a-f]{64}\Z")
SHA1 = re.compile(r"[0-9a-f]{40}\Z")
TARGET = re.compile(r"[A-Za-z0-9_.+-]{1,128}\Z")


def need(ok, reason):
    if not ok:
        raise ValueError(reason)


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def native_blob(raw):
    return hashlib.sha1(b"blob " + str(len(raw)).encode() + b"\0" + raw).hexdigest()


def unique(rows):
    out = {}
    for key, value in rows:
        need(key not in out, "duplicate JSON key")
        out[key] = value
    return out


def refuse_number(_):
    raise ValueError("unexpected JSON number")


def relative(path):
    need(type(path) is str and 0 < len(path) <= 1024 and SOURCE_LEAF.fullmatch(path)
         and all(part not in (".", "..") for part in path.split("/")), "relative source role")
    return path


def absolute(path):
    need(type(path) is str and 0 < len(path) <= 4096 and path.startswith("/")
         and not path.startswith("//") and not any(ord(ch) < 32 or ord(ch) > 126 for ch in path)
         and "\\" not in path, "absolute role")
    q = PurePosixPath(path)
    need(str(q) == path and path != "/" and ".." not in q.parts, "canonical absolute role")
    return path


def inside(path, root):
    return path == root or path.startswith(root + "/")


def below(path, root):
    path = absolute(path)
    need(path.startswith(root + "/"), "outside enrolled root")
    return relative(path[len(root) + 1:])


def load_policy(raw):
    need(type(raw) is bytes and len(raw) == POLICY_BYTES and digest(raw) == POLICY_SHA,
         "exact independently enrolled policy")
    doc = json.loads(raw.decode("utf-8"), object_pairs_hook=unique,
                     parse_constant=refuse_number, parse_float=refuse_number)
    need(type(doc) is dict and doc.keys() == {
        "schema", "status", "sourceCommit", "sourceTree", "c1Commit", "c1Tree",
        "c1CompileDB", "material", "sourceCensus", "cmakeCensus", "includes",
        "configured", "options", "counts"
    } and doc["schema"] == "flitz-fs-clang-l0-expected-source-config-v1"
         and doc["sourceCommit"] == "032b9ba877b10f91fa2e62e4bea64f921ae843d4"
         and doc["sourceTree"] == POLICY_ROOT, "exact policy subject")
    material = {}
    prior = ""
    for row in doc["material"]:
        need(type(row) is list and len(row) == 4, "material pin shape")
        path, count, sha, git = row
        relative(path)
        need(path > prior and type(count) is int and 0 < count <= 16*1024*1024
             and type(sha) is str and SHA256.fullmatch(sha)
             and type(git) is str and SHA1.fullmatch(git), "material pin")
        material[path] = (count, sha, git)
        prior = path
    census = {}
    for row in doc["sourceCensus"]:
        need(type(row) is list and len(row) == 4, "source census role")
        path, kind, count, git = row
        relative(path)
        need(path not in census and kind in ("potential-TU", "header") and type(count) is int
             and 0 < count <= 16*1024*1024 and type(git) is str and SHA1.fullmatch(git),
             "source census identity")
        if path in material:
            need((count, git) == (material[path][0], material[path][2]), "source enrollment parity")
        census[path] = kind
    selected = set()
    objects = set()
    for row in doc["configured"]:
        need(type(row) is list and len(row) == 5, "baseline configured row")
        target, path, lang, obj, flags = row
        relative(path)
        relative(obj)
        need(type(target) is str and TARGET.fullmatch(target)
             and path in material and census.get(path) == "potential-TU"
             and lang in ("c", "cxx") and (lang == "c") == path.endswith(".c")
             and obj == "CMakeFiles/" + target + ".dir/" + path + ".o"
             and (target, path) not in selected and obj not in objects
             and type(flags) is list and flags and all(type(x) is str for x in flags),
             "baseline configured identity")
        selected.add((target, path))
        objects.add(obj)
    distinct = {path for target, path in selected}
    need(len(material) == 458 and sum(x[0] for x in material.values()) == 9545513
         and len(census) == 439 and sum(x == "potential-TU" for x in census.values()) == 240
         and sum(x == "header" for x in census.values()) == 199
         and len(selected) == 163 and len({target for target, path in selected}) == 105
         and len(distinct) == 155 and len(set(census) - set(material)) == 1
         and len({path for path, kind in census.items() if kind == "potential-TU"} - distinct) == 85,
         "baseline conservation")
    return doc


def verify_material(material, pins):
    """Values must be independently read exact ordinary source bytes."""
    need(type(material) is dict and type(pins) is list
         and 0 < len(pins) <= 1024 and len(material) == len(pins), "material role roster")
    expected = set()
    total = 0
    for row in pins:
        need(type(row) is list and len(row) == 4, "material role pin")
        path, count, sha, git = row
        relative(path)
        need(path not in expected and path in material and type(count) is int
             and 0 < count <= 16*1024*1024, "material extent")
        raw = material[path]
        need(type(raw) is bytes and len(raw) == count and digest(raw) == sha
             and native_blob(raw) == git, "actual source bytes")
        total += len(raw)
        need(total <= 32*1024*1024, "aggregate source material extent")
        expected.add(path)
    need(set(material) == expected, "complete source material set")
    return total


def exact_cache(raw, source, build, compiler, options):
    need(type(raw) is bytes and 0 < len(raw) <= 1024*1024, "cache extent")
    data = raw.decode("utf-8").splitlines()
    values = {}
    for row in data:
        if not row or row.startswith(("#", "//")):
            continue
        name, sep, payload = row.partition(":")
        kind, eq, value = payload.partition("=")
        need(sep and eq and name and name not in values, "cache role grammar")
        values[name] = (kind, value)
    for name, value in options.items():
        need(values.get(name) == ("BOOL", value), "actual profile option")
    for name, item in {
        "CMAKE_EXPORT_COMPILE_COMMANDS": ("BOOL", "ON"),
        "CMAKE_BUILD_TYPE": ("STRING", "Release"),
        "CMAKE_GENERATOR": ("INTERNAL", "Unix Makefiles"),
        "CMAKE_HOME_DIRECTORY": ("INTERNAL", source),
        "CMAKE_CACHEFILE_DIR": ("INTERNAL", build),
    }.items():
        need(values.get(name) == item, "actual cache context")
    for lang, key in (("C", "c"), ("CXX", "cxx")):
        actual = values.get("CMAKE_" + lang + "_COMPILER")
        need(actual is not None and actual[0] in ("FILEPATH", "STRING")
             and actual[1] == compiler[key], "actual cache compiler")
    for name in ("CMAKE_TOOLCHAIN_FILE", "CMAKE_C_COMPILER_LAUNCHER", "CMAKE_CXX_COMPILER_LAUNCHER",
                 "CMAKE_C_FLAGS", "CMAKE_CXX_FLAGS", "CMAKE_EXE_LINKER_FLAGS",
                 "CMAKE_MODULE_LINKER_FLAGS", "CMAKE_SHARED_LINKER_FLAGS", "CMAKE_STATIC_LINKER_FLAGS"):
        need(name not in values or values[name][1] == "", "unexpected ambient build policy")
    return {"bytes": len(raw), "sha256": digest(raw)}


def verify_configured(capture, policy, cache, source_material):
    """Only compose the already qualified configuration/source proof.
    No report, compiler execution, dependency traversal, or clean inference.
    """
    doc = load_policy(policy)
    need(verify_material(source_material, doc["material"]) == 9545513, "source closure")
    need(type(capture) is dict and capture.get("state") ==
         "SELECTED_FS_CONFIGURATION_SOURCE_CUSTODY_ONLY"
         and capture.get("repository_coverage") == "UNASSESSED", "capture state")
    cfg = capture["configuration"]
    need(type(cfg) is dict and cfg.get("state") == "SELECTED_CMAKE_CONFIGURATION_CONSISTENCY_ONLY"
         and cfg.get("complete_repository_coverage") == "UNASSESSED"
         and type(cfg.get("selected_targets")) is int and cfg["selected_targets"] == 105
         and type(cfg.get("selected_units")) is int and cfg["selected_units"] == 163
         and type(cfg.get("all_configured_targets")) is int and 105 <= cfg["all_configured_targets"] <= 4096,
         "actual selected configuration census")
    sub = cfg["subject"]
    need(type(sub) is dict and sub.keys() ==
         {"source_root", "build_root", "report_root", "compiler", "include_roots", "expected"},
         "configuration subject")
    source, build, reports = (absolute(sub[k]) for k in ("source_root", "build_root", "report_root"))
    need(build == source + "/build-portable" and not inside(reports, source)
         and not inside(source, reports), "separate report/build roles")
    compiler = sub["compiler"]
    need(type(compiler) is dict and compiler.keys() == {"c", "cxx"}
         and compiler["c"] != compiler["cxx"]
         and all(not inside(absolute(v), source) and not inside(v, reports) for v in compiler.values()),
         "exact outside compiler roles")
    need(type(sub["include_roots"]) is list and sorted(below(path, source) for path in sub["include_roots"])
         == doc["includes"], "independent exact include root set")
    cache_identity = exact_cache(cache, source, build, compiler, doc["options"])
    exact_roles = set()
    need(type(sub["expected"]) is list and len(sub["expected"]) == 163, "subject row census")
    for r in sub["expected"]:
        need(type(r) is dict and r.keys() == {"source", "output", "language", "target"},
             "subject row")
        exact_roles.add((r["target"], below(r["source"], source), r["language"], below(r["output"], build)))
    expect = {tuple(row[:4]) for row in doc["configured"]}
    need(exact_roles == expect, "independent prior actual target/source/object occurrences")
    admitted = cfg["admission"]
    need(type(admitted) is dict and admitted.get("state") == "ADMISSION_CONSISTENCY_ONLY_NO_EXECUTION"
         and admitted.get("whole_repository_coverage") == "UNASSESSED"
         and type(admitted.get("selected_units")) is int and admitted["selected_units"] == 163
         and type(admitted.get("rows")) is list and len(admitted["rows"]) == 163, "admitted row roster")
    actual = []
    actual_reports = set()
    for number, row in enumerate(admitted["rows"]):
        need(type(row) is dict and row.keys() ==
             {"source", "target", "object", "directory", "report", "argv"}
             and row["directory"] == build and type(row["argv"]) is list
             and all(type(x) is str and 0 < len(x) <= 4096 for x in row["argv"])
             and len(row["argv"]) > 7, "admitted analyzer row")
        src, obj = below(row["source"], source), below(row["object"], build)
        report = row["report"]
        need(report == reports + f"/unit-{number:05d}.sarif" and report not in actual_reports,
             "exact distinct report role")
        actual_reports.add(report)
        args = row["argv"]
        lang = "c" if src.endswith(".c") else "cxx"
        need(args[0] == compiler[lang]
             and args[-6:] == ["--analyze", "-Xanalyzer", "-analyzer-output=sarif", "-o", report, row["source"]],
             "exact analyzer-only suffix")
        flags = []
        i = 1
        while i < len(args) - 6:
            arg = args[i]
            i += 1
            if arg == "-I":
                need(i < len(args)-6, "explicit include operand")
                flags.extend(("-I", "@SOURCE@/" + below(args[i], source)))
                i += 1
            else:
                flags.append(arg)
        actual.append([row["target"], src, lang, obj, flags])
    need(len(actual_reports) == 163 and sorted(actual) == doc["configured"],
         "actual selected semantic command census")
    selected = {row[1] for row in actual}
    dispositions = {
        row[0]: ("CONFIGURED_TU" if row[0] in selected else
                 "HEADER_DEPENDENCY_COVERAGE_UNASSESSED" if row[1] == "header" else
                 "NOT_CONFIGURED_IN_L0")
        for row in doc["sourceCensus"]
    }
    need(len(dispositions) == 439 and sum(x == "CONFIGURED_TU" for x in dispositions.values()) == 155
         and sum(x == "NOT_CONFIGURED_IN_L0" for x in dispositions.values()) == 85,
         "all tracked source role dispositions")
    return {"state": "FS_L0_SELECTED_CONFIGURATION_COMPOSITION_ONLY",
            "source_material_roles": 458, "source_material_bytes": 9545513,
            "cache": cache_identity, "selected_targets": 105, "selected_rows": 163,
            "selected_distinct_tu": 155, "not_configured_tu": 85,
            "headers_dependency_coverage_unassessed": 199,
            "dispositions": dispositions, "actors_executed_by_this_gate": False,
            "analyzer_coverage": "UNASSESSED", "repository_coverage": "UNASSESSED"}
