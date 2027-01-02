"""Invented FS sixteen-slot plan controls, no hosted current or provider claim."""
import hashlib
import json
import unittest

import flitz_fs_native_adjudication_plan as plan
import flitz_workflow_evidence_gate as gate


def pin(raw):
    framed = b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw
    return [len(raw), hashlib.sha256(raw).hexdigest(),
            hashlib.sha1(framed, usedforsecurity=False).hexdigest(),
            hashlib.sha256(framed).hexdigest()]


def event():
    return {"repo": "strmt7/FlitzFS", "head": "a" * 40, "tree": "b" * 40,
            "before": "c" * 40, "event": "PUSH_MAIN_NONFORCED", "attempt": 1}


def config():
    return {"schema": "flitz-coverage-config-v1", "repo": "FlitzFS", "classes": {},
            "python_lane": {}, "native_lanes": {k: {"platform": platform, "enabled": enabled}
                                               for k, (platform, enabled) in plan.CURRENT_LANES.items()}}


def inputs():
    cfg = gate.wire(config())
    cp = pin(cfg)
    matrix = gate.wire({"include": [{"lane": lane, "os": "ubuntu-26.04"}
                                     for lane in ("linux-clean-portable-r0", "linux-extent-regression",
                                                  "linux-native-off")]})[:-1]
    ev = event()
    wp = pin(b"synthetic immutable workflow source\n")
    skip = {"sha256": "d" * 64, "binding": plan.skip_binding(ev, "101", wp)}
    return [ev, "101", cfg, cp, matrix, hashlib.sha256(matrix).hexdigest(), wp, "e" * 64, skip]


def derive(args=None):
    return plan.derive_candidate(*(inputs() if args is None else args))


def observe(doc):
    raw = gate.wire(doc)
    digest = hashlib.sha256(raw).hexdigest()
    rows = []
    for i, req in enumerate(doc["rows"], 1000):
        skip = req["disposition"] == "EXPECTED_SKIP"
        row = {**{k: req[k] for k in ("workflow", "run", "job", "variant")},
               "jobId": str(i), "state": "SKIPPED" if skip else "SUCCESS",
               "receiptKind": req["receiptKind"], "receiptProof": None,
               "skipProof": req["expectedSkipProof"], "officialJobProof": None}
        row["officialJobProof"] = {"sha256": hashlib.sha256(("official:" + str(i)).encode()).hexdigest(),
                                    "binding": gate.proof_binding(doc["identity"], digest, row, "OFFICIAL_JOB")}
        if not skip:
            row["receiptProof"] = {"sha256": hashlib.sha256(("receipt:" + str(i)).encode()).hexdigest(),
                                    "binding": gate.proof_binding(doc["identity"], digest, row, row["receiptKind"])}
        rows.append(row)
    actual = {"schema": "flitz-workflow-exact-job-observations-v2", "identity": doc["identity"],
              "planDigest": digest, "authority": "f" * 64, "rows": rows}
    return raw, digest, actual


def evaluate(raw, pd, actual):
    body = gate.wire(actual)
    return gate.evaluate(raw, pd, body, hashlib.sha256(body).hexdigest())


class FSNativePlanTests(unittest.TestCase):
    def test_exact_five_config_lanes_three_enabled_and_six_matrix_slots(self):
        a = inputs()
        self.assertEqual(plan.exact_matrix(a[2], a[3], a[4], a[5]),
                         ("linux-clean-portable-r0", "linux-extent-regression", "linux-native-off"))
        doc = derive(a)
        keys = {(r["job"], r["variant"], r["receiptKind"]) for r in doc["rows"]}
        self.assertEqual(len(keys), 16)
        for lane in plan.exact_matrix(a[2], a[3], a[4], a[5]):
            self.assertIn(("build", lane, "BUILD"), keys)
            self.assertIn(("upload", lane, "UPLOAD"), keys)
        for lane in ("linux-native-codecs-on", "windows-native-off"):
            self.assertFalse(any(row[1] == lane for row in keys))
        self.assertIn(("upload-native-global-zero-supplement", "clean", "UPLOAD"), keys)
        self.assertIn(("upload-native-global-zero-supplement", "core", "UPLOAD"), keys)

    def test_all_recurring_supplement_roles_and_exact_one_historical_skip(self):
        doc = derive()
        required = {r["job"] for r in doc["rows"] if r["disposition"] == "REQUIRED"}
        self.assertEqual(required, {"plan", "build", "upload", "summarize", "research-object-zero-baseline",
                                     "upload-research-object-zero-baseline", "commerce-aead-object-zero-baseline",
                                     "upload-commerce-aead-object-zero-baseline", "clean-generation-object-zero-baseline",
                                     "upload-native-global-zero-supplement"})
        skipped = [r for r in doc["rows"] if r["disposition"] == "EXPECTED_SKIP"]
        self.assertEqual(len(skipped), 1)
        self.assertEqual((skipped[0]["job"], skipped[0]["receiptKind"], skipped[0]["expectedSkipProof"]),
                         ("windows-coff-zero-pilot", None, "d" * 64))

    def test_repin_config_changed_enabled_platform_missing_or_added_refused(self):
        for action in (lambda c: c["native_lanes"]["windows-native-off"].__setitem__("enabled", True),
                       lambda c: c["native_lanes"]["linux-native-off"].__setitem__("enabled", 1),
                       lambda c: c["native_lanes"]["linux-native-off"].__setitem__("platform", "win32"),
                       lambda c: c["native_lanes"].pop("linux-native-off"),
                       lambda c: c["native_lanes"].update(other={"enabled": True, "platform": "linux"})):
            a = inputs()
            c = config()
            action(c)
            a[2] = gate.wire(c)
            a[3] = pin(a[2])
            with self.assertRaises(gate.Refusal):
                derive(a)

    def test_config_prehash_type_extent_raw_framed_and_git_address(self):
        for at, wrong in ((0, True), (1, "0" * 64), (2, "0" * 40), (3, "0" * 64)):
            a = inputs()
            a[3][at] = wrong
            with self.assertRaises(gate.Refusal):
                derive(a)
        a = inputs()
        a[2] = bytearray(a[2])
        with self.assertRaises(gate.Refusal):
            derive(a)

    def test_matrix_missing_duplicate_reordered_extra_wrong_os_even_repinned(self):
        original = json.loads(inputs()[4])
        for rows in (original["include"][:-1], list(reversed(original["include"])),
                     original["include"] + [original["include"][0]],
                     original["include"] + [{"lane": "foreign", "os": "ubuntu-26.04"}],
                     [{**original["include"][0], "os": "windows-2025"}, *original["include"][1:]]):
            a = inputs()
            a[4] = gate.wire({"include": rows})[:-1]
            a[5] = hashlib.sha256(a[4]).hexdigest()
            with self.assertRaises(gate.Refusal):
                derive(a)

    def test_impossible_historical_pilot_not_recurring_skip(self):
        a = inputs()
        a[0]["before"] = plan.PILOT_HISTORICAL_BEFORE
        a[8]["binding"] = plan.skip_binding(a[0], a[1], a[6])
        with self.assertRaises(gate.Refusal):
            derive(a)
        a = inputs()
        a[8]["binding"] = "0" * 64
        with self.assertRaises(gate.Refusal):
            derive(a)

    def test_wrong_event_run_or_workflow_pin_and_hard_unbound(self):
        for field, value in ((0, {**event(), "repo": "strmt7/FlitzRAM"}), (1, "0"),
                             (6, [1, "0" * 64, "0" * 64, "0" * 64]), (7, True)):
            a = inputs()
            a[field] = value
            with self.assertRaises(gate.Refusal):
                derive(a)
        self.assertEqual(plan.actual_entry(), 78)

    def test_full_synthetic_plan_and_typed_observations_pass_no_credit(self):
        doc = derive()
        raw, digest, actual = observe(doc)
        result = evaluate(raw, digest, actual)
        self.assertEqual((result["state"], result["exitCode"], len(result["complete"]),
                          len(result["expectedSkipsNoCredit"])), ("PASS", 0, 15, 1))
        self.assertFalse(result["actualCoverageCredit"])
        self.assertFalse(result["releaseAuthorized"])
        self.assertFalse(result["requiredStatusInstalled"])

    def test_missing_supplement_and_actual_failed_build_are_not_green_upload(self):
        doc = derive()
        raw, digest, actual = observe(doc)
        del actual["rows"][next(i for i, r in enumerate(actual["rows"])
                                if r["job"] == "upload-native-global-zero-supplement" and r["variant"] == "core")]
        r = evaluate(raw, digest, actual)
        self.assertEqual(r["state"], "HOLD")
        target = next(row for row in actual["rows"] if row["job"] == "build")
        target.update(state="FAILURE", receiptKind=None, receiptProof=None)
        target["officialJobProof"]["binding"] = gate.proof_binding(doc["identity"], digest, target, "OFFICIAL_JOB")
        r = evaluate(raw, digest, actual)
        self.assertEqual((r["state"], r["exitCode"], len(r["knownFailures"])), ("FAIL", 1, 1))
        self.assertEqual(r["unresolved"][0][-1], "MISSING_JOB")


if __name__ == "__main__":
    unittest.main()
