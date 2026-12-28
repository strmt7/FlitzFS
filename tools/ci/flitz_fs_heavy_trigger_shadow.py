"""Original inert FS expensive-workflow trigger shadow; never changes execution.

Only immutable, complete parent/current diff evidence and exact reviewed heavy
workflow source pins may identify a candidate. The caller must independently
admit GitHub event/source authority. This model never skips a job, changes
required status checks, invokes a tool, or asserts transitive input closure.
"""

from __future__ import annotations

import re

SCHEMA = "FLITZ_FS_HEAVY_TRIGGER_SHADOW_R0"
REPOSITORY = "strmt7/FlitzFS"
EXACT_METADATA = ".github/workflows/flitz-clean-win32-link-stock-metadata.yml"
HEAVY = ("safe_cpu_native_callback", "pinned_compression_mechanism")
PROTECTED = (
    "workflow_lint",
    "native_current_receipt",
    "tracked_inventory",
    "dependency_inventory",
    "source_evidence",
    "security",
    "store_preflight",
    "mandatory_development_intent",
    "selected_clang",
    "manual_schedule",
    "heavy_source_tool_guards",
    "native_product_inputs",
    "required_status_contexts",
    "clean_win32_link_actor",
    "automatic_sarif",
)
CURRENT_WORKFLOW_ROWS = (
    (
        ".github/workflows/ci.yml",
        38710,
        "86ddf406f6146a721150441653c20bef9ffc9abdddb2d8a8f99a0758d1e80185",
        "3db68a6e36d53227c24976a176a0c4d94cf113bf",
        "5e5856792a7cb1907285e0e3b30eb7c6c4ff785f9e0bf30c5c288247e5a40d95",
    ),
    (
        ".github/workflows/extent-reference.yml",
        3160,
        "d4b8c16e8539532ade01c20b62e8b7bc6d3451cb536179bf7e914013ca5f0e67",
        "e434624e02c236f36c51d9195d328bd6bfc40a21",
        "754d13edee6bf66db75122860d9036d44dca94d6bf3464bb7766f0d6dbb13c5e",
    ),
)
NATIVE1 = re.compile(r"[0-9a-f]{40}")
STRONG = re.compile(r"[0-9a-f]{64}")
DIFF_CAP = 128
PIN_CAP = 1024 * 1024


class Hold(ValueError):
    """Closed classification refusal; no raw changed path or event value."""


def need(ok, reason):
    if type(ok) is not bool or not ok:
        raise Hold(reason)


def fields(value, expected, reason):
    need(type(value) is dict, reason)
    need(all(type(key) is str for key in value), reason)
    need(set(value) == expected, reason)


def exact_text(value, expected, reason):
    need(type(value) is str and value == expected, reason)


def exact_bool(value, expected, reason):
    need(type(value) is bool and value is expected, reason)


def native1(value, reason):
    need(type(value) is str and NATIVE1.fullmatch(value) is not None and value != "0" * 40, reason)
    return value


def strong(value, reason):
    need(type(value) is str and STRONG.fullmatch(value) is not None, reason)


def pin(value, reason):
    fields(value, {"bytes", "sha256", "git1", "git256"}, reason)
    need(type(value["bytes"]) is int and 0 < value["bytes"] <= PIN_CAP, reason)
    strong(value["sha256"], reason)
    native1(value["git1"], reason)
    strong(value["git256"], reason)


def expected_workflow_pins():
    return {
        path: {"bytes": extent, "sha256": strong_pin, "git1": git1, "git256": git256}
        for path, extent, strong_pin, git1, git256 in CURRENT_WORKFLOW_ROWS
    }


def workflow_pins(value):
    expected_rows = expected_workflow_pins()
    fields(value, set(expected_rows), "WORKFLOW_ROSTER")
    for path, expected in expected_rows.items():
        pin(value[path], "WORKFLOW_PIN")
        need(value[path] == expected, "WORKFLOW_PIN")


def exact_parent_diff(diff):
    fields(
        diff,
        {"authority", "before", "after", "tree_before", "tree_after", "parents", "complete", "changes"},
        "DIFF_FIELDS",
    )
    exact_text(diff["authority"], "INDEPENDENT_IMMUTABLE_NATIVE_PARENT_DIFF", "DIFF_AUTHORITY")
    before = native1(diff["before"], "DIFF_BEFORE")
    after = native1(diff["after"], "DIFF_AFTER")
    native1(diff["tree_before"], "DIFF_TREE")
    native1(diff["tree_after"], "DIFF_TREE")
    need(before != after and diff["tree_before"] != diff["tree_after"], "DIFF_IDENTITY")
    parents = diff["parents"]
    need(type(parents) is list and len(parents) == 1, "DIFF_PARENT")
    exact_text(parents[0], before, "DIFF_PARENT")
    exact_bool(diff["complete"], True, "DIFF_INCOMPLETE")
    changes = diff["changes"]
    need(type(changes) is list and len(changes) <= DIFF_CAP, "DIFF_BOUND")
    need(len(changes) == 1, "DIFF_NOT_EXCLUSIVE")
    row = changes[0]
    fields(row, {"path", "status", "old_mode", "new_mode", "old", "new"}, "CHANGE_FIELDS")
    exact_text(row["path"], EXACT_METADATA, "CHANGE_NOT_FIXED_METADATA")
    exact_text(row["status"], "modified", "CHANGE_STATUS")
    exact_text(row["old_mode"], "100644", "CHANGE_MODE")
    exact_text(row["new_mode"], "100644", "CHANGE_MODE")
    pin(row["old"], "CHANGE_PIN")
    pin(row["new"], "CHANGE_PIN")
    need(
        row["old"]["git1"] != row["new"]["git1"]
        and row["old"]["sha256"] != row["new"]["sha256"]
        and row["old"]["git256"] != row["new"]["git256"],
        "CHANGE_IDENTITY",
    )
    return before, after


def exact_live_event(event, before, after):
    """Pure shape check only; no event authenticity is inferred."""
    fields(
        event,
        {
            "event_name",
            "repository",
            "ref",
            "actor",
            "triggering_actor",
            "public",
            "private",
            "forced",
            "created",
            "deleted",
            "before",
            "after",
            "workflow_sha",
            "run_attempt",
            "commit_count",
        },
        "EVENT_FIELDS",
    )
    exact_text(event["event_name"], "push", "NON_PUSH_KEEP")
    exact_text(event["repository"], REPOSITORY, "EVENT_REPOSITORY")
    exact_text(event["ref"], "refs/heads/main", "EVENT_REF")
    exact_text(event["actor"], "strmt7", "EVENT_ACTOR")
    exact_text(event["triggering_actor"], "strmt7", "EVENT_ACTOR")
    exact_bool(event["public"], True, "EVENT_VISIBILITY")
    exact_bool(event["private"], False, "EVENT_VISIBILITY")
    for key in ("forced", "created", "deleted"):
        exact_bool(event[key], False, "EVENT_NOT_NORMAL")
    exact_text(event["before"], before, "EVENT_DIFF")
    exact_text(event["after"], after, "EVENT_DIFF")
    exact_text(event["workflow_sha"], after, "EVENT_WORKFLOW")
    need(type(event["run_attempt"]) is int and event["run_attempt"] == 1, "EVENT_ATTEMPT")
    need(type(event["commit_count"]) is int and event["commit_count"] == 1, "EVENT_COMMIT_COUNT")


def result(state, reason, basis, candidates=()):
    return {
        "schema": SCHEMA,
        "state": state,
        "reason": reason,
        "basis": basis,
        "execution": "KEEP_ALL",
        "candidate_heavy": list(candidates),
        "protected": list(PROTECTED),
        "required_status": "UNASSESSED",
        "transitive_product_native_input_closure": "UNASSESSED",
        "actual_shadow_preflight": "UNASSESSED",
        "skip_admission": "NO",
        "live_trigger_mutation": "NO",
    }


def classify_shadow(mode, diff, current_workflow_pins, event=None):
    """Fail-safe shadow only; historical replay cannot mint live event proof."""
    try:
        need(type(mode) is str and mode in ("HISTORICAL_REPLAY", "LIVE_SHADOW"), "SHADOW_MODE")
        if mode == "HISTORICAL_REPLAY":
            need(event is None, "REPLAY_EVENT_UNEXPECTED")
        else:
            # Non-push (manual, schedule, PR or another event) never becomes
            # a skip candidate, even before validating the remaining fields.
            need(type(event) is dict and all(type(key) is str for key in event), "EVENT_FIELDS")
            need("event_name" in event, "EVENT_FIELDS")
            exact_text(event["event_name"], "push", "NON_PUSH_KEEP")
        workflow_pins(current_workflow_pins)
        before, after = exact_parent_diff(diff)
        if mode == "LIVE_SHADOW":
            exact_live_event(event, before, after)
        return result(
            "CANDIDATE_ONLY",
            "EXACT_EXCLUSIVE_METADATA_MODIFICATION",
            "IMMUTABLE_REPLAY" if mode == "HISTORICAL_REPLAY" else "LIVE_SHAPE_ONLY",
            HEAVY,
        )
    except Hold as exc:
        # The only exception texts emitted here are closed original literals.
        return result("KEEP_ALL", str(exc), "UNASSESSED")
