"""First-party exact same-event native PLAN source receipt (prospective).

A preterminal receipt from the separate same-run hosted source sidecar job,
using the existing needs.plan.outputs.matrix, not a local replacement, not a
successful job or coverage measurement.
The original event/stock/source/held loader and later official API proof must be
independently authenticated by the exact hosted owners. None are admitted here.
"""
from __future__ import annotations

import base64
import hashlib
import re

import flitz_fs_native_adjudication_plan as fsplan
import flitz_workflow_evidence_gate as gate

REPO = "strmt7/FlitzFS"
MAX_WORKFLOW_BYTES = 1024**2
SOURCE_JOB = "native-plan-source-evidence"
SOURCE_STEP = "Retain exact native16 PLAN source and matrix evidence"
SOURCE_RECORD_CAP = 16384
ACTUAL_SOURCE_AUTHORITY = None


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def exact_pin(raw, pin, cap):
    gate.need(type(raw) is bytes and fsplan.pin_shape(pin, cap) and len(raw) == pin[0])
    framed = b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw
    gate.need(sha(raw) == pin[1] and hashlib.sha1(framed, usedforsecurity=False).hexdigest() == pin[2]
              and sha(framed) == pin[3])


def preterminal_source_projection(event, run, config_raw, workflow_raw, source_owner_raw, matrix_raw,
                                  authority_raw, authority_digest):
    """Data-only projection of an independently authenticated owned source.

    Exact original current event, root/stock/source owner and sidecar runtime
    proof are inputs authenticated outside this pure code, not derived from
    the same caller's asserted digest. Actual matrix bytes originate at the
    existing same-run needs.plan.outputs.matrix. The future fixed owner
    obtains them once, rejoins exact source/stock and closes capture before
    an output is accepted. No claim that the plan job is terminal yet.
    """
    event = gate.identity(event)
    gate.need(event["repo"] == REPO and gate.match(gate.RUN, run))
    gate.need(type(authority_raw) is bytes and 0 < len(authority_raw) <= SOURCE_RECORD_CAP)
    auth = gate.parse(authority_raw, authority_digest)
    gate.exact(auth, ("schema", "identity", "run", "configPin4", "workflowPin4", "sourceOwnerPin4",
                      "sourceProof", "stockProof", "eventProof", "matrixOutputSource", "sourceRejoin"))
    gate.need(auth["schema"] == "flitz-fs-native-plan-preterminal-authority-v1"
              and gate.identity(auth["identity"]) == event and auth["run"] == run
              and auth["matrixOutputSource"] == "NEEDS_PLAN_OUTPUT_MATRIX"
              and all(gate.match(gate.HEX64, auth[k]) for k in ("sourceProof", "stockProof", "eventProof"))
              and auth["sourceRejoin"] is True)
    exact_pin(config_raw, auth["configPin4"], 65536)
    exact_pin(workflow_raw, auth["workflowPin4"], MAX_WORKFLOW_BYTES)
    exact_pin(source_owner_raw, auth["sourceOwnerPin4"], 65536)
    gate.need(type(matrix_raw) is bytes and 0 < len(matrix_raw) <= 4096)
    matrix_digest = sha(matrix_raw)
    gate.need(fsplan.exact_matrix(config_raw, auth["configPin4"], matrix_raw, matrix_digest)
              == ("linux-clean-portable-r0", "linux-extent-regression", "linux-native-off"))
    record = {"schema": "flitz-fs-native-plan-preterminal-source-v1", "identity": event, "run": run,
              "workflow": fsplan.WORKFLOW, "job": SOURCE_JOB, "variant": "single",
              "configPin4": auth["configPin4"], "workflowPin4": auth["workflowPin4"],
              "sourceOwnerPin4": auth["sourceOwnerPin4"], "matrixSHA256": matrix_digest,
              "matrixBytes": len(matrix_raw), "matrixOutputSource": "NEEDS_PLAN_OUTPUT_MATRIX",
              "sourceAuthoritySHA256": authority_digest, "sourceProof": auth["sourceProof"],
              "stockProof": auth["stockProof"], "eventProof": auth["eventProof"],
              "sourceRejoin": True, "planJobTerminal": False, "sidecarJobTerminal": False, "actualCoverageCredit": False,
              "providerAttempted": False, "requiredStatusInstalled": False}
    raw = gate.wire(record)
    gate.need(0 < len(raw) <= SOURCE_RECORD_CAP)
    return raw, sha(raw)


def parse_source_record(raw, digest):
    gate.need(type(raw) is bytes and 0 < len(raw) <= SOURCE_RECORD_CAP)
    doc = gate.parse(raw, digest)
    gate.exact(doc, ("schema", "identity", "run", "workflow", "job", "variant", "configPin4", "workflowPin4",
                     "sourceOwnerPin4", "matrixSHA256", "matrixBytes", "matrixOutputSource", "sourceAuthoritySHA256",
                     "sourceProof", "stockProof", "eventProof", "sourceRejoin", "planJobTerminal", "sidecarJobTerminal",
                     "actualCoverageCredit", "providerAttempted", "requiredStatusInstalled"))
    gate.need(doc["schema"] == "flitz-fs-native-plan-preterminal-source-v1"
              and gate.identity(doc["identity"])["repo"] == REPO and gate.match(gate.RUN, doc["run"])
              and doc["workflow"] == fsplan.WORKFLOW and doc["job"] == SOURCE_JOB and doc["variant"] == "single"
              and fsplan.pin_shape(doc["configPin4"], 65536)
              and fsplan.pin_shape(doc["workflowPin4"], MAX_WORKFLOW_BYTES)
              and fsplan.pin_shape(doc["sourceOwnerPin4"], 65536)
              and type(doc["matrixBytes"]) is int and 0 < doc["matrixBytes"] <= 4096
              and doc["matrixOutputSource"] == "NEEDS_PLAN_OUTPUT_MATRIX"
              and all(gate.match(gate.HEX64, doc[k]) for k in ("matrixSHA256", "sourceAuthoritySHA256",
                      "sourceProof", "stockProof", "eventProof"))
              and doc["sourceRejoin"] is True and doc["planJobTerminal"] is False and doc["sidecarJobTerminal"] is False
              and doc["providerAttempted"] is False and doc["actualCoverageCredit"] is False
              and doc["requiredStatusInstalled"] is False)
    return doc


def source_outputs(raw, digest):
    parse_source_record(raw, digest)
    return {"plan_source_b64": base64.b64encode(raw).decode("ascii"),
            "plan_source_sha256": digest}


def source_from_outputs(outputs, expected_source_digest):
    # 'needs' output bytes and independent exact current owner authority must
    # both be joined; the output's own claimed digest is not that authority.
    gate.exact(outputs, ("plan_source_b64", "plan_source_sha256"))
    gate.need(gate.match(gate.HEX64, expected_source_digest)
              and outputs["plan_source_sha256"] == expected_source_digest)
    value = outputs["plan_source_b64"]
    gate.need(type(value) is str and 0 < len(value) <= 21848
              and re.fullmatch(r"[A-Za-z0-9+/]+={0,2}", value) is not None)
    try:
        raw = base64.b64decode(value, validate=True)
    except (ValueError, TypeError) as exc:
        raise gate.Refusal("invalid original plan source output") from exc
    gate.need(0 < len(raw) <= SOURCE_RECORD_CAP and base64.b64encode(raw).decode("ascii") == value)
    parse_source_record(raw, expected_source_digest)
    return raw


def actual_entry():
    # Hard-unbound. No stock, source loader, child, API, artifact, output
    # file, token, hosted workflow or provider contact from this candidate.
    if ACTUAL_SOURCE_AUTHORITY is None:
        return 78
    return 78
