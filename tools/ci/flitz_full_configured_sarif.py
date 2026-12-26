"""Complete configured FS first-party Clang SARIF dry-run projection.

Pure bounded transport and merge. No Git, compiler, network, upload or process launch.
The caller must supply independently verified current binding, complete source census,
and exact held source bodies. A missing or held shard is never converted to an empty scan.
"""

import base64
import hashlib
import json
import re
from collections import namedtuple

CATEGORY = "flitz-clang-fs-linux-cpu-configured-first-party-v1"
SCHEMA = "flitz-fs-configured-clang-shard/1"
OUTPUT_LIMIT = 32768
MAX_SHARD_RESULTS = 128
MAX_RESULTS = 8 * MAX_SHARD_RESULTS
MAX_SOURCE_BYTES = 128 * 1024 * 1024
ROSTER = (166, 158, 95, 223)
EXTENDED_ROSTER = (170, 162, 91, 231)
EXTENDED_SCHEMA = "flitz-fs-configured-clang-shard/2"
EXTENDED_CATEGORY = "flitz-clang-fs-linux-cpu-extended-configured-first-party-v1"
EXTENDED_MAX_RESULTS = 9 * MAX_SHARD_RESULTS
RECEIPT_ROSTER = (172, 164, 93, 239)
RECEIPT_SCHEMA = "flitz-fs-configured-clang-shard/3"
RECEIPT_CATEGORY = "flitz-clang-fs-linux-cpu-receipt-configured-first-party-v1"
RECEIPT_MAX_RESULTS = 9 * MAX_SHARD_RESULTS
# Three explicit reviewed profiles only. No caller-supplied geometry or
# automatic promotion from either historical complete dashboard.
Scope = namedtuple(
    "Scope", "roster shards targets census_rows material_rows tu_count max_results schema receipt_schema category"
)
BASE_SCOPE = Scope(
    ROSTER, 8, 107, 476, 504, 253, MAX_RESULTS, SCHEMA,
    "flitz-clang-fs-l0-analyzer-private/2", CATEGORY,
)
EXTENDED_SCOPE = Scope(
    EXTENDED_ROSTER, 9, 111, 484, 513, 253, EXTENDED_MAX_RESULTS, EXTENDED_SCHEMA,
    "flitz-clang-fs-l0-extended-analyzer-private/1", EXTENDED_CATEGORY,
)
RECEIPT_SCOPE = Scope(
    RECEIPT_ROSTER, 9, 113, 496, 527, 257, RECEIPT_MAX_RESULTS, RECEIPT_SCHEMA,
    "flitz-clang-fs-l0-receipt-dashboard-analyzer-private/1", RECEIPT_CATEGORY,
)
CENSUS_METADATA_ONLY = ("tools/dev/packed_inode_compatibility.cpp", 18331, "d67bf6fa354b40c8900b238fc0c7e5213f1a0077")
STATIC_METADATA_ONLY = {
    "tools/dev/compatibility/CMakeLists.txt": ("cmake", "100644", "1953c223ef5a5502da98a8a40ea3998e5fa98bbc"),
    "tools/dev/legacy_codec_cross/CMakeLists.txt": ("cmake", "100644", "a88d0e89507bb9578c1e21a7dc2cf5e3fa308b53"),
    CENSUS_METADATA_ONLY[0]: ("potential-TU", "100644", CENSUS_METADATA_ONLY[2]),
}
BINDING_KEYS = frozenset(("head", "tree", "manifest", "graph", "compiler", "route_shape", "census", "run", "attempt"))


def need(ok):
    if not ok:
        raise ValueError("fixed complete configured FS SARIF admission")


def scope(extended=False, receipt_dashboard=False):
    need(type(extended) is bool and type(receipt_dashboard) is bool and not (extended and receipt_dashboard))
    return RECEIPT_SCOPE if receipt_dashboard else EXTENDED_SCOPE if extended else BASE_SCOPE


def exact_int(value, lower, upper):
    return type(value) is int and lower <= value <= upper


def hex_string(value, width):
    return type(value) is str and re.fullmatch(r"[a-f0-9]{" + str(width) + r"}", value) is not None


def canonical(value):
    return (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False) + "\n").encode(
        "ascii"
    )


def unique_pairs(pairs):
    out = {}
    for key, value in pairs:
        need(key not in out)
        out[key] = value
    return out


def refuse_constant(_):
    raise ValueError("nonfinite complete configured SARIF transport")


def binding(value):
    need(type(value) is dict and set(value) == BINDING_KEYS)
    need(hex_string(value["head"], 40) and hex_string(value["tree"], 40))
    for role in ("manifest", "graph", "compiler", "route_shape", "census"):
        need(hex_string(value[role], 64))
    need(type(value["run"]) is str and re.fullmatch(r"[0-9]{1,32}", value["run"]) is not None)
    need(value["attempt"] == 1 and type(value["attempt"]) is int)
    return value


def shard_indices(shard, *, extended=False, receipt_dashboard=False):
    profile = scope(extended, receipt_dashboard)
    need(exact_int(shard, 0, profile.shards - 1))
    return list(range(shard * 21, min(shard * 21 + 21, profile.roster[0])))


def shard_record(value, expected, census, selected, *, extended=False, receipt_dashboard=False):
    profile = scope(extended, receipt_dashboard)
    need(type(value) is dict)
    need(set(value) == {"schema", "binding", "shard", "roster", "receipt", "aggregate", "routes"})
    need(value["schema"] == profile.schema and binding(value["binding"]) == binding(expected))
    need(type(value["roster"]) is list and value["roster"] == list(profile.roster))
    need(all(type(v) is int for v in value["roster"]))
    need(hex_string(value["receipt"], 64))
    indices = shard_indices(value["shard"], extended=extended, receipt_dashboard=receipt_dashboard)
    count = len(indices)
    aggregate = value["aggregate"]
    need(type(aggregate) is dict)
    need(
        set(aggregate)
        == {
            "selected",
            "analyzer_attempted",
            "dependency_closed",
            "producer_reports",
            "textminimal_joined",
            "reported_findings",
            "held",
        }
    )
    for key in ("selected", "analyzer_attempted", "dependency_closed", "producer_reports", "textminimal_joined"):
        need(type(aggregate[key]) is int and aggregate[key] == count)
    need(type(aggregate["held"]) is int and aggregate["held"] == 0)
    need(exact_int(aggregate["reported_findings"], 0, count * 64))
    need(type(value["routes"]) is list and len(value["routes"]) == count)
    routed = producer = outside = 0
    for index, row in zip(indices, value["routes"], strict=True):
        need(type(row) is dict and set(row) == {"unit", "state", "producer_findings", "withheld_by_policy", "routes"})
        need(type(row["unit"]) is int and row["unit"] == index and row["state"] == "OBSERVED_TYPED_ROUTE")
        n, withheld = row["producer_findings"], row["withheld_by_policy"]
        need(exact_int(n, 0, 64) and exact_int(withheld, 0, n))
        need(type(row["routes"]) is list and len(row["routes"]) + withheld == n)
        for loc in row["routes"]:
            selected.verify_location(loc, census, selected.FS_PUBLIC_ROOTS)
        producer += n
        routed += len(row["routes"])
        outside += withheld
    need(routed <= MAX_SHARD_RESULTS and producer == aggregate["reported_findings"] and routed + outside == producer)
    return value


def encode_shard(value, expected, census, selected, *, extended=False, receipt_dashboard=False):
    row = shard_record(value, expected, census, selected, extended=extended, receipt_dashboard=receipt_dashboard)
    raw = canonical(row)
    text = base64.b64encode(raw).decode("ascii")
    need(0 < len(text) <= OUTPUT_LIMIT)
    return text


def decode_shard(text, expected, census, selected, *, extended=False, receipt_dashboard=False):
    scope(extended, receipt_dashboard)
    need(type(text) is str and 0 < len(text) <= OUTPUT_LIMIT and text.isascii())
    need(re.fullmatch(r"[A-Za-z0-9+/]+={0,2}", text) is not None)
    try:
        raw = base64.b64decode(text, validate=True)
        value = json.loads(
            raw.decode("ascii", "strict"), object_pairs_hook=unique_pairs, parse_constant=refuse_constant
        )
    except (ValueError, UnicodeError, RecursionError):
        raise ValueError("fixed configured SARIF transport") from None
    need(canonical(value) == raw and base64.b64encode(raw).decode("ascii") == text)
    return shard_record(value, expected, census, selected, extended=extended, receipt_dashboard=receipt_dashboard)


def from_verified_receipt(
    raw, expected, current, policy, source, build, shard, locked_excluded, selected, checkpoint=None, *, extended=False, receipt_dashboard=False
):
    """Produce only from an already complete, independently held same-job receipt.

    The caller obtains current from the exact final custody observer, not from
    an untrusted event or job output. This function performs the complete typed
    receipt and normalized configured-row join and does not authenticate a hex
    string or launch a tool.
    """
    def stage(label, unit=-1):
        if checkpoint is not None:
            checkpoint(label, unit)

    stage("receipt-binding")
    profile = scope(extended, receipt_dashboard)
    binding(expected)
    indices = shard_indices(shard, extended=extended, receipt_dashboard=receipt_dashboard)
    need(type(raw) is bytes and 0 < len(raw) <= selected.CAP)
    receipt = selected.json_body(raw)
    need(type(receipt) is dict and type(current) is dict)
    need(
        set(current)
        == {"manifest", "policy", "initial", "configuration", "tree", "graph", "compiler", "route_shape", "census"}
    )
    for key in ("manifest", "policy", "initial", "configuration"):
        ident = current[key]
        need(type(ident) is dict and set(ident) == {"bytes", "sha256"})
        need(exact_int(ident["bytes"], 1, selected.CAP) and hex_string(ident["sha256"], 64))
    need(current["tree"] == expected["tree"] and current["manifest"]["sha256"] == expected["manifest"])
    for role in ("graph", "compiler", "route_shape", "census"):
        need(current[role] == expected[role])
    stage("receipt-authority")
    need(
        receipt.get("schema") == profile.receipt_schema
        and receipt.get("head") == expected["head"]
        and receipt.get("run") == expected["run"]
        and receipt.get("current_tree") == expected["tree"]
        and receipt.get("material_manifest") == current["manifest"]
        and receipt.get("current_policy") == current["policy"]
        and receipt.get("initial_material_receipt") == current["initial"]
        and receipt.get("configuration_receipt") == current["configuration"]
        and receipt.get("selection") == str(shard)
        and receipt.get("product_build") is False
        and receipt.get("repository_coverage") == "UNASSESSED"
    )
    stage("policy-counts")
    need(type(policy) is dict and policy.get("sourceCommit") == expected["head"])
    need(policy.get("sourceTree") == expected["tree"])
    counts = policy.get("counts")
    need(type(counts) is dict)
    for key, value in (
        ("configuredRows", profile.roster[0]),
        ("configuredDistinctTU", profile.roster[1]),
        ("configuredTargets", profile.targets),
        ("notConfiguredTU", profile.roster[2]),
        ("headers", profile.roster[3]),
    ):
        need(type(counts.get(key)) is int and counts[key] == value)
    stage("census-graph")
    census_rows = policy["sourceCensus"]
    census = selected.source_census(census_rows, 40)
    need(
        len(census_rows) == profile.census_rows
        and hashlib.sha256(canonical(census_rows)).hexdigest() == expected["census"]
    )
    configured = policy.get("configured")
    need(type(configured) is list and len(configured) == profile.roster[0])
    need(hashlib.sha256(canonical(configured)).hexdigest() == expected["graph"])
    normalized = []
    for row in configured:
        need(type(row) is list and len(row) == 5)
        target, path, language, obj, flags = row
        need(type(target) is str and re.fullmatch(r"[A-Za-z0-9._+-]{1,128}", target) is not None)
        need(selected.relative_name(path) == path and selected.relative_name(obj) == obj and obj.endswith(".o"))
        need(language in ("c", "cxx") and type(flags) is list and len(flags) <= 128)
        need(all(type(flag) is str and 0 < len(flag) <= 4096 for flag in flags))
        normalized.append((obj, target, path))
    need(
        len({row[0] for row in normalized}) == profile.roster[0]
        and len({row[2] for row in normalized}) == profile.roster[1]
    )
    need(len({row[1] for row in normalized}) == profile.targets)
    normalized.sort()
    for root in (source, build):
        need(type(root) is str and root.startswith("/") and not root.endswith("/") and "//" not in root)
        need(all(p not in ("", ".", "..") for p in root[1:].split("/")))
    need(build == source + "/build-portable")
    stage("material-census")
    material = {}
    material_native = {}
    need(type(policy.get("material")) is list and len(policy["material"]) == profile.material_rows)
    for row in policy["material"]:
        need(type(row) is list and len(row) == 4)
        name, extent, digest, native = row
        need(selected.relative_name(name) == name and name not in material)
        need(exact_int(extent, 0, selected.CAP) and hex_string(digest, 64) and hex_string(native, 40))
        material[name] = {"bytes": extent, "sha256": digest}
        material_native[name] = (extent, native)
    # The current material observer already proved these static native locks.
    # Only the one exact metadata-only conventional TU is outside held material.
    need(type(locked_excluded) is dict and locked_excluded == STATIC_METADATA_ONLY)
    name, extent, native = CENSUS_METADATA_ONLY
    absent = [row for row in census if row[0] not in material_native]
    need(absent == [CENSUS_METADATA_ONLY])
    need([row for row in census_rows if row[0] == name] == [[name, "potential-TU", extent, native]])
    need(CENSUS_METADATA_ONLY[0] not in {row[2] for row in normalized})
    need(
        all(
            material_native.get(name) == (extent, native)
            for name, extent, native in census
            if name != CENSUS_METADATA_ONLY[0]
        )
    )
    stage("unit-roster")
    units, routes, aggregate = (receipt.get(name) for name in ("units", "public_finding_routes", "aggregate"))
    need(type(receipt.get("indices")) is list and receipt["indices"] == indices)
    need(all(type(index) is int for index in receipt["indices"]))
    need(type(units) is list and type(routes) is list and len(units) == len(routes) == len(indices))
    need(type(aggregate) is dict)
    projected_aggregate = {}
    for key in (
        "selected",
        "analyzer_attempted",
        "dependency_closed",
        "producer_reports",
        "textminimal_joined",
        "reported_findings",
        "held",
    ):
        need(type(aggregate.get(key)) is int)
        projected_aggregate[key] = aggregate[key]
    total = 0
    for index, unit, route in zip(indices, units, routes, strict=True):
        stage("unit-identity", index)
        obj, target, path = normalized[index]
        need(type(unit) is dict and type(unit.get("index")) is int and unit["index"] == index)
        need(unit.get("state") == "OBSERVED")
        need(
            (unit.get("target"), unit.get("source"), unit.get("object"))
            == (target, source + "/" + path, build + "/" + obj)
        )
        count = unit.get("producer_findings")
        need(exact_int(count, 0, 64) and type(route) is dict)
        need(route.get("unit") == index and route.get("producer_findings") == count)
        stage("unit-commands", index)
        for key in ("dependency_command", "analyzer_command"):
            command = unit.get(key)
            need(type(command) is dict and command.get("reason") == "natural" and command.get("retired") is True)
            need(type(command.get("rc")) is int and command["rc"] == 0)
        stage("unit-producer", index)
        report = unit.get("report")
        need(type(report) is dict and set(report) == {"bytes", "sha256"})
        need(exact_int(report["bytes"], 1, selected.CAP) and hex_string(report["sha256"], 64))
        geometry = unit.get("geometry")
        text = unit.get("textminimal")
        need(type(geometry) is dict and geometry.get("state") == "OBSERVED_PRODUCER_LOCATION_JOIN")
        need(type(text) is dict and text.get("state") == "OBSERVED_TEXTMINIMAL_SARIF_JOIN")
        need(type(text.get("warning_headers")) is int and text["warning_headers"] == count)
        stage("unit-route", index)
        dependencies = unit.get("dependencies")
        need(type(dependencies) is dict and type(dependencies.get("roles")) is dict)
        roles = dependencies["roles"]
        need(type(route.get("routes")) is list)
        for location in route["routes"]:
            role_index = selected.verify_location(location, census, selected.FS_PUBLIC_ROOTS)
            name, extent, _ = census[role_index]
            joined = roles.get(source + "/" + name)
            need(type(joined) is dict and joined.get("kind") == "project")
            identity = joined.get("identity")
            need(type(identity) is dict and set(identity) == {"bytes", "sha256"})
            need(type(identity["bytes"]) is int and identity["bytes"] == extent and hex_string(identity["sha256"], 64))
            need(material.get(name) == identity)
        total += count
    stage("aggregate")
    need(type(aggregate.get("textminimal_warning_headers")) is int)
    need(total == aggregate["textminimal_warning_headers"] == projected_aggregate["reported_findings"])
    row = {
        "schema": profile.schema,
        "binding": expected.copy(),
        "shard": shard,
        "roster": list(profile.roster),
        "receipt": hashlib.sha256(raw).hexdigest(),
        "aggregate": projected_aggregate,
        "routes": routes,
    }
    stage("encode")
    return encode_shard(row, expected, census, selected, extended=extended, receipt_dashboard=receipt_dashboard)


def merge_shards(outputs, expected, census_rows, pins, read_verified, selected, *, extended=False, receipt_dashboard=False):
    """Pure bounded merge; source bytes from independent exact current checkout."""
    profile = scope(extended, receipt_dashboard)
    binding(expected)
    census = selected.source_census(census_rows, 40)
    need(hashlib.sha256(canonical(census_rows)).hexdigest() == expected["census"])
    need(
        len(census_rows) == profile.census_rows and sum(row[1] == "header" for row in census_rows) == profile.roster[3]
    )
    need(sum(row[1] == "potential-TU" for row in census_rows) == profile.tu_count)
    need(type(outputs) is list and len(outputs) == profile.shards and type(pins) is dict)
    need(callable(read_verified))
    rows = [decode_shard(output, expected, census, selected, extended=extended, receipt_dashboard=receipt_dashboard) for output in outputs]
    need([row["shard"] for row in rows] == list(range(profile.shards)))
    need(len({row["receipt"] for row in rows}) == profile.shards)
    indices = [record["unit"] for shard in rows for record in shard["routes"]]
    need(indices == list(range(profile.roster[0])))
    unique = {}
    source_bodies = {}
    producer = outside = routed = source_total = 0
    for shard in rows:
        producer += shard["aggregate"]["reported_findings"]
        for record in shard["routes"]:
            outside += record["withheld_by_policy"]
            for loc in record["routes"]:
                index = selected.verify_location(loc, census, selected.FS_PUBLIC_ROOTS)
                path, extent, native = census[index]
                if path not in source_bodies:
                    pin = pins.get(path)
                    need(type(pin) is dict and set(pin) == {"bytes", "sha256"})
                    need(type(pin["bytes"]) is int and pin["bytes"] == extent and hex_string(pin["sha256"], 64))
                    need(extent <= selected.CAP and source_total + extent <= MAX_SOURCE_BYTES)
                    raw = read_verified(path)
                    source_total += extent
                    need(type(raw) is bytes and len(raw) == extent and extent <= selected.CAP)
                    need(hashlib.sha256(raw).hexdigest() == pin["sha256"] and selected.source_native(raw, 40) == native)
                    source_bodies[path] = raw
                selected.source_geometry(source_bodies[path], loc["line"], loc["column"])
                key = (loc["rule"], path, loc["line"], loc["column"])
                row = unique.setdefault(key, {"index": index, "occurrences": []})
                need(row["index"] == index)
                row["occurrences"].append(record["unit"])
                routed += 1
                need(routed <= profile.max_results)
    need(routed + outside == producer)
    for path, body in source_bodies.items():
        need(read_verified(path) == body)
    rules = sorted({key[0] for key in unique})
    rule_indices = {rule: i for i, rule in enumerate(rules)}
    results = []
    for (rule, path, line, column), row in sorted(unique.items()):
        occurrences = sorted(row["occurrences"])
        need(occurrences and all(exact_int(unit, 0, profile.roster[0] - 1) for unit in occurrences))
        results.append(
            {
                "ruleId": rule,
                "ruleIndex": rule_indices[rule],
                "message": {
                    "text": "Clang Static Analyzer reported " + rule + " in this configured first-party scope."
                },
                "locations": [
                    {
                        "physicalLocation": {
                            "artifactLocation": {"uri": path},
                            "region": {"startLine": line, "startColumn": column},
                        }
                    }
                ],
                "properties": {
                    "producerUnits": sorted(set(occurrences)),
                    "producerOccurrences": len(occurrences),
                    "sourceRoleIndex": row["index"],
                },
            }
        )
    need(sum(result["properties"]["producerOccurrences"] for result in results) == routed)
    doc = {
        "$schema": selected.SCHEMA,
        "version": "2.1.0",
        "runs": [
            {
                "automationDetails": {"id": profile.category + "/"},
                "tool": {
                    "driver": {
                        "name": "Clang Static Analyzer",
                        "version": "23.1.8",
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
                    "sourceCommit": expected["head"],
                    "sourceTree": expected["tree"],
                    "materialManifestSHA256": expected["manifest"],
                    "configuredGraphSHA256": expected["graph"],
                    "configuredUnitCount": profile.roster[0],
                    "distinctTranslationUnits": profile.roster[1],
                    "unconfiguredPotentialTUs": profile.roster[2],
                    "headersUnassessed": profile.roster[3],
                    "producerFindings": producer,
                    "routedOccurrences": routed,
                    "firstPartyResults": len(results),
                    "deduplicatedOccurrences": routed - len(results),
                    "outsideSelectedFirstPartyScope": outside,
                    "repositoryCoverage": "UNASSESSED",
                },
            }
        ],
    }
    # The supported GitHub uploader may add its documented source fingerprints.
    # No custom hashes are substituted for stable primaryLocationLineHash.
    need(len(canonical(doc)) <= 1024 * 1024)
    return doc
