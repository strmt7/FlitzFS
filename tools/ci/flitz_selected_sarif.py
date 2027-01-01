"""Project only completed, geometry-joined public first-party Clang findings to SARIF."""

import hashlib
import json
import os
import re
import stat
import sys
import types
from pathlib import Path, PurePosixPath

CAP = 64 * 1024 * 1024
MAX_RESULTS = 128
SCHEMA = "https://json.schemastore.org/sarif-2.1.0.json"
FS_CATEGORY = "flitz-clang-fs-l0-pilot-first-party-v1"
FS_PILOT = {
    ("flitzfs_blake3", "third_party/blake3/c/blake3.c"),
    ("flitzfs_block_iscsi_controlled_authority_tests", "tests/test_block_iscsi_controlled_authority_v1.cpp"),
    ("flitzfs_core", "src/native_security.cpp"),
}
FS_PUBLIC_ROOTS = ("src/", "include/flitzfs/", "tests/")
EXCLUDED = frozenset(("third_party", "vendor", "external", "vendored"))
CURRENT_MODULES = {
    "clang_fs_l0_profile.py": (
        166699,
        "8dda5d17f47c38615200da2411742ae0fdf41339bb511204c6b1e96f75500765",
        "e6ac3903aedd03f2663e89851d0735f793f41ba3",
    ),
    "clang_fs_l0_material.py": (
        127009,
        "4c2c16db9c2ab9e6e9f73eb4be992280875ea3cc6b1e07d38bcdf861da21f4f2",
        "b72fae69712602c15317e9976584e3b4a13120af",
    ),
    "clang_fs_l0_material_current.py": (
        32379,
        "c4f03ed05492693f6cb95de75dcb06adfdd8bcb9afb0f7874c5318687ea31b5a",
        "c49bb73e2cf0e817519be5cee64fa50c8f1d8cbe",
    ),
    "clang_fs_l0_material_enrollment.json": (
        122960,
        "3863acdd43a921caf09f9fe3a96560e684b44a1f83dec1cf6e20b10a57c72636",
        "2211cdd3436ae8bbf29b1215489e7493d0876507",
    ),
}
AUTOMATIC_MODULES = {
    "flitz_automatic_scoped_sarif.py": (
        16973,
        "73f69e2abc9deb01da184114fecf86ae874de2404ef0215e9ad56211e6df0241",
        "ae6d345d812e76073dd9b14b553134175a402d47",
    ),
    "clang_compile_admission.py": (
        11788,
        "dccbdfd5c37eb2b3ca9ae062a798a017219dbe01067303c1e2656a297a17e2cb",
        "10e082bd755db89074fbd677b1b3474d1a236fe7",
    ),
    "clang_sarif_observation.py": (
        9569,
        "b1be943f135e60fee3916b4050ed476176148a6221a0500ea8c46f5b8b043c09",
        "d412c049e20985a0a86aba4f030583d9f720151e",
    ),
    "clang_l0_dependency_report.py": (
        15434,
        "9f24b16653b256d1b4f3b42c7bb5bdddd8dc40d433226f44a798b0c8789e6063",
        "3e8b4be2bd72e431fefbd2da51e3cf7e38050118",
    ),
    "clang_public_push_gate.py": (
        57966,
        "ccdfbe0d2357b4528c43a341223b43043c84ff048ea2e8498061d5b057dd9274",
        "a055d9ff1ab5cdee1661c1f0b84aa42182a60c45",
    ),
    "clang_public_push_route.py": (
        18676,
        "9adc5f39da8d8b7e91dcdfdf915810bb220eff6dc4bb61ca45f40515f51ded96",
        "38a995579fee50d4bc1ef2ccb1c4d855f8c49ae3",
    ),
}


def need(ok):
    if not ok:
        raise ValueError("fixed selected first-party SARIF admission")


def exact_int(value, low=0, high=MAX_RESULTS):
    return type(value) is int and low <= value <= high


def hex_string(value, width):
    return type(value) is str and re.fullmatch(r"[0-9a-f]{" + str(width) + r"}", value) is not None


def relative_name(name):
    need(type(name) is str and 0 < len(name) <= 300)
    need(re.fullmatch(r"[A-Za-z0-9._+-]+(?:/[A-Za-z0-9._+-]+)*", name) is not None)
    need(all(part not in (".", "..") for part in name.split("/")))
    return name


def canonical_json(value):
    return (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")


def duplicate_free(pairs):
    out = {}
    for key, value in pairs:
        need(key not in out)
        out[key] = value
    return out


def refuse_constant(_):
    raise ValueError("nonfinite JSON value")


def json_body(raw):
    need(type(raw) is bytes and 0 < len(raw) <= CAP)
    return json.loads(raw.decode("utf-8", "strict"), object_pairs_hook=duplicate_free, parse_constant=refuse_constant)


def source_native(raw, width):
    need(width in (40, 64))
    body = b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw
    # SHA-1 is required solely for native Git object identity, never security authority.
    return (hashlib.sha1(body, usedforsecurity=False) if width == 40 else hashlib.sha256(body)).hexdigest()


def stamp(info):
    return (
        info.st_dev,
        info.st_ino,
        info.st_mode,
        info.st_uid,
        info.st_nlink,
        info.st_size,
        info.st_mtime_ns,
        info.st_ctime_ns,
    )


def read_role(path, limit=CAP):
    need(path.is_absolute() and path.resolve(strict=True) == path)
    before = path.lstat()
    need(stat.S_ISREG(before.st_mode) and before.st_nlink == 1 and 0 <= before.st_size <= limit)
    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW), "rb") as stream:
        need(stamp(os.fstat(stream.fileno())) == stamp(before))
        raw = stream.read(before.st_size + 1)
        need(stamp(os.fstat(stream.fileno())) == stamp(before))
    need(len(raw) == before.st_size and stamp(path.lstat()) == stamp(before))
    return raw, stamp(before)


def source_geometry(raw, line, column):
    """Match the pinned Clang producer geometry: strict UTF-8 CR/LF/CRLF, no tab expansion."""
    value = raw.decode("utf-8", "strict")
    need(value.count("\n") + value.count("\r") <= 4_000_000)
    lengths, start = [], 0
    for end in re.finditer(r"\r\n|\r|\n", value):
        need(len(lengths) < 1_999_999)
        lengths.append(end.start() - start)
        start = end.end()
    lengths.append(len(value) - start)
    need(exact_int(line, 1, len(lengths)) and exact_int(column, 1, lengths[line - 1] + 1))


def source_census(rows, width):
    need(type(rows) is list and 0 < len(rows) <= 4096 and width in (40, 64))
    out = []
    names = set()
    for row in rows:
        need(type(row) is list and len(row) == 4)
        name, kind, extent, native = row
        relative_name(name)
        need(
            name not in names
            and kind in ("header", "potential-TU")
            and exact_int(extent, 0, CAP)
            and hex_string(native, width)
        )
        names.add(name)
        out.append((name, extent, native))
    return out


def verify_location(location, census, roots):
    need(type(location) is dict and set(location) == {"source_role_index", "path", "line", "column", "rule"})
    index = location["source_role_index"]
    need(exact_int(index, 0, len(census) - 1))
    path = relative_name(location["path"])
    need(
        path == census[index][0]
        and path.startswith(roots)
        and all(part not in EXCLUDED for part in PurePosixPath(path).parts)
    )
    need(exact_int(location["line"], 1, 999999999) and exact_int(location["column"], 1, 999999999))
    rule = location["rule"]
    need(type(rule) is str and re.fullmatch(r"[A-Za-z0-9._-]{1,128}", rule) is not None)
    return index


def sarif_projection(category, version, selected, route_records, census, roots):
    """Pure projection: one result per actual routed role, no severity invention or filtering."""
    need(type(category) is str and re.fullmatch(r"[a-z0-9-]{1,80}", category) is not None)
    need(type(version) is str and re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version) is not None)
    need(
        type(selected) is list
        and 0 < len(selected) <= 21
        and selected == sorted(set(selected))
        and all(exact_int(unit, 0, 4095) for unit in selected)
    )
    need(type(route_records) is list and len(route_records) == len(selected))
    rows, total, withheld = [], 0, 0
    for unit, record in zip(selected, route_records, strict=True):
        need(
            type(record) is dict
            and set(record) == {"unit", "state", "producer_findings", "withheld_by_policy", "routes"}
        )
        count, omitted = record["producer_findings"], record["withheld_by_policy"]
        need(type(record["unit"]) is int and record["unit"] == unit and record["state"] == "OBSERVED_TYPED_ROUTE")
        need(exact_int(count, 0, 64) and exact_int(omitted, 0, count) and type(record["routes"]) is list)
        need(len(record["routes"]) + omitted == count)
        for location in record["routes"]:
            verify_location(location, census, roots)
            rows.append((unit, location))
        total += count
        withheld += omitted
    need(len(rows) <= MAX_RESULTS and len(rows) + withheld == total)
    rules = sorted({row["rule"] for _, row in rows})
    rule_indices = {rule: i for i, rule in enumerate(rules)}
    rows.sort(
        key=lambda pair: (pair[0], pair[1]["source_role_index"], pair[1]["line"], pair[1]["column"], pair[1]["rule"])
    )
    results = []
    for unit, row in rows:
        rule = row["rule"]
        results.append(
            {
                "ruleId": rule,
                "ruleIndex": rule_indices[rule],
                "message": {"text": "Clang Static Analyzer reported " + rule + " in this selected first-party scope."},
                "locations": [
                    {
                        "physicalLocation": {
                            "artifactLocation": {"uri": row["path"]},
                            "region": {"startLine": row["line"], "startColumn": row["column"]},
                        }
                    }
                ],
                "properties": {"producerUnit": unit, "sourceRoleIndex": row["source_role_index"]},
            }
        )
    # The producer's rule IDs and geometry remain exact; source text, private paths, and raw messages
    # never enter this output. No severity or CodeQL equivalence is inferred. GitHub may fingerprint/deduplicate.
    doc = {
        "$schema": SCHEMA,
        "version": "2.1.0",
        "runs": [
            {
                "automationDetails": {"id": category + "/"},
                "tool": {
                    "driver": {
                        "name": "Clang Static Analyzer",
                        "version": version,
                        "informationUri": "https://clang.llvm.org/docs/ClangStaticAnalyzer.html",
                        "rules": [
                            {"id": rule, "name": rule, "shortDescription": {"text": "Clang rule " + rule}}
                            for rule in rules
                        ],
                    }
                },
                "invocations": [{"executionSuccessful": True}],
                "results": results,
                "properties": {
                    "selectedUnitCount": len(selected),
                    "producerFindings": total,
                    "firstPartyResults": len(results),
                    "outsideSelectedFirstPartyScope": withheld,
                    "repositoryCoverage": "UNASSESSED",
                },
            }
        ],
    }
    return doc


def fs_projection(receipt, policy, source, expected_head, expected_run, read=read_role, current=None):
    """Join the completed pilot to canonical material; v1 is historical pure controls only."""
    need(type(receipt) is dict)
    if current is None:
        need(receipt.get("schema") == "flitz-clang-fs-l0-analyzer-private/1")
    else:
        need(
            type(current) is dict
            and set(current) == {"manifest", "policy", "initial", "configuration", "tree"}
            and receipt.get("schema") == "flitz-clang-fs-l0-analyzer-private/2"
            and receipt.get("material_manifest") == current["manifest"]
            and receipt.get("current_policy") == current["policy"]
            and receipt.get("initial_material_receipt") == current["initial"]
            and receipt.get("configuration_receipt") == current["configuration"]
            and receipt.get("current_tree") == current["tree"]
            and type(policy) is dict
            and policy.get("sourceCommit") == expected_head
            and policy.get("sourceTree") == current["tree"]
        )
    need(
        hex_string(expected_head, 40)
        and receipt.get("head") == expected_head
        and receipt.get("run") == expected_run
        and re.fullmatch(r"[0-9]{1,32}", expected_run) is not None
    )
    need(
        receipt.get("selection") == "pilot"
        and receipt.get("product_build") is False
        and receipt.get("repository_coverage") == "UNASSESSED"
    )
    need(type(policy) is dict and type(receipt.get("aggregate")) is dict)
    indices, units, routes = (receipt.get(name) for name in ("indices", "units", "public_finding_routes"))
    need(
        type(indices) is list
        and len(indices) == 3
        and indices == sorted(set(indices))
        and all(exact_int(index, 0, 165) for index in indices)
    )
    need(type(units) is list and len(units) == 3 and type(routes) is list and len(routes) == 3)
    census = source_census(policy["sourceCensus"], 40)
    aggregate = receipt["aggregate"]
    for field in ("selected", "analyzer_attempted", "dependency_closed", "producer_reports", "textminimal_joined"):
        need(aggregate.get(field) == 3 and type(aggregate[field]) is int)
    need(aggregate.get("held") == 0 and type(aggregate["held"]) is int)
    material = {}
    actual_pilot = set()
    for index, unit, route in zip(indices, units, routes, strict=True):
        need(
            type(unit) is dict
            and type(unit.get("index")) is int
            and unit.get("index") == index
            and unit.get("state") == "OBSERVED"
        )
        count = unit.get("producer_findings")
        need(
            exact_int(count, 0, 64)
            and type(route) is dict
            and route.get("unit") == index
            and route.get("producer_findings") == count
        )
        for key in ("dependency_command", "analyzer_command"):
            command = unit.get(key)
            need(
                type(command) is dict
                and command.get("reason") == "natural"
                and type(command.get("rc")) is int
                and command.get("rc") == 0
            )
        need(unit.get("geometry", {}).get("state") == "OBSERVED_PRODUCER_LOCATION_JOIN")
        text = unit.get("textminimal", {})
        need(
            text.get("state") == "OBSERVED_TEXTMINIMAL_SARIF_JOIN"
            and type(text.get("warning_headers")) is int
            and text.get("warning_headers") == count
        )
        target, path = unit.get("target"), unit.get("source")
        need(type(target) is str and type(path) is str and path.startswith(str(source) + "/"))
        rel = relative_name(path[len(str(source)) + 1 :])
        need((target, rel) in FS_PILOT and (target, rel) not in actual_pilot)
        actual_pilot.add((target, rel))
        roles = unit.get("dependencies", {}).get("roles")
        need(type(roles) is dict and type(route.get("routes")) is list)
        for location in route["routes"]:
            role_index = verify_location(location, census, FS_PUBLIC_ROOTS)
            name, extent, native = census[role_index]
            file = source / name
            expected = roles.get(str(file))
            need(type(expected) is dict and expected.get("kind") == "project")
            identity = expected.get("identity")
            need(
                type(identity) is dict
                and set(identity) == {"bytes", "sha256"}
                and type(identity["bytes"]) is int
                and identity["bytes"] == extent
                and hex_string(identity["sha256"], 64)
            )
            raw, before = read(file, extent)
            need(
                len(raw) == extent
                and hashlib.sha256(raw).hexdigest() == identity["sha256"]
                and source_native(raw, 40) == native
            )
            source_geometry(raw, location["line"], location["column"])
            if name in material:
                need(material[name] == (raw, before))
            else:
                material[name] = (raw, before)
    need(actual_pilot == FS_PILOT)
    total = sum(unit["producer_findings"] for unit in units)
    need(
        type(aggregate.get("reported_findings")) is int
        and type(aggregate.get("textminimal_warning_headers")) is int
        and aggregate["reported_findings"] == aggregate["textminimal_warning_headers"] == total
    )
    doc = sarif_projection(FS_CATEGORY, "23.1.8", indices, routes, census, FS_PUBLIC_ROOTS)
    if current is not None:
        prop = doc["runs"][0]["properties"]
        prop["materialManifestSHA256"] = current["manifest"]["sha256"]
        prop["sourceCommit"] = expected_head
        prop["sourceTree"] = current["tree"]
    return doc, material


def identity(raw):
    need(type(raw) is bytes)
    return {"bytes": len(raw), "sha256": hashlib.sha256(raw).hexdigest()}


def known_direct(row):
    need(
        type(row) is dict
        and type(row.get("rc")) is int
        and row["rc"] == 0
        and row.get("reason") == "natural"
        and row.get("retired") is True
        and row.get("pidfdObservation") is True
        and row.get("knownDirectClose") is True
        and row.get("descendants") == "UNASSESSED"
    )


def below(path, root):
    need(type(path) is str and path.startswith(str(root) + "/"))
    return relative_name(path[len(str(root)) + 1 :])


def automatic_basis(index, unit, row, compiler, source, work, configure, includes, guard):
    """Join both observed argv to the exact admitted configured row, then normalize only named transient roles."""
    need(
        exact_int(index, 0, 165)
        and type(row) is dict
        and set(row) == {"source", "target", "object", "directory", "report", "argv"}
        and all(unit.get(key) == row[key] for key in ("source", "target", "object"))
    )
    lang = "c" if row["source"].endswith(".c") else "cxx"
    relative = below(row["source"], source)
    need(PurePosixPath(relative).suffix in ((".c",) if lang == "c" else (".cc", ".cpp", ".cxx")))
    need(
        type(compiler) is dict
        and set(compiler) == {"c", "cxx"}
        and all(guard.absolute(value) == value for value in compiler.values())
    )
    report = str(configure / "reports" / f"unit-{index:05d}.sarif")
    dep = str(work / f"unit-{index:05d}.d")
    args = row["argv"]
    need(
        type(args) is list
        and 6 < len(args) <= 512
        and all(type(arg) is str and 0 < len(arg) <= 4096 for arg in args)
        and args[0] == compiler[lang]
        and row["report"] == report
        and args[-6:] == ["--analyze", "-Xanalyzer", "-analyzer-output=sarif", "-o", report, row["source"]]
        and "-fno-caret-diagnostics" not in args
    )
    first, second = unit["dependency_command"], unit["analyzer_command"]
    known_direct(first)
    known_direct(second)
    need(
        first.get("cwd") == second.get("cwd") == row["directory"]
        and first.get("label") == f"unit-{index:05d}-dependency"
        and second.get("label") == f"unit-{index:05d}-analyze"
        and first.get("argv") == [*args[:-6], "-M", "-MF", dep, "-MT", f"flitz_clang_unit_{index:04d}", row["source"]]
        and second.get("argv") == [*args[:-6], "-fno-caret-diagnostics", *args[-6:]]
    )
    build = source / "build-portable"
    directory = "." if row["directory"] == str(build) else below(row["directory"], build)
    obj = below(row["object"], build)
    need(
        obj.endswith(".o")
        and type(includes) is list
        and 0 < len(includes) <= 128
        and len(set(includes)) == len(includes)
    )
    approved_includes = [relative_name(name) for name in includes]
    normalized = []
    machine = guard.MACHINE.get(relative, ())
    machine_seen = []
    std_seen = False
    inner, pos = args[1:-6], 0
    while pos < len(inner):
        arg = inner[pos]
        pos += 1
        need(all(32 <= ord(ch) <= 126 for ch in arg) and not any(ch in arg for ch in r"\\;|&<>`$"))
        if arg in ("-I", "-isystem", "-iquote"):
            need(pos < len(inner))
            name = below(inner[pos], source)
            need(any(name == root or name.startswith(root + "/") for root in approved_includes))
            normalized.extend((arg, "source/" + name))
            pos += 1
            continue
        # The admitted configured row already checks exact machine/macro/standard/flags.
        # Do not silently normalize an unknown pathname hidden in another argument.
        need("/" not in arg and not arg.startswith("@"))
        if arg.startswith(("-D", "-U")):
            need(guard.DEFINE.fullmatch(arg[2:]) is not None and (not arg.startswith("-U") or "=" not in arg))
        elif arg.startswith("-std="):
            need(not std_seen and arg[5:] in guard.STD and (("++" in arg) == (lang == "cxx")))
            std_seen = True
        elif arg in guard.ALL_MACHINE:
            need(arg in machine and arg not in machine_seen)
            machine_seen.append(arg)
        else:
            need(
                arg in guard.SIMPLE
                or (
                    guard.FLAG.fullmatch(arg) is not None
                    and arg not in ("-Wa", "-Wl", "-Wp")
                    and not arg.startswith(
                        ("-Wno-analyzer", "-Wno-static-analyzer", "-Wno-everything", "-Wa=", "-Wl=", "-Wp=")
                    )
                )
            )
        normalized.append(arg)
    need(tuple(machine_seen) == machine)
    basis = {
        "compiler_role": lang,
        "directory_within_build": directory,
        "source": relative,
        "arguments": normalized,
        "analyzer_suffix": [
            "-fno-caret-diagnostics",
            "--analyze",
            "-Xanalyzer",
            "-analyzer-output=sarif",
            "-o",
            "report",
            "source",
        ],
    }
    return hashlib.sha256(canonical_json(basis)).hexdigest()


def automatic_authority(receipt, config, calibration, binding, head, run, before, gate, route_gate):
    """Exact same-job source admission, not a fresh scan or authority from a receipt alone."""
    need(
        hex_string(before, 40)
        and before not in (head, "0" * 40)
        and calibration.get("schema") == "flitz-clang-calibration-private/2"
        and calibration.get("head") == head
        and calibration.get("run") == run
        and type(calibration.get("attempt")) is int
        and calibration["attempt"] == 1
        and calibration.get("coverage") == "UNASSESSED"
    )
    push = route_gate.pilot_basis(receipt.get("push_admission"), gate)
    need(
        push
        == route_gate.pilot_basis(config.get("push_admission"), gate)
        == route_gate.pilot_basis(calibration.get("push_admission"), gate)
    )
    result = push["result"]
    need(
        result.get("head") == head
        and result.get("before") == before
        and result.get("tree") == binding["tree"]
        and push["claim"] == {"head": head, "before": before, "commits": 1}
    )
    commands = calibration.get("commands")
    need(type(commands) is list and len(commands) == 11)
    for row in commands:
        known_direct(row)


def automatic_projection(
    receipt,
    policy,
    source,
    work,
    configure,
    config,
    initial_bodies,
    head,
    run,
    binding,
    banner,
    common,
    guard,
    base,
    geo,
    read=read_role,
):
    """Normalize one actual, complete pilot and independently preserve the retained raw primary routes."""
    manual, routed = fs_projection(receipt, policy, source, head, run, read=read, current=binding)
    census = source_census(policy["sourceCensus"], 40)
    by_name = {name: (idx, extent, native) for idx, (name, extent, native) in enumerate(census)}
    pins, report_reads, normalized = {}, {}, []
    material = {}
    need(type(policy["material"]) is list and 0 < len(policy["material"]) <= 4096)
    for name, extent, sha, native in policy["material"]:
        relative_name(name)
        need(name not in material and exact_int(extent, 0, CAP) and hex_string(sha, 64) and hex_string(native, 40))
        material[name] = {"bytes": extent, "sha256": sha, "native": native}
    need(type(initial_bodies) is dict and set(initial_bodies) == set(material))
    configured = config["configuration_capture"]["configuration"]["admission"]
    rows = configured["rows"]
    need(
        configured.get("state") == "ADMISSION_CONSISTENCY_ONLY_NO_EXECUTION"
        and type(configured.get("selected_units")) is int
        and configured["selected_units"] == 166
        and type(rows) is list
        and len(rows) == 166
    )
    for index, unit, route in zip(receipt["indices"], receipt["units"], receipt["public_finding_routes"], strict=True):
        basis = automatic_basis(
            index, unit, rows[index], config["compiler"], source, work, configure, policy["includes"], guard
        )
        roles = unit["dependencies"]["roles"]
        need(type(roles) is dict and 0 < len(roles) <= 32768)
        public = []
        for path, role in roles.items():
            need(
                type(role) is dict
                and set(role) == {"kind", "identity"}
                and role["kind"] in ("project", "llvm", "system")
            )
            identity_value = role["identity"]
            need(
                type(identity_value) is dict
                and set(identity_value) == {"bytes", "sha256"}
                and exact_int(identity_value["bytes"], 0, CAP)
                and hex_string(identity_value["sha256"], 64)
            )
            if role["kind"] != "project":
                need(type(path) is str and path.startswith("/") and not path.startswith(str(source) + "/"))
                continue
            name = below(path, source)
            expected = material[name]
            need(identity_value == {key: expected[key] for key in ("bytes", "sha256")})
            raw = initial_bodies[name]
            need(identity(raw) == identity_value and source_native(raw, 40) == expected["native"])
            if common.first_party(name, FS_PUBLIC_ROOTS):
                need(name in by_name and by_name[name][1:] == (expected["bytes"], expected["native"]))
                public.append(name)
                need(name not in pins or pins[name] == expected)
                pins[name] = expected
        public.sort()
        need(len(public) == len(set(public)))
        report = configure / "reports" / f"unit-{index:05d}.sarif"
        raw, mark = read(report, base.REPORT_LIMIT)
        need(identity(raw) == unit["report"])
        counts = base.report(raw, banner)
        doc = json_body(raw)
        run_row = doc["runs"][0]
        need(
            counts == unit["base_report"]
            and counts["findings"] == unit["producer_findings"]
            and run_row["columnKind"] == common.COLUMN_KIND
        )
        actual_routes, outside = [], 0
        for finding in run_row["results"]:
            physical = finding["locations"][0]["physicalLocation"]
            absolute = geo.file_uri(physical["artifactLocation"]["uri"])
            need(absolute in roles)
            role = roles[absolute]
            region = physical["region"]
            line, column, rule = region["startLine"], region["startColumn"], finding["ruleId"]
            if role["kind"] != "project":
                outside += 1
                continue
            name = below(absolute, source)
            if name not in public:
                outside += 1
                continue
            location = {
                "source_role_index": by_name[name][0],
                "path": name,
                "line": line,
                "column": column,
                "rule": rule,
            }
            verify_location(location, census, FS_PUBLIC_ROOTS)
            actual_routes.append(location)
        actual_routes.sort(key=lambda row: (row["source_role_index"], row["line"], row["column"], row["rule"]))
        need(actual_routes == route["routes"] and outside == route["withheld_by_policy"])
        report_reads[report] = (raw, mark)
        normalized.append(
            {
                "index": index,
                "target": unit["target"],
                "source": below(unit["source"], source),
                "basis_sha256": basis,
                "report_sha256": unit["report"]["sha256"],
                "state": unit["geometry"]["state"],
                "column_kind": run_row["columnKind"],
                "dependency_closed": True,
                "analyzer_closed": True,
                "public_dependencies": public,
                "producer_findings": unit["producer_findings"],
                "outside_scope": outside,
                "routes": [{key: row[key] for key in ("path", "line", "column", "rule")} for row in actual_routes],
            }
        )
    context = {
        "repository": "strmt7/FlitzFS",
        "profile": "fs-configured-pilot-v1",
        "head": head,
        "tree": binding["tree"],
        "run": run,
        "material_sha256": binding["manifest"]["sha256"],
        "policy_sha256": binding["policy"]["sha256"],
        "clang_version": "23.1.8",
    }
    category, doc = common.build(context, normalized, pins, {name: body[0] for name, body in routed.items()})
    current, historical = doc["runs"][0]["properties"], manual["runs"][0]["properties"]
    need(
        all(
            current[key] == historical[key]
            for key in (
                "selectedUnitCount",
                "producerFindings",
                "firstPartyResults",
                "outsideSelectedFirstPartyScope",
                "repositoryCoverage",
            )
        )
    )

    # Same complete locations and rule multiplicity; ordinal presentation differs.
    def comparable(value):
        return sorted(
            (row["properties"]["producerUnit"], row["ruleId"], canonical_json(row["locations"]))
            for row in value["runs"][0]["results"]
        )

    need(comparable(doc) == comparable(manual))
    return category, doc, routed, report_reads


def read_automatic_banner(known, config, calibration, read=read_role):
    retained = {}
    banners = []
    for label, lang, ordinal in (("clang-c-version", "c", 3), ("clang-cxx-version", "cxx", 4)):
        row = calibration["commands"][ordinal]
        known_direct(row)
        need(row["argv"] == [config["compiler"][lang], "--version"])
        receipt_path = known / (label + ".receipt.json")
        retained[receipt_path] = read(receipt_path, 1024 * 1024)
        need(json_body(retained[receipt_path][0]) == row)
        for stream in ("stdout", "stderr"):
            path = known / (label + "." + stream)
            retained[path] = read(path, 64 * 1024 * 1024)
            need(identity(retained[path][0]) == row[stream])
        banner = retained[known / (label + ".stdout")][0].decode("utf-8", "strict").splitlines()[0]
        need(re.fullmatch(r"clang version 23\.1\.8(?: [\x20-\x7e]+)?", banner) is not None)
        banners.append(banner)
    need(banners[0] == banners[1])
    return banners[0], retained


def main():
    need(len(sys.argv) == 1 and sys.flags.isolated and sys.flags.no_site and sys.flags.dont_write_bytecode)
    env = os.environ
    automatic = env.get("GITHUB_EVENT_NAME") == "push"
    need(
        not automatic
        or (
            env.get("GITHUB_JOB") == "calibration"
            and env.get("FLITZ_AUTOMATIC_SCOPED_SARIF") == "FS_CONFIGURED_PILOT_R1"
            and hex_string(env.get("FLITZ_AUTO_EXPECTED_BEFORE"), 40)
        )
    )
    need(
        env.get("GITHUB_REPOSITORY") == "strmt7/FlitzFS"
        and env.get("GITHUB_REF") == "refs/heads/main"
        and env.get("RUNNER_ENVIRONMENT") == "github-hosted"
        and env.get("RUNNER_OS") == "Linux"
        and env.get("RUNNER_ARCH") == "X64"
        and env.get("GITHUB_RUN_ATTEMPT") == "1"
        and env.get("GITHUB_ACTOR") == env.get("GITHUB_TRIGGERING_ACTOR") == "strmt7"
        and env.get("GITHUB_EVENT_NAME") in ("workflow_dispatch", "push")
        and env.get("FLITZ_ANALYSIS_SELECTION") == "pilot"
        and env.get("FLITZ_L0_PUBLIC") == "public:false"
        and env.get("GITHUB_WORKFLOW_REF")
        == "strmt7/FlitzFS/.github/workflows/clang-fs-l0-configuration.yml@refs/heads/main"
        and "GH_TOKEN" not in env
        and "GITHUB_TOKEN" not in env
    )
    head, run = env.get("GITHUB_SHA"), env.get("GITHUB_RUN_ID")
    need(
        head == env.get("EXPECTED_HEAD") == env.get("GITHUB_WORKFLOW_SHA")
        and hex_string(head, 40)
        and type(run) is str
        and re.fullmatch(r"[0-9]{1,32}", run) is not None
    )
    temp, workspace = Path(env["RUNNER_TEMP"]), Path(env["GITHUB_WORKSPACE"])
    need(
        temp.resolve(strict=True) == temp
        and workspace.resolve(strict=True) == workspace
        and not temp.is_relative_to(workspace)
        and not workspace.is_relative_to(temp)
    )
    work = temp / ("flitz-clang-fs-l0-analysis-" + run)
    configure = temp / ("flitz-clang-fs-l0-" + run)
    canonical = configure / "source"
    need(work.resolve(strict=True) == work and canonical.resolve(strict=True) == canonical)
    ci = workspace / "tools/ci"
    selected_modules = CURRENT_MODULES | (AUTOMATIC_MODULES if automatic else {})
    module_reads = {}

    def pinned(name):
        p = ci / name
        size, sha, native = selected_modules[name]
        raw, mark = read_role(p, size)
        need(len(raw) == size and hashlib.sha256(raw).hexdigest() == sha and source_native(raw, 40) == native)
        if name in module_reads:
            need(module_reads[name] == (raw, mark))
        else:
            module_reads[name] = (raw, mark)
        return raw, mark

    def load(name):
        raw, _ = pinned(name)
        obj = types.ModuleType("exact_sarif_" + name.replace(".", "_"))
        obj.__file__ = str(ci / name)
        sys.modules[obj.__name__] = obj
        exec(compile(raw, obj.__file__, "exec", dont_inherit=True, optimize=0), obj.__dict__)
        return obj

    material_gate = load("clang_fs_l0_material.py")
    observer = load("clang_fs_l0_material_current.py")
    profile = load("clang_fs_l0_profile.py")
    static_raw, _ = pinned("clang_fs_l0_material_enrollment.json")
    reference_file = ci / "clang_fs_l0_policy.json"
    reference = read_role(reference_file, 166483)
    profile.load_policy(reference[0])
    initial, initial_pin = observer.read_initial(material_gate, static_raw, workspace, temp, head, run)
    current_policy = profile.derive_current_policy(reference[0], static_raw, initial, material_gate)
    need(observer.selected_bodies(material_gate, static_raw, canonical) == initial["bodies"])
    receipt_file = work / "private-receipt.json"
    config_file = configure / "private-receipt.json"
    manifest_file = configure / "current-manifest.json"
    policy_file = configure / "current-policy.json"
    receipt = read_role(receipt_file)
    config = read_role(config_file)
    manifest = read_role(manifest_file, 2 * 1024 * 1024)
    policy = read_role(policy_file, 1024 * 1024)
    config_doc = json_body(config[0])
    binding = {
        "manifest": observer.identity(manifest[0]),
        "policy": observer.identity(policy[0]),
        "initial": initial_pin,
        "configuration": observer.identity(config[0]),
        "tree": initial["tree"],
    }
    need(
        manifest[0] == initial["manifest"]
        and policy[0] == material_gate.canonical_json(current_policy)
        and config_doc.get("schema") == "flitz-clang-fs-l0-configuration-private/2"
        and config_doc.get("head") == head
        and config_doc.get("run") == run
        and config_doc.get("source_policy_commit") == head
        and config_doc.get("source_policy_tree") == binding["tree"]
        and config_doc.get("initial_material_receipt") == initial_pin
        and config_doc.get("material_manifest") == binding["manifest"]
        and config_doc.get("current_policy") == binding["policy"]
        and config_doc.get("tracked_source")
        == config_doc.get("tracked_source_final")
        == observer.observation_identity(initial)
    )
    supplemental = {}
    category = FS_CATEGORY
    receipt_doc = json_body(receipt[0])
    if automatic:
        known = temp / ("flitz-clang-calibration-" + run)
        need(known.resolve(strict=True) == known)
        calibration_path = known / "private-receipt.json"
        calibration_file = read_role(calibration_path, 32 * 1024 * 1024)
        need(identity(calibration_file[0]) == config_doc.get("known_controls_receipt"))
        supplemental[calibration_path] = calibration_file
        calibration = json_body(calibration_file[0])
        common = load("flitz_automatic_scoped_sarif.py")
        guard = load("clang_compile_admission.py")
        base = load("clang_sarif_observation.py")
        geo = load("clang_l0_dependency_report.py")
        gate = load("clang_public_push_gate.py")
        route_gate = load("clang_public_push_route.py")
        automatic_authority(
            receipt_doc,
            config_doc,
            calibration,
            binding,
            head,
            run,
            env["FLITZ_AUTO_EXPECTED_BEFORE"],
            gate,
            route_gate,
        )
        banner, banner_reads = read_automatic_banner(known, config_doc, calibration)
        supplemental.update(banner_reads)
        category, doc, material, report_reads = automatic_projection(
            receipt_doc,
            current_policy,
            canonical,
            work,
            configure,
            config_doc,
            initial["bodies"],
            head,
            run,
            binding,
            banner,
            common,
            guard,
            base,
            geo,
        )
        need(not set(supplemental).intersection(report_reads))
        supplemental.update(report_reads)
    else:
        doc, material = fs_projection(receipt_doc, current_policy, canonical, head, run, current=binding)
    final, final_pin = observer.read_initial(material_gate, static_raw, workspace, temp, head, run)
    need(
        observer.same_observation(initial, final)
        and final_pin == initial_pin
        and observer.selected_bodies(material_gate, static_raw, canonical) == initial["bodies"]
        and read_role(receipt_file) == receipt
        and read_role(config_file) == config
        and read_role(manifest_file, 2 * 1024 * 1024) == manifest
        and read_role(policy_file, 1024 * 1024) == policy
        and read_role(reference_file, 166483) == reference
    )
    for name in selected_modules:
        need(name in module_reads)
        pinned(name)
    for path, old in supplemental.items():
        need(read_role(path, len(old[0])) == old)
    for name, old in material.items():
        need(read_role(canonical / name, len(old[0])) == old)
    # This file is the sole, explicitly named SARIF output. Never upload a directory or an incomplete receipt.
    out = work / ("automatic-selected-first-party.sarif" if automatic else "selected-first-party.sarif")
    os.umask(0o077)
    raw = canonical_json(doc)
    need(0 < len(raw) <= 1024 * 1024 and not os.path.lexists(out))
    with out.open("xb") as stream:
        need(stream.write(raw) == len(raw))
    need(read_role(out, len(raw))[0] == raw)
    prop = doc["runs"][0]["properties"]
    print(
        (
            "FLITZ_AUTOMATIC_SCOPED_SARIF_READY category="
            if automatic
            else "FLITZ_SELECTED_FIRST_PARTY_SARIF_READY category="
        )
        + category
        + " selected=3 results="
        + str(prop["firstPartyResults"])
        + " outside_scope="
        + str(prop["outsideSelectedFirstPartyScope"])
        + " bytes="
        + str(len(raw))
        + " sha256="
        + hashlib.sha256(raw).hexdigest()
        + " material_manifest_sha256="
        + binding["manifest"]["sha256"]
        + (" scope_sha256=" + prop["scopeSHA256"] if automatic else "")
        + " repository_coverage=UNASSESSED",
        flush=True,
    )


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, TypeError, KeyError, UnicodeError, IndexError):
        print("FLITZ_SELECTED_FIRST_PARTY_SARIF_HOLD no_upload=YES repository_coverage=UNASSESSED", flush=True)
        raise SystemExit(78) from None
