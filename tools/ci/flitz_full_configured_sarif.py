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
# Six explicit reviewed profiles only. No caller-supplied geometry or
# automatic promotion from any historical complete dashboard.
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
V29_ROSTER = (166, 158, 126, 258)
V29_SCHEMA = "flitz-fs-configured-clang-shard/4"
V29_ROUTE_SHAPE = "2a63fc96057c47fa6d5e0fea57d0852fd9c1210809d988015cbb484e87bacbed"
V29_CATEGORY = "flitz-clang-fs-linux-cpu-configured-v29-first-party-v1"
V29_SCOPE = Scope(
    V29_ROSTER, 8, 107, 542, 574, 284, MAX_RESULTS, V29_SCHEMA,
    "flitz-clang-fs-l0-analyzer-private/2", V29_CATEGORY,
)
FULL8_ROSTER = (166, 158, 176, 333)
FULL8_SCHEMA = "flitz-fs-configured-clang-shard/5"
FULL8_ROUTE_SHAPE = "b5a452931883ac64060621b826a74f76552db1fd4398157b32caac93f0c8e7aa"
FULL8_CATEGORY = "flitz-clang-fs-linux-cpu-full8-current-scoped-location-v1"
FULL8_SCOPE = Scope(
    FULL8_ROSTER, 8, 107, 667, 702, 334, MAX_RESULTS, FULL8_SCHEMA,
    "flitz-clang-fs-l0-analyzer-private/2", FULL8_CATEGORY,
)
FULL8_R2_SCHEMA = "flitz-fs-configured-clang-shard/6"
FULL8_R2_ROUTE_SHAPE = "9293d03ddc3b7e8ad1f8404bb8d4a31c51a771d87bc5071b75295adfa5e7c677"
FULL8_R2_CATEGORY = "flitz-clang-fs-linux-cpu-full8-r2-current-scoped-location-v1"
FULL8_R2_SCOPE = Scope(
    FULL8_ROSTER, 8, 107, 667, 702, 334, MAX_RESULTS, FULL8_R2_SCHEMA,
    "flitz-clang-fs-l0-analyzer-private/2", FULL8_R2_CATEGORY,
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


def scope(extended=False, receipt_dashboard=False, current_v29=False, current_full8=False, current_full8_r2=False):
    need(all(type(v) is bool for v in (extended, receipt_dashboard, current_v29, current_full8, current_full8_r2)))
    need(sum((extended, receipt_dashboard, current_v29, current_full8, current_full8_r2)) <= 1)
    if current_full8_r2:
        return FULL8_R2_SCOPE
    if current_full8:
        return FULL8_SCOPE
    if current_v29:
        return V29_SCOPE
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


def shard_indices(shard, *, extended=False, receipt_dashboard=False, current_v29=False, current_full8=False, current_full8_r2=False):
    profile = scope(extended, receipt_dashboard, current_v29, current_full8, current_full8_r2)
    need(exact_int(shard, 0, profile.shards - 1))
    return list(range(shard * 21, min(shard * 21 + 21, profile.roster[0])))


def shard_record(value, expected, census, selected, *, extended=False, receipt_dashboard=False, current_v29=False, current_full8=False, current_full8_r2=False):
    profile = scope(extended, receipt_dashboard, current_v29, current_full8, current_full8_r2)
    need(type(value) is dict)
    need(set(value) == {"schema", "binding", "shard", "roster", "receipt", "aggregate", "routes"})
    need(value["schema"] == profile.schema and binding(value["binding"]) == binding(expected))
    if current_v29 or current_full8 or current_full8_r2:
        need(expected["route_shape"] == (V29_ROUTE_SHAPE if current_v29 else
                                        FULL8_R2_ROUTE_SHAPE if current_full8_r2 else FULL8_ROUTE_SHAPE))
    need(type(value["roster"]) is list and value["roster"] == list(profile.roster))
    need(all(type(v) is int for v in value["roster"]))
    need(hex_string(value["receipt"], 64))
    indices = shard_indices(value["shard"], extended=extended, receipt_dashboard=receipt_dashboard, current_v29=current_v29, current_full8=current_full8, current_full8_r2=current_full8_r2)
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
        keys = {"unit", "state", "producer_findings", "withheld_by_policy", "routes"}
        if current_v29 or current_full8 or current_full8_r2:
            keys.add("scope_exclusions")
        need(type(row) is dict and set(row) == keys)
        need(type(row["unit"]) is int and row["unit"] == index and row["state"] == "OBSERVED_TYPED_ROUTE")
        n, withheld = row["producer_findings"], row["withheld_by_policy"]
        need(exact_int(n, 0, 64) and exact_int(withheld, 0, n))
        need(type(row["routes"]) is list and len(row["routes"]) + withheld == n)
        if current_v29 or current_full8 or current_full8_r2:
            counts = row["scope_exclusions"]
            need(type(counts) is dict and set(counts) == {"vendor_or_external", "other_project", "compiler_or_system"})
            need(all(exact_int(v, 0, withheld) for v in counts.values()) and sum(counts.values()) == withheld)
        for loc in row["routes"]:
            selected.verify_location(loc, census, selected.FS_PUBLIC_ROOTS)
        producer += n
        routed += len(row["routes"])
        outside += withheld
    need(routed <= MAX_SHARD_RESULTS and producer == aggregate["reported_findings"] and routed + outside == producer)
    return value


def encode_shard(value, expected, census, selected, *, extended=False, receipt_dashboard=False, current_v29=False, current_full8=False, current_full8_r2=False):
    row = shard_record(value, expected, census, selected, extended=extended, receipt_dashboard=receipt_dashboard, current_v29=current_v29, current_full8=current_full8, current_full8_r2=current_full8_r2)
    raw = canonical(row)
    text = base64.b64encode(raw).decode("ascii")
    need(0 < len(text) <= OUTPUT_LIMIT)
    return text


def decode_shard(text, expected, census, selected, *, extended=False, receipt_dashboard=False, current_v29=False, current_full8=False, current_full8_r2=False):
    scope(extended, receipt_dashboard, current_v29, current_full8, current_full8_r2)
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
    return shard_record(value, expected, census, selected, extended=extended, receipt_dashboard=receipt_dashboard, current_v29=current_v29, current_full8=current_full8, current_full8_r2=current_full8_r2)


def from_verified_receipt(
    raw, expected, current, policy, source, build, shard, locked_excluded, selected, checkpoint=None, *, extended=False, receipt_dashboard=False, current_v29=False, current_full8=False, current_full8_r2=False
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
    profile = scope(extended, receipt_dashboard, current_v29, current_full8, current_full8_r2)
    binding(expected)
    indices = shard_indices(shard, extended=extended, receipt_dashboard=receipt_dashboard, current_v29=current_v29, current_full8=current_full8, current_full8_r2=current_full8_r2)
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
            if current_v29 or current_full8 or current_full8_r2:
                selected.known_direct(command)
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
    return encode_shard(row, expected, census, selected, extended=extended, receipt_dashboard=receipt_dashboard, current_v29=current_v29, current_full8=current_full8, current_full8_r2=current_full8_r2)


def merge_shards(outputs, expected, census_rows, pins, read_verified, selected, *, extended=False, receipt_dashboard=False, current_v29=False, current_full8=False, current_full8_r2=False):
    """Pure bounded merge; source bytes from independent exact current checkout."""
    profile = scope(extended, receipt_dashboard, current_v29, current_full8, current_full8_r2)
    binding(expected)
    census = selected.source_census(census_rows, 40)
    need(hashlib.sha256(canonical(census_rows)).hexdigest() == expected["census"])
    need(
        len(census_rows) == profile.census_rows and sum(row[1] == "header" for row in census_rows) == profile.roster[3]
    )
    need(sum(row[1] == "potential-TU" for row in census_rows) == profile.tu_count)
    need(type(outputs) is list and len(outputs) == profile.shards and type(pins) is dict)
    need(callable(read_verified))
    rows = [decode_shard(output, expected, census, selected, extended=extended, receipt_dashboard=receipt_dashboard, current_v29=current_v29, current_full8=current_full8, current_full8_r2=current_full8_r2) for output in outputs]
    need([row["shard"] for row in rows] == list(range(profile.shards)))
    need(len({row["receipt"] for row in rows}) == profile.shards)
    indices = [record["unit"] for shard in rows for record in shard["routes"]]
    need(indices == list(range(profile.roster[0])))
    unique = {}
    source_bodies = {}
    producer = outside = routed = source_total = 0
    exclusions = dict.fromkeys(("vendor_or_external", "other_project", "compiler_or_system"), 0)
    for shard in rows:
        producer += shard["aggregate"]["reported_findings"]
        for record in shard["routes"]:
            outside += record["withheld_by_policy"]
            if current_v29 or current_full8 or current_full8_r2:
                for name in exclusions:
                    exclusions[name] += record["scope_exclusions"][name]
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
                    "text": "Clang Static Analyzer reported " + rule + (" in this path-qualified configured scope." if current_full8 or current_full8_r2 else " in this configured first-party scope.")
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
    if current_v29 or current_full8 or current_full8_r2:
        need(sum(exclusions.values()) == outside)
        # The current producer's exact UTF-8 scalar column and newline geometry.
        run = doc["runs"][0]
        run.update(columnKind="unicodeCodePoints", defaultEncoding="UTF-8",
                   newlineSequences=["\r\n", "\r", "\n"])
        run["properties"].update(workflowRun=expected["run"],
                                 compilerInventorySHA256=expected["compiler"],
                                 sourceCensusSHA256=expected["census"],
                                 routeShapeSHA256=expected["route_shape"],
                                 configuredScope=("FS_FULL8_R2_CURRENT_LINUX_CPU_ONLY" if current_full8_r2
                                                  else "FS_FULL8_CURRENT_LINUX_CPU_ONLY" if current_full8
                                                  else "FS_V29_CONFIGURED_LINUX_CPU_ONLY"),
                                 scopeExclusions=exclusions)
        if current_full8 or current_full8_r2:
            run["properties"].update(sourceRights="UNASSESSED", containment="UNASSESSED",
                                     uploadAdmission="NO")
    # The supported GitHub uploader may add its documented source fingerprints.
    # No custom hashes are substituted for stable primaryLocationLineHash.
    need(len(canonical(doc)) <= 1024 * 1024)
    return doc

# The merge job's command-file output is bounded typed metadata, never SARIF.
# The same-job pre-upload gate must independently reread the exact report.
V29_MERGE_SCHEMA = "flitz-fs-configured-merge/1"
V29_MERGE_OUTPUT_LIMIT = 4096


def v29_merge_receipt(raw, expected):
    binding(expected)
    need(type(raw) is bytes and 0 < len(raw) <= 1024 * 1024)
    try:
        doc = json.loads(raw.decode("ascii", "strict"), object_pairs_hook=unique_pairs, parse_constant=refuse_constant)
    except (ValueError, UnicodeError, RecursionError):
        raise ValueError("fixed V29 complete merge document") from None
    need(canonical(doc) == raw and type(doc) is dict and set(doc) == {"$schema", "version", "runs"})
    need(doc["$schema"] == "https://json.schemastore.org/sarif-2.1.0.json"
         and doc["version"] == "2.1.0" and type(doc["runs"]) is list and len(doc["runs"]) == 1)
    need(expected["route_shape"] == V29_ROUTE_SHAPE)
    run = doc["runs"][0]
    need(type(run) is dict and set(run) == {"automationDetails", "tool", "invocations", "results", "properties",
                                          "columnKind", "defaultEncoding", "newlineSequences"})
    need(run["automationDetails"] == {"id": V29_CATEGORY + "/"}
         and run["columnKind"] == "unicodeCodePoints" and run["defaultEncoding"] == "UTF-8"
         and run["newlineSequences"] == ["\r\n", "\r", "\n"]
         and run["invocations"] == [{"executionSuccessful": True}])
    props = run["properties"]
    need(type(props) is dict and set(props) == {
        "sourceCommit", "sourceTree", "materialManifestSHA256", "configuredGraphSHA256", "configuredUnitCount",
        "distinctTranslationUnits", "unconfiguredPotentialTUs", "headersUnassessed", "producerFindings",
        "routedOccurrences", "firstPartyResults", "deduplicatedOccurrences", "outsideSelectedFirstPartyScope",
        "repositoryCoverage", "workflowRun", "compilerInventorySHA256", "sourceCensusSHA256", "routeShapeSHA256",
        "configuredScope", "scopeExclusions",
    })
    for name, key in (("sourceCommit", "head"), ("sourceTree", "tree"), ("materialManifestSHA256", "manifest"),
                      ("configuredGraphSHA256", "graph"), ("workflowRun", "run"), ("compilerInventorySHA256", "compiler"),
                      ("sourceCensusSHA256", "census"), ("routeShapeSHA256", "route_shape")):
        need(type(props[name]) is str and props[name] == expected[key])
    for name, count in zip(("configuredUnitCount", "distinctTranslationUnits", "unconfiguredPotentialTUs",
                            "headersUnassessed"), V29_ROSTER, strict=True):
        need(type(props[name]) is int and props[name] == count)
    need(props["repositoryCoverage"] == "UNASSESSED" and props["configuredScope"] == "FS_V29_CONFIGURED_LINUX_CPU_ONLY")
    producer, routed, unique, duplicate, outside = (props[name] for name in (
        "producerFindings", "routedOccurrences", "firstPartyResults", "deduplicatedOccurrences",
        "outsideSelectedFirstPartyScope"))
    need(exact_int(producer, 0, V29_ROSTER[0] * 64) and exact_int(routed, 0, min(producer, MAX_RESULTS))
         and exact_int(unique, 0, routed) and exact_int(duplicate, 0, routed) and exact_int(outside, 0, producer)
         and routed + outside == producer and unique + duplicate == routed)
    counts = props["scopeExclusions"]
    need(type(counts) is dict and set(counts) == {"vendor_or_external", "other_project", "compiler_or_system"}
         and all(exact_int(n, 0, outside) for n in counts.values()) and sum(counts.values()) == outside)
    tool = run["tool"]
    need(type(tool) is dict and set(tool) == {"driver"})
    driver = tool["driver"]
    need(type(driver) is dict and set(driver) == {"name", "version", "informationUri", "rules"}
         and driver["name"] == "Clang Static Analyzer" and driver["version"] == "23.1.8"
         and driver["informationUri"] == "https://clang.llvm.org/docs/ClangStaticAnalyzer.html")
    need(type(driver["rules"]) is list and len(driver["rules"]) <= unique)
    rules = []
    for rule in driver["rules"]:
        need(type(rule) is dict and set(rule) == {"id", "name", "shortDescription"})
        name = rule["id"]
        need(type(name) is str and re.fullmatch(r"[A-Za-z0-9._-]{1,128}", name) is not None
             and rule["name"] == name and rule["shortDescription"] == {"text": "Clang rule " + name})
        rules.append(name)
    need(rules == sorted(set(rules)))
    results = run["results"]
    need(type(results) is list and len(results) == unique)
    occurrence_count = 0
    identities = []
    for result in results:
        need(type(result) is dict and set(result) == {"ruleId", "ruleIndex", "message", "locations", "properties"})
        rule, ri = result["ruleId"], result["ruleIndex"]
        need(exact_int(ri, 0, len(rules) - 1) and rule == rules[ri]
             and result["message"] == {"text": "Clang Static Analyzer reported " + rule + " in this configured first-party scope."})
        locations = result["locations"]
        need(type(locations) is list and len(locations) == 1 and type(locations[0]) is dict
             and set(locations[0]) == {"physicalLocation"})
        loc = locations[0]["physicalLocation"]
        need(type(loc) is dict and set(loc) == {"artifactLocation", "region"})
        path, region = loc["artifactLocation"], loc["region"]
        need(type(path) is dict and set(path) == {"uri"} and type(path["uri"]) is str
             and len(path["uri"]) <= 300 and path["uri"].startswith(("src/", "include/flitzfs/", "tests/"))
             and re.fullmatch(r"[A-Za-z0-9._+-]+(?:/[A-Za-z0-9._+-]+)*", path["uri"]) is not None
             and not any(p in (".", "..", "third_party", "vendor", "vendored", "external") for p in path["uri"].split("/")))
        need(type(region) is dict and set(region) == {"startLine", "startColumn"}
             and all(exact_int(v, 1, 999999999) for v in region.values()))
        identities.append((rule, path["uri"], region["startLine"], region["startColumn"]))
        item = result["properties"]
        need(type(item) is dict and set(item) == {"producerUnits", "producerOccurrences", "sourceRoleIndex"})
        units, count, source_index = item["producerUnits"], item["producerOccurrences"], item["sourceRoleIndex"]
        need(type(units) is list and 0 < len(units) <= V29_ROSTER[0]
             and all(exact_int(i, 0, V29_ROSTER[0] - 1) for i in units) and units == sorted(set(units))
             and exact_int(count, len(units), routed) and exact_int(source_index, 0, V29_SCOPE.census_rows - 1))
        occurrence_count += count
    need(occurrence_count == routed and identities == sorted(set(identities))
         and sorted({row[0] for row in identities}) == rules)
    return {
        "schema": V29_MERGE_SCHEMA, "binding": expected.copy(), "category": V29_CATEGORY,
        "sarif": {"bytes": len(raw), "sha256": hashlib.sha256(raw).hexdigest()},
        "producer": producer, "routed": routed, "unique": unique, "outside": outside,
        "scope_exclusions": counts.copy(),
    }


def encode_v29_merge(raw, expected):
    text = base64.b64encode(canonical(v29_merge_receipt(raw, expected))).decode("ascii")
    need(0 < len(text) <= V29_MERGE_OUTPUT_LIMIT)
    return text


def verify_v29_merge(text, raw, head, run):
    need(type(text) is str and text.isascii() and 0 < len(text) <= V29_MERGE_OUTPUT_LIMIT
         and re.fullmatch(r"[A-Za-z0-9+/]+={0,2}", text) is not None)
    try:
        body = base64.b64decode(text, validate=True)
        receipt = json.loads(body.decode("ascii", "strict"), object_pairs_hook=unique_pairs, parse_constant=refuse_constant)
    except (ValueError, UnicodeError, RecursionError):
        raise ValueError("fixed V29 complete merge transport") from None
    need(type(receipt) is dict and set(receipt) == {"schema", "binding", "category", "sarif", "producer", "routed",
                                                  "unique", "outside", "scope_exclusions"})
    expected = binding(receipt["binding"])
    need(type(head) is str and type(run) is str and expected["head"] == head and expected["run"] == run)
    need(canonical(receipt) == body and base64.b64encode(body).decode("ascii") == text)
    need(receipt == v29_merge_receipt(raw, expected))
    return receipt
