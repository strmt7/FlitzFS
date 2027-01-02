"""Inert synthetic shape and expectation tests; no compiler, network or attestation."""
import copy
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import types

RUNNER_BYTES = 47348
RUNNER_SHA = "b8d1251140b40251a30c04e8b88fc80b14c1585f80431df7beb87a6709cee2d8"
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


def live_policy_native_controls(m, gate, material):
    """Invented policy files/tree, original exact Git/material parser; delegate is a sentinel."""
    base_environment = {"GITHUB_JOB": "calibration", "GITHUB_EVENT_NAME": "push",
                        "GITHUB_REPOSITORY": "strmt7/FlitzFS", "GITHUB_REF": "refs/heads/main"}
    if not m.ordinary_live_policy(base_environment):
        raise AssertionError("ordinary live policy context")
    refused = 0
    for key, value in (("GITHUB_JOB", "automatic-shard0"), ("GITHUB_EVENT_NAME", "workflow_dispatch"),
                       ("GITHUB_REPOSITORY", "fixture/foreign"), ("GITHUB_REF", "refs/heads/foreign")):
        if m.ordinary_live_policy({**base_environment, key: value}):
            raise AssertionError("nonordinary route policy admitted")
        refused += 1
    route_body = b'{"fixture-route":1}\n'
    static_body = b'{"fixture-enrollment":1}\n'
    with tempfile.TemporaryDirectory(prefix="flitz-live-policy-fixture-") as directory:
        source = Path(directory).resolve(strict=True)
        ci = source / "tools/ci"
        ci.mkdir(parents=True)
        path = ci / "clang_public_push_route_policy.json"
        path.write_bytes(route_body)
        state = m.read_current_route_policy(source)
        m.rejoin_current_route_policy(source, state)
        if state["body"] != route_body or state["sha256"] != hashlib.sha256(route_body).hexdigest():
            raise AssertionError("live bounded role")
        calls = []

        def delegate(*values, require_automatic):
            if not require_automatic:
                raise AssertionError("live delegation flag")
            calls.append(values)
            return "fixture-delegate-accepted"

        role = types.SimpleNamespace(classify=delegate)
        adapter = m.live_policy_route(material, role, gate, state)

        def native_tree(route_bytes, route_mode="100644", route_name="clang_public_push_route_policy.json"):
            leaves = {
                "tools/ci/" + route_name: (route_mode, "blob", material.native("blob", route_bytes)),
                "tools/ci/clang_fs_l0_material_enrollment.json": (
                    "100644", "blob", material.native("blob", static_body)),
            }
            ci_tree = material.canonical_tree([(name.rpartition("/")[2].encode("ascii"), mode, oid)
                                               for name, (mode, _, oid) in leaves.items()])
            tools_tree = material.canonical_tree([(b"ci", "040000", ci_tree)])
            root_tree = material.canonical_tree([(b"tools", "040000", tools_tree)])
            rows = {**leaves, "tools": ("040000", "tree", tools_tree),
                    "tools/ci": ("040000", "tree", ci_tree)}
            raw = b"".join((mode + " " + kind + " " + oid + "\t" + name + "\0").encode("ascii")
                           for name, (mode, kind, oid) in sorted(rows.items()))
            return root_tree, raw

        def commit(tree, parent=None, label=b"fixture"):
            return (b"tree " + tree.encode("ascii") + b"\n"
                    + (b"parent " + parent.encode("ascii") + b"\n" if parent is not None else b"")
                    + b"author Fixture <fixture@example.invalid> 1 +0000\n"
                    + b"committer Fixture <fixture@example.invalid> 1 +0000\n\n" + label + b"\n")

        tree, native = native_tree(route_body)
        previous = commit(tree, label=b"prior")
        before = gate.native_commit(previous)
        current = commit(tree, before)
        head = gate.native_commit(current)
        argv = (current, previous, head, before, b"tools/ci/clang_public_push_route_policy.json\0",
                native, native, static_body, route_body, material, gate)
        if adapter.classify(*argv, require_automatic=True) != "fixture-delegate-accepted" or calls != [argv]:
            raise AssertionError("native policy delegation")

        def altered(index, value):
            result = list(argv)
            result[index] = value
            return tuple(result)

        def bad(values, reason, automatic=True):
            nonlocal refused
            try:
                adapter.classify(*values, require_automatic=automatic)
            except gate.PushHold as error:
                if error.reason != reason:
                    raise AssertionError((error.reason, reason)) from error
                refused += 1
            else:
                raise AssertionError("native policy refusal admitted")

        bad(argv, "route-policy", False)
        bad(altered(9, object()), "route-policy")
        bad(altered(10, object()), "route-policy")
        bad(altered(8, b"foreign"), "route-policy")
        bad(altered(7, b"foreign"), "route-policy")
        bad(altered(2, "0" * 40), "commit-identity")
        foreign_prior = commit(tree, label=b"other prior")
        changed = list(argv)
        changed[1] = foreign_prior
        changed[3] = gate.native_commit(foreign_prior)
        bad(tuple(changed), "commit-parent")
        bad(altered(5, native + b"x"), "route-native")
        for changed_tree, changed_native in (
            native_tree(b"foreign route"),
            native_tree(route_body, "100755"),
            native_tree(route_body, route_name="foreign.json"),
        ):
            changed_commit = commit(changed_tree, before)
            changed = list(argv)
            changed[0] = changed_commit
            changed[2] = gate.native_commit(changed_commit)
            changed[5] = changed_native
            bad(tuple(changed), "route-policy")
        role.classify = lambda *values, **kwargs: "foreign"
        bad(argv, "route-policy")
        if calls != [argv]:
            raise AssertionError("refused route delegated")

        def bad_file(action):
            nonlocal refused
            refuse(action)
            refused += 1

        path.write_bytes(b"fixture policy changed")
        bad_file(lambda: m.rejoin_current_route_policy(source, state))
        prior = ci / "fixture-prior-owned"
        path.rename(prior)
        path.write_bytes(route_body)
        bad_file(lambda: m.rejoin_current_route_policy(source, state))
        alias = ci / "fixture-alias"
        os.link(path, alias)
        bad_file(lambda: m.read_current_route_policy(source))
        alias.unlink()
        path.unlink()
        path.symlink_to(prior)
        bad_file(lambda: m.read_current_route_policy(source))
        path.unlink()
        path.write_bytes(route_body)
        path.chmod(0o664)
        bad_file(lambda: m.read_current_route_policy(source))
    if refused != 21:
        raise AssertionError("live policy control census")
    print("CLANG_FS_LIVE_NATIVE_POLICY_SYNTHETIC positives=3 refused=21 delegate=FIXTURE supplier=NO compiler=NO")



def main():
    if len(sys.argv) not in (3, 6):
        raise ValueError("runner and report exact roles, optional ordinary native-policy fixture")
    m = load(sys.argv[1], RUNNER_BYTES, RUNNER_SHA, "flitz_calibration_test_runner")
    report = load(sys.argv[2], REPORT_BYTES, REPORT_SHA, "flitz_calibration_test_report")
    # Pure argument construction only. GH 2.108.0 marks signer-repo and
    # signer-workflow mutually exclusive; the full workflow identity pins both.
    gh = Path("/calibration/gh")
    asset = Path("/calibration/" + m.LLVM_NAME)
    bundle = Path("/calibration/" + m.LLVM_NAME + ".jsonl")
    expected = [gh, "attestation", "verify", asset, "--repo", "llvm/llvm-project",
                "--signer-workflow", "llvm/llvm-project/.github/workflows/release-binaries.yml",
                "--source-ref", "refs/tags/llvmorg-23.1.8", "--source-digest", m.LLVM_COMMIT,
                "--signer-digest", m.LLVM_COMMIT, "--deny-self-hosted-runners",
                "--predicate-type", "https://slsa.dev/provenance/v1", "--format", "json"]
    if m.attestation_args(gh, asset) != expected:
        raise AssertionError("exact online publisher argv")
    if m.attestation_args(gh, asset, bundle) != expected + ["--bundle", str(bundle)]:
        raise AssertionError("exact bundle publisher argv")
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
    # Exact public diagnostic vocabulary remains value-free for every known
    # phase, every local guard and a foreign exception carrying opaque text.
    prefix = "CLANG_CALIBRATION_R6 state=HOLD repository_coverage=UNASSESSED phase="
    phases = (
        "runtime", "host-context", "run-identity", "owned-paths", "disk-admission", "provider-context",
        "private-stage", "reviewed-source", "stock-admission", "gh-download", "llvm-bundle-download",
        "llvm-download", "gh-extract", "gh-version", "attestation-online", "attestation-bundle",
        "verified-inputs", "llvm-extract", "llvm-inventory", "actor-identity", "clang-c-version",
        "clang-cxx-version", "case-0-run", "case-0-report", "case-1-run", "case-1-report",
        "case-2-run", "case-2-report", "case-3-run", "case-3-report", "case-4-run", "case-4-report",
        "case-5-run", "case-5-report", "reconciliation",
        "final-custody", "private-receipt",
    )
    if set(phases) != m.PHASES or len(phases) != 37 or len(m.HOLD_LABELS) != 68:
        raise AssertionError("diagnostic vocabulary census")
    secret = "OPAQUE-SECRET-LIKE-SYNTHETIC"
    diagnostics = 0
    for phase in phases:
        if m.hold_marker(phase, m.CalibrationHold("known case process")) != prefix + phase + " reason=known-case-process":
            raise AssertionError("fixed phase projection")
        diagnostics += 1
    for label in sorted(m.HOLD_LABELS):
        value = m.hold_marker("runtime", m.CalibrationHold(label))
        expected = label.lower().replace(" ", "-").replace("/", "-")
        if value != prefix + "runtime reason=" + expected or not all(c in "abcdefghijklmnopqrstuvwxyz0123456789-" for c in expected):
            raise AssertionError("fixed local guard projection")
        diagnostics += 1
    class NoString(Exception):
        def __str__(self):
            raise AssertionError("untrusted exception text was rendered")
    foreign = (
        (m.CalibrationHold(secret), "contract-hold"),
        (m.CalibrationHold([secret]), "contract-hold"),
        (m.CalibrationHold("host field", secret), "contract-hold"),
        (TimeoutError(secret), "timeout"),
        (subprocess.TimeoutExpired(secret, 1), "timeout"),
        (PermissionError(secret), "permission"),
        (OSError(secret), "os-error"),
        (MemoryError(secret), "memory"),
        (ValueError(secret), "shape-or-stock-guard"),
        (RuntimeError(secret), "runtime-or-stock-guard"),
        (NoString(secret), "unexpected"),
    )
    for error, reason in foreign:
        observed = m.hold_marker(secret, error)
        if observed != prefix + "unclassified reason=" + reason or secret in observed:
            raise AssertionError("foreign diagnostic escaped fixed vocabulary")
        diagnostics += 1
    if diagnostics != 116:
        raise AssertionError("diagnostic control census")
    joined = raw_case(True)
    physical(joined)["region"]["startColumn"] = 12
    jraw = encode(joined)
    known_line = b"/calibration/known.c:3:12: warning: synthetic-only [core.NullDereference]\n"
    aliases = {str(source):str(source),"/calibration/alias.c":str(source)}
    observed = m.textminimal_join(jraw, report, banner, b"", known_line, aliases)
    if observed["warning_headers"] != 1 or observed["presentation"] != "NO_CARET_SUMMARY":
        raise AssertionError("fabricated warning header equality")
    if m.textminimal_join(encode(clean), report, banner, b"", b"", aliases)["warning_headers"] != 0:
        raise AssertionError("fabricated negative report equality")
    if m.textminimal_join(jraw, report, banner, b"", known_line.replace(b"known.c",b"alias.c"), aliases) != dict(observed, stderr=report.identity(known_line.replace(b"known.c",b"alias.c"))):
        raise AssertionError("fabricated exact dependency alias")
    bad_text = (b"", known_line+known_line, known_line+b"1 warning generated.\n",
                known_line+b"  3 | excerpt\n", known_line+b"\n",
                known_line.replace(b"3:12",b"4:12"), known_line.replace(b"3:12",b"3:13"),
                known_line.replace(b"core.NullDereference",b"other.Rule"),
                known_line.replace(b"synthetic-only",b"short-description differs"),
                known_line.replace(b"warning:",b"note:"), known_line.replace(b"warning:",b"error:"),
                known_line.replace(b"known.c",b"foreign.c"), known_line[:-1],
                b"\x1b[31m"+known_line, b"\xff\n")
    for value in bad_text:
        refuse(lambda value=value: m.textminimal_join(jraw,report,banner,b"",value,aliases))
    refuse(lambda:m.textminimal_join(jraw,report,banner,b"other stream",known_line,aliases))
    refuse(lambda:m.textminimal_join(encode(clean),report,banner,b"",known_line,aliases))
    refuse(lambda:m.textminimal_join(encode(positive),report,banner,b"",known_line,aliases))
    if len(bad_text)+3 != 18:
        raise AssertionError("textminimal control census")
    nested_main = "/calibration/nested-known.cpp"
    nested_outer = "/calibration/nested-known-outer.hpp"
    nested_inner = "/calibration/nested-known-inner.hpp"
    nested_source = Path(nested_main)
    material = m.known_material(nested_source.parent,nested_source.name,m.CASES[4][1])
    context = m.include_context(nested_main,material,set(material),[])
    alias = {p:p for p in material}
    nested = raw_case(True)
    nested_uri = "file://"+nested_inner
    physical(nested)["artifactLocation"]["uri"] = nested_uri
    physical(nested)["region"]["startColumn"] = 12
    nested["runs"][0]["artifacts"][0]["location"]["uri"] = nested_uri
    nr = encode(nested)
    head1 = ("In file included from "+nested_main+":1:\n").encode()
    head2 = ("In file included from "+nested_outer+":1:\n").encode()
    warning = (nested_inner+":3:12: warning: synthetic-only [core.NullDereference]\n").encode()
    correct = head1+head2+warning
    observed_nested = m.textminimal_join(nr,report,banner,b"",correct,alias,context)
    if (observed_nested["warning_headers"],observed_nested["include_context_frames"],
        observed_nested["include_context_chains"],observed_nested["reused_include_context"]) != (1,2,1,0):
        raise AssertionError("exact nested include context")
    if m.case_result(nr,report,banner,nested_source,True,material)["findings"]!=1:
        raise AssertionError("nested known geometry")
    blank = m.textminimal_join(encode(clean),report,banner,b"",b"",alias,context)
    if blank["warning_headers"] or blank["include_context_frames"]:
        raise AssertionError("negative nested context")
    duplicate = copy.deepcopy(nested)
    duplicate["runs"][0]["results"].append(copy.deepcopy(duplicate["runs"][0]["results"][0]))
    again = m.textminimal_join(encode(duplicate),report,banner,b"",correct+warning,alias,context)
    if (again["warning_headers"],again["include_context_frames"],again["reused_include_context"]) != (2,2,1):
        raise AssertionError("exact repeated context")
    rejected = (
        warning,head1+warning,head2+head1+warning,head1+head2,correct+head1,
        correct.replace(b":1:\n",b":2:\n",1),
        correct.replace(b"nested-known-outer.hpp:1:",b"foreign.hpp:1:"),
        correct.replace(b"synthetic-only",b"distinct verbose message"),
        correct+b"1 warning generated.\n",
        correct.replace(b"In file included from",b"In included file",1),
        head1+head2+head2+warning,
    )
    for value in rejected:
        refuse(lambda value=value:m.textminimal_join(nr,report,banner,b"",value,alias,context))
    refuse(lambda:m.textminimal_join(nr,report,banner,b"",correct,alias))
    refuse(lambda:m.textminimal_join(encode(clean),report,banner,b"",correct,alias,context))
    bad = dict(material);bad[nested_main] = b"#include MACRO\n"
    refuse(lambda:m.textminimal_join(nr,report,banner,b"",correct,alias,m.include_context(nested_main,bad,set(bad),[])))
    ambiguous = set(material)|{"/other/nested-known-outer.hpp"}
    refuse(lambda:m.textminimal_join(nr,report,banner,b"",correct,alias,m.include_context(nested_main,material,ambiguous,["/other"])))
    refuse(lambda:m.case_result(nr,report,banner,nested_source,True,{}))
    if len(rejected)+5 != 16:
        raise AssertionError("nested include control census")
    print("CLANG_CALIBRATION_SHAPE_R6 fake_subjects=2 fake_reports=3 refused=29 diagnostic_controls=116 attestation_argv=2 execution=NO coverage=UNASSESSED")
    print("CLANG_TEXTMINIMAL_SYNTHETIC_R6 matched=3 refused=18 warning_preserved=YES summary_disabled=YES nested_matched=4 nested_refused=16 compiler=NO analysis=NO")


    if len(sys.argv) == 6:
        gate = load(sys.argv[3], *m.PUSH_GATE, "flitz_live_policy_test_gate")
        route = load(sys.argv[4], *m.PUSH_ROUTE, "flitz_live_policy_test_route")
        material = load(sys.argv[5], *m.PUSH_MATERIAL, "flitz_live_policy_test_material")
        if not callable(route.classify):
            raise AssertionError("exact route classifier")
        live_policy_native_controls(m, gate, material)


if __name__ == "__main__":
    main()
