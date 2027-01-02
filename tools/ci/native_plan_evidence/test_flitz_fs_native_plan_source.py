"""Invented positive and adverse source sidecar wire and pin controls."""
import copy
import hashlib
import json
import unittest
from unittest import mock

import flitz_fs_native_adjudication_plan as fsplan
import flitz_fs_native_plan_source as source
import flitz_workflow_evidence_gate as gate


def pin(raw):
    framed = b"blob " + str(len(raw)).encode() + b"\0" + raw
    return [len(raw), hashlib.sha256(raw).hexdigest(),
            hashlib.sha1(framed, usedforsecurity=False).hexdigest(), hashlib.sha256(framed).hexdigest()]


def wire_pin(value):
    raw = gate.wire(value)
    return raw, hashlib.sha256(raw).hexdigest()


def fixture():
    event = {"repo": source.REPO, "head": "a" * 40, "tree": "b" * 40, "before": "c" * 40,
             "event": "PUSH_MAIN_NONFORCED", "attempt": 1}
    config = gate.wire({"schema": "flitz-coverage-config-v1", "repo": "FlitzFS", "classes": {},
                       "python_lane": {}, "native_lanes": {k: {"platform": platform, "enabled": enabled}
                           for k, (platform, enabled) in fsplan.CURRENT_LANES.items()}})
    matrix = gate.wire({"include": [{"lane": lane, "os": "ubuntu-26.04"}
                                     for lane in ("linux-clean-portable-r0", "linux-extent-regression",
                                                  "linux-native-off")]})[:-1]
    workflow = b"invented fixed workflow source\n"
    owner = b"invented fixed held sidecar owner\n"
    authority = {"schema": "flitz-fs-native-plan-preterminal-authority-v1",
                 "identity": event, "run": "101", "configPin4": pin(config),
                 "workflowPin4": pin(workflow), "sourceOwnerPin4": pin(owner),
                 "sourceProof": "1" * 64, "stockProof": "2" * 64, "eventProof": "3" * 64,
                 "matrixOutputSource": "NEEDS_PLAN_OUTPUT_MATRIX", "sourceRejoin": True}
    return event, config, workflow, owner, matrix, authority


def project(f, override=None):
    event, config, workflow, owner, matrix, authority = f
    return source.preterminal_source_projection(event, "101", config, workflow, owner, matrix,
                                                *wire_pin(authority if override is None else override))


class PlanSourceTests(unittest.TestCase):
    def test_exact_existing_needs_matrix_and_separate_preterminal_sidecar_no_job_or_coverage_claim(self):
        f = fixture()
        raw, digest = project(f)
        doc = source.parse_source_record(raw, digest)
        self.assertEqual((doc["job"], doc["matrixOutputSource"]), ("native-plan-source-evidence", "NEEDS_PLAN_OUTPUT_MATRIX"))
        self.assertEqual((doc["matrixSHA256"], doc["matrixBytes"]), (source.sha(f[4]), len(f[4])))
        self.assertEqual((doc["configPin4"], doc["workflowPin4"], doc["sourceOwnerPin4"]),
                         (pin(f[1]), pin(f[2]), pin(f[3])))
        self.assertEqual(doc["identity"], f[0])
        for field in ("planJobTerminal", "sidecarJobTerminal", "actualCoverageCredit",
                      "providerAttempted", "requiredStatusInstalled"):
            self.assertIs(doc[field], False)
        self.assertEqual(source.source_from_outputs(source.source_outputs(raw, digest), digest), raw)

    def test_prehash_raw_shape_pin_extent_source_and_actual_matrix_drift(self):
        for raw, expected, cap in ((bytearray(b"a"), pin(b"a"), 1), (b"xx", pin(b"xx"), 1),
                                    (b"a", [True, *pin(b"a")[1:]], 1)):
            with mock.patch.object(source, "sha") as hashed:
                with self.assertRaises(gate.Refusal):
                    source.exact_pin(raw, expected, cap)
                hashed.assert_not_called()
        for index in (1, 2, 3):
            f = list(fixture())
            f[index] += b"\n"
            with self.assertRaises(gate.Refusal):
                project(f)
        for matrix in (b"", b"x" * 4097, b'{"include":[]}', fixture()[4] + b"\n"):
            f = list(fixture())
            f[4] = matrix
            with self.assertRaises(gate.Refusal):
                project(f)

    def test_independent_authority_wrong_event_run_source_or_typed_rejoin_refuses(self):
        f = fixture()
        for field, value in (("run", "202"), ("identity", dict(f[0], head="e" * 40)),
                             ("matrixOutputSource", "SELF_RECONSTRUCTED"), ("sourceRejoin", 1),
                             ("sourceProof", "not-a-proof"), ("stockProof", True), ("eventProof", "")):
            bad = copy.deepcopy(f[-1])
            bad[field] = value
            with self.assertRaises(gate.Refusal):
                project(f, bad)

    def test_output_repin_extra_payload_bounded_wire_and_false_terminal_refusals(self):
        raw, digest = project(fixture())
        doc = json.loads(raw)
        replay, replay_digest = wire_pin(dict(doc, sourceProof="8" * 64))
        changed = source.source_outputs(replay, replay_digest)
        with self.assertRaises(gate.Refusal):
            source.source_from_outputs(changed, digest)
        extra, extra_digest = wire_pin(dict(doc, extraPayload="not-an-output-role"))
        with self.assertRaises(gate.Refusal):
            source.source_outputs(extra, extra_digest)
        for field, value in (("plan_source_b64", "x" * 21849), ("plan_source_sha256", "a" * 64)):
            output = source.source_outputs(raw, digest)
            output[field] = value
            with self.assertRaises(gate.Refusal):
                source.source_from_outputs(output, digest)
        for field in ("planJobTerminal", "sidecarJobTerminal", "actualCoverageCredit",
                      "providerAttempted", "requiredStatusInstalled"):
            with self.assertRaises(gate.Refusal):
                source.source_outputs(*wire_pin(dict(doc, **{field: True})))
        self.assertEqual(source.actual_entry(), 78)


if __name__ == "__main__":
    unittest.main()
