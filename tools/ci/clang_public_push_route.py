"""Complete native owner-push route classification for the selected FS L0 workflow.
Pure source: no process, filesystem, network, compiler, scanner or upload.
The current route policy enrolls path roles, not mutable first-party body hashes.
"""
import hashlib
import json
import re

SCHEMA = "flitz-fs-clang-public-push-route-policy/1"
POLICY_ROLE = "tools/ci/clang_public_push_route_policy.json"
ROLES = ("MATERIAL", "LOCKED_EXCLUDED", "GATE_INPUT", "DOC_ONLY", "OTHER_SELECTED")
REGULAR = ("100644", "100755")
MAX_ROWS = 8192
MAX_POLICY = 1024 * 1024
GATE_INPUTS = (
    ".github/workflows/clang-fs-l0-configuration.yml",
    ".github/workflows/clang-known-calibration.yml",
    "LICENSING.md",
    "tools/ci/clang_cmake_roster.py",
    "tools/ci/clang_compile_admission.py",
    "tools/ci/clang_configuration_capture.py",
    "tools/ci/clang_fs_l0_analyzer.py",
    "tools/ci/clang_fs_l0_configure.py",
    "tools/ci/clang_fs_l0_material.py",
    "tools/ci/clang_fs_l0_material_current.py",
    "tools/ci/clang_fs_l0_material_enrollment.json",
    "tools/ci/clang_fs_l0_policy.json",
    "tools/ci/clang_fs_l0_profile.py",
    "tools/ci/clang_known_calibration.py",
    "tools/ci/clang_l0_dependency_report.py",
    "tools/ci/clang_public_push_gate.py",
    "tools/ci/clang_public_push_route.py",
    "tools/ci/clang_public_push_route_policy.json",
    "tools/ci/clang_sarif_observation.py",
    "tools/ci/flitz_selected_sarif.py",
    "tools/ci/prepare_hosted_tools.py",
    "tools/ci/test_clang_fs_l0_analyzer.py",
    "tools/ci/test_clang_fs_l0_material.py",
    "tools/ci/test_clang_fs_l0_profile.py",
    "tools/ci/test_clang_known_calibration.py",
    "tools/ci/test_clang_l0_dependency_report.py",
    "tools/ci/test_clang_public_push_gate.py",
    "tools/ci/test_clang_public_push_route.py",
    "tools/ci/test_flitz_selected_sarif.py",
)

DASHBOARD_GATE_INPUTS = (
    "tools/ci/flitz_full_configured_sarif.py",
    "tools/ci/test_flitz_full_configured_sarif.py",
)


AUTOMATIC_SARIF_GATE_INPUTS = (
    "tools/ci/flitz_automatic_scoped_sarif.py",
    "tools/ci/flitz_unreaped_direct_child.py",
    "tools/ci/test_flitz_automatic_scoped_sarif.py",
    "tools/ci/test_flitz_fs_automatic_scoped_sarif.py",
    "tools/ci/test_flitz_unreaped_direct_child.py",
)


def shape_bytes(rows):
    return (json.dumps(rows, separators=(",", ":"), ensure_ascii=True,
                       allow_nan=False) + "\n").encode("ascii")


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def path_ok(path):
    return (type(path) is str and 0 < len(path) <= 256 and path.isascii()
            and all(part not in ("", ".", "..")
                    and re.fullmatch(r"[A-Za-z0-9_.-]+", part) is not None
                    for part in path.split("/")))


def doc_only_path(path):
    # A policy row must still explicitly enroll each exact path. This
    # grammar is an upper bound, not a discovery rule or a wildcard bypass.
    return (path in ("README.md", "CONTRIBUTING.md",
                     "docs/brand/flitzfs-cover-dark.svg",
                     "docs/brand/flitzfs-cover-light.svg")
            or path.startswith("docs/") and path.endswith(".md"))


def exact_paths(paths, gate):
    gate.need(type(paths) is list and len(paths) <= MAX_ROWS
              and all(path_ok(p) for p in paths)
              and paths == sorted(set(paths)), "route-policy")
    return set(paths)


def decode_policy(raw, static_raw, material, gate):
    gate.need(type(raw) is bytes and 0 < len(raw) <= MAX_POLICY, "route-policy")
    try:
        doc = json.loads(raw.decode("utf-8", "strict"),
                         object_pairs_hook=material._no_duplicates,
                         parse_constant=material._bad_number,
                         parse_float=material._bad_number)
        static = material.decode_static(static_raw)
    except (ValueError, UnicodeError, TypeError, RecursionError):
        raise gate.PushHold("route-policy") from None
    gate.need(type(doc) is dict and set(doc) == {"schema", "rows", "transition"}
              and doc["schema"] == SCHEMA and type(doc["rows"]) is list
              and 0 < len(doc["rows"]) <= MAX_ROWS, "route-policy")
    rows = {}
    for row in doc["rows"]:
        gate.need(type(row) is list and len(row) == 3, "route-policy")
        p, mode, role = row
        gate.need(path_ok(p) and p not in rows and type(mode) is str
                  and mode in REGULAR and type(role) is str and role in ROLES,
                  "route-policy")
        if role == "DOC_ONLY":
            gate.need(mode == "100644" and doc_only_path(p), "route-policy")
        rows[p] = (mode, role)
    gate.need(list(rows) == sorted(rows), "route-policy")
    # These are exact independent B material roles and actual scanner /
    # workflow inputs, never eligible for a documentation no-op.
    # Only the complete explicitly enrolled dashboard pair may extend the
    # historical gate roster; partial presence cannot become another role.
    dashboard_present = {p for p in DASHBOARD_GATE_INPUTS if p in rows}
    gate.need(dashboard_present in (set(), set(DASHBOARD_GATE_INPUTS)), "route-policy")
    # The original historical policy remains decodable; a partial new gate
    # roster can never masquerade as OTHER_SELECTED or documentation.
    automatic_present = {p for p in AUTOMATIC_SARIF_GATE_INPUTS if p in rows}
    gate.need(automatic_present in (set(), set(AUTOMATIC_SARIF_GATE_INPUTS)), "route-policy")
    gate.need(not automatic_present or dashboard_present == set(DASHBOARD_GATE_INPUTS), "route-policy")
    gate.need({p for p, r in rows.items() if r[1] == "MATERIAL"}
              == set(static["material"])
              and {p for p, r in rows.items() if r[1] == "LOCKED_EXCLUDED"}
              == set(static["excluded"])
              and {p for p, r in rows.items() if r[1] == "GATE_INPUT"}
              == set(GATE_INPUTS) | dashboard_present | automatic_present
              and all(rows[p][0] == r[1] for p, r in static["material"].items())
              and all(rows[p][0] == r[1] for p, r in static["excluded"].items()),
              "route-policy")
    t = doc["transition"]
    gate.need(type(t) is dict and set(t) == {
        "before_shape_sha256", "current_shape_sha256", "added", "removed", "mode_changes"}
        and all(type(t[k]) is str and re.fullmatch(r"[a-f0-9]{64}", t[k])
                for k in ("before_shape_sha256", "current_shape_sha256")),
        "route-policy")
    added, removed = exact_paths(t["added"], gate), exact_paths(t["removed"], gate)
    gate.need(not added & removed and added <= set(rows) and not removed & set(rows),
              "route-policy")
    changes = t["mode_changes"]
    gate.need(type(changes) is list and len(changes) <= MAX_ROWS, "route-policy")
    mode_names = []
    for c in changes:
        gate.need(type(c) is list and len(c) == 3 and path_ok(c[0])
                  and c[0] in rows and c[0] not in added and c[0] not in removed
                  and type(c[1]) is str and c[1] in REGULAR
                  and type(c[2]) is str and c[2] in REGULAR
                  and c[1] != c[2] and rows[c[0]][0] == c[2], "route-policy")
        mode_names.append(c[0])
    gate.need(mode_names == sorted(set(mode_names)), "route-policy")
    return rows, static, t


def leaf_shape(native, gate):
    leaves = {}
    for p, value in native.items():
        mode, role, oid = value
        if role == "tree":
            continue
        gate.need(path_ok(p) and role == "blob" and mode in REGULAR,
                  "route-nonregular")
        leaves[p] = (mode, role, oid)
    gate.need(0 < len(leaves) <= MAX_ROWS, "route-policy")
    rows = [[p, leaves[p][0], leaves[p][1]] for p in sorted(leaves)]
    return leaves, rows


def current_material_shape(native, static, material, gate):
    conventional, cmake = {}, {}
    try:
        for p, (mode, role, _) in native.items():
            if role == "tree":
                continue
            kind, is_cmake = material.kinds(p)
            if kind is not None:
                material.enrolled_path(p)
                conventional[p] = (kind, mode)
            if is_cmake:
                material.enrolled_path(p)
                cmake[p] = mode
    except (ValueError, TypeError):
        raise gate.PushHold("route-material") from None
    gate.need(conventional == static["conventional"] and cmake == static["cmake"],
              "route-material")
    for p, (_, mode, _) in static["material"].items():
        gate.need(p in native and native[p][:2] == (mode, "blob"), "route-material")
    for p, (_, mode, oid) in static["excluded"].items():
        gate.need(native.get(p) == (mode, "blob", oid), "route-material")
    for p, (_, _, oid) in static["fixed"].items():
        gate.need(native[p][2] == oid, "route-material")


def classify(current_commit, before_commit, head, before, changed_raw,
             current_tree_raw, before_tree_raw, static_raw, route_raw, material, gate, *,
             require_automatic=False):
    """Join both complete native trees, exact diff, current role enrollment."""
    gate.need(gate.vid(head) and gate.vid(before) and head != before
              and gate.native_commit(current_commit) == head
              and gate.native_commit(before_commit) == before, "commit-identity")
    tree, parents = gate.commit_header(current_commit)
    old_tree, _ = gate.commit_header(before_commit)
    gate.need(parents == [before], "commit-parent")
    try:
        current_native = material.parse_native_tree(current_tree_raw, tree)
        before_native = material.parse_native_tree(before_tree_raw, old_tree)
    except (ValueError, UnicodeError, TypeError, RecursionError):
        raise gate.PushHold("route-native") from None
    current, current_shape = leaf_shape(current_native, gate)
    previous, previous_shape = leaf_shape(before_native, gate)
    roles, static, transition = decode_policy(route_raw, static_raw, material, gate)
    # Every active selected current producer after this enrollment requires
    # all five exact gate inputs. Only the historical pure fixture caller
    # uses the default false to exercise the exact earlier policy bodies.
    gate.need(type(require_automatic) is bool and (not require_automatic or all(
              roles.get(p) == ("100644", "GATE_INPUT") for p in AUTOMATIC_SARIF_GATE_INPUTS)),
              "route-policy")
    gate.need({p: row[0] for p, row in current.items()}
              == {p: row[0] for p, row in roles.items()}, "route-shape")
    current_material_shape(current_native, static, material, gate)
    gate.need(type(changed_raw) is bytes and 0 < len(changed_raw) <= 16384
              and changed_raw.endswith(b"\0"), "changed-format")
    names = changed_raw[:-1].split(b"\0")
    gate.need(all(names) and len(names) == len(set(names)), "changed-format")
    try:
        roster = tuple(sorted(name.decode("ascii", "strict") for name in names))
    except UnicodeError:
        raise gate.PushHold("changed-roster") from None
    gate.need(gate.path_roster(roster) == set(names), "changed-roster")
    delta = {p for p in set(current) | set(previous) if current.get(p) != previous.get(p)}
    gate.need(delta == set(roster), "changed-exact")
    # A reviewed exact enrollment transition is necessary for any new,
    # missing or changed-mode path. Content-only pushes need no repin.
    shape_changed = current_shape != previous_shape
    if shape_changed:
        added = sorted(set(current) - set(previous))
        removed = sorted(set(previous) - set(current))
        modes = [[p, previous[p][0], current[p][0]]
                 for p in sorted(set(previous) & set(current))
                 if previous[p][0] != current[p][0]]
        gate.need(POLICY_ROLE in delta
                  and transition == {
                      "before_shape_sha256": digest(shape_bytes(previous_shape)),
                      "current_shape_sha256": digest(shape_bytes(current_shape)),
                      "added": added, "removed": removed, "mode_changes": modes},
                  "route-transition")
    else:
        gate.need(digest(shape_bytes(current_shape)) == transition["current_shape_sha256"],
                  "route-transition")
    typed = []
    for p in roster:
        if p not in current:
            gate.need(shape_changed, "route-transition")
            role = "ENROLLED_REMOVAL"
        else:
            role = roles[p][1]
            if p not in previous or previous[p][0] != current[p][0]:
                gate.need(shape_changed, "route-transition")
                # New/mode-edited documentation never qualifies this
                # change as a no-op, even when explicitly enrolled.
                role = "ENROLLED_TRANSITION"
        typed.append([p, role])
    docs = sum(row[1] == "DOC_ONLY" for row in typed)
    selected = len(typed) - docs
    decision = "NOT_SELECTED" if not shape_changed and selected == 0 else "PILOT"
    return {
        "subject": "CURRENT_NATIVE_ROUTE_ONLY",
        "head": head, "before": before, "tree": tree, "before_tree": old_tree,
        "changed": len(typed), "roster": typed, "docs": docs, "selected": selected,
        "decision": decision, "shape_changed": shape_changed,
        "current_shape_sha256": digest(shape_bytes(current_shape)),
        "before_shape_sha256": digest(shape_bytes(previous_shape)),
        "current_tree_roster_sha256": digest(current_tree_raw),
        "before_tree_roster_sha256": digest(before_tree_raw),
        "route_policy_sha256": digest(route_raw),
        "material_policy_sha256": digest(static_raw),
        "repository_coverage": "UNASSESSED",
    }


def marker(receipt, gate):
    gate.need(type(receipt) is dict and type(receipt.get("result")) is dict,
              "route-output")
    result = receipt["result"]
    typed = result.get("roster")
    gate.need(result.get("subject") == "CURRENT_NATIVE_ROUTE_ONLY"
              and type(typed) is list and 1 <= len(typed) <= 64
              and type(result.get("changed")) is int and result["changed"] == len(typed)
              and type(result.get("docs")) is int and type(result.get("selected")) is int
              and type(result.get("shape_changed")) is bool
              and result.get("repository_coverage") == "UNASSESSED", "route-output")
    for row in typed:
        gate.need(type(row) is list and len(row) == 2 and path_ok(row[0])
                  and row[1] in (*ROLES, "ENROLLED_TRANSITION", "ENROLLED_REMOVAL"),
                  "route-output")
    gate.path_roster(tuple(row[0] for row in typed))
    docs = sum(row[1] == "DOC_ONLY" for row in typed)
    selected = len(typed)-docs
    decision = "NOT_SELECTED" if not result["shape_changed"] and selected == 0 else "PILOT"
    gate.need((docs, selected, decision) ==
              (result["docs"], result["selected"], result.get("decision")),
              "route-output")
    return ("CLANG_PUBLIC_PUSH_ROUTE state=" + decision + " changed=" + str(len(typed)) +
            " docs_only=" + str(docs) + " selected=" + str(selected) +
            " shape_transition=" + ("YES" if result["shape_changed"] else "NO") +
            " material=" + ("PENDING" if decision == "PILOT" else "UNCHANGED_NATIVE_ROSTER_ONLY") +
            " publisher=NO compiler=NO scanner=NO upload=NO repository_coverage=UNASSESSED")


def pilot_basis(receipt, gate):
    """Stable complete dynamic push receipt for separate same-job consumers.

    The caller independently executes the exact native gate again. No legacy
    path-intersection receipt, docs no-op or incomplete command join may
    authorize publisher acquisition, configuration or analysis.
    """
    gate.need(type(receipt) is dict and set(receipt) == {
        "schema", "claim", "result", "event_sha256", "git_sha256",
        "commands", "scope", "repository_coverage"}
        and receipt["schema"] == "flitz-fs-clang-public-push/2"
        and receipt["scope"] == "NATIVE_ROUTE_ONLY_BEFORE_SUPPLIER"
        and receipt["repository_coverage"] == "UNASSESSED", "route-output")
    marker(receipt, gate)
    result = receipt["result"]
    gate.need(set(result) == {
        "subject", "head", "before", "tree", "before_tree", "changed",
        "roster", "docs", "selected", "decision", "shape_changed",
        "current_shape_sha256", "before_shape_sha256", "current_tree_roster_sha256",
        "before_tree_roster_sha256", "route_policy_sha256", "material_policy_sha256",
        "repository_coverage"} and result["decision"] == "PILOT"
        and all(gate.vid(result[key]) for key in ("head", "before", "tree", "before_tree"))
        and result["head"] != result["before"], "route-output")
    claim = receipt["claim"]
    gate.need(type(claim) is dict and set(claim) == {"head", "before", "commits"}
              and type(claim["commits"]) is int and claim["commits"] == 1
              and claim["head"] == result["head"] and claim["before"] == result["before"],
              "route-output")
    def strong(value):
        return type(value) is str and re.fullmatch(r"[a-f0-9]{64}", value) is not None
    gate.need(all(strong(result[key]) for key in (
        "current_shape_sha256", "before_shape_sha256", "current_tree_roster_sha256",
        "before_tree_roster_sha256", "route_policy_sha256", "material_policy_sha256"))
        and all(strong(receipt[key]) for key in ("event_sha256", "git_sha256"))
        and result["shape_changed"] ==
            (result["current_shape_sha256"] != result["before_shape_sha256"]), "route-output")
    commands = receipt["commands"]
    gate.need(type(commands) is list and len(commands) == 6, "route-output")
    for row in commands:
        gate.need(type(row) is dict and set(row) == {
            "stdout_bytes", "stdout_sha256", "stderr_bytes", "rc", "retired"}
            and type(row["stdout_bytes"]) is int and 0 < row["stdout_bytes"] <= gate.CAP
            and strong(row["stdout_sha256"])
            and type(row["stderr_bytes"]) is int and row["stderr_bytes"] == 0
            and type(row["rc"]) is int and row["rc"] == 0
            and row["retired"] is True, "route-output")
    head_raw = (result["head"] + "\n").encode("ascii")
    gate.need(commands[0]["stdout_bytes"] == len(head_raw)
              and commands[0]["stdout_sha256"] == digest(head_raw)
              and commands[4]["stdout_sha256"] == result["current_tree_roster_sha256"]
              and commands[5]["stdout_sha256"] == result["before_tree_roster_sha256"],
              "route-output")
    # Commands contain no unstable PIDs or local paths, only exact stream
    # identities and retirement status. Compare the entire schema2 receipt.
    return receipt
