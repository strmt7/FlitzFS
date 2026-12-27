"""Original current-source policy manifest shadow, first narrow migration slice.

Pure only: no files, Git, process, scanner, authority, rights, or publication.
A native relation supplied by this caller is not proof of actual same-job
source custody. The outer must separately establish that authority.
"""

import hashlib
import json
from dataclasses import dataclass

import flitz_security_route as route

SCHEMA = "flitz-source-policy/2"
MANIFEST = "tools/ci/flitz_source_policy_v2.json"
LICENSE = "LICENSING.md"
MAX_MANIFEST = 1024 * 1024
MAX_LICENSE = 256 * 1024
MAX_CHAIN_BODY = 4 * 1024 * 1024
MAX_COMMIT = 1024 * 1024
MAX_COMMITS = 256
MAX_GENERATIONS = 64
MAX_FIXED = 512
MAX_SOURCE = 192 * 1024 * 1024
MAX_CHAIN_SOURCE = 192 * 1024 * 1024
MAX_NOTICE_PATHS = 64
ROLES = ("DOC_ONLY", "GATE_INPUT", "LOCKED", "MATERIAL", "OTHER_SELECTED")
SPECIAL = frozenset(ROLES[:-1])
# One exact existing FS helper may be externally pinned without changing its OTHER role.
OTHER_EXECUTION_ROLE = ("strmt7/FlitzFS", "tools/ci/build_windows_h10_local_bridge_stage_b2.ps1")
KIND = "ORIGINAL_ONLY_CONDITIONAL"
NEW_SUFFIXES = frozenset({".py", ".yml", ".yaml", ".json", ".md", ".txt"})
KEYS = (
    "schema",
    "repository",
    "objectFormat",
    "generation",
    "previous",
    "genesis",
    "retained",
    "enrollment",
    "notices",
    "lastTransition",
)


class Hold(ValueError):
    """Fixed scalar refusal, never raw input or path."""


def need(ok, reason):
    if not ok:
        raise Hold(reason)


def shape(value, keys, reason):
    need(type(value) is dict and set(value) == set(keys), reason)
    return value


def digest(body):
    return hashlib.sha256(body).hexdigest()


def native(body, fmt, kind="blob"):
    need(type(body) is bytes and fmt in ("sha1", "sha256"), "NATIVE_TYPE")
    raw = kind.encode("ascii") + b" " + str(len(body)).encode("ascii") + b"\0" + body
    return hashlib.new(fmt, raw).hexdigest()


def canonical(value):
    return route.canonical(value) + b"\n"


def _pairs(pairs):
    out = {}
    for key, value in pairs:
        need(key not in out, "JSON_DUPLICATE")
        out[key] = value
    return out


def _number_refused(_):
    raise Hold("JSON_NUMBER")


def decode(raw):
    need(type(raw) is bytes and 0 < len(raw) <= MAX_MANIFEST, "MANIFEST_CAP")
    try:
        value = json.loads(
            raw.decode("ascii"), object_pairs_hook=_pairs, parse_float=_number_refused, parse_constant=_number_refused
        )
        need(canonical(value) == raw, "MANIFEST_CANONICAL")
    except (UnicodeError, RecursionError, OverflowError, TypeError, ValueError) as err:
        if isinstance(err, Hold):
            raise
        raise Hold("MANIFEST_JSON") from None
    return shape(value, KEYS, "MANIFEST_SHAPE")


def pin(raw, fmt):
    return [len(raw), digest(raw), native(raw, fmt)]


def _pin_shape(value, width):
    need(
        type(value) is list
        and len(value) == 3
        and type(value[0]) is int
        and 0 <= value[0] <= MAX_SOURCE
        and route.strong(value[1])
        and route.oid(value[2], width),
        "PIN_SHAPE",
    )


def _safe_roles(rows, width):
    need(type(rows) is tuple and 0 < len(rows) <= route.MAX_ROWS, "CENSUS_CAP")
    need(all(type(row) is tuple and len(row) == 4 for row in rows), "CENSUS_SHAPE")
    try:
        listed = [list(row) for row in rows]
        for row in listed:
            need(type(row[0]) is str and len(row[0]) <= route.MAX_PATH, "CENSUS_SHAPE")
            route.row_value(row, width)
        result = route.census_rows(listed, width, digest(route.canonical(listed)))
    except (route.Hold, TypeError, ValueError, OverflowError, RecursionError):
        raise Hold("CENSUS_SHAPE") from None
    need(list(result) == sorted(result), "CENSUS_ORDER")
    need(all(mode in route.ORDINARY for mode, _, _ in result.values()), "CENSUS_NONREGULAR")
    return result


def _tree_id(rows, fmt):
    root = {}
    for path, (mode, oid, _) in rows.items():
        here = root
        parts = path.split("/")
        for p in parts[:-1]:
            here = here.setdefault(p, {})
            need(type(here) is dict, "TREE_ALIAS")
        need(parts[-1] not in here, "TREE_ALIAS")
        here[parts[-1]] = (mode, oid)

    def visit(node):
        encoded = []
        order = sorted(node, key=lambda p: p.encode("ascii") + (b"/" if type(node[p]) is dict else b""))
        for name in order:
            value = node[name]
            mode, oid = ("40000", visit(value)) if type(value) is dict else value
            encoded.append(mode.encode("ascii") + b" " + name.encode("ascii") + b"\0" + bytes.fromhex(oid))
        return native(b"".join(encoded), fmt, "tree")

    return visit(root)


def _commit_parent(raw, fmt, head, tree, base):
    need(type(raw) is bytes and 0 < len(raw) <= MAX_COMMIT and native(raw, fmt, "commit") == head, "COMMIT_BODY")
    headers, sep, _ = raw.partition(b"\n\n")
    need(sep == b"\n\n" and b"\0" not in headers and b"\r" not in headers, "COMMIT_SHAPE")
    lines = headers.split(b"\n")
    expected = b"tree " + tree.encode("ascii")
    need(lines[0] == expected and sum(x.startswith(b"tree ") for x in lines) == 1, "COMMIT_TREE")
    parents = []
    for line in lines[1:]:
        if line.startswith(b"parent "):
            try:
                parent = line[7:].decode("ascii")
            except UnicodeError:
                raise Hold("COMMIT_PARENT") from None
            need(route.oid(parent, len(head)), "COMMIT_PARENT")
            parents.append(parent)
    consecutive = lines[1 : 1 + len(parents)]
    need(consecutive == [b"parent " + p.encode("ascii") for p in parents], "COMMIT_PARENT")
    if base:
        return None
    need(len(parents) == 1, "CHAIN_NONLINEAR")
    return parents[0]


@dataclass(frozen=True)
class Snapshot:
    head: str
    tree: str
    commit: bytes
    rows: tuple
    held_bodies: tuple


@dataclass(frozen=True)
class Anchor:
    repository: str
    object_format: str
    head: str
    tree: str
    v1_policy_sha256: str
    historical_sha256: str
    verifier_sha256: str
    license_pin: tuple
    special: tuple
    execution_pins: tuple


def _anchor(anchor):
    need(
        type(anchor) is Anchor and type(anchor.repository) is str and anchor.repository in route.PROFILES, "ANCHOR_REPO"
    )
    fmt, width = route.PROFILES[anchor.repository]
    need(
        anchor.object_format == fmt and route.oid(anchor.head, width) and route.oid(anchor.tree, width), "ANCHOR_NATIVE"
    )
    need(
        all(route.strong(x) for x in (anchor.v1_policy_sha256, anchor.historical_sha256, anchor.verifier_sha256)),
        "ANCHOR_POLICY",
    )
    need(type(anchor.license_pin) is tuple, "ANCHOR_LICENSE")
    _pin_shape(list(anchor.license_pin), width)
    need(0 < anchor.license_pin[0] <= MAX_LICENSE, "ANCHOR_LICENSE")
    need(type(anchor.special) is tuple and len(anchor.special) <= route.MAX_ROWS, "ANCHOR_SPECIAL")
    special = {}
    for row in anchor.special:
        need(type(row) is tuple and len(row) == 3, "ANCHOR_SPECIAL")
        p, mode, role = row
        need(
            route.safe_path(p)
            and p not in special
            and type(mode) is str
            and mode in route.ORDINARY
            and type(role) is str
            and role in SPECIAL
            and p != MANIFEST,
            "ANCHOR_SPECIAL",
        )
        special[p] = (mode, role)
    need(list(special) == sorted(special) and special.get(LICENSE) == ("100644", "GATE_INPUT"), "ANCHOR_ORDER")
    need(type(anchor.execution_pins) is tuple and len(anchor.execution_pins) <= MAX_FIXED, "ANCHOR_EXECUTION")
    fixed = {}
    for row in anchor.execution_pins:
        need(type(row) is tuple and len(row) == 4, "ANCHOR_EXECUTION")
        p, *value = row
        need(
            route.safe_path(p)
            and (p in special or (anchor.repository, p) == OTHER_EXECUTION_ROLE)
            and p not in fixed
            and p not in (LICENSE, MANIFEST),
            "ANCHOR_EXECUTION",
        )
        _pin_shape(value, width)
        fixed[p] = value
    need(list(fixed) == sorted(fixed), "ANCHOR_ORDER")
    return fmt, width, special, fixed


def _view(snap, fmt, width, chain_budget, *, base=False):
    need(type(chain_budget) is int and 0 <= chain_budget <= MAX_CHAIN_SOURCE, "CHAIN_SOURCE_CAP")
    need(type(snap) is Snapshot and route.oid(snap.head, width) and route.oid(snap.tree, width), "SNAPSHOT_NATIVE")
    rows = _safe_roles(snap.rows, width)
    need(_tree_id(rows, fmt) == snap.tree, "TREE_NATIVE")
    parent = _commit_parent(snap.commit, fmt, snap.head, snap.tree, base)
    need(
        type(snap.held_bodies) is tuple and len(snap.held_bodies) <= MAX_FIXED + MAX_GENERATIONS * MAX_NOTICE_PATHS + 2,
        "BODY_ROSTER",
    )
    bodies = {}
    total = 0
    for row in snap.held_bodies:
        need(type(row) is tuple and len(row) == 2, "BODY_ROSTER")
        p, b = row
        need(type(p) is str and p in rows and p not in bodies and type(b) is bytes, "BODY_ROSTER")
        cap = MAX_MANIFEST if p == MANIFEST else MAX_LICENSE if p == LICENSE else MAX_SOURCE
        need(len(b) <= cap and len(b) <= MAX_SOURCE - total, "BODY_CAP")
        need(len(b) <= chain_budget - total, "CHAIN_SOURCE_CAP")
        mode, oid, size = rows[p]
        need(mode in route.ORDINARY and size == len(b) and oid == native(b, fmt), "BODY_NATIVE")
        total += len(b)
        bodies[p] = b
    need(list(bodies) == sorted(bodies), "BODY_ORDER")
    return rows, bodies, parent, total


def _origin(anchor):
    return {
        "commit": anchor.head,
        "tree": anchor.tree,
        "v1PolicySHA256": anchor.v1_policy_sha256,
        "historicalSHA256": anchor.historical_sha256,
        "verifierSHA256": anchor.verifier_sha256,
        "licensePin": list(anchor.license_pin),
    }


def _retained(anchor):
    return {"special": [list(x) for x in anchor.special], "executionPins": [list(x) for x in anchor.execution_pins]}


def _enrollment():
    return {
        "authority": "SHADOW_ONLY",
        "default": "OTHER_SELECTED",
        "unknown": "HOLD_OR_FULL",
        "materialChange": False,
        "executionChange": False,
        "historicalRearm": False,
    }


def _transition(kind, paths, index):
    return {"kind": kind, "added": paths, "changed": [], "removed": [], "noticeIndex": index}


def _new_other(path, special):
    return (
        route.safe_path(path)
        and all(ch.isascii() and (ch.isalnum() or ch in "._/-") for ch in path)
        and path not in special
        and path not in (MANIFEST, LICENSE)
        and path.rsplit("/", 1)[-1].casefold() not in route.POLICY_NAMES
        and route.suffix(path) in NEW_SUFFIXES
    )


def render_notice(paths):
    need(
        type(paths) is list
        and 0 < len(paths) <= MAX_NOTICE_PATHS
        and all(route.safe_path(x) for x in paths)
        and paths == sorted(set(paths)),
        "NOTICE_PATHS",
    )
    # This is a fixed source-scope declaration, not a title or legal grant validator.
    text = "\n## Original-only source enrollment (conditional)\n\n"
    text += "The following newly enrolled original source paths are subject to the existing original-only terms, "
    text += "only to the extent the applicable copyright holder owns and may grant those rights:\n"
    text += "".join("- " + p + "\n" for p in paths)
    text += (
        "\nNo prior grant, third-party material, service, supplier binary, title, combined work, "
        "release, Store, commercial distribution, or execution authority is changed by this enrollment.\n"
    )
    return text.encode("ascii")


def _notices(doc, fmt, width, special, bodies, rows, license_base):
    notices = doc["notices"]
    need(type(notices) is list and len(notices) <= MAX_GENERATIONS - 1, "NOTICE_CAP")
    expected_body = license_base
    seen = set()
    for entry in notices:
        shape(entry, ("kind", "paths", "noticePin", "sourcePins"), "NOTICE_SHAPE")
        need(entry["kind"] == KIND, "NOTICE_KIND")
        paths = entry["paths"]
        raw = render_notice(paths)
        need(all(_new_other(p, special) and p not in seen and p in bodies for p in paths), "NOTICE_PATHS")
        seen.update(paths)
        _pin_shape(entry["noticePin"], width)
        need(entry["noticePin"] == pin(raw, fmt), "NOTICE_PIN")
        source_pins = entry["sourcePins"]
        need(type(source_pins) is list and len(source_pins) == len(paths), "NOTICE_SOURCE")
        for p, q in zip(paths, source_pins, strict=True):
            need(type(q) is list and len(q) == 4 and q[0] == p and rows[p][0] == "100644", "NOTICE_SOURCE")
            _pin_shape(q[1:], width)
            need(q[1:] == pin(bodies[p], fmt), "NOTICE_SOURCE")
        need(len(raw) <= MAX_LICENSE - len(expected_body), "LICENSE_CAP")
        expected_body += raw
    need(bodies.get(LICENSE) == expected_body, "LICENSE_APPEND_ONLY")
    return seen


def _source_guard(rows, bodies, special, fixed):
    for p, (mode, _) in special.items():
        need(p in rows and rows[p][0] == mode, "SPECIAL_MODE_OR_ABSENT")
    for p, expected in fixed.items():
        need(
            p in rows
            and (p in special or rows[p][0] == "100644")
            and p in bodies
            and expected[0] == len(bodies[p])
            and expected[1] == digest(bodies[p])
            and expected[2] == rows[p][1],
            "FIXED_EXECUTION_PIN",
        )


def check_shadow(anchor, base, chain):
    """Validate a bounded pure native witness; never authorize real execution."""
    fmt, width, special, fixed = _anchor(anchor)
    need(type(chain) is tuple and 0 < len(chain) <= MAX_COMMITS, "CHAIN_CAP")
    old, bodies, _, used_source = _view(base, fmt, width, MAX_CHAIN_SOURCE, base=True)
    need(base.head == anchor.head and base.tree == anchor.tree and MANIFEST not in old, "GENESIS_BASE")
    need(set(bodies) == set(fixed) | {LICENSE} and old[LICENSE][0] == "100644", "BASE_ROSTER")
    license_base = bodies[LICENSE]
    need(
        pin(license_base, fmt) == list(anchor.license_pin)
        and license_base.endswith(b"\n")
        and b"\r" not in license_base
        and b"\0" not in license_base,
        "ANCHOR_LICENSE",
    )
    _source_guard(old, bodies, special, fixed)
    latest_doc = None
    latest_raw = None
    checkpoint = None
    prior_head = base.head
    aggregate = len(license_base)
    generation = 0
    diff_count = 0
    seen_heads = {base.head}
    for snap in chain:
        rows, bodies, parent, used = _view(snap, fmt, width, MAX_CHAIN_SOURCE - used_source)
        used_source += used
        need(parent == prior_head and snap.head not in seen_heads, "CHAIN_PARENT")
        seen_heads.add(snap.head)
        need(
            MANIFEST in bodies and LICENSE in bodies and rows[MANIFEST][0] == rows[LICENSE][0] == "100644",
            "CONTROL_ROSTER",
        )
        raw = bodies[MANIFEST]
        need(len(raw) + len(bodies[LICENSE]) <= MAX_CHAIN_BODY - aggregate, "CHAIN_BODY_CAP")
        aggregate += len(raw) + len(bodies[LICENSE])
        doc = decode(raw)
        need(
            doc["schema"] == SCHEMA
            and doc["repository"] == anchor.repository
            and doc["objectFormat"] == fmt
            and type(doc["generation"]) is int
            and 1 <= doc["generation"] <= MAX_GENERATIONS,
            "MANIFEST_IDENTITY",
        )
        need(
            doc["genesis"] == _origin(anchor)
            and doc["retained"] == _retained(anchor)
            and doc["enrollment"] == _enrollment(),
            "IMMUTABLE_POLICY",
        )
        # Dict equality alone equates True with 1; canonical bytes make exact types distinct.
        need(
            route.canonical(doc["genesis"]) == route.canonical(_origin(anchor))
            and route.canonical(doc["retained"]) == route.canonical(_retained(anchor))
            and route.canonical(doc["enrollment"]) == route.canonical(_enrollment()),
            "IMMUTABLE_TYPES",
        )
        _source_guard(rows, bodies, special, fixed)
        noticed = _notices(doc, fmt, width, special, bodies, rows, license_base)
        need(not noticed & set(fixed), "NOTICE_FIXED_EXECUTION")
        need(set(bodies) == set(fixed) | noticed | {MANIFEST, LICENSE}, "CURRENT_BODY_ROSTER")
        delta = {p for p in old.keys() | rows.keys() if old.get(p) != rows.get(p)}
        diff_count = len(delta)
        if latest_doc is None:
            need(
                doc["generation"] == 1
                and doc["previous"] is None
                and doc["notices"] == []
                and delta == {MANIFEST}
                and doc["lastTransition"] == _transition("GENESIS_SHADOW", [MANIFEST], None),
                "GENESIS_TRANSITION",
            )
            generation = 1
        elif raw == latest_raw:
            need(
                doc["generation"] == generation and rows[LICENSE] == old[LICENSE] and rows[MANIFEST] == old[MANIFEST],
                "UNCHANGED_MANIFEST",
            )
            # An unrelated current change never creates authority or a skip.
        else:
            need(generation < MAX_GENERATIONS and doc["generation"] == generation + 1, "GENERATION_SEQUENCE")
            old_checkpoint, old_pin = checkpoint
            expected_previous = {
                "generation": generation,
                "blob": old_pin[2],
                "sha256": old_pin[1],
                "commit": old_checkpoint.head,
                "tree": old_checkpoint.tree,
            }
            need(route.canonical(doc["previous"]) == route.canonical(expected_previous), "PREVIOUS_MANIFEST")
            old_notices = latest_doc["notices"]
            need(
                len(doc["notices"]) == len(old_notices) + 1
                and route.canonical(doc["notices"][:-1]) == route.canonical(old_notices),
                "NOTICE_HISTORY",
            )
            paths = doc["notices"][-1]["paths"]
            need(delta == set(paths) | {MANIFEST, LICENSE} and all(p not in old for p in paths), "NARROW_DIFF")
            need(
                route.canonical(doc["lastTransition"])
                == route.canonical(_transition("APPEND_ORIGINAL_OTHER", paths, len(old_notices))),
                "TRANSITION_SHAPE",
            )
            generation += 1
        if raw != latest_raw:
            checkpoint = (snap, pin(raw, fmt))
            latest_raw = raw
            latest_doc = doc
        old = rows
        prior_head = snap.head
    counts = dict.fromkeys(ROLES, 0)
    for p in old:
        counts[special[p][1] if p in special else "OTHER_SELECTED"] += 1
    return {
        "schema": "flitz-source-policy-shadow/1",
        "state": "BROAD_PENDING",
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "coverage": "UNASSESSED",
        "generation": generation,
        "commits": len(chain),
        "lastDiff": diff_count,
        "counts": counts,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
        "historicalRearm": False,
        "rights": "UNASSESSED",
    }


# The first same-job adapter interprets only this exact FS profile.
FS_REPO = "strmt7/FlitzFS"
FS_V1 = "tools/ci/clang_public_push_route_policy.json"
FS_HELPER = OTHER_EXECUTION_ROLE[1]
FS_VERIFIER = "tools/ci/flitz_source_policy_v2.py"
FS_FIXED_BODIES = tuple(sorted((LICENSE, FS_V1, FS_HELPER, FS_VERIFIER)))
FS_PROBE = "tools/dev/flitz_m2_shadow_probe.txt"
FS_PROBE_BODY = b"FLITZ M2 PROJECTION ONLY\n"
FS_CENSUS_CAP = 16 * 1024 * 1024
FS_FIXED_CAP = 4 * 1024 * 1024
FS_BLOB_CAP = 256 * 1024 * 1024
FS_UNIQUE_CAP = 512 * 1024 * 1024
FS_CLASSES = frozenset(
    {
        "workflow",
        "vendored",
        "dependency_input",
        "build_configuration",
        "native_source",
        "python_source",
        "script_source",
        "test_research",
        "tooling",
        "rights_notice",
        "other_tracked",
    }
)
FS_RELATION_KEYS = (
    "schema",
    "state",
    "repository",
    "objectFormat",
    "head",
    "tree",
    "run",
    "attempt",
    "receiptSHA256",
    "censusSHA256",
    "privateLeaves",
    "privateBytes",
    "sourceLeaves",
    "sourceBytes",
    "declaredDistinctObjects",
    "physicalAuthority",
    "sourceAuthority",
    "actualCoverage",
    "scannerExecution",
    "invocationAuthorized",
    "uploadAuthorized",
    "newSkipAuthorized",
)
FS_CENSUS_KEYS = (
    "schema",
    "repository",
    "format",
    "head",
    "ref",
    "tree",
    "treeObjects",
    "trackedLeaves",
    "uniqueBlobs",
    "uniqueBytes",
    "roleBytes",
    "classCounts",
    "rows",
    "analyzerCoverage",
    "rawTransport",
    "censusSHA256",
)


@dataclass(frozen=True)
class FsShadowApproval:
    """Externally established current/immutable source approvals, not authority by type."""

    repository: str
    object_format: str
    head: str
    tree: str
    run: str
    attempt: int
    relation_sha256: str
    census_sha256: str
    census_body_sha256: str
    observer_sha256: str
    historical_sha256: str
    historical_proof_sha256: str
    source_pins: tuple
    expected_counts: tuple


def _fs_int(value, cap):
    return type(value) is int and 0 <= value <= cap


def _fs_path(path):
    return (
        type(path) is str
        and 0 < len(path) <= route.MAX_PATH
        and route.safe_path(path)
        and all(ch.isascii() and (ch.isalnum() or ch in "._/-") for ch in path)
    )


def _fs_json(raw, cap, code):
    need(type(raw) is bytes and 0 < len(raw) <= cap, code)
    try:
        return json.loads(
            raw.decode("ascii"),
            object_pairs_hook=_pairs,
            parse_float=_number_refused,
            parse_constant=_number_refused,
        )
    except (UnicodeError, RecursionError, OverflowError, TypeError, ValueError) as err:
        if isinstance(err, Hold):
            raise
        raise Hold(code) from None


def _fs_approval(a):
    need(type(a) is FsShadowApproval, "FS_APPROVAL")
    need(
        type(a.repository) is str
        and a.repository == FS_REPO
        and type(a.object_format) is str
        and a.object_format == "sha1"
        and route.oid(a.head, 40)
        and route.oid(a.tree, 40)
        and type(a.run) is str
        and 0 < len(a.run) <= 32
        and a.run.isascii()
        and a.run.isdigit()
        and not a.run.startswith("0")
        and type(a.attempt) is int
        and a.attempt == 1,
        "FS_CONTEXT",
    )
    need(
        all(
            route.strong(x)
            for x in (
                a.relation_sha256,
                a.census_sha256,
                a.census_body_sha256,
                a.observer_sha256,
                a.historical_sha256,
                a.historical_proof_sha256,
            )
        ),
        "FS_APPROVAL_PIN",
    )
    need(
        type(a.source_pins) is tuple
        and len(a.source_pins) == len(FS_FIXED_BODIES)
        and all(type(row) is tuple and len(row) == 4 for row in a.source_pins),
        "FS_FIXED_ROSTER",
    )
    need(
        all(type(row[0]) is str for row in a.source_pins) and tuple(row[0] for row in a.source_pins) == FS_FIXED_BODIES,
        "FS_FIXED_ROSTER",
    )
    for p, *value in a.source_pins:
        _pin_shape(value, 40)
        need(0 < value[0] <= (MAX_LICENSE if p == LICENSE else MAX_MANIFEST), "FS_FIXED_CAP")
    need(
        type(a.expected_counts) is tuple
        and len(a.expected_counts) == len(ROLES)
        and all(_fs_int(n, route.MAX_ROWS) for n in a.expected_counts)
        and 0 < sum(a.expected_counts) <= route.MAX_ROWS,
        "FS_EXPECTED_COUNTS",
    )


def _fs_relation(a, raw):
    doc = shape(_fs_json(raw, 16384, "FS_RELATION_JSON"), FS_RELATION_KEYS, "FS_RELATION_SHAPE")
    expected = {
        "schema": "flitz-native-current-held-snapshot/1",
        "state": "HELD_SNAPSHOT_RELATION",
        "repository": a.repository,
        "objectFormat": a.object_format,
        "head": a.head,
        "tree": a.tree,
        "run": a.run,
        "attempt": a.attempt,
        "receiptSHA256": a.observer_sha256,
        "censusSHA256": a.census_sha256,
        "privateLeaves": 37,
        "sourceLeaves": 10,
        "declaredDistinctObjects": 54,
        "physicalAuthority": "EXTERNAL_PRECONDITION",
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "actualCoverage": "UNASSESSED",
        "scannerExecution": False,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
    }
    need(
        _fs_int(doc["privateBytes"], MAX_SOURCE)
        and doc["privateBytes"] > 0
        and _fs_int(doc["sourceBytes"], 8 * 1024 * 1024)
        and doc["sourceBytes"] > 0,
        "FS_RELATION_CAP",
    )
    expected.update(privateBytes=doc["privateBytes"], sourceBytes=doc["sourceBytes"])
    # Compare against a closed bounded expected value before serializing input.
    need(canonical(expected) == raw and digest(raw) == a.relation_sha256, "FS_RELATION_BINDING")


def _fs_historical(a, raw):
    doc = shape(
        _fs_json(raw, 16384, "FS_HISTORY_JSON"),
        ("schema", "repository", "objectFormat", "head", "tree", "v1PolicySHA256", "recordSHA256"),
        "FS_HISTORY_SHAPE",
    )
    need(
        doc["schema"] == "flitz-fs-v1-historical-source-anchor/1"
        and doc["repository"] == a.repository
        and doc["objectFormat"] == a.object_format
        and route.oid(doc["head"], 40)
        and route.oid(doc["tree"], 40)
        and route.strong(doc["v1PolicySHA256"])
        and doc["recordSHA256"] == a.historical_proof_sha256,
        "FS_HISTORY_BINDING",
    )
    need(canonical(doc) == raw and digest(raw) == a.historical_sha256, "FS_HISTORY_BINDING")


def _fs_census_native(a, raw, commit):
    doc = shape(_fs_json(raw, FS_CENSUS_CAP, "FS_CENSUS_JSON"), FS_CENSUS_KEYS, "FS_CENSUS_SHAPE")
    expected = {
        "schema": "flitz-native-source-census/1",
        "repository": a.repository,
        "format": a.object_format,
        "head": a.head,
        "ref": "refs/heads/main",
        "tree": a.tree,
        "analyzerCoverage": "UNASSESSED",
        "rawTransport": "NO",
    }
    need(all(doc[k] == v for k, v in expected.items()), "FS_CENSUS_CONTEXT")
    need(
        type(doc["rows"]) is list and 0 < len(doc["rows"]) <= route.MAX_ROWS,
        "FS_CENSUS_ROWS",
    )
    rows = []
    strong = {}
    unique = {}
    dirs = {""}
    counts = {}
    role_bytes = 0
    unique_bytes = 0
    for row in doc["rows"]:
        shape(row, ("path", "mode", "native", "classes", "bytes", "sha256"), "FS_CENSUS_ROW")
        p, mode, oid, size = (row[k] for k in ("path", "mode", "native", "bytes"))
        need(
            _fs_path(p)
            and p not in strong
            and type(mode) is str
            and mode in route.ORDINARY
            and route.oid(oid, 40)
            and _fs_int(size, FS_BLOB_CAP)
            and route.strong(row["sha256"]),
            "FS_CENSUS_ROW",
        )
        tags = row["classes"]
        need(
            type(tags) is list
            and 0 < len(tags) <= len(FS_CLASSES)
            and all(type(tag) is str and tag in FS_CLASSES for tag in tags)
            and tags == sorted(set(tags)),
            "FS_CENSUS_CLASS",
        )
        for tag in tags:
            counts[tag] = counts.get(tag, 0) + 1
        props = (size, row["sha256"])
        if oid in unique:
            need(unique[oid] == props, "FS_CENSUS_OBJECT")
        else:
            need(size <= FS_UNIQUE_CAP - unique_bytes, "FS_CENSUS_CAP")
            unique[oid] = props
            unique_bytes += size
        need(size <= 4 * FS_UNIQUE_CAP - role_bytes, "FS_CENSUS_CAP")
        role_bytes += size
        rows.append((p, mode, oid, size))
        strong[p] = row["sha256"]
        parts = p.split("/")
        dirs.update("/".join(parts[:i]) for i in range(1, len(parts)))
    need(list(strong) == sorted(strong), "FS_CENSUS_ORDER")
    native_rows = _safe_roles(tuple(rows), 40)
    need(_tree_id(native_rows, "sha1") == a.tree, "FS_CENSUS_TREE")
    _commit_parent(commit, "sha1", a.head, a.tree, True)
    summary = {
        "treeObjects": len(dirs),
        "trackedLeaves": len(rows),
        "uniqueBlobs": len(unique),
        "uniqueBytes": unique_bytes,
        "roleBytes": role_bytes,
    }
    need(all(type(doc[k]) is int and doc[k] == v for k, v in summary.items()), "FS_CENSUS_SUMMARY")
    need(
        type(doc["classCounts"]) is dict
        and doc["classCounts"].keys() == counts.keys()
        and all(type(doc["classCounts"][k]) is int and doc["classCounts"][k] == v for k, v in counts.items()),
        "FS_CENSUS_SUMMARY",
    )
    body_hash = digest(canonical({k: v for k, v in doc.items() if k != "censusSHA256"}))
    need(
        doc["censusSHA256"] == body_hash == a.census_sha256
        and canonical(doc) == raw
        and digest(raw) == a.census_body_sha256,
        "FS_CENSUS_BINDING",
    )
    return native_rows, strong, tuple(rows), len(dirs)


def _fs_census(a, raw, commit):
    result = _fs_census_native(a, raw, commit)
    need(MANIFEST not in result[0], "FS_ACTUAL_MANIFEST_PRESENT")
    need(FS_PROBE not in result[0], "FS_PROBE_PRESENT")
    return result


def _fs_census_enrolled(a, raw, commit):
    result = _fs_census_native(a, raw, commit)
    need(MANIFEST in result[0], "C1_MANIFEST_ABSENT")
    need(FS_PROBE not in result[0], "FS_PROBE_PRESENT")
    return result


def _fs_fixed(a, fixed_bodies, rows, strong):
    need(
        type(fixed_bodies) is tuple
        and len(fixed_bodies) == len(FS_FIXED_BODIES)
        and all(type(row) is tuple and len(row) == 2 for row in fixed_bodies),
        "FS_FIXED_ROSTER",
    )
    need(
        all(type(row[0]) is str for row in fixed_bodies) and tuple(row[0] for row in fixed_bodies) == FS_FIXED_BODIES,
        "FS_FIXED_ROSTER",
    )
    bodies = {}
    seen = set()
    total = 0
    for (p, b), want in zip(fixed_bodies, a.source_pins, strict=True):
        need(
            type(b) is bytes
            and 0 < len(b) <= (MAX_LICENSE if p == LICENSE else MAX_MANIFEST)
            and len(b) <= FS_FIXED_CAP - total,
            "FS_FIXED_CAP",
        )
        total += len(b)
        observed = pin(b, "sha1")
        need(
            tuple(observed) == want[1:]
            and rows.get(p) == ("100644", observed[2], observed[0])
            and strong.get(p) == observed[1]
            and observed[2] not in seen,
            "FS_FIXED_BINDING",
        )
        seen.add(observed[2])
        bodies[p] = b
    # Fixed identities must be unambiguous in the full native path roster.
    need(sum(row[1] in seen for row in rows.values()) == len(bodies), "FS_FIXED_ALIAS")
    return bodies


def _fs_policy(a, raw, rows):
    doc = shape(_fs_json(raw, MAX_MANIFEST, "FS_V1_JSON"), ("schema", "rows", "transition"), "FS_V1_SHAPE")
    need(
        doc["schema"] == "flitz-fs-clang-public-push-route-policy/1"
        and type(doc["rows"]) is list
        and len(doc["rows"]) == len(rows),
        "FS_V1_SHAPE",
    )
    special = []
    roles = {}
    counts = dict.fromkeys(ROLES, 0)
    for (path, native_row), policy_row in zip(rows.items(), doc["rows"], strict=True):
        need(type(policy_row) is list and len(policy_row) == 3, "FS_V1_ROW")
        p, mode, role = policy_row
        need(
            p == path
            and mode == native_row[0]
            and type(role) is str
            and role in ("DOC_ONLY", "GATE_INPUT", "LOCKED_EXCLUDED", "MATERIAL", "OTHER_SELECTED"),
            "FS_V1_ROW",
        )
        role = "LOCKED" if role == "LOCKED_EXCLUDED" else role
        counts[role] += 1
        roles[p] = role
        if role in SPECIAL:
            special.append((p, mode, role))
    need(
        tuple(counts[r] for r in ROLES) == a.expected_counts
        and roles.get(LICENSE) == roles.get(FS_V1) == "GATE_INPUT"
        and roles.get(FS_HELPER) == roles.get(FS_VERIFIER) == "OTHER_SELECTED",
        "FS_V1_COUNTS",
    )
    trans = shape(
        doc["transition"],
        ("before_shape_sha256", "current_shape_sha256", "added", "removed", "mode_changes"),
        "FS_V1_TRANSITION",
    )
    added = trans["added"]
    need(
        route.strong(trans["before_shape_sha256"])
        and type(added) is list
        and len(added) <= len(rows)
        and all(_fs_path(p) and p in rows for p in added)
        and added == sorted(set(added))
        and type(trans["removed"]) is list
        and not trans["removed"]
        and type(trans["mode_changes"]) is list
        and not trans["mode_changes"],
        "FS_V1_TRANSITION",
    )
    current_shape = digest(canonical([[p, mode, "blob"] for p, (mode, _, _) in rows.items()]))
    need(trans["current_shape_sha256"] == current_shape, "FS_V1_TRANSITION")
    pretty = json.dumps(doc, indent=2, ensure_ascii=True, allow_nan=False).encode("ascii")
    need(pretty == raw, "FS_V1_CANONICAL")
    return tuple(special), counts, current_shape


def _fs_projection(rows, bodies, parent):
    # This identity never denotes an actual commit or worktree mutation.
    mode_rows = _safe_roles(tuple((p, *r) for p, r in sorted(rows.items())), 40)
    tree = _tree_id(mode_rows, "sha1")
    commit = (
        f"tree {tree}\nparent {parent}\n"
        "author Flitz Shadow <shadow@example.invalid> 0 +0000\n"
        "committer Flitz Shadow <shadow@example.invalid> 0 +0000\n\n"
        "Pure synthetic projection only\n"
    ).encode("ascii")
    return Snapshot(
        native(commit, "sha1", "commit"),
        tree,
        commit,
        tuple((p, *r) for p, r in mode_rows.items()),
        tuple(sorted(bodies.items())),
    )


def _fs_with_body(rows, bodies, path, raw):
    bodies[path] = raw
    rows[path] = ("100644", native(raw, "sha1"), len(raw))


def project_fs_v1_shadow(approved, relation_raw, census_raw, commit_raw, historical_raw, fixed_bodies):
    """Pure current FS roster relation and explicitly synthetic future V2 shape.

    Actual native observation and historical approval are outer preconditions.
    No source acquisition, new Git, scanner, rights, execution or real migration.
    """
    _fs_approval(approved)
    _fs_relation(approved, relation_raw)
    _fs_historical(approved, historical_raw)
    rows, strong, ordered, tree_count = _fs_census(approved, census_raw, commit_raw)
    fixed = _fs_fixed(approved, fixed_bodies, rows, strong)
    special, counts, current_shape = _fs_policy(approved, fixed[FS_V1], rows)
    anchor = Anchor(
        FS_REPO,
        "sha1",
        approved.head,
        approved.tree,
        digest(fixed[FS_V1]),
        approved.historical_sha256,
        digest(fixed[FS_VERIFIER]),
        tuple(pin(fixed[LICENSE], "sha1")),
        special,
        ((FS_HELPER, *pin(fixed[FS_HELPER], "sha1")),),
    )
    held = {p: fixed[p] for p in (LICENSE, FS_HELPER)}
    base = Snapshot(approved.head, approved.tree, commit_raw, ordered, tuple(sorted(held.items())))
    doc = {
        "schema": SCHEMA,
        "repository": FS_REPO,
        "objectFormat": "sha1",
        "generation": 1,
        "previous": None,
        "genesis": _origin(anchor),
        "retained": _retained(anchor),
        "enrollment": _enrollment(),
        "notices": [],
        "lastTransition": _transition("GENESIS_SHADOW", [MANIFEST], None),
    }
    projected_rows = dict(rows)
    projected_bodies = dict(held)
    manifest1 = canonical(doc)
    _fs_with_body(projected_rows, projected_bodies, MANIFEST, manifest1)
    first = _fs_projection(projected_rows, projected_bodies, base.head)
    notice = render_notice([FS_PROBE])
    _fs_with_body(projected_rows, projected_bodies, LICENSE, held[LICENSE] + notice)
    _fs_with_body(projected_rows, projected_bodies, FS_PROBE, FS_PROBE_BODY)
    doc.update(
        generation=2,
        previous={
            "generation": 1,
            "blob": native(manifest1, "sha1"),
            "sha256": digest(manifest1),
            "commit": first.head,
            "tree": first.tree,
        },
        notices=[
            {
                "kind": KIND,
                "paths": [FS_PROBE],
                "noticePin": pin(notice, "sha1"),
                "sourcePins": [[FS_PROBE, *pin(FS_PROBE_BODY, "sha1")]],
            }
        ],
        lastTransition=_transition("APPEND_ORIGINAL_OTHER", [FS_PROBE], 0),
    )
    _fs_with_body(projected_rows, projected_bodies, MANIFEST, canonical(doc))
    second = _fs_projection(projected_rows, projected_bodies, first.head)
    result = check_shadow(anchor, base, (first, second))
    need(
        result["state"] == "BROAD_PENDING"
        and result["generation"] == 2
        and result["lastDiff"] == 3
        and result["commits"] == 2
        and result["counts"] == (counts | {"OTHER_SELECTED": counts["OTHER_SELECTED"] + 2})
        and result["invocationAuthorized"] is False
        and result["uploadAuthorized"] is False
        and result["newSkipAuthorized"] is False
        and result["historicalRearm"] is False,
        "FS_SYNTHETIC_PROJECTION",
    )
    missing = _fs_projection(rows, held, base.head)
    try:
        check_shadow(anchor, base, (missing,))
    except Hold as err:
        need(str(err) == "CONTROL_ROSTER", "FS_SYNTHETIC_REFUSAL")
    else:
        raise Hold("FS_SYNTHETIC_REFUSAL")
    return {
        "schema": "flitz-fs-native-v1-shadow-projection/1",
        "state": "CURRENT_V1_RELATION_SYNTHETIC_V2_ONLY",
        "repository": FS_REPO,
        "objectFormat": "sha1",
        "head": approved.head,
        "tree": approved.tree,
        "run": approved.run,
        "attempt": approved.attempt,
        "censusSHA256": approved.census_sha256,
        "heldRelationSHA256": approved.relation_sha256,
        "historicalSHA256": approved.historical_sha256,
        "v1PolicySHA256": digest(fixed[FS_V1]),
        "v1ShapeSHA256": current_shape,
        "verifierSHA256": digest(fixed[FS_VERIFIER]),
        "treeObjects": tree_count,
        "trackedLeaves": len(rows),
        "v1Counts": counts,
        "actualManifest": "V2_MANIFEST_ABSENT",
        "actualV2Authority": "HOLD",
        "syntheticGenesisTree": first.tree,
        "syntheticAppendTree": second.tree,
        "syntheticGeneration": result["generation"],
        "syntheticLastDiff": result["lastDiff"],
        "syntheticMissingManifest": "CONTROL_ROSTER",
        "physicalAuthority": "EXTERNAL_PRECONDITION",
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "coverage": "UNASSESSED",
        "rights": "UNASSESSED",
        "scannerExecution": False,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
        "historicalRearm": False,
    }


# FS historical-only pin freeze relation, never active route/execute authority.
M4_HISTORICAL_JOBS = (
    (
        ".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4b.yml",
        "tools/ci/qualify_hosted_durable_receipt_stage_c4b.py",
    ),
    (
        ".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4d.yml",
        "tools/ci/qualify_hosted_protected_witness_stage_c4d.py",
    ),
    (
        ".github/workflows/p0-fixed-carrier-independent-anchor-stage-c4e.yml",
        "tools/ci/qualify_hosted_independent_anchor_stage_c4e.py",
    ),
    (
        ".github/workflows/p0-fixed-carrier-output-transfer-stage-b1.yml",
        "tools/ci/qualify_hosted_output_transfer_stage_b1.py",
    ),
    (".github/workflows/p0-fixed-carrier-transfer-stage-a.yml", "tools/ci/qualify_hosted_transfer_stage_a.py"),
    (
        ".github/workflows/p0-h10-local-bridge-stage-b2-arm64.yml",
        "tools/ci/build_windows_h10_local_bridge_stage_b2.ps1",
    ),
    (".github/workflows/p0-h10-local-bridge-stage-b2-x64.yml", "tools/ci/build_windows_h10_local_bridge_stage_b2.ps1"),
    (
        ".github/workflows/p0-h10-local-bridge-stage-c1-arm64.yml",
        "tools/ci/build_windows_h10_local_bridge_stage_c1.ps1",
    ),
    (".github/workflows/p0-h10-local-bridge-stage-c1-x64.yml", "tools/ci/build_windows_h10_local_bridge_stage_c1.ps1"),
    (
        ".github/workflows/p0-h10-local-bridge-stage-c2-arm64.yml",
        "tools/ci/build_windows_h10_local_bridge_stage_c2.ps1",
    ),
    (".github/workflows/p0-h10-local-bridge-stage-c2-x64.yml", "tools/ci/build_windows_h10_local_bridge_stage_c2.ps1"),
    (
        ".github/workflows/p0-h10-local-bridge-stage-c3-arm64.yml",
        "tools/ci/build_windows_h10_local_bridge_stage_c3.ps1",
    ),
    (".github/workflows/p0-h10-local-bridge-stage-c3-x64.yml", "tools/ci/build_windows_h10_local_bridge_stage_c3.ps1"),
    (
        ".github/workflows/p0-h10-local-bridge-stage-c4c-arm64.yml",
        "tools/ci/build_windows_h10_local_bridge_stage_c4c.ps1",
    ),
    (
        ".github/workflows/p0-h10-local-bridge-stage-c4c-x64.yml",
        "tools/ci/build_windows_h10_local_bridge_stage_c4c.ps1",
    ),
)
M4_HISTORICAL = tuple(sorted({p for pair in M4_HISTORICAL_JOBS for p in pair}))
M4_PROBE = "tools/ci/flitz_source_policy_m4_historical_probe.py"
M4_PROBE_BODY = b"# Synthetic source-policy shadow only.\n"


@dataclass(frozen=True)
class HistoricalFreezeApproval:
    repository: str
    object_format: str
    head: str
    tree: str
    license_pin: tuple
    historical_pins: tuple


def _m4_frozen(approved, snap, fmt, width, budget, *, base=False):
    rows, bodies, parent, used = _view(snap, fmt, width, budget, base=base)
    roster = set(M4_HISTORICAL) | {LICENSE}
    if not base:
        roster.add(M4_PROBE)
    need(set(bodies) == roster, "M4_BODY_ROSTER")
    for p, count, strong, oid in approved.historical_pins:
        need(rows[p] == ("100644", oid, count), "M4_HISTORICAL_ROW")
        need(pin(bodies[p], fmt) == [count, strong, oid], "M4_HISTORICAL_PIN")
    if base:
        need(M4_PROBE not in rows and MANIFEST not in rows, "M4_PROBE_PRESENT")
        need(rows[LICENSE][0] == "100644", "M4_LICENSE_MODE")
        need(pin(bodies[LICENSE], fmt) == list(approved.license_pin), "M4_LICENSE_PIN")
        for workflow, helper in M4_HISTORICAL_JOBS:
            body = bodies[workflow]
            # Exact lexical witness of the known literal, not a YAML or
            # call-graph parser. Independent full source/AST and current
            # native authority are prerequisites for any future activation.
            trigger = (
                b'\n"on":\n  push:\n    branches:\n      - main\n    paths:\n      - '
                + b"'"
                + workflow.encode("ascii")
                + b"'\n"
            )
            need(body.count(trigger) == 1, "M4_HISTORICAL_TRIGGER")
            need(helper.rsplit("/", 1)[-1].encode("ascii") in body, "M4_HISTORICAL_HELPER")
    return rows, bodies, parent, used


def check_fs_historical_freeze_shadow(approved, base, projected):
    """Prove one synthetic append while retaining exact old historical pins.

    This cannot authorize a real append, freeze, invocation, skip or migration.
    The actual base custody and complete call graph are external preconditions.
    """
    need(
        type(approved) is HistoricalFreezeApproval
        and approved.repository == "strmt7/FlitzFS"
        and approved.object_format == "sha1",
        "M4_APPROVAL",
    )
    fmt, width = route.PROFILES[approved.repository]
    need(route.oid(approved.head, width) and route.oid(approved.tree, width), "M4_APPROVAL_NATIVE")
    need(type(approved.license_pin) is tuple, "M4_LICENSE_PIN")
    _pin_shape(list(approved.license_pin), width)
    need(0 < approved.license_pin[0] <= MAX_LICENSE, "M4_LICENSE_PIN")
    need(
        type(approved.historical_pins) is tuple and len(approved.historical_pins) == len(M4_HISTORICAL),
        "M4_APPROVAL_ROSTER",
    )
    paths = []
    for row in approved.historical_pins:
        need(type(row) is tuple and len(row) == 4 and type(row[0]) is str, "M4_APPROVAL_ROSTER")
        paths.append(row[0])
        _pin_shape(list(row[1:]), width)
        need(row[1] > 0, "M4_APPROVAL_ROSTER")
    need(tuple(paths) == M4_HISTORICAL, "M4_APPROVAL_ROSTER")
    need(
        type(base) is Snapshot and base.head == approved.head and base.tree == approved.tree,
        "M4_BASE",
    )
    before, old_bodies, _, used = _m4_frozen(approved, base, fmt, width, MAX_CHAIN_SOURCE, base=True)
    after, new_bodies, parent, total = _m4_frozen(approved, projected, fmt, width, MAX_CHAIN_SOURCE - used)
    need(parent == base.head, "M4_PARENT")
    need(set(after) - set(before) == {M4_PROBE} and not set(before) - set(after), "M4_PATH_DELTA")
    changes = {p for p in before if before[p] != after[p]}
    need(changes == {LICENSE}, "M4_PATH_DELTA")
    need(after[LICENSE][0] == before[LICENSE][0] == "100644", "M4_LICENSE_MODE")
    need(
        new_bodies[LICENSE] == old_bodies[LICENSE] + render_notice([M4_PROBE]),
        "M4_LICENSE_APPEND",
    )
    need(
        after[M4_PROBE][0] == "100644" and new_bodies[M4_PROBE] == M4_PROBE_BODY,
        "M4_PROBE_BODY",
    )
    need(all(old_bodies[p] == new_bodies[p] for p in M4_HISTORICAL), "M4_HISTORICAL_PIN")
    return {
        "state": "SYNTHETIC_HISTORICAL_FREEZE_SHADOW",
        "historicalWorkflows": len(M4_HISTORICAL_JOBS),
        "historicalHelpers": len(M4_HISTORICAL) - len(M4_HISTORICAL_JOBS),
        "historicalRoles": len(M4_HISTORICAL),
        "nativePathDelta": 2,
        "sourceBytes": used + total,
        "newRoute": "OTHER_SELECTED",
        "selection": "BROAD_SELECTED",
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "callGraph": "EXTERNAL_PRECONDITION",
        "historicalRearm": False,
        "invocationAuthorized": False,
        "newSkipAuthorized": False,
        "uploadAuthorized": False,
        "coverage": "UNASSESSED",
        "rights": "UNASSESSED",
    }


# One-time real native V1 enrollment is separate from the synthetic shadow.
C1_REGISTRY = "tools/ci/flitz_source_historical_authority.json"
C1_REGISTRY_PIN = (
    12447,
    "63b1da839d2aba360a35f8f78932ed1c935ca96b55d41cb4ad0ff410f782aa4b",
    "5a921c22642b930cf184931cd5b3d4793689313d",
)
C1_POLICY_CONSUMERS = (
    ".github/workflows/clang-fs-l0-configuration.yml",
    ".github/workflows/clang-known-calibration.yml",
    "tools/ci/clang_fs_l0_analyzer.py",
    "tools/ci/clang_fs_l0_configure.py",
    "tools/ci/clang_known_calibration.py",
    FS_V1,
    "tools/ci/test_clang_fs_l0_analyzer.py",
    "tools/ci/test_clang_fs_l0_profile.py",
    "tools/ci/test_clang_known_calibration.py",
    "tools/ci/test_clang_public_push_route.py",
)
C1_EVALUATOR_ROLES = (FS_VERIFIER, "tools/ci/test_flitz_source_policy_v2.py")
C1_KIND = "GENESIS_V1_ENROLLMENT_SHADOW"


@dataclass(frozen=True)
class FsV1EnrollmentApproval:
    """Independent outer approvals, never authority conferred by this type."""

    predecessor: FsShadowApproval
    current: FsShadowApproval
    predecessor_parent: str
    delta: tuple


def _c1_delta(a):
    need(type(a) is FsV1EnrollmentApproval, "C1_APPROVAL")
    _fs_approval(a.predecessor)
    _fs_approval(a.current)
    old, new = a.predecessor, a.current
    need(
        route.oid(a.predecessor_parent, 40)
        and old.head != new.head
        and old.tree != new.tree
        and old.run != new.run
        and old.historical_sha256 == new.historical_sha256
        and old.historical_proof_sha256 == new.historical_proof_sha256,
        "C1_PREDECESSOR",
    )
    need(type(a.delta) is tuple and 0 < len(a.delta) <= 14, "C1_DELTA_ROSTER")
    roles = {}
    for row in a.delta:
        need(type(row) is tuple and len(row) == 4, "C1_DELTA_ROW")
        path, mode, before, after = row
        need(_fs_path(path) and type(mode) is str and mode == "100644" and path not in roles, "C1_DELTA_ROW")
        need(type(after) is tuple and (before is None if path == MANIFEST else type(before) is tuple), "C1_DELTA_PIN")
        _pin_shape(list(after), 40)
        if before is not None:
            _pin_shape(list(before), 40)
            need(before != after, "C1_DELTA_UNCHANGED")
        need(after[0] > 0 and (before is None or before[0] > 0), "C1_DELTA_PIN")
        roles[path] = (mode, before, after)
    required = {LICENSE, MANIFEST, *C1_POLICY_CONSUMERS}
    need(
        list(roles) == sorted(roles) and set(roles) in (required, required | set(C1_EVALUATOR_ROLES)),
        "C1_DELTA_ROSTER",
    )
    need(new.expected_counts == (*old.expected_counts[:-1], old.expected_counts[-1] + 1), "C1_ROLE_COUNTS")
    return roles


def _c1_registry(raw, old_license):
    need(type(raw) is bytes and 0 < len(raw) <= 65536 and tuple(pin(raw, "sha1")) == C1_REGISTRY_PIN, "C1_REGISTRY_PIN")
    doc = shape(
        _fs_json(raw, 65536, "C1_REGISTRY_JSON"),
        ("schema", "anchor", "license", "relations", "roles", "authority"),
        "C1_REGISTRY_SHAPE",
    )
    need(
        doc["schema"] == "flitz-fs-historical-source-reference/1"
        and doc["anchor"]
        == {
            "head": "f8daaf2fd34400bb0d4779ee3c262c7b5c2d1ac3",
            "tree": "021f6ae8861847e3a9deab4e7174a8d2eb560b29",
            "leaves": 2064,
            "workflows": 55,
            "controls": 352,
            "controlBytes": 6810175,
            "lexicalReferralPairs": 202,
            "reusableWorkflowJobs": 0,
            "scope": "STATIC_SOURCE_RELATION_ONLY",
        }
        and doc["authority"]
        == {
            "historicalReferenceOnly": True,
            "currentExecution": False,
            "automaticRearm": False,
            "newSkip": False,
            "scanner": False,
            "rights": "UNASSESSED",
        }
        and json.dumps(doc, separators=(",", ":"), ensure_ascii=True).encode("ascii") == raw
        and all(
            type(doc["anchor"][k]) is int
            for k in ("leaves", "workflows", "controls", "controlBytes", "lexicalReferralPairs", "reusableWorkflowJobs")
        )
        and all(
            type(doc["authority"][k]) is bool
            for k in ("historicalReferenceOnly", "currentExecution", "automaticRearm", "newSkip", "scanner")
        ),
        "C1_REGISTRY_SHAPE",
    )
    hist_license = shape(doc["license"], ("lf", "crlf"), "C1_REGISTRY_LICENSE")
    lf = shape(hist_license["lf"], ("bytes", "sha256", "git", "nativeSha256"), "C1_REGISTRY_LICENSE")
    need(
        type(old_license) is bytes
        and _fs_int(lf["bytes"], MAX_LICENSE)
        and 0 < lf["bytes"] < len(old_license) <= MAX_LICENSE
        and b"\r" not in old_license,
        "C1_REGISTRY_LICENSE",
    )
    prefix = old_license[: lf["bytes"]]
    for key, body in (("lf", prefix), ("crlf", prefix.replace(b"\n", b"\r\n"))):
        item = shape(hist_license[key], ("bytes", "sha256", "git", "nativeSha256"), "C1_REGISTRY_LICENSE")
        need(
            type(item["bytes"]) is int
            and route.strong(item["sha256"])
            and route.oid(item["git"], 40)
            and route.oid(item["nativeSha256"], 64)
            and item
            == {
                "bytes": len(body),
                "sha256": digest(body),
                "git": native(body, "sha1"),
                "nativeSha256": native(body, "sha256"),
            },
            "C1_REGISTRY_LICENSE",
        )
    need(
        type(doc["roles"]) is list
        and len(doc["roles"]) == 25
        and type(doc["relations"]) is list
        and len(doc["relations"]) == 15,
        "C1_REGISTRY_ROSTER",
    )
    roles = {}
    for item in doc["roles"]:
        shape(item, ("path", "mode", "bytes", "sha256", "nativeSha1", "nativeSha256"), "C1_REGISTRY_ROW")
        path = item["path"]
        need(
            _fs_path(path)
            and path not in roles
            and item["mode"] == "100644"
            and _fs_int(item["bytes"], MAX_MANIFEST)
            and item["bytes"] > 0
            and route.strong(item["sha256"])
            and route.oid(item["nativeSha1"], 40)
            and route.oid(item["nativeSha256"], 64),
            "C1_REGISTRY_ROW",
        )
        roles[path] = item
    need(tuple(roles) == M4_HISTORICAL, "C1_REGISTRY_ROSTER")
    workflows, helpers = [], []
    for item in doc["relations"]:
        shape(item, ("workflow", "helper", "event", "branch", "soleChangedPath"), "C1_REGISTRY_RELATION")
        w, h = item["workflow"], item["helper"]
        need(
            _fs_path(w)
            and _fs_path(h)
            and w.startswith(".github/workflows/p0-")
            and w.endswith(".yml")
            and h.startswith("tools/ci/")
            and h.endswith((".py", ".ps1"))
            and item["event"] == "push"
            and item["branch"] == "main"
            and item["soleChangedPath"] == w,
            "C1_REGISTRY_RELATION",
        )
        workflows.append(w)
        helpers.append(h)
    need(
        tuple(zip(workflows, helpers, strict=True)) == M4_HISTORICAL_JOBS
        and len(set(helpers)) == 10
        and set(workflows) | set(helpers) == set(roles)
        and not set(workflows) & set(helpers),
        "C1_REGISTRY_RELATION",
    )
    return roles, doc["relations"], hist_license


def _c1_snapshot(snap, approval, census_raw, *, enrolled, budget):
    need(type(enrolled) is bool, "C1_SNAPSHOT_MODE")
    need(type(snap) is Snapshot and snap.head == approval.head and snap.tree == approval.tree, "C1_SNAPSHOT_CONTEXT")
    # Full native census must independently match the held Snapshot; closed entry
    # points choose the absence/presence mode, not a caller extension.
    native_rows, strong, ordered, tree_count = (
        _fs_census_enrolled(approval, census_raw, snap.commit)
        if enrolled
        else _fs_census(approval, census_raw, snap.commit)
    )
    rows, bodies, parent, total = _view(snap, "sha1", 40, budget, base=False)
    need(rows == native_rows and snap.rows == ordered, "C1_CENSUS_SNAPSHOT")
    seen = set()
    for path, body in bodies.items():
        need(digest(body) == strong[path] and rows[path][1] not in seen, "C1_HELD_STRONG")
        seen.add(rows[path][1])
    need(sum(row[1] in seen for row in rows.values()) == len(bodies), "C1_HELD_ALIAS")
    _fs_fixed(approval, tuple((p, bodies[p]) for p in FS_FIXED_BODIES if p in bodies), rows, strong)
    return rows, strong, bodies, parent, total, tree_count


def _c1_manifest(approved, special, helper, old_license):
    old, new = approved.predecessor, approved.current
    old_pins = dict((path, tuple(pins)) for path, *pins in old.source_pins)
    new_pins = dict((path, tuple(pins)) for path, *pins in new.source_pins)
    bound_history = digest(
        canonical(
            {
                "m3HistoricalSHA256": old.historical_sha256,
                "m3HistoricalProofSHA256": old.historical_proof_sha256,
                "registryPin": list(C1_REGISTRY_PIN),
            }
        )
    )
    anchor = Anchor(
        FS_REPO,
        "sha1",
        old.head,
        old.tree,
        old_pins[FS_V1][1],
        bound_history,
        new_pins[FS_VERIFIER][1],
        tuple(pin(old_license, "sha1")),
        special,
        ((FS_HELPER, *pin(helper, "sha1")),),
    )
    _anchor(anchor)
    return canonical(
        {
            "schema": SCHEMA,
            "repository": FS_REPO,
            "objectFormat": "sha1",
            "generation": 1,
            "previous": None,
            "genesis": _origin(anchor),
            "retained": _retained(anchor),
            "enrollment": _enrollment(),
            "notices": [],
            "lastTransition": {
                "kind": C1_KIND,
                "added": [MANIFEST],
                "changed": sorted(row[0] for row in approved.delta if row[0] != MANIFEST),
                "removed": [],
                "noticeIndex": None,
            },
        }
    )


def verify_fs_v1_enrollment_migration(
    approved,
    predecessor,
    current,
    prior_relation,
    current_relation,
    prior_census,
    current_census,
    historical_raw,
):
    """External exact prior/current native observations; verify one enrollment relation only.

    No file, tool, Git, scanner, execution, rights or active routing authority.
    """
    delta = _c1_delta(approved)
    old, new = approved.predecessor, approved.current
    _fs_relation(old, prior_relation)
    _fs_relation(new, current_relation)
    _fs_historical(old, historical_raw)
    _fs_historical(new, historical_raw)
    orows, ostr, ob, op, ot, old_trees = _c1_snapshot(
        predecessor, old, prior_census, enrolled=False, budget=MAX_CHAIN_SOURCE
    )
    nrows, nstr, nb, np, nt, new_trees = _c1_snapshot(
        current, new, current_census, enrolled=True, budget=MAX_CHAIN_SOURCE - ot
    )
    need(op == approved.predecessor_parent and np == predecessor.head, "C1_NATIVE_PARENT")
    need(set(nrows) - set(orows) == {MANIFEST} and not set(orows) - set(nrows), "C1_NATIVE_ADDITION")
    differences = sorted(
        p for p in set(orows) | set(nrows) if orows.get(p) != nrows.get(p) or ostr.get(p) != nstr.get(p)
    )
    need(differences == list(delta), "C1_NATIVE_DELTA")
    need(C1_REGISTRY in ob and C1_REGISTRY in nb and ob[C1_REGISTRY] == nb[C1_REGISTRY], "C1_REGISTRY_BODY")
    history, relations, historical_license = _c1_registry(ob[C1_REGISTRY], ob[LICENSE])
    common = set(FS_FIXED_BODIES) | set(history) | {C1_REGISTRY}
    need(set(ob) == common | (set(delta) - {MANIFEST}) and set(nb) == common | set(delta), "C1_HELD_ROSTER")
    for path, (mode, before, after) in delta.items():
        need(nrows[path][0] == mode and tuple(pin(nb[path], "sha1")) == after, "C1_CURRENT_PIN")
        if path != MANIFEST:
            need(orows[path][0] == mode and tuple(pin(ob[path], "sha1")) == before, "C1_PRIOR_PIN")
        else:
            need(path not in ob and before is None, "C1_PRIOR_MANIFEST")
    ospecial, oc, oshape = _fs_policy(old, ob[FS_V1], orows)
    nspecial, nc, nshape = _fs_policy(new, nb[FS_V1], nrows)
    prior_doc = _fs_json(ob[FS_V1], MAX_MANIFEST, "C1_POLICY")
    current_doc = _fs_json(nb[FS_V1], MAX_MANIFEST, "C1_POLICY")
    want_rows = sorted(prior_doc["rows"] + [[MANIFEST, "100644", "OTHER_SELECTED"]])
    need(
        current_doc["rows"] == want_rows
        and ospecial == nspecial
        and current_doc["transition"]
        == {
            "before_shape_sha256": oshape,
            "current_shape_sha256": nshape,
            "added": [MANIFEST],
            "removed": [],
            "mode_changes": [],
        },
        "C1_POLICY_DELTA",
    )
    prior_roles = {p: role for p, _, role in prior_doc["rows"]}
    current_roles = {p: role for p, _, role in current_doc["rows"]}
    for path, item in history.items():
        body = ob[path]
        need(
            body == nb[path]
            and prior_roles[path] == current_roles[path] == "OTHER_SELECTED"
            and item["mode"] == orows[path][0] == nrows[path][0]
            and (item["bytes"], item["sha256"], item["nativeSha1"], item["nativeSha256"])
            == (len(body), digest(body), native(body, "sha1"), native(body, "sha256")),
            "C1_HISTORICAL_ROLE",
        )
    for item in relations:
        w, helper = item["workflow"], item["helper"]
        trigger = '"on":\n  push:\n    branches:\n      - main\n    paths:\n      - ' + repr(w) + "\n\n"
        need(
            ob[w].decode("utf-8", "strict").count(trigger) == 1
            and helper.rsplit("/", 1)[1] in ob[w].decode("utf-8", "strict")
            and "GITHUB_WORKFLOW_REF" in ob[helper].decode("utf-8", "strict")
            and "GITHUB_EVENT_NAME" in ob[helper].decode("utf-8", "strict")
            and historical_license["lf"]["sha256"] in ob[helper].decode("utf-8", "strict")
            and historical_license["crlf"]["sha256"] in ob[helper].decode("utf-8", "strict"),
            "C1_HISTORICAL_RELATION",
        )
    need(ob[FS_HELPER] == nb[FS_HELPER], "C1_FIXED_EXECUTION")
    notice = render_notice([MANIFEST])
    need(len(notice) <= MAX_LICENSE - len(ob[LICENSE]) and nb[LICENSE] == ob[LICENSE] + notice, "C1_LICENSE_APPEND")
    want = _c1_manifest(approved, ospecial, ob[FS_HELPER], ob[LICENSE])
    need(len(want) <= MAX_MANIFEST and nb[MANIFEST] == want, "C1_MANIFEST")
    return {
        "schema": "flitz-fs-v1-enrollment-migration/1",
        "state": "BOUND_NATIVE_RELATION_SHADOW_ONLY",
        "repository": FS_REPO,
        "objectFormat": "sha1",
        "priorHead": old.head,
        "priorTree": old.tree,
        "head": new.head,
        "tree": new.tree,
        "priorRelationSHA256": old.relation_sha256,
        "currentRelationSHA256": new.relation_sha256,
        "priorCensusSHA256": old.census_sha256,
        "currentCensusSHA256": new.census_sha256,
        "priorCounts": oc,
        "currentCounts": nc,
        "priorTrees": old_trees,
        "currentTrees": new_trees,
        "deltaRoles": len(delta),
        "historicalPreserved": len(history),
        "generation": 1,
        "manifestPin": pin(want, "sha1"),
        "heldBodyBytes": ot + nt,
        "physicalAuthority": "EXTERNAL_PRECONDITION",
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "coverage": "UNASSESSED",
        "rights": "UNASSESSED",
        "scannerExecution": False,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
        "historicalRearm": False,
    }


# Continuation of the separately qualified real V1 enrollment. The prior
# hosted proof is an external pinned observation, never replayed as current.
C2_HOST_FIELDS = (
    "actualV2Authority",
    "archiveBytes",
    "archiveSHA256",
    "auditRegistration",
    "coverage",
    "currentCensusSHA256",
    "currentCounts",
    "currentRelationSHA256",
    "currentSelectedBytes",
    "currentSelectedRoles",
    "currentTrees",
    "deltaRoles",
    "generation",
    "head",
    "heldBodyBytes",
    "historicalPreserved",
    "historicalRearm",
    "hostCensusSHA256",
    "hostHead",
    "hostRun",
    "hostTree",
    "interimCensusSHA256",
    "interimHead",
    "invocationAuthorized",
    "knownClose",
    "manifestPin",
    "newSkipAuthorized",
    "objectFormat",
    "physicalAuthority",
    "priorCensusSHA256",
    "priorCounts",
    "priorHead",
    "priorObjectRoles",
    "priorPacketSHA256",
    "priorRelationSHA256",
    "priorSelectedBytes",
    "priorSelectedRoles",
    "priorTree",
    "priorTrees",
    "protectedStockBytes",
    "protectedStockFiles",
    "protectedStockSHA256",
    "repository",
    "rights",
    "scannerExecution",
    "schema",
    "seals",
    "sourceAuthority",
    "state",
    "staticImports",
    "stockRepeat",
    "successor",
    "tree",
    "uploadAuthorized",
)
C2_REBIND = "REBIND_EXISTING_OTHER"
C2_APPEND = "APPEND_ORIGINAL_OTHER"
C2_MIXED = "APPEND_VERBATIM_HISTORICAL_LICENSE_ARCHIVE"
C2_COUNT64 = "REBIND_MEASURED_CLANG_TEST_COUNT"
C2_ARCHIVE_PATH = "LICENSES/AGPL-3.0.txt"
C2_ROOT_LICENSE = "LICENSE"
C2_COUNT_PATH = ".github/workflows/clang-fs-l0-configuration.yml"
# Exact previously published, separately reviewed native transitions, not a generic gate exception.
C2_MIXED_CONTEXT = (
    "e933c7fe099624bc3d1d1c0fca05d712fd9f781f",
    "e58397cb8b1a7caa5809373fdf93c3766f4b90fe",
    "cabdcc7eadff4184c16cf0b6751fcf111aff0d30",
    "1b65aa84991994f4092e4b7b2fa79c18392dda20",
)
C2_MIXED_ROLES = (
    (
        ".github/workflows/clang-fs-l0-configuration.yml",
        (
            99673,
            "ae1882d4a773e1cbd908ea07d1e1e64567e29b086f8003703427dadd8a3b26bd",
            "a82d256f2b3124fcd0d6979eaed2ef267e1fa40b",
            "599a5174a5fef72fa2caae38171b90a303ca1eee33f9fb30dc8a2966130dd523",
        ),
        (
            99673,
            "0986cb87e92aec8e1d2400fa7c370a995edb393f9f32cb2efcc422596ff3b657",
            "81780706ac3ccc32410f05bdef5e31f73f37885e",
            "b4252009a5d0c614715d955a193b21ba7f9b339fafaac6468282461989040ebe",
        ),
    ),
    (
        ".github/workflows/clang-known-calibration.yml",
        (
            4771,
            "10b0db2f557aa1ae8de2db99cb4c154c1d4e1bdee8ec905d539390dbe0c41372",
            "05803cfad5141659be936358a3c49100fa4b2679",
            "0d79116d5fd5fed1e83bb3f9fb84c2229ff9c0c0235feb8a847ee88ff5bb4fbf",
        ),
        (
            4771,
            "123f84f24cd5fc0263309be558489e7052de03891fe87fa1b5bae28372b41890",
            "4e41981675ce0fca21e37840b03b29f65dc4fc22",
            "a017839d02b2b3f5fd251605d9e38a0f94c724924fd8a5c0bf3336c689c15fc5",
        ),
    ),
    (
        ".github/workflows/explorer-package-lineage.yml",
        (
            5330,
            "ff05dca7853b69a14c9d41df7badbccaae5dd902c6fe848f929c7d249f7e747b",
            "cc7fca496499c9cee494054cc56a22d39b7dace0",
            "2f17db9a8c685cfe74fb3c2d6a0af676b439da537bae1f6de44a70a15580c125",
        ),
        (
            5362,
            "ef9c92ca24dd71b3332c695a163eb67e81d1d492cfaa65aee0321a2a1c885c9c",
            "07f9ae1abf9b0f11943242e04bc2d0f015365264",
            "344a970bb5025ca539ba65d391c26392f445815ab86aab8734f9709a90472a8e",
        ),
    ),
    (
        ".github/workflows/volume-app.yml",
        (
            13163,
            "0879fa9ed5557b862f17d0a26b1dbeda463b92235ae7f5bc1892b38877aeb792",
            "e1cb24eaf2e1e4f36e0035ec16db8f7e35d303e0",
            "518a82d2a4f6e7c73fcd3e26352d6ef9fb200e667fb4155ed2a60829a4c494c3",
        ),
        (
            13195,
            "a95edef9cfad743da76a33cc56bfb03b150425c4b21581c02002746f837bc8eb",
            "2fb82263180f1931ff15fcc6035fd8736d939662",
            "ad0068dcfb8984d7234eb3bc64cf7b13b11f4242054ea2d76bd5fd67dca18a44",
        ),
    ),
    (
        "LICENSE",
        (
            34523,
            "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef",
            "0ad25db4bd1d86c452db3f9602ccdbe172438f52",
            "f411c2535762f7fd99c56d45b0942ddc78395144f5f47ea9ddd78814093fb966",
        ),
        (
            2413,
            "dafeeec09f5a99d3e5638fa26b2099c820f930610083594ee64ad6bd98c476a2",
            "129ec85614fa8c7303afb4bf4cd14c599a160091",
            "99997b40fdb0003cc77f75994e3e4c199ff9a35e37bc7c13a573d8b93f7ebdda",
        ),
    ),
    (
        "LICENSES/AGPL-3.0.txt",
        None,
        (
            34523,
            "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef",
            "0ad25db4bd1d86c452db3f9602ccdbe172438f52",
            "f411c2535762f7fd99c56d45b0942ddc78395144f5f47ea9ddd78814093fb966",
        ),
    ),
    (
        "LICENSING.md",
        (
            66602,
            "4c5997c99e8f5d5bc665d7d83b61827fb6cd28a6419392c63212bb26901c9773",
            "e283a075c779f550fde64d06f12025a5b0b61c05",
            "f96e86c5907262f168b15f1fd2d67a47efe8b8269b2b662f4619efcf8fe375f2",
        ),
        (
            68048,
            "676cbd436d3b80decee1fa0f20035f9a130bb89e1052e8e5d1e3572b80d2df9e",
            "8493a105aaf866f23b4e553f375598ea0a228265",
            "381495c6f4c90c37d4cd96e0ea5e0980592e446cd0ee3abd1945af39c79f4f91",
        ),
    ),
    (
        "README.md",
        (
            8417,
            "ab7a9481a1003ffc622827c7e47414056d6a4bcb6e076be50699325ef05d9912",
            "61ba374400e0d4f59b1f66aab206fde0813ec7a3",
            "04092f5341b23c322efc48e4b79627b060096e36d309435b68396ca085c9cc77",
        ),
        (
            8660,
            "55d2e6445557305eeefbb0dae45bbad8f8403c184557b434d5af7e75c5bf3aa3",
            "6e95b1a609340dec212f27d9cb79343429f4aeed",
            "fbe397323751e26748bb9478ee6ac9f9dc38038ee98201c8736fecc0e186704f",
        ),
    ),
    (
        "tools/ci/clang_fs_l0_analyzer.py",
        (
            69696,
            "0f9ad6b32868502741626077f2ac2e3aafe4a2af4419dc7b6047f6db9471d4a1",
            "d05b73a1513ef6a37f1e749beeabd6b1fb9c23cb",
            "26e29b4e2f6267f738a71bf667b791a5e8f0a9d9aa53a92af2144a2e7cb41800",
        ),
        (
            69696,
            "ac7a33379015ba5c9cb99d36c3e4bc62c00bf4afbe2d6159b25d34600924069c",
            "8b350287a73a32c4fee122ea2b5fb2338b757485",
            "139779f9029d407286be17abd7ab6d23ab427b929fdfd0538252be9792b64264",
        ),
    ),
    (
        "tools/ci/clang_fs_l0_configure.py",
        (
            37007,
            "aa25c05bf77da28adc7d589fe2cbbbfa6f913182f4f3d3184969f6cf3d96a658",
            "59adb159e0c3349ac4fc41fd0eb2570d9941a033",
            "e5ecb15e2060ebc7f198758e814b41a76e22698221636018bf408bb9316a581c",
        ),
        (
            37007,
            "94c4f22968f501d2c9521f972e7bca876f72e10a2bf4dc3bbeb5510bbdc2a32e",
            "dfe1de99a0476e581e277ebe310f95571078aaca",
            "24cc8927f519cd78f0a45ce26ed16c21e8af47a74b1016c42b5e568b06bb41db",
        ),
    ),
    (
        "tools/ci/clang_known_calibration.py",
        (
            41810,
            "0d5a8e79d1598e6d5a6e34abedf30fd7a9488c5b2aa9d5f7f983bf4619029257",
            "0ac3c497d5c95694cf4d5d09e2c120115fbf6d1b",
            "064a5574459ac5866892fc51942136d1a62947f2b4cdd44e7151ef945a387a4a",
        ),
        (
            41810,
            "499530776071d8539697add5eb21d804ad6d1f5ac8e5a3ae0daa0c5f3a7db9db",
            "617ee8b52c2665c0c935e006019c5b23dd5f7d5e",
            "16bf02810e986480502afd5de1e74ad8a5e8861248c98d5e53376f7379ed72b8",
        ),
    ),
    (
        "tools/ci/clang_public_push_route_policy.json",
        (
            217169,
            "6890e0c1929f7b44749e4fea77717d66bffc7e21fa8cb1e94a45e3748edb308f",
            "9d4788e14b70f1036ede26be222cbc7e1288d9b9",
            "7932f57a8844f1f9c9daa6100a8d43584ac86efab3719d864bc25e361ce31c35",
        ),
        (
            217237,
            "429479af23a1ec47f6f040dbdbcecfba7d927674b506460ffb4c3fa279692818",
            "662dcfc1df81df532a3741dd0aee3b55f0901f1b",
            "18144aae34ffee2165849a0e0f8f9a5aa689cc900adf481b21ed236b3bfa0650",
        ),
    ),
    (
        "tools/ci/flitz_license_provenance.py",
        (
            18634,
            "92bf7c8c5c6bb5a95122ff56cbb089110f9e8501c3bd75296972c25c76a9c70b",
            "cfe04ccf397a04ff4a1979c8d1743054ff067198",
            "301e0a103831b57401efbe6db36d487b5d95c2b82fea98afe3627d00c48f57cd",
        ),
        (
            22978,
            "02a60babf09573896f0832c42d38f40d0cde574d0f7f45bdae161fcb0ec7b23b",
            "d712a1fa295768f6cb6a7ca70547a660c3992a02",
            "6b646dc63ff36487aa31bca6b70e209009e7fae1b13b90acccb419c277a7af3f",
        ),
    ),
    (
        "tools/ci/test_clang_fs_l0_analyzer.py",
        (
            36719,
            "241dab6af865d2cfdc92b4590fa39ee19ce446fa708a486224e5bf6d353fb2d1",
            "ea5488959e58f2462e1f19dac129ef9b9e9ac5d8",
            "001f6db082c71ed034e80102ea1b571cf670695d9415f302f30242c81333175a",
        ),
        (
            36719,
            "90165b0b3218f2e9c57f0bdfa0acff69afdd617d33014049319a940d9c1961e3",
            "d52c85ef723cc4ebab3d22b98bdb9b3e10d7c4df",
            "947b744702f529a05d2d3b8febd080a35c76ba0621e6361d36057fdb51af0423",
        ),
    ),
    (
        "tools/ci/test_clang_fs_l0_profile.py",
        (
            129599,
            "df5d2c25ff829f495d3a3f11402ad0e33e5c5fb5940e50dc980e27870bfc249a",
            "d32559d0c6e08c4912f5bd8194472f54a3449a77",
            "181ef159bda359c86d6a100b4a47807f11912004ca458977ebbd30f2b4d86d21",
        ),
        (
            129599,
            "f04bffe740ef3e619d5e557c5414e13268bcaae380a54173571128927da36442",
            "2acca69f05101c600556c9d3f9cb7e802885981d",
            "3520ca86def01668d15e7bd0fad2039c9d91aac3df1a95c926bdc424054cb94e",
        ),
    ),
    (
        "tools/ci/test_clang_known_calibration.py",
        (
            16210,
            "dc2bd5a0786b108c413ecef90aa87430caaa688d6b4577e7e581e5d5fe48f2a0",
            "20383604708fef9d32eda074b4b20112bc0c93bd",
            "30756edf34428db95d955847494d118c189122254565e3cd1ce4a611a1b192ee",
        ),
        (
            16210,
            "dc53123e17183726c369893d93c6cdd148d61c1f96b4ee911db9934e21c58e06",
            "5c30d9145078921c7e520fa8922734e540476b71",
            "c7abfa3d09cd7c38308619f4e6c6a6b216af5624503a8a8f3309d0ada0a83988",
        ),
    ),
    (
        "tools/ci/test_clang_public_push_route.py",
        (
            131528,
            "f8fc3c67b2099793fabac9ab5223f9607b1ea2c9bf0d11a7fad83841728bf0f9",
            "bf016f90073fbc18454724e0a048b061eae8720d",
            "dfe741a8f399a9883f2a1812942fd7ffc5bd901b21c6b4208969a901e70cc1b0",
        ),
        (
            133940,
            "dad16112f44c1fce210d644607bfb199a9f10880e897ab1952bbe0dc214b2ee1",
            "269fef83812793ffcbdfbb16220b22b4e85d4893",
            "e1942b90d477bd0f5390d61a28381bc274edc0396424617063b225bf736cf10a",
        ),
    ),
    (
        "tools/ci/test_flitz_license_provenance.py",
        (
            12417,
            "91622b822c5beb74cead5309a8cb3146a13a6237d081b79208c725e852e97d75",
            "8c9ac1dbd25a5e4d5fa0a2725755257a5bad588b",
            "ed63653947822ac206f26112c0aa1b1b0fd0881f4e1562218f916722a516af2a",
        ),
        (
            18385,
            "0e42ddc056787b4251bcce859002d4468b082b8bb0a0f0009cb7f36827e6fa20",
            "16ed584f96034ff096876e01f5ce0be3f421da32",
            "c565a77eefdc3baa0626be0d222e16d286f2842813abe8f363f504cc75c299c0",
        ),
    ),
    (
        "tools/ci/test_stage_volume_app.py",
        (
            32651,
            "173fdd3b2d1338c8969bc791e228825ecb13ea01636716807e8acaf198223fec",
            "b1e758ff9cabaa5ab3ec9da33adf4082561f51eb",
            "cce801988190922e23ffaf617b1038bd01da34f95fcecf1057751bcd6b2808fb",
        ),
        (
            34731,
            "86c0642f42fc088ad416ab65b432567dd1168e54abcaf7db38a6e50cfae95166",
            "39dcb9c8f8c9ec90941368f1a7bc90aa48d1334e",
            "9bfc7f6624092778927bb2f93517c3b82df86a8d753df0bc2747362e17444ade",
        ),
    ),
    (
        "tools/ci/volume_app_notices.py",
        (
            6505,
            "1356d899fc29971768077bc930fe9eec75e92cd7c408f694accef984031308f1",
            "8d3de06dacb08f8fa19906348dc9d7e9499525c9",
            "c1718ffcb2e21ab68361059a7d5069830cdd14318a324eca31f37463d06efe74",
        ),
        (
            7276,
            "3b4134b76c1b667bc2662a4a9dee9ab6227e577e360a5cc9a2514b234be222bd",
            "3c0b137618b71f09a1c99ed515e1beceaa4c6126",
            "a5574eddb4716c7800b1b223cdd42d71d8f25e3c165f3d2c567664e02005407a",
        ),
    ),
    (
        "tools/flitzfs_private_msix_prepack.py",
        (
            10490,
            "ada714bd33f389c32c6a571170200d547410097a8e7b337e3c557254e0d72318",
            "0aaf90dc86fe89c901136cb297fa8defa11d1bbf",
            "a6144ab0110641421ef644a00f8a83822c0b4cb894c7da043164e09eb610ae61",
        ),
        (
            10519,
            "8e8bfac8bb986041539eda3c3466657c1982b5a8d877aef7cd3d1237de4f720b",
            "691c8f6a631f351e4e524274bc8d9b02c0fa5050",
            "b683650c48e97a67b11b8c2136d51440d6c3175186eb23a04bfeba657a084a2c",
        ),
    ),
    (
        "tools/test_flitzfs_private_msix_prepack.py",
        (
            9412,
            "4679d2abc3577fd193d53e5a6e3984493979eae041fe03726f3affe5798bb18b",
            "0cb77bb7afa552d0fd8a9a4dcab6bd515b45509b",
            "8eb9a43bf33b4bc7caffbfdb6ea4cbf4ccd2ad9d4506710e801f4381447681a2",
        ),
        (
            10171,
            "c9adf900acfbdbc9458064537ba37edc429be64c3bdd976e53c1f17579942ebb",
            "344263a1431828ad8257e0ce975825b3966c837b",
            "de90e655c395261233c828512f3ed779e452ba5036c7aa337769e2833fff81fc",
        ),
    ),
)
C2_MIXED_SUFFIX = (
    1446,
    "ec4560e1c6168bcf25fa313b4c58a8abb33a97b0f84df915abf91471e1495b37",
    "f8e834d3e0707f09dfd360fb5714030f649b2464",
    "3737b9e6100f5df5476aa1ad45d55d50e4ec33ebef4958dcd9519dd8863803ba",
)
C2_COUNT_CONTEXT = (
    "cabdcc7eadff4184c16cf0b6751fcf111aff0d30",
    "1b65aa84991994f4092e4b7b2fa79c18392dda20",
    "33cd8ec4b777cd2dd435082c15c5b8e9ed740fc6",
    "330b474328a5658ce9417cf30e7617393c6cc897",
)
C2_COUNT_ROLES = (
    (
        C2_COUNT_PATH,
        (
            99673,
            "0986cb87e92aec8e1d2400fa7c370a995edb393f9f32cb2efcc422596ff3b657",
            "81780706ac3ccc32410f05bdef5e31f73f37885e",
            "b4252009a5d0c614715d955a193b21ba7f9b339fafaac6468282461989040ebe",
        ),
        (
            99673,
            "e8b39958fcac5e49e9291469e3906ccee6fc0aaa41b3a0c29b9fb09b60035279",
            "e074db77c6fe444f8f30002356f09620518a6abc",
            "a5b1718425b52d461964848b8fb396be43d0686f54adc580ebb3ea3e73aaf7c9",
        ),
    ),
)
C2_COUNT_MARKER_CHANGES = (
    (b"result.testsRun == 63", b"result.testsRun == 64"),
    (b"CLANG_PUBLIC_PUSH_ROUTE_PURE tests=63", b"CLANG_PUBLIC_PUSH_ROUTE_PURE tests=64"),
)
C2_MAX_STEPS = 64
C2_MAX_DELTA = MAX_NOTICE_PATHS + len(C1_POLICY_CONSUMERS) + 2


@dataclass(frozen=True)
class FsContinuationApproval:
    """Externally established checkpoint and individual current source approvals."""

    host: FsShadowApproval
    host_result_sha256: str
    host_raw_log_sha256: str
    steps: tuple


@dataclass(frozen=True)
class FsContinuationStep:
    current: FsShadowApproval
    kind: str
    delta: tuple


def _c2_host(a, raw):
    need(type(a) is FsContinuationApproval, "C2_APPROVAL")
    _fs_approval(a.host)
    need(
        route.strong(a.host_result_sha256)
        and route.strong(a.host_raw_log_sha256)
        and type(a.steps) is tuple
        and 0 < len(a.steps) <= C2_MAX_STEPS,
        "C2_APPROVAL",
    )
    doc = shape(_fs_json(raw, 16384, "C2_HOST_JSON"), C2_HOST_FIELDS, "C2_HOST_SHAPE")
    host = a.host
    expected = {
        "schema": "flitz-fs-v1-enrollment-migration/1",
        "state": "BOUND_NATIVE_RELATION_SHADOW_ONLY",
        "actualV2Authority": "HOLD",
        "repository": FS_REPO,
        "objectFormat": "sha1",
        "hostHead": host.head,
        "hostTree": host.tree,
        "hostRun": host.run,
        "hostCensusSHA256": host.census_sha256,
        "currentCounts": dict(zip(ROLES, host.expected_counts, strict=True)),
        "historicalPreserved": 25,
        "deltaRoles": 14,
        "generation": 1,
        "knownClose": True,
        "stockRepeat": True,
        "staticImports": 7,
        "auditRegistration": 1,
        "seals": 47,
        "physicalAuthority": "OBSERVED_SAME_JOB_HELD_BYTES",
        "sourceAuthority": "OBSERVED_CURRENT_NATIVE_SOURCE_RELATION",
        "coverage": "UNASSESSED",
        "rights": "UNASSESSED",
        "successor": "NO",
        "scannerExecution": False,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
        "historicalRearm": False,
    }
    need(
        all(canonical(doc[k]) == canonical(v) for k, v in expected.items())
        and canonical(doc) == raw
        and digest(raw) == a.host_result_sha256,
        "C2_HOST_BINDING",
    )
    for k in ("head", "tree", "priorHead", "priorTree", "interimHead"):
        need(route.oid(doc[k], 40), "C2_HOST_NATIVE")
    need(doc["head"] != host.head and doc["tree"] != host.tree, "C2_HOST_NATIVE")
    for k in (
        "archiveSHA256",
        "currentCensusSHA256",
        "currentRelationSHA256",
        "interimCensusSHA256",
        "priorCensusSHA256",
        "priorPacketSHA256",
        "priorRelationSHA256",
        "protectedStockSHA256",
    ):
        need(route.strong(doc[k]), "C2_HOST_PIN")
    for k in (
        "archiveBytes",
        "currentSelectedBytes",
        "currentSelectedRoles",
        "currentTrees",
        "heldBodyBytes",
        "priorObjectRoles",
        "priorSelectedBytes",
        "priorSelectedRoles",
        "priorTrees",
        "protectedStockBytes",
        "protectedStockFiles",
    ):
        need(_fs_int(doc[k], MAX_CHAIN_SOURCE) and doc[k] > 0, "C2_HOST_COUNTS")
    need(
        doc["heldBodyBytes"] == doc["currentSelectedBytes"] + doc["priorSelectedBytes"]
        and doc["priorCounts"] == {**doc["currentCounts"], "OTHER_SELECTED": host.expected_counts[-1] - 1}
        and all(type(n) is int for n in doc["priorCounts"].values()),
        "C2_HOST_COUNTS",
    )
    _pin_shape(doc["manifestPin"], 40)
    return doc


def _c2_delta(step):
    need(
        type(step) is FsContinuationStep
        and type(step.kind) is str
        and step.kind in (C2_REBIND, C2_APPEND, C2_MIXED, C2_COUNT64),
        "C2_STEP",
    )
    _fs_approval(step.current)
    need(type(step.delta) is tuple and 0 < len(step.delta) <= C2_MAX_DELTA, "C2_DELTA")
    found = {}
    for item in step.delta:
        need(type(item) is tuple and len(item) == 4, "C2_DELTA")
        path, mode, old, new = item
        need(_fs_path(path) and type(mode) is str and mode == "100644" and path not in found, "C2_DELTA")
        need(type(new) is tuple and (old is None or type(old) is tuple), "C2_DELTA_PIN")
        _pin_shape(list(new), 40)
        if old is not None:
            _pin_shape(list(old), 40)
        need(new[0] > 0 and (old is None or old != new), "C2_DELTA_PIN")
        found[path] = (old, new)
    need(list(found) == sorted(found), "C2_DELTA_ORDER")
    return found


def _c2_manifest_base(doc, license_raw, proof, host, special, helper):
    genesis = shape(
        doc["genesis"],
        ("commit", "tree", "v1PolicySHA256", "historicalSHA256", "verifierSHA256", "licensePin"),
        "C2_GENESIS",
    )
    historical_binding = digest(
        canonical(
            {
                "m3HistoricalSHA256": host.historical_sha256,
                "m3HistoricalProofSHA256": host.historical_proof_sha256,
                "registryPin": list(C1_REGISTRY_PIN),
            }
        )
    )
    _pin_shape(genesis["licensePin"], 40)
    base_license = license_raw[: genesis["licensePin"][0]]
    anchor = Anchor(
        FS_REPO,
        "sha1",
        genesis["commit"],
        genesis["tree"],
        genesis["v1PolicySHA256"],
        historical_binding,
        genesis["verifierSHA256"],
        tuple(genesis["licensePin"]),
        special,
        ((FS_HELPER, *pin(helper, "sha1")),),
    )
    _, _, keep, fixed = _anchor(anchor)
    transition = {
        "kind": C1_KIND,
        "added": [MANIFEST],
        "changed": sorted({LICENSE, *C1_POLICY_CONSUMERS, *C1_EVALUATOR_ROLES}),
        "removed": [],
        "noticeIndex": None,
    }
    need(
        genesis["commit"] == proof["priorHead"]
        and genesis["tree"] == proof["priorTree"]
        and genesis["verifierSHA256"] == dict((p, sha) for p, _, sha, _ in host.source_pins)[FS_VERIFIER]
        and pin(base_license, "sha1") == genesis["licensePin"]
        and license_raw == base_license + render_notice([MANIFEST])
        and canonical(doc)
        == canonical(
            {
                "schema": SCHEMA,
                "repository": FS_REPO,
                "objectFormat": "sha1",
                "generation": 1,
                "previous": None,
                "genesis": _origin(anchor),
                "retained": _retained(anchor),
                "enrollment": _enrollment(),
                "notices": [],
                "lastTransition": transition,
            }
        ),
        "C2_GENESIS",
    )
    return keep, fixed


def _c2_exact_prior_transition(step, prior_head, prior_tree, delta, bodies, nb):
    # This relation admits only the independently reviewed historical body identities.
    # It does not confer authority on the selected source or its rights.
    if step.kind == C2_MIXED:
        context, roster = C2_MIXED_CONTEXT, C2_MIXED_ROLES
    else:
        need(step.kind == C2_COUNT64, "C2_FIXED_TRANSITION")
        context, roster = C2_COUNT_CONTEXT, C2_COUNT_ROLES
    need(
        (prior_head, prior_tree, step.current.head, step.current.tree) == context
        and tuple(delta) == tuple(p for p, _, _ in roster),
        "C2_FIXED_TRANSITION",
    )
    for p, old, new in roster:
        want_old = None if old is None else old[:3]
        need(delta[p] == (want_old, new[:3]), "C2_FIXED_TRANSITION_PIN")
        need(
            (old is None or native(bodies[p], "sha256") == old[3]) and native(nb[p], "sha256") == new[3],
            "C2_FIXED_TRANSITION_PIN",
        )
    if step.kind == C2_COUNT64:
        body = bodies[C2_COUNT_PATH]
        for old, new in C2_COUNT_MARKER_CHANGES:
            need(body.count(old) == 1, "C2_COUNT64_LITERAL")
            body = body.replace(old, new, 1)
        need(body == nb[C2_COUNT_PATH], "C2_COUNT64_LITERAL")
    else:
        license_raw = bodies[LICENSE]
        need(
            C2_ARCHIVE_PATH not in bodies
            and nb[C2_ARCHIVE_PATH] == bodies[C2_ROOT_LICENSE]
            and nb[LICENSE].startswith(license_raw),
            "C2_ARCHIVE_VERBATIM",
        )
        suffix = nb[LICENSE][len(license_raw) :]
        need(
            (*pin(suffix, "sha1"), native(suffix, "sha256")) == C2_MIXED_SUFFIX,
            "C2_ARCHIVE_SCOPE_APPEND",
        )


def verify_fs_c1_continuation(approved, host_result, historical_raw, host_snapshot, host_relation, host_census, chain):
    """Pure closed continuation of the real-C1 checkpoint.

    External actual custody and independent review of every approved delta
    remain mandatory. No operation, routing, scanner or rights is authorized.
    A normalized host result is pinned separately from the original job log.
    """
    proof = _c2_host(approved, host_result)
    host = approved.host
    need(type(chain) is tuple and len(chain) == len(approved.steps), "C2_CHAIN")
    deltas = tuple(_c2_delta(step) for step in approved.steps)
    _fs_relation(host, host_relation)
    _fs_historical(host, historical_raw)
    old, strong, bodies, _, used, old_trees = _c1_snapshot(
        host_snapshot, host, host_census, enrolled=True, budget=MAX_CHAIN_SOURCE
    )
    need(C1_REGISTRY in bodies and MANIFEST in bodies, "C2_BASE_ROSTER")
    history, _, _ = _c1_registry(bodies[C1_REGISTRY], bodies[LICENSE])
    old_manifest = bodies[MANIFEST]
    need(pin(old_manifest, "sha1") == proof["manifestPin"], "C2_BASE_MANIFEST")
    doc = decode(old_manifest)
    special, counts, old_shape = _fs_policy(host, bodies[FS_V1], old)
    keep, fixed = _c2_manifest_base(doc, bodies[LICENSE], proof, host, special, bodies[FS_HELPER])
    need(counts == proof["currentCounts"] and old_trees == proof["currentTrees"], "C2_BASE_POLICY")
    unchanged = set(history) | set(fixed) | {C1_REGISTRY}
    common = set(FS_FIXED_BODIES) | unchanged | {MANIFEST}
    prior_rows = _fs_json(bodies[FS_V1], MAX_MANIFEST, "C2_V1")["rows"]
    prior_roles = {p: role for p, _, role in prior_rows}
    for path, item in history.items():
        need(
            path in bodies
            and prior_roles.get(path) == "OTHER_SELECTED"
            and old[path][0] == item["mode"]
            and (len(bodies[path]), digest(bodies[path]), native(bodies[path], "sha1"), native(bodies[path], "sha256"))
            == (item["bytes"], item["sha256"], item["nativeSha1"], item["nativeSha256"]),
            "C2_HISTORICAL",
        )
    _source_guard(old, bodies, keep, fixed)
    need(
        set(bodies) == common | {p for p, (before, _) in deltas[0].items() if before is not None},
        "C2_BASE_ROSTER",
    )
    checkpoint = (1, proof["head"], proof["tree"], pin(old_manifest, "sha1"))
    prior_head = host.head
    prior_tree = host.tree
    archived = set()
    seen_heads = {host.head, proof["head"], proof["priorHead"]}
    seen_runs = {host.run}
    noticed = set()
    aggregate = len(old_manifest) + len(bodies[LICENSE])
    generation = 1
    last_diff = 0
    for i, (step, witness, delta) in enumerate(zip(approved.steps, chain, deltas, strict=True)):
        cur = step.current
        need(type(witness) is tuple and len(witness) == 3, "C2_CHAIN")
        snap, relation_raw, census_raw = witness
        need(
            cur.head not in seen_heads
            and cur.run not in seen_runs
            and cur.historical_sha256 == host.historical_sha256
            and cur.historical_proof_sha256 == host.historical_proof_sha256,
            "C2_CONTEXT",
        )
        _fs_relation(cur, relation_raw)
        _fs_historical(cur, historical_raw)
        rows, nstrong, nb, parent, total, _ = _c1_snapshot(
            snap, cur, census_raw, enrolled=True, budget=MAX_CHAIN_SOURCE - used
        )
        used += total
        need(parent == prior_head, "C2_PARENT")
        seen_heads.add(cur.head)
        seen_runs.add(cur.run)
        native_delta = {p for p in set(old) | set(rows) if old.get(p) != rows.get(p) or strong.get(p) != nstrong.get(p)}
        need(native_delta == set(delta) and not set(old) - set(rows), "C2_NATIVE_DELTA")
        need(not native_delta & unchanged, "C2_HISTORICAL")
        raw = nb.get(MANIFEST)
        need(raw is not None and LICENSE in nb, "C2_CONTROL_ROSTER")
        need(len(raw) + len(nb[LICENSE]) <= MAX_CHAIN_BODY - aggregate, "C2_CHAIN_BODY")
        aggregate += len(raw) + len(nb[LICENSE])
        newspecial, counts, current_shape = _fs_policy(cur, nb[FS_V1], rows)
        current_policy = _fs_json(nb[FS_V1], MAX_MANIFEST, "C2_V1")
        need(newspecial == special, "C2_SPECIAL")
        _source_guard(rows, nb, keep, fixed)
        added = sorted(set(rows) - set(old))
        for p, (before, after) in delta.items():
            need(
                p in nb and rows[p][0] == "100644" and tuple(pin(nb[p], "sha1")) == after,
                "C2_NEW_PIN",
            )
            if before is None:
                need(p not in old and p not in bodies, "C2_OLD_PIN")
            else:
                need(
                    p in bodies and old[p][0] == "100644" and tuple(pin(bodies[p], "sha1")) == before,
                    "C2_OLD_PIN",
                )
        if step.kind == C2_REBIND:
            need(
                not added
                and all(prior_roles.get(p) == "OTHER_SELECTED" and p != MANIFEST for p in delta)
                and raw == old_manifest
                and nb[LICENSE] == bodies[LICENSE]
                and nb[FS_V1] == bodies[FS_V1],
                "C2_REBIND_SCOPE",
            )
        elif step.kind in (C2_MIXED, C2_COUNT64):
            _c2_exact_prior_transition(step, prior_head, prior_tree, delta, bodies, nb)
            need(raw == old_manifest, "C2_FIXED_MANIFEST")
            if step.kind == C2_MIXED:
                need(
                    added == [C2_ARCHIVE_PATH]
                    and not archived
                    and current_policy["rows"] == sorted(prior_rows + [[C2_ARCHIVE_PATH, "100644", "OTHER_SELECTED"]])
                    and current_policy["transition"]
                    == {
                        "before_shape_sha256": old_shape,
                        "current_shape_sha256": current_shape,
                        "added": added,
                        "removed": [],
                        "mode_changes": [],
                    },
                    "C2_ARCHIVE_POLICY",
                )
                archived.add(C2_ARCHIVE_PATH)
            else:
                need(
                    not added
                    and prior_roles.get(C2_COUNT_PATH) == "GATE_INPUT"
                    and nb[LICENSE] == bodies[LICENSE]
                    and nb[FS_V1] == bodies[FS_V1],
                    "C2_COUNT64_SCOPE",
                )
        else:
            need(
                generation < MAX_GENERATIONS
                and 0 < len(added) <= MAX_NOTICE_PATHS
                and all(p != C2_ARCHIVE_PATH and _new_other(p, keep) and p not in noticed for p in added)
                and native_delta == set(added) | {MANIFEST, LICENSE, *C1_POLICY_CONSUMERS},
                "C2_APPEND_SCOPE",
            )
            want_policy_rows = sorted(prior_rows + [[p, "100644", "OTHER_SELECTED"] for p in added])
            need(
                current_policy["rows"] == want_policy_rows
                and current_policy["transition"]
                == {
                    "before_shape_sha256": old_shape,
                    "current_shape_sha256": current_shape,
                    "added": added,
                    "removed": [],
                    "mode_changes": [],
                },
                "C2_POLICY_DELTA",
            )
            notice_raw = render_notice(added)
            need(
                len(notice_raw) <= MAX_LICENSE - len(bodies[LICENSE]) and nb[LICENSE] == bodies[LICENSE] + notice_raw,
                "C2_LICENSE_APPEND",
            )
            previous_generation, previous_head, previous_tree, previous_pin = checkpoint
            next_doc = {
                **doc,
                "generation": generation + 1,
                "previous": {
                    "generation": previous_generation,
                    "blob": previous_pin[2],
                    "sha256": previous_pin[1],
                    "commit": previous_head,
                    "tree": previous_tree,
                },
                "notices": [
                    *doc["notices"],
                    {
                        "kind": KIND,
                        "paths": added,
                        "noticePin": pin(notice_raw, "sha1"),
                        "sourcePins": [[p, *pin(nb[p], "sha1")] for p in added],
                    },
                ],
                "lastTransition": {
                    "kind": C2_APPEND,
                    "added": added,
                    "changed": sorted({LICENSE, MANIFEST, *C1_POLICY_CONSUMERS}),
                    "removed": [],
                    "noticeIndex": len(doc["notices"]),
                },
            }
            need(canonical(next_doc) == raw, "C2_APPEND_MANIFEST")
            doc = next_doc
            generation += 1
            checkpoint = (generation, snap.head, snap.tree, pin(raw, "sha1"))
            noticed.update(added)
        next_old = set()
        if i + 1 < len(deltas):
            next_old = {p for p, (before, _) in deltas[i + 1].items() if before is not None}
        need(set(nb) == common | noticed | archived | set(delta) | next_old, "C2_CURRENT_ROSTER")
        need(all(nb[p] == bodies[p] for p in unchanged), "C2_HISTORICAL")
        unchanged.update(archived)
        prior_rows = current_policy["rows"]
        prior_roles = {p: role for p, _, role in prior_rows}
        old_shape = current_shape
        old_manifest = raw
        old, strong, bodies, prior_head = rows, nstrong, nb, cur.head
        prior_tree = cur.tree
        last_diff = len(delta)
    return {
        "schema": "flitz-fs-c1-continuation/1",
        "state": "BOUND_CONTINUATION_SHADOW_ONLY",
        "repository": FS_REPO,
        "objectFormat": "sha1",
        "hostHead": host.head,
        "hostTree": host.tree,
        "hostResultSHA256": approved.host_result_sha256,
        "hostRawLogSHA256": approved.host_raw_log_sha256,
        "head": prior_head,
        "tree": approved.steps[-1].current.tree,
        "censusSHA256": approved.steps[-1].current.census_sha256,
        "checkpointHead": checkpoint[1],
        "checkpointTree": checkpoint[2],
        "manifestPin": checkpoint[3],
        "generation": generation,
        "steps": len(chain),
        "lastDeltaRoles": last_diff,
        "historicalPreserved": len(history),
        "newOtherRoles": len(noticed),
        "historicalLicenseArchives": len(archived),
        "heldBodyBytes": used,
        "counts": counts,
        "physicalAuthority": "EXTERNAL_PRECONDITION",
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "activeV2Authority": "HOLD",
        "coverage": "UNASSESSED",
        "rights": "UNASSESSED",
        "scannerExecution": False,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
        "historicalRearm": False,
    }
