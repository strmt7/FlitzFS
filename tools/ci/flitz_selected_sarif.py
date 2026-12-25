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
    "clang_fs_l0_profile.py": (18814, "61de8c2025f236bb24c6819435bb05ebcdf7350da92b44e9bdb7718ff6f02cd6"),
    "clang_fs_l0_material.py": (21195, "6d7a12599c3ccd63a1486a2bdf1c51d6f9ed37706ccc2989287215b6ae522d96"),
    "clang_fs_l0_material_current.py": (13373, "d01c76f69abd2e97473eef58da1bcf4fe7b57dd9675488e519c5a39bd552b70e"),
    "clang_fs_l0_material_enrollment.json": (68337, "55ff42dffd3131a17cf5e8873c2274aa161a07c0fa2f4d4ee0bf0134ba78f497"),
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
        need(type(current) is dict and set(current) ==
             {"manifest", "policy", "initial", "configuration", "tree"}
             and receipt.get("schema") == "flitz-clang-fs-l0-analyzer-private/2"
             and receipt.get("material_manifest") == current["manifest"]
             and receipt.get("current_policy") == current["policy"]
             and receipt.get("initial_material_receipt") == current["initial"]
             and receipt.get("configuration_receipt") == current["configuration"]
             and receipt.get("current_tree") == current["tree"]
             and type(policy) is dict and policy.get("sourceCommit") == expected_head
             and policy.get("sourceTree") == current["tree"])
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


def main():
    need(len(sys.argv) == 1 and sys.flags.isolated and sys.flags.no_site and sys.flags.dont_write_bytecode)
    env = os.environ
    need(
        env.get("GITHUB_REPOSITORY") == "strmt7/FlitzFS"
        and env.get("GITHUB_REF") == "refs/heads/main"
        and env.get("RUNNER_ENVIRONMENT") == "github-hosted"
        and env.get("RUNNER_OS") == "Linux"
        and env.get("RUNNER_ARCH") == "X64"
        and env.get("GITHUB_RUN_ATTEMPT") == "1"
        and env.get("GITHUB_ACTOR") == env.get("GITHUB_TRIGGERING_ACTOR") == "strmt7"
        and env.get("GITHUB_EVENT_NAME") == "workflow_dispatch"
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

    def pinned(name):
        p = ci / name
        size, sha = CURRENT_MODULES[name]
        raw, stamp = read_role(p, size)
        need(len(raw) == size and hashlib.sha256(raw).hexdigest() == sha)
        return raw, stamp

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
    binding = {"manifest": observer.identity(manifest[0]), "policy": observer.identity(policy[0]),
               "initial": initial_pin, "configuration": observer.identity(config[0]),
               "tree": initial["tree"]}
    need(manifest[0] == initial["manifest"] and policy[0] == material_gate.canonical_json(current_policy)
         and config_doc.get("schema") == "flitz-clang-fs-l0-configuration-private/2"
         and config_doc.get("head") == head and config_doc.get("run") == run
         and config_doc.get("source_policy_commit") == head
         and config_doc.get("source_policy_tree") == binding["tree"]
         and config_doc.get("initial_material_receipt") == initial_pin
         and config_doc.get("material_manifest") == binding["manifest"]
         and config_doc.get("current_policy") == binding["policy"]
         and config_doc.get("tracked_source") == config_doc.get("tracked_source_final")
             == observer.observation_identity(initial))
    doc, material = fs_projection(json_body(receipt[0]), current_policy, canonical, head, run, current=binding)
    final, final_pin = observer.read_initial(material_gate, static_raw, workspace, temp, head, run)
    need(observer.same_observation(initial, final) and final_pin == initial_pin
         and observer.selected_bodies(material_gate, static_raw, canonical) == initial["bodies"]
         and read_role(receipt_file) == receipt and read_role(config_file) == config
         and read_role(manifest_file, 2 * 1024 * 1024) == manifest
         and read_role(policy_file, 1024 * 1024) == policy and read_role(reference_file, 166483) == reference)
    for name in CURRENT_MODULES:
        pinned(name)
    for name, old in material.items():
        need(read_role(canonical / name, len(old[0])) == old)
    # This file is the sole, explicitly named SARIF output. Never upload a directory or an incomplete receipt.
    out = work / "selected-first-party.sarif"
    os.umask(0o077)
    raw = canonical_json(doc)
    need(0 < len(raw) <= 1024 * 1024 and not os.path.lexists(out))
    with out.open("xb") as stream:
        need(stream.write(raw) == len(raw))
    need(read_role(out, len(raw))[0] == raw)
    prop = doc["runs"][0]["properties"]
    print(
        "FLITZ_SELECTED_FIRST_PARTY_SARIF_READY category="
        + FS_CATEGORY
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
        + " repository_coverage=UNASSESSED",
        flush=True,
    )


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, TypeError, KeyError, UnicodeError, IndexError):
        print("FLITZ_SELECTED_FIRST_PARTY_SARIF_HOLD no_upload=YES repository_coverage=UNASSESSED", flush=True)
        raise SystemExit(78) from None
