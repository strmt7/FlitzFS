"""Inert synthetic shape and expectation tests; no compiler, network or attestation."""
import copy
import hashlib
import json
from pathlib import Path
import sys
import types

RUNNER_BYTES = 22435
RUNNER_SHA = "f7b6c8c07dfcf68c41b43580cc59f4cd93240a2154ede32c5a557532d5412976"
REPORT_BYTES = 9569
REPORT_SHA = "b1be943f135e60fee3916b4050ed476176148a6221a0500ea8c46f5b8b043c09"


def load(path, length, digest, name):
    raw = Path(path).read_bytes()
    if len(raw) != length or hashlib.sha256(raw).hexdigest() != digest:
        raise ValueError("fixture source pin")
    m = types.ModuleType(name)
    m.__file__ = path
    sys.modules[name] = m
    exec(compile(raw, path, "exec", dont_inherit=True, optimize=0), m.__dict__)
    return m


def encode(value):
    return json.dumps(value, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def refuse(action):
    try:
        action()
    except (ValueError, KeyError, TypeError, IndexError, UnicodeError):
        return
    raise AssertionError("fabricated malformed case admitted")


def main():
    if len(sys.argv) != 3:
        raise ValueError("runner and report exact roles")
    m = load(sys.argv[1], RUNNER_BYTES, RUNNER_SHA, "flitz_calibration_test_runner")
    report = load(sys.argv[2], REPORT_BYTES, REPORT_SHA, "flitz_calibration_test_report")
    subject = {"name": m.LLVM_NAME, "digest": {"sha256": m.LLVM[2]}}
    other = {"name": "other", "digest": {"sha256": "0"*64}}
    def verification(subjects):
        return [{"verificationResult": {"signature": {"certificate": {}},
                 "verifiedTimestamps": [{}], "statement": {"predicateType": "https://slsa.dev/provenance/v1",
                 "subject": subjects}}}]
    # Fabricated SHAPE only, never a cryptographic verification.
    m.verified_subject(encode(verification([subject])))
    m.verified_subject(encode(verification([other, subject])))
    bad = [b"", b"[]", b"{}", b"\xff", b'{"a":1,"a":2}', b'{"x":NaN}',
           encode(verification([other])), encode(verification([{"name": m.LLVM_NAME,
                    "digest": {"sha256": "0"*64}}])),
           encode(verification([{"name": m.LLVM_NAME, "digest": {"sha256": "0"*64}}, subject])),
           encode(verification([{"name": [], "digest": {}}]))]
    for field in ("signature", "verifiedTimestamps", "statement"):
        x = verification([subject])
        del x[0]["verificationResult"][field]
        bad.append(encode(x))
    x = verification([subject]); x[0]["verificationResult"]["statement"]["predicateType"] = "other"
    bad.append(encode(x))
    for raw in bad:
        refuse(lambda raw=raw: m.verified_subject(raw))
    subject_count = len(bad)

    banner = "clang version 23.1.8 (synthetic known-case shape)"
    source = Path("/calibration/known.c")
    uri = source.as_uri()
    rule = {"id": "core.NullDereference", "name": "core.NullDereference",
            "defaultConfiguration": {"enabled": True}}
    result = {"ruleIndex": 0, "ruleId": rule["id"], "level": "warning",
              "message": {"text": "synthetic-only"}, "locations": [{"physicalLocation": {
                  "artifactLocation": {"uri": uri, "index": 0}, "region": {"startLine": 3}}}],
              "partialFingerprints": {"clang/issueHash/v1": "opaque"}}
    def raw_case(positive):
        return {"$schema": report.SCHEMA, "version": "2.1.0", "runs": [
            {"tool": {"driver": {"name": "clang", "fullName": "clang static analyzer", "language": "en-US",
             "version": banner, "informationUri": "https://clang.llvm.org/docs/UsersManual.html",
             "rules": [copy.deepcopy(rule)] if positive else []}},
             "results": [copy.deepcopy(result)] if positive else [],
             "artifacts": [{"location": {"uri": uri, "index": 0}}] if positive else [],
             "columnKind": "unicodeCodePoints"}]}
    def physical(doc):
        return doc["runs"][0]["results"][0]["locations"][0]["physicalLocation"]
    clean = raw_case(False)
    positive = raw_case(True)
    if m.case_result(encode(clean), report, banner, source, False) != {"findings": 0, "rules": 0, "artifacts": 0}:
        raise AssertionError("fabricated clean shape")
    if m.case_result(encode(positive), report, banner, source, True) != {"findings": 1, "rules": 1, "artifacts": 1}:
        raise AssertionError("fabricated positive shape")
    optional = raw_case(True)
    del physical(optional)["artifactLocation"]["index"]
    del optional["runs"][0]["artifacts"][0]["location"]["index"]
    m.case_result(encode(optional), report, banner, source, True)
    variants = []
    x = raw_case(True); physical(x)["region"]["startLine"] = 4; variants.append(x)
    x = raw_case(True); physical(x)["artifactLocation"]["index"] = True; variants.append(x)
    x = raw_case(True); physical(x)["artifactLocation"]["index"] = 1; variants.append(x)
    x = raw_case(True); x["runs"][0]["artifacts"][0]["location"]["index"] = 1; variants.append(x)
    x = raw_case(True); physical(x)["artifactLocation"]["uri"] = "file:///other.c"; variants.append(x)
    x = raw_case(True); physical(x)["artifactLocation"]["uri"] = "file:///other.c"
    x["runs"][0]["artifacts"][0]["location"]["uri"] = "file:///other.c"; variants.append(x)
    x = raw_case(True); physical(x)["artifactLocation"]["uri"] = "file://untrusted/calibration/known.c"
    x["runs"][0]["artifacts"][0]["location"]["uri"] = "file://untrusted/calibration/known.c"; variants.append(x)
    x = raw_case(True); x["runs"][0]["artifacts"] = []; variants.append(x)
    x = raw_case(True); x["runs"][0]["artifacts"].append({"location": {"uri": uri}}); variants.append(x)
    x = raw_case(True); x["runs"][0]["tool"]["driver"]["rules"][0]["id"] = "core.Other"
    x["runs"][0]["tool"]["driver"]["rules"][0]["name"] = "core.Other"
    x["runs"][0]["results"][0]["ruleId"] = "core.Other"; variants.append(x)
    x = raw_case(True); del x["runs"][0]["results"][0]["locations"][0]["physicalLocation"]; variants.append(x)
    x = raw_case(True); x["runs"][0]["results"].append(copy.deepcopy(result)); variants.append(x)
    for x in variants:
        refuse(lambda x=x: m.case_result(encode(x), report, banner, source, True))
    refuse(lambda: m.case_result(encode(clean), report, banner, source, True))
    refuse(lambda: m.case_result(encode(positive), report, banner, source, False))
    x = raw_case(False); x["runs"][0]["artifacts"] = [{"location": {"uri": uri}}]
    refuse(lambda: m.case_result(encode(x), report, banner, source, False))
    count = len(variants) + 3
    if subject_count != 14 or count != 15:
        raise AssertionError("fixture refusal census")
    print("CLANG_CALIBRATION_SHAPE_R1 fake_subjects=2 fake_reports=3 refused=29 execution=NO coverage=UNASSESSED")


if __name__ == "__main__":
    main()
