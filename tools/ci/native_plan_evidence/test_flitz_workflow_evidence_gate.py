"""Invented data-only controls; no project, workflow, provider or process contact."""
import copy
import hashlib
import unittest

import flitz_workflow_evidence_gate as gate

H = "a" * 40
T = "b" * 40
B = "c" * 40
D = "d" * 64
P = "e" * 64
W1 = ".github/workflows/flitz-coverage.yml"
W2 = ".github/workflows/flitz-python-static-denominator.yml"


def encode(value):
    raw = gate.wire(value)
    return raw, hashlib.sha256(raw).hexdigest()


def proof(seed, event, plan_digest, row, kind):
    return {"sha256": hashlib.sha256(seed.encode("ascii")).hexdigest(),
            "binding": gate.proof_binding(event, plan_digest, row, kind)}


def fix_binding(row, actual, *, official=True, receipt=False):
    if official:
        row["officialJobProof"]["binding"] = gate.proof_binding(
            actual["identity"], actual["planDigest"], row, "OFFICIAL_JOB")
    if receipt:
        row["receiptProof"]["binding"] = gate.proof_binding(
            actual["identity"], actual["planDigest"], row, row["receiptKind"])


def fixture():
    event = {"repo": "strmt7/FlitzFS", "head": H, "tree": T, "before": B,
             "event": "PUSH_MAIN_NONFORCED", "attempt": 1}
    rows = [
        {"workflow": W1, "run": "101", "job": "build", "variant": "linux",
         "disposition": "REQUIRED", "receiptKind": "BUILD", "expectedSkipProof": None},
        {"workflow": W1, "run": "101", "job": "build", "variant": "windows",
         "disposition": "REQUIRED", "receiptKind": "BUILD", "expectedSkipProof": None},
        {"workflow": W1, "run": "101", "job": "windows-coff-zero-pilot", "variant": "single",
         "disposition": "EXPECTED_SKIP", "receiptKind": None, "expectedSkipProof": P},
        {"workflow": W2, "run": "102", "job": "python-static", "variant": "single",
         "disposition": "REQUIRED", "receiptKind": "STATIC_BASELINE", "expectedSkipProof": None},
        {"workflow": W2, "run": "102", "job": "python-static-upload", "variant": "single",
         "disposition": "REQUIRED", "receiptKind": "UPLOAD", "expectedSkipProof": None},
    ]
    plan = {"schema": "flitz-workflow-exact-required-evidence-plan-v1", "identity": event,
            "authority": D, "rows": rows}
    obs = []
    for i, row in enumerate(rows, 1):
        skipped = row["disposition"] == "EXPECTED_SKIP"
        obs.append({**{k: row[k] for k in ("workflow", "run", "job", "variant")},
                    "jobId": str(i+1000), "state": "SKIPPED" if skipped else "SUCCESS",
                    "officialJobProof": None, "receiptKind": row["receiptKind"],
                    "receiptProof": None, "skipProof": P if skipped else None})
    actual = {"schema": "flitz-workflow-exact-job-observations-v2", "identity": copy.deepcopy(event),
              "authority": D, "planDigest": encode(plan)[1], "rows": obs}
    for row in obs:
        row["officialJobProof"] = proof("official:" + row["jobId"], event, actual["planDigest"],
                                         row, "OFFICIAL_JOB")
        if row["state"] == "SUCCESS":
            row["receiptProof"] = proof("receipt:" + row["jobId"], event, actual["planDigest"],
                                      row, row["receiptKind"])
    return plan, actual


def verdict(plan, actual):
    p, pd = encode(plan)
    a, ad = encode(actual)
    return gate.evaluate(p, pd, a, ad)


def set_state(row, state, actual):
    row.update(state=state, receiptKind=None, receiptProof=None, skipProof=None)
    fix_binding(row, actual)


class EvidenceGateTests(unittest.TestCase):
    def test_exact_two_distinct_workflows_and_matrix_complete(self):
        p, a = fixture()
        result = verdict(p, a)
        self.assertEqual((result["state"], result["exitCode"]), ("PASS", 0))
        self.assertEqual(len(result["complete"]), 4)
        self.assertEqual(len(result["expectedSkipsNoCredit"]), 1)
        self.assertFalse(result["actualCoverageCredit"])
        self.assertFalse(result["requiredStatusInstalled"])
        self.assertFalse(result["releaseAuthorized"])

    def test_required_matrix_missing_not_hidden_by_green_upload(self):
        p, a = fixture()
        del a["rows"][1]
        r = verdict(p, a)
        self.assertEqual((r["state"], r["exitCode"]), ("HOLD", 78))
        self.assertEqual(r["unresolved"], [[W1, "101", "build", "windows", "MISSING_JOB"]])

    def test_failure_dominates_missing_and_pending(self):
        p, a = fixture()
        set_state(a["rows"][0], "FAILURE", a)
        set_state(a["rows"][3], "PENDING", a)
        del a["rows"][1]
        r = verdict(p, a)
        self.assertEqual((r["state"], r["exitCode"]), ("FAIL", 1))
        self.assertEqual(len(r["knownFailures"]), 1)
        self.assertEqual(len(r["unresolved"]), 2)

    def test_skipped_neutral_cancel_unknown_pending_required_non_success(self):
        for state in ("SKIPPED", "NEUTRAL", "CANCELLED", "UNKNOWN", "PENDING"):
            p, a = fixture()
            set_state(a["rows"][0], state, a)
            r = verdict(p, a)
            self.assertEqual((r["state"], r["exitCode"]), ("HOLD", 78))
            self.assertEqual(r["unresolved"][0][-1], "REQUIRED_" + state)

    def test_expected_skip_needs_exact_event_predicate_proof(self):
        for wrong in (None, D):
            p, a = fixture()
            a["rows"][2]["skipProof"] = wrong
            r = verdict(p, a)
            self.assertEqual(r["state"], "HOLD")
            self.assertEqual(r["expectedSkipsNoCredit"], [])
            self.assertEqual(r["unresolved"][0][-1], "SKIP_NOT_PROVEN")

    def test_expected_skip_unexpected_execution_not_credit(self):
        p, a = fixture()
        row = a["rows"][2]
        row.update(state="SUCCESS", receiptKind="BUILD", receiptProof=None, skipProof=None)
        fix_binding(row, a)
        row["receiptProof"] = proof("unexpected:1003", a["identity"], a["planDigest"], row, "BUILD")
        r = verdict(p, a)
        self.assertEqual(r["state"], "FAIL")
        self.assertEqual(r["knownFailures"][0][-1], "UNEXPECTED_EXECUTION")

    def test_wrong_kind_even_with_success_not_credit(self):
        p, a = fixture()
        a["rows"][3]["receiptKind"] = "MEASURED"
        fix_binding(a["rows"][3], a, official=False, receipt=True)
        r = verdict(p, a)
        self.assertEqual(r["state"], "HOLD")
        self.assertEqual(r["unresolved"][0][-1], "WRONG_RECEIPT_KIND")

    def test_current_identity_and_plan_digest_no_relabel(self):
        for key, wrong in (("head", B), ("before", H), ("tree", H), ("attempt", True),
                           ("event", "PULL_REQUEST"), ("repo", "strmt7/FlitzRAM")):
            p, a = fixture()
            a["identity"][key] = wrong
            with self.assertRaises(gate.Refusal):
                verdict(p, a)
        p, a = fixture()
        a["planDigest"] = D
        with self.assertRaises(gate.Refusal):
            verdict(p, a)

    def test_duplicate_foreign_job_or_wrong_run_refused(self):
        for action in (lambda rows: rows.__setitem__(1, copy.deepcopy(rows[0])),
                       lambda rows: rows[1].__setitem__("jobId", rows[0]["jobId"]),
                       lambda rows: rows[3].__setitem__("run", "101"),
                       lambda rows: rows[0].__setitem__("variant", "foreign")):
            p, a = fixture()
            action(a["rows"])
            with self.assertRaises(gate.Refusal):
                verdict(p, a)

    def test_plan_cannot_equate_distinct_workflow_run_or_empty_required(self):
        p, a = fixture()
        for row in p["rows"]:
            row["run"] = "101"
        a["planDigest"] = encode(p)[1]
        with self.assertRaises(gate.Refusal):
            verdict(p, a)
        p, a = fixture()
        p["rows"] = [p["rows"][2]]
        a["rows"] = [a["rows"][2]]
        a["planDigest"] = encode(p)[1]
        with self.assertRaises(gate.Refusal):
            verdict(p, a)

    def test_untyped_success_without_exact_receipt_refused(self):
        for missing in ("receiptKind", "receiptProof", "officialJobProof"):
            p, a = fixture()
            a["rows"][0][missing] = None
            with self.assertRaises(gate.Refusal):
                verdict(p, a)

    def test_canonical_duplicate_nonfinite_wrong_pin_and_bound(self):
        for raw in (b'{"x":1,"x":1}\n', b'{"x":NaN}\n', b'{"x":1.5}\n', b'{"x": 1}\n'):
            with self.assertRaises(gate.Refusal):
                gate.parse(raw, hashlib.sha256(raw).hexdigest())
        p, _ = fixture()
        raw, _ = encode(p)
        with self.assertRaises(gate.Refusal):
            gate.parse(raw, D)
        with self.assertRaises(gate.Refusal):
            gate.parse(bytearray(raw), D)
        with self.assertRaises(gate.Refusal):
            gate.parse(b"x" * (gate.MAX_BYTES + 1), D)


    def test_distinct_complete_proof_envelopes_wrong_slot_and_replay(self):
        for field in ("officialJobProof", "receiptProof"):
            p, a = fixture()
            # A whole old envelope cannot be substituted in a distinct valid job slot.
            a["rows"][1][field] = copy.deepcopy(a["rows"][0][field])
            with self.assertRaises(gate.Refusal):
                verdict(p, a)
            # Even a recomputed row-binding cannot reuse the same proof identity.
            fix_binding(a["rows"][1], a, official=(field == "officialJobProof"),
                        receipt=(field == "receiptProof"))
            with self.assertRaises(gate.Refusal):
                verdict(p, a)
        p, a = fixture()
        a["rows"][1]["receiptProof"]["sha256"] = a["rows"][0]["officialJobProof"]["sha256"]
        with self.assertRaises(gate.Refusal):
            verdict(p, a)

    def test_shared_skip_predicate_allowed_distinct_job_envelopes_no_credit(self):
        p, a = fixture()
        row = copy.deepcopy(p["rows"][2])
        row["variant"] = "second"
        p["rows"].insert(2, row)
        observed = copy.deepcopy(a["rows"][2])
        observed["variant"] = "second"
        observed["jobId"] = "2001"
        a["rows"].insert(2, observed)
        a["planDigest"] = encode(p)[1]
        for r in a["rows"]:
            r["officialJobProof"] = proof("official:" + r["jobId"], a["identity"], a["planDigest"],
                                            r, "OFFICIAL_JOB")
            if r["state"] == "SUCCESS":
                fix_binding(r, a, official=False, receipt=True)
        result = verdict(p, a)
        self.assertEqual((result["state"], len(result["expectedSkipsNoCredit"])), ("PASS", 2))
        self.assertFalse(result["actualCoverageCredit"])


if __name__ == "__main__":
    unittest.main()
