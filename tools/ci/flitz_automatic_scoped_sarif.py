"""Original common output for exact, completed first-party Clang scopes.

The repository-specific producer adapter must independently authenticate the
current hosted event, material, analyzer/tool, complete unit receipts, and
source custody. This pure module does not perform those actions or grant any
execution/upload authority. It never substitutes a partial or held scan.
"""

import base64
import hashlib
import json
import re
from pathlib import PurePosixPath

MIB = 1024 * 1024
BODY_CAP = 64 * MIB
MAX_ROLES = 4096
MAX_DEPENDENCIES = 32768
MAX_RESULTS = 256
SARIF_SCHEMA = "https://json.schemastore.org/sarif-2.1.0.json"
VERSION = "23.1.8"
COLUMN_KIND = "unicodeCodePoints"
NEWLINE_SEQUENCES = ("\r\n", "\r", "\n")
CATEGORY_PREFIX = "flitz-clang-auto-v1-"
EXCLUDED = frozenset(("third_party", "vendor", "vendored", "external"))
ZIP_PREFIXES = ("src/", "tests/", "include/")
# Exact producer-admitted original research tests, not the whole tools tree.
ZIP_RESEARCH = frozenset(
    (
        "tools/research/literal_columns_tests.cpp",
        "tools/research/marker_codec_tests.cpp",
        "tools/research/numeric_decimal_tests.cpp",
        "tools/research/numeric_transform_tests.cpp",
        "tools/research/palette_codec_tests.cpp",
        "tools/research/scratch_archive.cpp",
        "tools/research/structured_codec_tests.cpp",
        "tools/research/structured_policy.cpp",
        "tools/research/scratch_archive.hpp",
        "tools/research/structured_codec_tests.hpp",
    )
)
# Exact existing RAM producer seven/12 local first-party role closure, not
# the rest of research/adaptive_page or a production/GPU coverage promise.
RAM_DEPENDENCIES = {
    "research/adaptive_page/adaptive_page_contract.cpp": (
        "research/adaptive_page/adaptive_page.hpp",
        "research/adaptive_page/adaptive_page_contract.cpp",
    ),
    "research/adaptive_page/gpu_compact_predecessor_contract.cpp": (
        "research/adaptive_page/adaptive_page.hpp",
        "research/adaptive_page/gpu_compact_predecessor.hpp",
        "research/adaptive_page/gpu_compact_predecessor_contract.cpp",
        "research/adaptive_page/owned_adaptive_page.hpp",
    ),
    "research/adaptive_page/link_peer.cpp": (
        "research/adaptive_page/adaptive_page.hpp",
        "research/adaptive_page/link_peer.cpp",
    ),
    "research/adaptive_page/owned_adaptive_anchor_pool_contract.cpp": (
        "research/adaptive_page/adaptive_page.hpp",
        "research/adaptive_page/owned_adaptive_anchor_pool_contract.cpp",
        "research/adaptive_page/owned_adaptive_page.hpp",
    ),
    "research/adaptive_page/owned_adaptive_arena_contract.cpp": (
        "research/adaptive_page/adaptive_page.hpp",
        "research/adaptive_page/owned_adaptive_arena.hpp",
        "research/adaptive_page/owned_adaptive_arena_contract.cpp",
        "research/adaptive_page/owned_adaptive_buffer.hpp",
        "research/adaptive_page/owned_adaptive_page.hpp",
    ),
    "research/adaptive_page/owned_adaptive_buffer_contract.cpp": (
        "research/adaptive_page/adaptive_page.hpp",
        "research/adaptive_page/owned_adaptive_buffer.hpp",
        "research/adaptive_page/owned_adaptive_buffer_contract.cpp",
        "research/adaptive_page/owned_adaptive_page.hpp",
    ),
    "research/adaptive_page/owned_adaptive_page_contract.cpp": (
        "research/adaptive_page/adaptive_page.hpp",
        "research/adaptive_page/owned_adaptive_page.hpp",
        "research/adaptive_page/owned_adaptive_page_contract.cpp",
    ),
}
PROFILES = {
    "fs-configured-pilot-v1": ("strmt7/FlitzFS", 40, 3, ("src/", "tests/", "include/flitzfs/"), None),
    "zip-configured-shard0-v1": ("strmt7/FlitzZip", 40, 17, ZIP_PREFIXES, tuple(range(17))),
    "ram-direct7-v1": ("strmt7/FlitzRAM", 64, 7, ("research/adaptive_page/",), tuple(range(7))),
    "ram-configured7-v1": ("strmt7/FlitzRAM", 64, 7, ("research/adaptive_page/",), tuple(range(7))),
}
FS_PILOT = frozenset(
    (
        ("flitzfs_blake3", "third_party/blake3/c/blake3.c"),
        (
            "flitzfs_block_iscsi_controlled_authority_tests",
            "tests/test_block_iscsi_controlled_authority_v1.cpp",
        ),
        ("flitzfs_core", "src/native_security.cpp"),
    )
)


def need(ok, reason):
    if not ok:
        raise ValueError(reason)


def fields(value, expected, reason):
    need(type(value) is dict and set(value) == expected, reason)


def integer(value, low, high):
    return type(value) is int and low <= value <= high


def hex_string(value, width):
    return type(value) is str and re.fullmatch(r"[a-f0-9]{" + str(width) + r"}", value) is not None


def canonical(value):
    return (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")


def relative(name):
    need(type(name) is str and 0 < len(name) <= 300, "PATH")
    need(re.fullmatch(r"[A-Za-z0-9._+-]+(?:/[A-Za-z0-9._+-]+)*", name) is not None, "PATH")
    need(all(part not in (".", "..") for part in name.split("/")), "PATH")
    return name


def first_party(name, prefixes):
    if EXCLUDED.intersection(PurePosixPath(name).parts):
        return False
    if prefixes == ZIP_PREFIXES and name in ZIP_RESEARCH:
        return True
    if prefixes == ("research/adaptive_page/",):
        return any(name in dependencies for dependencies in RAM_DEPENDENCIES.values())
    return name.startswith(prefixes)


def native(raw, width):
    need(type(raw) is bytes and width in (40, 64), "NATIVE")
    body = b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw
    # Native Git object identity only, not a cryptographic trust assertion.
    return (hashlib.sha1(body, usedforsecurity=False) if width == 40 else hashlib.sha256(body)).hexdigest()


def validate_context(context):
    fields(
        context,
        {"repository", "profile", "head", "tree", "run", "material_sha256", "policy_sha256", "clang_version"},
        "CONTEXT",
    )
    need(type(context["profile"]) is str and context["profile"] in PROFILES, "PROFILE")
    repository, width, count, prefixes, indices = PROFILES[context["profile"]]
    need(
        type(context["repository"]) is str
        and context["repository"] == repository
        and type(context["clang_version"]) is str
        and context["clang_version"] == VERSION,
        "PROFILE",
    )
    need(hex_string(context["head"], width) and hex_string(context["tree"], width), "NATIVE")
    need(
        type(context["run"]) is str
        and re.fullmatch(r"[1-9][0-9]{0,31}", context["run"]) is not None
        and hex_string(context["material_sha256"], 64)
        and hex_string(context["policy_sha256"], 64),
        "CONTEXT",
    )
    return width, count, prefixes, indices


def validate_geometry(raw, locations):
    need(type(raw) is bytes and len(raw) <= BODY_CAP, "SOURCE_EXTENT")
    try:
        text = raw.decode("utf-8", "strict")
    except UnicodeError:
        raise ValueError("SOURCE_UTF8") from None
    # Only CR, LF and CRLF delimit source lines; do not expand tabs or
    # split Unicode control characters as artificial new source lines.
    requested = {line for line, _ in locations}
    found = {}
    line, position = 1, 0
    for end in re.finditer(r"\r\n|\r|\n", text):
        need(line < 2_000_000, "SOURCE_GEOMETRY")
        if line in requested:
            found[line] = end.start() - position
        line += 1
        position = end.end()
    if line in requested:
        found[line] = len(text) - position
    need(requested == set(found), "SOURCE_GEOMETRY")
    need(all(1 <= column <= found[line] + 1 for line, column in locations), "SOURCE_GEOMETRY")


def build(context, units, pins, routed_bodies):
    """Return one exact SARIF document and its stable coverage category.

    A unit's basis pin is derived by its actual producer adapter from the
    exact analyzer argv, with only reviewed transient workspace/output
    prefixes normalized. It is not a hash of the current commit. Changing the
    semantic command/dependency names changes the category. All finding
    multiplicity is retained; no cap truncation, severity, or broad coverage.
    """
    width, count, prefixes, expected_indices = validate_context(context)
    need(type(units) is list and len(units) == count, "UNIT_COUNT")
    need(type(pins) is dict and 0 < len(pins) <= MAX_ROLES, "PIN_ROSTER")
    need(type(routed_bodies) is dict and len(routed_bodies) <= MAX_RESULTS, "BODY_ROSTER")
    for path, pin in pins.items():
        relative(path)
        fields(pin, {"bytes", "sha256", "native"}, "PIN")
        need(
            first_party(path, prefixes)
            and integer(pin["bytes"], 0, BODY_CAP)
            and hex_string(pin["sha256"], 64)
            and hex_string(pin["native"], width),
            "PIN",
        )
    seen, pairs, all_dependencies = [], set(), set()
    scope_units, routes, locations = [], [], {}
    producer_count = outside_count = dependency_count = 0
    for unit in units:
        fields(
            unit,
            {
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
            },
            "UNIT_SHAPE",
        )
        index, target, source = unit["index"], unit["target"], relative(unit["source"])
        need(
            integer(index, 0, MAX_ROLES - 1)
            and (not seen or index > seen[-1])
            and type(target) is str
            and re.fullmatch(r"[A-Za-z0-9._+-]{1,160}", target) is not None
            and (target, source) not in pairs,
            "UNIT_IDENTITY",
        )
        seen.append(index)
        pairs.add((target, source))
        need(
            type(unit["state"]) is str
            and unit["state"] == "OBSERVED_PRODUCER_LOCATION_JOIN"
            and unit["dependency_closed"] is True
            and unit["analyzer_closed"] is True
            and hex_string(unit["basis_sha256"], 64)
            and hex_string(unit["report_sha256"], 64),
            "UNIT_NOT_COMPLETE",
        )
        # The actual pinned producer envelope must explicitly identify the
        # same Unicode code-point columns; no UTF-16/byte assumption.
        need(type(unit["column_kind"]) is str and unit["column_kind"] == COLUMN_KIND, "COLUMN_KIND")
        deps = unit["public_dependencies"]
        need(type(deps) is list and len(deps) <= MAX_ROLES, "DEPENDENCIES")
        for path in deps:
            relative(path)
            need(path in pins, "DEPENDENCIES")
        need(deps == sorted(set(deps)), "DEPENDENCIES")
        if first_party(source, prefixes):
            need(source in deps, "UNIT_SOURCE_NOT_JOINED")
        if context["profile"].startswith("ram-"):
            need(source in RAM_DEPENDENCIES and tuple(deps) == RAM_DEPENDENCIES[source], "RAM_SCOPE")
        all_dependencies.update(deps)
        dependency_count += len(deps)
        need(dependency_count <= MAX_DEPENDENCIES, "DEPENDENCIES")
        scope_units.append(
            {
                "target": target,
                "source": source,
                "basis_sha256": unit["basis_sha256"],
                "public_dependencies": deps,
            }
        )
        total, outside, rows = unit["producer_findings"], unit["outside_scope"], unit["routes"]
        need(
            integer(total, 0, 32768)
            and integer(outside, 0, total)
            and type(rows) is list
            and len(rows) == total - outside
            and len(rows) <= MAX_RESULTS - len(routes),
            "FINDING_ROSTER",
        )
        producer_count += total
        outside_count += outside
        for ordinal, row in enumerate(rows):
            fields(row, {"path", "line", "column", "rule"}, "ROUTE")
            path = relative(row["path"])
            rule, line, column = row["rule"], row["line"], row["column"]
            need(
                path in deps
                and first_party(path, prefixes)
                and type(rule) is str
                and re.fullmatch(r"[A-Za-z0-9._-]{1,128}", rule) is not None
                and integer(line, 1, 2_000_000)
                and integer(column, 1, BODY_CAP + 1),
                "ROUTE",
            )
            locations.setdefault(path, []).append((line, column))
            routes.append((index, ordinal, path, line, column, rule))
    need(expected_indices is None or tuple(seen) == expected_indices, "UNIT_IDENTITY")
    if context["profile"] == "fs-configured-pilot-v1":
        need(pairs == FS_PILOT, "FS_PILOT")
    if context["profile"].startswith("ram-"):
        need({source for _, source in pairs} == set(RAM_DEPENDENCIES), "RAM_SCOPE")
    need(all_dependencies == set(pins), "PIN_ROSTER")
    need(set(locations) == set(routed_bodies), "BODY_ROSTER")
    need(len(routes) + outside_count == producer_count, "FINDING_ROSTER")
    body_total = 0
    for path, raw in routed_bodies.items():
        pin = pins[path]
        need(type(raw) is bytes and len(raw) == pin["bytes"], "SOURCE_EXTENT")
        body_total += len(raw)
        need(body_total <= BODY_CAP, "SOURCE_EXTENT")
        need(
            hashlib.sha256(raw).hexdigest() == pin["sha256"] and native(raw, width) == pin["native"],
            "SOURCE_IDENTITY",
        )
        validate_geometry(raw, locations[path])

    # Category excludes head, run, body identities and report digests so an
    # ordinary source edit within the same actual coverage can update alerts.
    # A changed profile, selected target/path, semantic argv basis, or local
    # first-party dependency roster is a different coverage category.
    scope = {
        "repository": context["repository"],
        "profile": context["profile"],
        "clang_version": VERSION,
        "units": sorted(scope_units, key=lambda row: (row["target"], row["source"])),
    }
    digest = hashlib.sha256(canonical(scope)).digest()
    category = CATEGORY_PREFIX + base64.b32encode(digest).decode("ascii").lower().rstrip("=")
    need(re.fullmatch(r"[a-z0-9-]{1,80}", category) is not None, "CATEGORY")
    rules = sorted({row[5] for row in routes})
    rule_indices = {rule: index for index, rule in enumerate(rules)}
    routes.sort(key=lambda row: (row[0], row[2], row[3], row[4], row[5], row[1]))
    results = [
        {
            "ruleId": rule,
            "ruleIndex": rule_indices[rule],
            "message": {"text": "Clang Static Analyzer reported " + rule + " in this selected first-party scope."},
            "locations": [
                {
                    "physicalLocation": {
                        "artifactLocation": {"uri": path},
                        "region": {"startLine": line, "startColumn": column},
                    }
                }
            ],
            "properties": {"producerUnit": index, "retainedRouteOrdinal": ordinal},
        }
        for index, ordinal, path, line, column, rule in routes
    ]
    doc = {
        "$schema": SARIF_SCHEMA,
        "version": "2.1.0",
        "runs": [
            {
                "automationDetails": {"id": category + "/"},
                "columnKind": COLUMN_KIND,
                "newlineSequences": list(NEWLINE_SEQUENCES),
                "defaultEncoding": "UTF-8",
                "tool": {
                    "driver": {
                        "name": "Clang Static Analyzer",
                        "version": VERSION,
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
                    "selectedUnitCount": count,
                    "producerFindings": producer_count,
                    "firstPartyResults": len(results),
                    "outsideSelectedFirstPartyScope": outside_count,
                    "publicDependencyRoles": len(pins),
                    "scopeSHA256": digest.hex(),
                    "sourceCommit": context["head"],
                    "sourceTree": context["tree"],
                    "materialManifestSHA256": context["material_sha256"],
                    "policySHA256": context["policy_sha256"],
                    "workflowRun": context["run"],
                    "profile": context["profile"],
                    "repositoryCoverage": "UNASSESSED",
                },
            }
        ],
    }
    need(len(canonical(doc)) <= MIB, "SARIF_EXTENT")
    return category, doc
