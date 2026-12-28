"""Original inert adapter for completed ZIP/RAM Clang producer units.

This code does not execute a command, open a path, load a repository, parse
an event, select an analyzer, or upload.  It consumes the exact in-memory
unit evidence of an already authenticated producer.  A separately reviewed
owner must bind the rights roster to current native material, keep all raw
source/report custody, and authorize only a complete final selection.
"""

import hashlib
import json
import math
import re
from pathlib import PurePosixPath
from urllib.parse import quote, unquote_to_bytes

MIB = 1024 * 1024
MAX_REPORT = 2 * MIB
MAX_REPORT_STRUCTURE = 100_000
MAX_REPORT_DEPTH = 128
MAX_ROLE = 4096
MAX_DEPENDENCIES = 32768
MAX_FINDINGS = 256
MAX_PRODUCER_FINDINGS = 32768
MAX_BODY = 64 * MIB
MAX_TOTAL_REPORT = 32 * MIB
ZIP = "zip-configured-shard0-v1"
RAM = "ram-direct7-v1"
PROFILES = {ZIP: (40, 17), RAM: (64, 7)}
PROJECT_KINDS = ("project_selected", "project_other")
EXTERNAL_KINDS = ("llvm", "system")
CATEGORIES = ("ORIGINAL_IN_SCOPE", "ORIGINAL_OUTSIDE_SCOPE", "TRACKED_THIRD_PARTY", "GENERATED")
RAM_BASIS = ("-std=c++20", "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-O2")
SUFFIX = ("--analyze", "-Xanalyzer", "-analyzer-output=sarif")


def need(value, reason):
    if not value:
        raise ValueError(reason)


def fields(value, names, reason):
    need(type(value) is dict and all(type(key) is str for key in value) and set(value) == set(names), reason)


def integer(value, low, high):
    return type(value) is int and low <= value <= high


def hex_string(value, width):
    return type(value) is str and re.fullmatch(r"[a-f0-9]{" + str(width) + r"}", value) is not None


def canonical(value):
    return (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")


def sha(raw):
    need(type(raw) is bytes, "BODY")
    return hashlib.sha256(raw).hexdigest()


def identity(raw):
    need(type(raw) is bytes, "BODY")
    return {"bytes": len(raw), "sha256": sha(raw)}


def native(raw, width):
    need(type(raw) is bytes and type(width) is int and width in (40, 64), "NATIVE")
    payload = b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw
    return (hashlib.sha1(payload, usedforsecurity=False) if width == 40 else hashlib.sha256(payload)).hexdigest()


def checked_identity(pin, cap):
    fields(pin, ("bytes", "sha256"), "IDENTITY")
    need(integer(pin["bytes"], 0, cap) and hex_string(pin["sha256"], 64), "IDENTITY")
    return pin


def relative(value):
    need(type(value) is str and 0 < len(value) <= 300, "PATH")
    need(re.fullmatch(r"[A-Za-z0-9._+-]+(?:/[A-Za-z0-9._+-]+)*", value) is not None, "PATH")
    need(all(part not in (".", "..") for part in value.split("/")), "PATH")
    return value


def absolute(value):
    need(
        type(value) is str and 1 < len(value) <= 4096 and value.startswith("/") and not value.startswith("//"),
        "ABSOLUTE",
    )
    need(all(32 <= ord(ch) <= 126 for ch in value), "ABSOLUTE")
    path = PurePosixPath(value)
    need(str(path) == value and ".." not in path.parts, "ABSOLUTE")
    return path


def rel(value, root, *, allow_root=False):
    path, base = absolute(value), absolute(root)
    need(path.is_relative_to(base), "ROOT")
    name = path.relative_to(base).as_posix()
    if name == ".":
        need(allow_root, "ROOT")
    else:
        relative(name)
    return name


def profile_width(profile):
    need(type(profile) is str and profile in PROFILES, "PROFILE")
    return PROFILES[profile][0]


def command_basis(profile, row, roots, compilers):
    """Preserve all admitted semantic tokens; normalize only exact known roots.

    The ZIP compile admission and RAM direct_plan have already established
    their command safety.  This additional closed grammar is not admission to
    execute; unexpected shape refuses automatic projection.
    """
    profile_width(profile)
    fields(roots, ("source", "build", "reports", "llvm"), "ROOTS")
    source_root, build, reports, llvm = (roots[key] for key in ("source", "build", "reports", "llvm"))
    for value in (source_root, build, reports, llvm):
        absolute(value)
    need(
        not absolute(reports).is_relative_to(absolute(source_root))
        and not absolute(source_root).is_relative_to(absolute(reports)),
        "ROOTS",
    )
    need(
        not absolute(llvm).is_relative_to(absolute(source_root))
        and not absolute(source_root).is_relative_to(absolute(llvm)),
        "ROOTS",
    )
    need(
        not absolute(llvm).is_relative_to(absolute(reports)) and not absolute(reports).is_relative_to(absolute(llvm)),
        "ROOTS",
    )
    fields(row, ("source", "target", "directory", "report", "argv"), "COMMAND")
    source = rel(row["source"], source_root)
    report = rel(row["report"], reports)
    target = row["target"]
    need(type(target) is str and re.fullmatch(r"[A-Za-z0-9._+-]{1,160}", target) is not None, "TARGET")
    argv = row["argv"]
    need(
        type(argv) is list and 7 <= len(argv) <= 512 and all(type(arg) is str and 0 < len(arg) <= 4096 for arg in argv),
        "ARGV",
    )
    need(argv[-6:] == [*SUFFIX, "-o", row["report"], row["source"]], "ARGV")
    fields(compilers, ("c", "cxx") if profile == ZIP else ("cxx",), "COMPILERS")
    for value in compilers.values():
        rel(value, llvm)
    need(len(set(compilers.values())) == len(compilers) and argv[0] in compilers.values(), "COMPILERS")
    compiler = next(role for role, value in compilers.items() if value == argv[0])
    middle = argv[1:-6]
    if profile == RAM:
        need(
            build == source_root and row["directory"] == source_root and target == "ram-direct-cpu-selected",
            "RAM_COMMAND",
        )
        need(compiler == "cxx" and tuple(middle) == (*RAM_BASIS, "-fno-caret-diagnostics"), "RAM_COMMAND")
        need(re.fullmatch(r"flitz_ram_unit_[0-9]{4}/report\.sarif", report) is not None, "REPORT_ROLE")
        flags = [["argument", arg] for arg in middle]
        directory = "."
    else:
        need(rel(build, source_root) == "build-portable", "ZIP_COMMAND")
        directory = rel(row["directory"], build, allow_root=True)
        need(re.fullmatch(r"unit-[0-9]{5}\.sarif", report) is not None, "REPORT_ROLE")
        flags = []
        at = 0
        while at < len(middle):
            arg = middle[at]
            at += 1
            if arg in ("-I", "-isystem", "-iquote"):
                need(at < len(middle), "INCLUDE")
                value = middle[at]
                at += 1
                path = absolute(value)
                if path.is_relative_to(absolute(build)):
                    flags.append(["include", arg, "build", rel(value, build, allow_root=True)])
                else:
                    flags.append(["include", arg, "source", rel(value, source_root, allow_root=True)])
            elif arg == '-DFLITZZIP_TEST_FIXTURES_DIR="' + source_root + '/tests/fixtures"':
                flags.append(["fixture-macro", "tests/fixtures"])
            else:
                need(
                    arg.startswith("-") and all(root not in arg for root in (source_root, build, reports, llvm)), "FLAG"
                )
                need("/" not in arg and all(32 <= ord(ch) <= 126 for ch in arg), "FLAG")
                flags.append(["argument", arg])
    # Output and source positions are fixed by the exact suffix above. No
    # run-relative output path, head, body hash or authority claim is encoded.
    return sha(
        canonical(
            {
                "profile": profile,
                "target": target,
                "source": source,
                "directory": directory,
                "compiler_role": compiler,
                "ordered_flags": flags,
                "analyzer": list(SUFFIX),
            }
        )
    )


def authority_row(value, width):
    fields(value, ("classification", "mode", "native", "canonical", "checkout"), "RIGHTS")
    kind = value["classification"]
    need(type(kind) is str and kind in CATEGORIES, "RIGHTS")
    checked_identity(value["checkout"], 16 * MIB)
    if kind == "GENERATED":
        need(value["mode"] is None and value["native"] is None and value["canonical"] is None, "RIGHTS")
    else:
        need(type(value["mode"]) is str and value["mode"] == "100644" and hex_string(value["native"], width), "RIGHTS")
        checked_identity(value["canonical"], 16 * MIB)
    if kind == "ORIGINAL_IN_SCOPE":
        need(value["canonical"] == value["checkout"], "CHECKOUT_NATIVE_EQUALITY")
    return kind


def closed_json(raw):
    """Retain one conservative, bounded additional decode at a time."""
    need(type(raw) is bytes and 0 < len(raw) <= MAX_REPORT, "REPORT_CAP")
    # Preflight the structural work before constructing another DOM. The
    # original pinned report parser and location join have already succeeded.
    quoted, escaped, depth, elements = False, False, 0, 0
    for byte in raw:
        if quoted:
            if escaped:
                escaped = False
            elif byte == 92:
                escaped = True
            elif byte == 34:
                quoted = False
        elif byte == 34:
            quoted = True
            elements += 1
        elif byte in (91, 123):
            depth += 1
            elements += 1
        elif byte in (93, 125):
            depth -= 1
        elif byte in (44, 58):
            elements += 1
        need(0 <= depth <= MAX_REPORT_DEPTH and elements <= MAX_REPORT_STRUCTURE, "REPORT_STRUCTURE")
    need(not quoted and not escaped and depth == 0, "REPORT_STRUCTURE")

    def unique(pairs):
        result = {}
        for key, value in pairs:
            need(key not in result, "REPORT_DUPLICATE")
            result[key] = value
        return result

    def refuse(_):
        raise ValueError("REPORT_NONFINITE")

    try:
        # Integer literals may not make an unbounded allocation.
        def number(value):
            need(len(value) <= 20, "REPORT_NUMBER")
            return int(value)

        def decimal(value):
            need(len(value) <= 64, "REPORT_NUMBER")
            result = float(value)
            need(math.isfinite(result), "REPORT_NUMBER")
            return result

        return json.loads(
            raw.decode("utf-8", "strict"),
            object_pairs_hook=unique,
            parse_constant=refuse,
            parse_int=number,
            parse_float=decimal,
        )
    except (UnicodeError, RecursionError, json.JSONDecodeError):
        raise ValueError("REPORT_GRAMMAR") from None


def artifact_uri(value):
    need(type(value) is str and 0 < len(value) <= 12296 and value.startswith("file:///"), "URI")
    try:
        decoded = unquote_to_bytes(value[7:]).decode("utf-8", "strict")
    except UnicodeError:
        raise ValueError("URI") from None
    absolute(decoded)
    need(value == "file://" + quote(decoded, safe="/-._~:@!$&'()*+,;="), "URI")
    return decoded


def project_unit(profile, index, row, roots, compilers, raw, receipt, joined, terminal, authority):
    """Consume one completed exact producer unit, returning bounded inert data.

    'authority' is a reviewed current path/rights binding from the separately
    authenticated material owner, not a prefix inference. Every project role
    must have an explicit classification; unknown is HOLD, not a silent skip.
    The original producer independently verifies native tree and actual bytes,
    full location geometry, dependency and direct-child custody.
    """
    width = profile_width(profile)
    need(integer(index, 0, PROFILES[profile][1] - 1), "UNIT_INDEX")
    basis = command_basis(profile, row, roots, compilers)
    source = rel(row["source"], roots["source"])
    expected_report = f"unit-{index:05d}.sarif" if profile == ZIP else f"flitz_ram_unit_{index:04d}/report.sarif"
    need(rel(row["report"], roots["reports"]) == expected_report, "REPORT_ROLE")
    fields(terminal, ("dependency", "analyzer", "report_repeat"), "TERMINAL")
    need(all(type(terminal[k]) is bool and terminal[k] is True for k in terminal), "TERMINAL")
    fields(
        receipt,
        (
            "state",
            "source",
            "cwd",
            "raw",
            "occurrences",
            "unique_requested",
            "unique_physical",
            "roles",
            "repository_coverage",
        ),
        "DEPENDENCY",
    )
    need(
        type(receipt["state"]) is str
        and receipt["state"] == "LEXICAL_AND_PHYSICAL_RECEIPT_JOIN_ONLY"
        and type(receipt["repository_coverage"]) is str
        and receipt["repository_coverage"] == "UNASSESSED"
        and type(receipt["source"]) is str
        and receipt["source"] == row["source"]
        and type(receipt["cwd"]) is str
        and receipt["cwd"] == row["directory"],
        "DEPENDENCY",
    )
    checked_identity(receipt["raw"], 4 * MIB)
    roles = receipt["roles"]
    need(
        type(roles) is dict
        and all(type(path) is str for path in roles)
        and integer(len(roles), 1, MAX_DEPENDENCIES)
        and integer(receipt["unique_physical"], len(roles), len(roles))
        and integer(receipt["unique_requested"], len(roles), MAX_DEPENDENCIES)
        and integer(receipt["occurrences"], receipt["unique_requested"], MAX_DEPENDENCIES),
        "DEPENDENCY",
    )
    need(
        type(authority) is dict and 0 < len(authority) <= MAX_ROLE and all(type(path) is str for path in authority),
        "RIGHTS",
    )
    first_party, role_kind, source_classification = {}, {}, None
    for location, role in roles.items():
        path = absolute(location)
        fields(role, ("kind", "identity"), "DEPENDENCY_ROLE")
        kind = role["kind"]
        need(type(kind) is str and kind in (*PROJECT_KINDS, *EXTERNAL_KINDS), "DEPENDENCY_ROLE")
        pin = checked_identity(role["identity"], 16 * MIB)
        role_kind[location] = kind
        if kind in PROJECT_KINDS:
            name = rel(location, roots["source"])
            need(name in authority, "RIGHTS_UNKNOWN")
            material = authority[name]
            classification = authority_row(material, width)
            need(material["checkout"] == pin, "DEPENDENCY_MATERIAL")
            need((kind == "project_selected") is (location == row["source"]), "SOURCE_ROLE")
            if kind == "project_selected":
                source_classification = classification
            if classification == "ORIGINAL_IN_SCOPE":
                first_party[name] = {**pin, "native": material["native"]}
        else:
            need(not path.is_relative_to(absolute(roots["source"])), "DEPENDENCY_ROLE")
    need(role_kind.get(row["source"]) == "project_selected" and source_classification in CATEGORIES, "SOURCE_ROLE")
    fields(
        joined,
        (
            "state",
            "repository_coverage",
            "producer_observed_findings",
            "rules",
            "artifacts",
            "physical_locations",
            "index_order_conflicts",
            "primary_counts",
            "raw",
        ),
        "JOIN",
    )
    need(
        type(joined["state"]) is str
        and joined["state"] == "OBSERVED_PRODUCER_LOCATION_JOIN"
        and type(joined["repository_coverage"]) is str
        and joined["repository_coverage"] == "UNASSESSED"
        and integer(joined["index_order_conflicts"], 0, 0)
        and integer(joined["producer_observed_findings"], 0, MAX_PRODUCER_FINDINGS)
        and integer(joined["rules"], 0, MAX_PRODUCER_FINDINGS)
        and integer(joined["physical_locations"], joined["producer_observed_findings"], MAX_DEPENDENCIES * 32),
        "JOIN",
    )
    need(checked_identity(joined["raw"], MAX_REPORT) == identity(raw), "REPORT_IDENTITY")
    doc = closed_json(raw)
    fields(doc, ("$schema", "version", "runs"), "REPORT")
    need(
        type(doc["$schema"]) is str
        and doc["$schema"] == "https://docs.oasis-open.org/sarif/sarif/v2.1.0/cos02/schemas/sarif-schema-2.1.0.json"
        and type(doc["version"]) is str
        and doc["version"] == "2.1.0"
        and type(doc["runs"]) is list
        and len(doc["runs"]) == 1,
        "REPORT",
    )
    run = doc["runs"][0]
    fields(run, ("tool", "results", "artifacts", "columnKind"), "REPORT")
    need(
        type(run["columnKind"]) is str
        and run["columnKind"] == "unicodeCodePoints"
        and type(run["results"]) is list
        and len(run["results"]) == joined["producer_observed_findings"]
        and type(run["artifacts"]) is list
        and integer(joined["artifacts"], len(run["artifacts"]), len(run["artifacts"])),
        "REPORT",
    )
    artifact_paths = []
    for index_in_report, artifact in enumerate(run["artifacts"]):
        fields(artifact, ("location", "length", "roles", "mimeType"), "ARTIFACT")
        loc = artifact["location"]
        fields(loc, ("uri", "index"), "ARTIFACT")
        name = artifact_uri(loc["uri"])
        need(integer(loc["index"], index_in_report, index_in_report) and name in roles, "ARTIFACT")
        need(
            integer(artifact["length"], roles[name]["identity"]["bytes"], roles[name]["identity"]["bytes"]), "ARTIFACT"
        )
        artifact_paths.append(name)
    need(len(set(artifact_paths)) == len(artifact_paths), "ARTIFACT")
    counts = dict.fromkeys((*PROJECT_KINDS, *EXTERNAL_KINDS), 0)
    routes = []
    for result in run["results"]:
        need(
            type(result) is dict
            and type(result.get("ruleId")) is str
            and type(result.get("locations")) is list
            and len(result["locations"]) == 1,
            "RESULT",
        )
        rule = result["ruleId"]
        need(re.fullmatch(r"[A-Za-z0-9_.-]{1,128}", rule) is not None, "RULE")
        location = result["locations"][0]
        need(type(location) is dict and type(location.get("physicalLocation")) is dict, "LOCATION")
        physical = location["physicalLocation"]
        fields(physical, ("artifactLocation", "region"), "LOCATION")
        artifact = physical["artifactLocation"]
        fields(artifact, ("uri", "index"), "LOCATION")
        name = artifact_uri(artifact["uri"])
        need(
            integer(artifact["index"], 0, len(artifact_paths) - 1) and artifact_paths[artifact["index"]] == name,
            "LOCATION",
        )
        region = physical["region"]
        need(
            type(region) is dict
            and integer(region.get("startLine"), 1, 2_000_000)
            and integer(region.get("startColumn"), 1, MAX_BODY + 1),
            "GEOMETRY",
        )
        kind = role_kind[name]
        counts[kind] += 1
        if kind in PROJECT_KINDS:
            path = rel(name, roots["source"])
            if path in first_party:
                need(len(routes) < MAX_FINDINGS, "FINDING_CAP")
                routes.append(
                    {"path": path, "line": region["startLine"], "column": region["startColumn"], "rule": rule}
                )
    fields(joined["primary_counts"], counts, "PRIMARY_COUNTS")
    need(all(integer(joined["primary_counts"][kind], value, value) for kind, value in counts.items()), "PRIMARY_COUNTS")
    projected = {
        "index": index,
        "target": row["target"],
        "source": source,
        "basis_sha256": basis,
        "report_sha256": joined["raw"]["sha256"],
        "state": "OBSERVED_PRODUCER_LOCATION_JOIN",
        "column_kind": run["columnKind"],
        "dependency_closed": True,
        "analyzer_closed": True,
        "public_dependencies": sorted(first_party),
        "producer_findings": len(run["results"]),
        "outside_scope": len(run["results"]) - len(routes),
        "routes": routes,
    }
    return {
        "unit": projected,
        "pins": first_party,
        "report_bytes": len(raw),
        "source_classification": source_classification,
    }


def finish(profile, projections, bodies):
    """Select the complete final scope for the exact existing common builder.

    The owner must first repeat current source/configuration/tool/receipt
    custody and supply the independently held routed canonical bodies. This
    pure function returns data, not a readiness or upload verdict.
    """
    width = profile_width(profile)
    need(type(projections) is list and len(projections) == PROFILES[profile][1], "COMPLETE_SCOPE")
    need(
        type(bodies) is dict and len(bodies) <= MAX_FINDINGS and all(type(path) is str for path in bodies),
        "BODY_ROSTER",
    )
    units, pins, routes, pairs, report_total, dependencies = [], {}, set(), set(), 0, 0
    findings_total = 0
    for index, projection in enumerate(projections):
        fields(projection, ("unit", "pins", "report_bytes", "source_classification"), "PROJECTION")
        unit = projection["unit"]
        fields(
            unit,
            (
                "index",
                "target",
                "source",
                "basis_sha256",
                "report_sha256",
                "state",
                "column_kind",
                "dependency_closed",
                "analyzer_closed",
                "public_dependencies",
                "producer_findings",
                "outside_scope",
                "routes",
            ),
            "UNIT",
        )
        need(
            integer(unit["index"], index, index)
            and integer(projection["report_bytes"], 1, MAX_REPORT)
            and type(unit["target"]) is str
            and re.fullmatch(r"[A-Za-z0-9._+-]{1,160}", unit["target"]) is not None
            and type(unit["state"]) is str
            and unit["state"] == "OBSERVED_PRODUCER_LOCATION_JOIN"
            and type(unit["column_kind"]) is str
            and unit["column_kind"] == "unicodeCodePoints"
            and unit["dependency_closed"] is True
            and unit["analyzer_closed"] is True
            and hex_string(unit["basis_sha256"], 64)
            and hex_string(unit["report_sha256"], 64),
            "UNIT",
        )
        source = relative(unit["source"])
        pair = (unit["target"], source)
        need(pair not in pairs, "UNIT_DUPLICATE")
        pairs.add(pair)
        report_total += projection["report_bytes"]
        need(report_total <= MAX_TOTAL_REPORT, "REPORT_TOTAL")
        local = projection["pins"]
        need(type(local) is dict and all(type(path) is str for path in local) and len(local) <= MAX_ROLE, "PIN_ROSTER")
        need(
            type(unit["public_dependencies"]) is list
            and all(type(path) is str for path in unit["public_dependencies"])
            and unit["public_dependencies"] == sorted(local),
            "DEPENDENCIES",
        )
        kind = projection["source_classification"]
        need(
            type(kind) is str and kind in CATEGORIES and ((unit["source"] in local) is (kind == "ORIGINAL_IN_SCOPE")),
            "SOURCE_CLASSIFICATION",
        )
        dependencies += len(local)
        need(dependencies <= MAX_DEPENDENCIES, "DEPENDENCIES")
        for path, pin in local.items():
            relative(path)
            fields(pin, ("bytes", "sha256", "native"), "PIN")
            need(
                integer(pin["bytes"], 0, 16 * MIB)
                and hex_string(pin["sha256"], 64)
                and hex_string(pin["native"], width),
                "PIN",
            )
            need(path not in pins or pins[path] == pin, "PIN_CONFLICT")
            pins[path] = pin.copy()
        need(len(pins) <= MAX_ROLE, "PIN_ROSTER")
        need(
            type(unit["routes"]) is list
            and integer(unit["producer_findings"], 0, MAX_PRODUCER_FINDINGS)
            and integer(unit["outside_scope"], 0, unit["producer_findings"])
            and len(unit["routes"]) == unit["producer_findings"] - unit["outside_scope"],
            "ROUTE_ROSTER",
        )
        findings_total += len(unit["routes"])
        need(findings_total <= MAX_FINDINGS, "FINDING_CAP")
        for route in unit["routes"]:
            fields(route, ("path", "line", "column", "rule"), "ROUTE")
            path = relative(route["path"])
            need(
                path in local
                and integer(route["line"], 1, 2_000_000)
                and integer(route["column"], 1, MAX_BODY + 1)
                and type(route["rule"]) is str
                and re.fullmatch(r"[A-Za-z0-9_.-]{1,128}", route["rule"]) is not None,
                "ROUTE",
            )
            routes.add(path)
        units.append(unit)
    need(set(bodies) == routes, "BODY_ROSTER")
    total = 0
    for path, body in bodies.items():
        need(type(body) is bytes, "BODY")
        total += len(body)
        need(total <= MAX_BODY, "BODY_TOTAL")
        pin = pins[path]
        need(
            identity(body) == {"bytes": pin["bytes"], "sha256": pin["sha256"]} and native(body, width) == pin["native"],
            "BODY_IDENTITY",
        )
    return units, pins, bodies


def source_counts(profile, projections):
    """Fixed producer denominator only, after the owner has called finish.

    Original-in-scope units and observed vendor/excluded/generated units are
    distinct. A count of all completed producer units is not a first-party
    translation-unit count or repository-wide coverage statement.
    """
    profile_width(profile)
    need(type(projections) is list and len(projections) == PROFILES[profile][1], "COMPLETE_SCOPE")
    counts = dict.fromkeys(CATEGORIES, 0)
    for index, value in enumerate(projections):
        fields(value, ("unit", "pins", "report_bytes", "source_classification"), "PROJECTION")
        kind = value["source_classification"]
        need(
            type(kind) is str
            and kind in CATEGORIES
            and type(value["unit"]) is dict
            and integer(value["unit"].get("index"), index, index),
            "SOURCE_CLASSIFICATION",
        )
        counts[kind] += 1
    return counts
