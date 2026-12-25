"""Project only completed, geometry-joined public first-party Clang findings to SARIF."""

import hashlib
import json
import os
import re
import stat
import sys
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


def fs_projection(receipt, policy, source, expected_head, expected_run, read=read_role):
    """Join the exact completed FS L0 pilot private receipt to its canonical material."""
    need(type(receipt) is dict and receipt.get("schema") == "flitz-clang-fs-l0-analyzer-private/1")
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
        and all(exact_int(index, 0, 164) for index in indices)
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
    canonical = temp / ("flitz-clang-fs-l0-" + run) / "source"
    need(work.resolve(strict=True) == work and canonical.resolve(strict=True) == canonical)
    receipt_file = work / "private-receipt.json"
    policy_file = workspace / "tools/ci/clang_fs_l0_policy.json"
    receipt = read_role(receipt_file)
    policy = read_role(policy_file)
    doc, material = fs_projection(json_body(receipt[0]), json_body(policy[0]), canonical, head, run)
    need(read_role(receipt_file) == receipt and read_role(policy_file) == policy)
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
        + " repository_coverage=UNASSESSED",
        flush=True,
    )


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, TypeError, KeyError, UnicodeError, IndexError):
        print("FLITZ_SELECTED_FIRST_PARTY_SARIF_HOLD no_upload=YES repository_coverage=UNASSESSED", flush=True)
        raise SystemExit(78) from None
