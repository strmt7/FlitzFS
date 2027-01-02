"""Data-only mandatory workflow evidence adjudicator, prospective source.

A hard-unbound pure join. Callers must independently authenticate the expected
lane plan, event/checkout identity, each official run/job and role-specific
same-event receipt. A SHA string supplied by a caller is not that authentication.
No Git, filesystem, network, status mutation, or provider/release decision.
"""
from __future__ import annotations

import hashlib
import json
import re

MAX_BYTES = 2 * 1024**2
REPOS = {"strmt7/FlitzZip", "strmt7/FlitzFS", "strmt7/FlitzRAM", "strmt7/FlitzSound"}
WORKFLOW = re.compile(r"\.github/workflows/[A-Za-z0-9][A-Za-z0-9._-]{0,127}\.ya?ml\Z")
ROLE = re.compile(r"[A-Za-z0-9][A-Za-z0-9._-]{0,95}\Z")
RUN = re.compile(r"[1-9][0-9]{0,19}\Z")
HEX40 = re.compile(r"[0-9a-f]{40}\Z")
HEX64 = re.compile(r"[0-9a-f]{64}\Z")
SCOPES = {"PLAN", "BUILD", "UPLOAD", "SUMMARY", "STATIC_BASELINE", "MEASURED", "SEMANTIC"}
STATES = {"SUCCESS", "FAILURE", "CANCELLED", "SKIPPED", "NEUTRAL", "PENDING", "UNKNOWN"}


class Refusal(ValueError):
    """Malformed or independently authority-mismatched input, never success."""


def need(ok):
    if not ok:
        raise Refusal("exact workflow evidence refusal")


def exact(x, fields):
    need(type(x) is dict and set(x) == set(fields))


def match(pattern, value):
    return type(value) is str and pattern.fullmatch(value) is not None


def wire(value):
    return (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True,
                       allow_nan=False) + "\n").encode("ascii")


def parse(raw, expected):
    def pairs(xs):
        result = {}
        for k, v in xs:
            need(k not in result)
            result[k] = v
        return result

    def reject(_):
        raise Refusal("noninteger numeric field")

    need(type(raw) is bytes and 0 < len(raw) <= MAX_BYTES and match(HEX64, expected))
    need(hashlib.sha256(raw).hexdigest() == expected)
    try:
        value = json.loads(raw, object_pairs_hook=pairs, parse_float=reject, parse_constant=reject)
        need(wire(value) == raw)
        return value
    except (ValueError, TypeError, RecursionError, UnicodeError) as exc:
        raise Refusal("noncanonical evidence") from exc


def identity(value):
    exact(value, ("repo", "head", "tree", "before", "event", "attempt"))
    need(type(value["repo"]) is str and value["repo"] in REPOS
         and all(match(HEX40, value[k]) and value[k] != "0" * 40 for k in ("head", "tree", "before"))
         and value["head"] != value["before"] and value["event"] == "PUSH_MAIN_NONFORCED"
         and type(value["attempt"]) is int and value["attempt"] == 1)
    return value


def role_key(row):
    need(match(WORKFLOW, row["workflow"]) and match(RUN, row["run"])
         and match(ROLE, row["job"]) and match(ROLE, row["variant"]))
    return row["workflow"], row["run"], row["job"], row["variant"]


def plan(raw, digest):
    doc = parse(raw, digest)
    exact(doc, ("schema", "identity", "authority", "rows"))
    need(doc["schema"] == "flitz-workflow-exact-required-evidence-plan-v1"
         and match(HEX64, doc["authority"]))
    event = identity(doc["identity"])
    rows = doc["rows"]
    need(type(rows) is list and 0 < len(rows) <= 1024)
    expected = {}
    workflow_runs = {}
    run_workflows = {}
    for row in rows:
        exact(row, ("workflow", "run", "job", "variant", "disposition",
                    "receiptKind", "expectedSkipProof"))
        key = role_key(row)
        wf, run, _, _ = key
        need(key not in expected and workflow_runs.setdefault(wf, run) == run
             and run_workflows.setdefault(run, wf) == wf)
        if row["disposition"] == "REQUIRED":
            need(type(row["receiptKind"]) is str and row["receiptKind"] in SCOPES
                 and row["expectedSkipProof"] is None)
        else:
            need(row["disposition"] == "EXPECTED_SKIP" and row["receiptKind"] is None
                 and match(HEX64, row["expectedSkipProof"]))
        expected[key] = row
    need(list(expected) == sorted(expected)
         and any(r["disposition"] == "REQUIRED" for r in expected.values()))
    return event, expected


def proof_binding(event, plan_digest, row, kind):
    """Row-binding shape; authentication of the complete proof is external."""
    return hashlib.sha256(wire({"identity": event, "planDigest": plan_digest,
                                "workflow": row["workflow"], "run": row["run"],
                                "job": row["job"], "variant": row["variant"],
                                "jobId": row["jobId"], "state": row["state"],
                                "kind": kind})).hexdigest()


def proof_id(value, event, plan_digest, row, kind, used):
    exact(value, ("sha256", "binding"))
    digest = value["sha256"]
    need(match(HEX64, digest) and digest not in used
         and value["binding"] == proof_binding(event, plan_digest, row, kind))
    used.add(digest)


def observations(raw, digest, event, expected, plan_digest):
    doc = parse(raw, digest)
    exact(doc, ("schema", "identity", "planDigest", "authority", "rows"))
    need(doc["schema"] == "flitz-workflow-exact-job-observations-v2"
         and identity(doc["identity"]) == event and doc["planDigest"] == plan_digest
         and match(HEX64, doc["authority"]))
    rows = doc["rows"]
    need(type(rows) is list and len(rows) <= len(expected))
    observed = {}
    job_ids = set()
    proofs = set()
    for row in rows:
        exact(row, ("workflow", "run", "job", "variant", "jobId", "state",
                    "officialJobProof", "receiptKind", "receiptProof", "skipProof"))
        key = role_key(row)
        need(key in expected and key not in observed and match(RUN, row["jobId"])
             and row["jobId"] not in job_ids)
        job_ids.add(row["jobId"])
        state = row["state"]
        need(type(state) is str and state in STATES)
        proof_id(row["officialJobProof"], event, plan_digest, row, "OFFICIAL_JOB", proofs)
        if state == "SUCCESS":
            need(type(row["receiptKind"]) is str and row["receiptKind"] in SCOPES
                 and row["skipProof"] is None)
            # Same underlying artifact may be used by multiple jobs; its authenticated
            # role/job closure envelope must be distinct and bound to this exact slot.
            proof_id(row["receiptProof"], event, plan_digest, row, row["receiptKind"], proofs)
        elif state == "SKIPPED":
            need(row["receiptKind"] is None and row["receiptProof"] is None
                 and (row["skipProof"] is None or match(HEX64, row["skipProof"])))
        else:
            need(row["receiptKind"] is None and row["receiptProof"] is None and row["skipProof"] is None)
        observed[key] = row
    need(list(observed) == sorted(observed))
    return observed


def evaluate(plan_raw, plan_digest, actual_raw, actual_digest):
    event, expected = plan(plan_raw, plan_digest)
    found = observations(actual_raw, actual_digest, event, expected, plan_digest)
    failed = []
    unresolved = []
    complete = []
    expected_skips = []
    for key, req in expected.items():
        row = found.get(key)
        if row is None:
            unresolved.append([*key, "MISSING_JOB"])
            continue
        state = row["state"]
        if state == "FAILURE":
            failed.append([*key, "KNOWN_JOB_FAILURE"])
        elif req["disposition"] == "EXPECTED_SKIP":
            if state == "SKIPPED" and row["skipProof"] == req["expectedSkipProof"]:
                expected_skips.append(list(key))
            elif state == "SUCCESS":
                failed.append([*key, "UNEXPECTED_EXECUTION"])
            else:
                unresolved.append([*key, "SKIP_NOT_PROVEN"])
        elif state == "SUCCESS" and row["receiptKind"] == req["receiptKind"]:
            complete.append(list(key))
        elif state == "SUCCESS":
            unresolved.append([*key, "WRONG_RECEIPT_KIND"])
        else:
            unresolved.append([*key, "REQUIRED_" + state])
    verdict = "FAIL" if failed else ("HOLD" if unresolved else "PASS")
    return {"schema": "flitz-workflow-exact-adjudication-v1", "identity": event,
            "state": verdict, "exitCode": {"PASS": 0, "FAIL": 1, "HOLD": 78}[verdict],
            "complete": complete, "expectedSkipsNoCredit": expected_skips,
            "knownFailures": failed, "unresolved": unresolved,
            "actualCoverageCredit": False, "providerMutation": False,
            "releaseAuthorized": False, "requiredStatusInstalled": False}
