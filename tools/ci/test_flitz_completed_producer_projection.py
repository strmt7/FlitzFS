"""Fixed original inert controls for the common completed-producer adapter."""

import copy
import unittest

from tools.ci import flitz_automatic_scoped_sarif as G
from tools.ci import flitz_completed_producer_projection as P


def material(path, raw, width, classification):
    return {
        "classification": classification,
        "mode": None if classification == "GENERATED" else "100644",
        "native": None if classification == "GENERATED" else P.native(raw, width),
        "canonical": None if classification == "GENERATED" else P.identity(raw),
        "checkout": P.identity(raw),
    }


def fixture(profile, index, prefix="/fixed"):
    width = P.PROFILES[profile][0]
    source_root = prefix + "/source"
    build = source_root + "/build-portable" if profile == P.ZIP else source_root
    reports = prefix + "/reports"
    llvm = prefix + "/llvm"
    roots = {"source": source_root, "build": build, "reports": reports, "llvm": llvm}
    compilers = {"cxx": llvm + "/bin/clang++"}
    if profile == P.ZIP:
        compilers["c"] = llvm + "/bin/clang"
        # Invented vendor/owned-excluded roles exercise the full producer
        # denominator without representing any actual repository graph.
        source = f"third_party/vendor/unit{index:02d}.c" if index < 8 else f"src/unit{index:02d}.cpp"
        choices = {
            source: "TRACKED_THIRD_PARTY"
            if index < 7
            else "ORIGINAL_OUTSIDE_SCOPE"
            if index == 7
            else "ORIGINAL_IN_SCOPE",
            "include/flitz/shared.hpp": "ORIGINAL_IN_SCOPE",
            "third_party/vendor/header.h": "TRACKED_THIRD_PARTY",
            "build-portable/generated.h": "GENERATED",
        }
        report = reports + f"/unit-{index:05d}.sarif"
        target = "vendor" if index < 8 else "original"
        compiler = compilers["c"] if index < 8 else compilers["cxx"]
        middle = ["-O2", "-I", source_root + "/include", "-iquote", build, "-DVALUE=2"]
    else:
        source = sorted(G.RAM_DEPENDENCIES)[index]
        choices = {path: "ORIGINAL_IN_SCOPE" for path in G.RAM_DEPENDENCIES[source]}
        report = reports + f"/flitz_ram_unit_{index:04d}/report.sarif"
        target = "ram-direct-cpu-selected"
        compiler = compilers["cxx"]
        middle = [*P.RAM_BASIS, "-fno-caret-diagnostics"]
    raw_bodies = {path: b"alpha\nbeta\n" for path in choices}
    authority = {path: material(path, raw_bodies[path], width, kind) for path, kind in choices.items()}
    row = {
        "source": source_root + "/" + source,
        "target": target,
        "directory": build,
        "report": report,
        "argv": [compiler, *middle, *P.SUFFIX, "-o", report, source_root + "/" + source],
    }
    external = "/usr/include/fixed.h"
    dep_roles = {
        source_root + "/" + path: {
            "kind": "project_selected" if path == source else "project_other",
            "identity": P.identity(raw),
        }
        for path, raw in raw_bodies.items()
    }
    dep_roles[external] = {"kind": "system", "identity": P.identity(b"external\n")}
    receipt = {
        "state": "LEXICAL_AND_PHYSICAL_RECEIPT_JOIN_ONLY",
        "source": row["source"],
        "cwd": row["directory"],
        "raw": P.identity(b"fixed deps"),
        "occurrences": len(dep_roles),
        "unique_requested": len(dep_roles),
        "unique_physical": len(dep_roles),
        "roles": dep_roles,
        "repository_coverage": "UNASSESSED",
    }
    # Two equal findings must remain two, and an external location remains in
    # the complete producer census. A vendor-origin finding is also excluded.
    public = "include/flitz/shared.hpp" if profile == P.ZIP else source
    targets = [source_root + "/" + public, source_root + "/" + public, external]
    if profile == P.ZIP and index < 8:
        targets.append(row["source"])
    artifacts = sorted(set(targets))
    positions = {path: i for i, path in enumerate(artifacts)}
    counts = dict.fromkeys((*P.PROJECT_KINDS, *P.EXTERNAL_KINDS), 0)
    result = []
    for path in targets:
        counts[dep_roles[path]["kind"]] += 1
        result.append(
            {
                "ruleId": "core.Fixed",
                "ruleIndex": 0,
                "level": "warning",
                "message": {"text": "synthetic input"},
                "partialFingerprints": {"clang/issueHash/v1": "fixed"},
                "locations": [
                    {
                        "physicalLocation": {
                            "artifactLocation": {"uri": "file://" + path, "index": positions[path]},
                            "region": {"startLine": 1, "startColumn": 2, "endColumn": 2},
                        }
                    }
                ],
            }
        )
    doc = {
        "$schema": "https://docs.oasis-open.org/sarif/sarif/v2.1.0/cos02/schemas/sarif-schema-2.1.0.json",
        "version": "2.1.0",
        "runs": [
            {
                "tool": {
                    "driver": {
                        "name": "clang",
                        "fullName": "clang static analyzer",
                        "language": "en-US",
                        "version": "clang version 23.1.8",
                        "informationUri": "https://clang.llvm.org/docs/UsersManual.html",
                        "rules": [
                            {"id": "core.Fixed", "name": "core.Fixed", "defaultConfiguration": {"enabled": True}}
                        ],
                    }
                },
                "results": result,
                "artifacts": [
                    {
                        "location": {"uri": "file://" + path, "index": positions[path]},
                        "length": dep_roles[path]["identity"]["bytes"],
                        "roles": ["resultFile"],
                        "mimeType": "text/plain",
                    }
                    for path in artifacts
                ],
                "columnKind": "unicodeCodePoints",
            }
        ],
    }
    raw = P.canonical(doc)
    joined = {
        "state": "OBSERVED_PRODUCER_LOCATION_JOIN",
        "repository_coverage": "UNASSESSED",
        "producer_observed_findings": len(result),
        "rules": 1,
        "artifacts": len(artifacts),
        "physical_locations": len(result),
        "index_order_conflicts": 0,
        "primary_counts": counts,
        "raw": P.identity(raw),
    }
    return {
        "profile": profile,
        "index": index,
        "row": row,
        "roots": roots,
        "compilers": compilers,
        "raw": raw,
        "receipt": receipt,
        "joined": joined,
        "terminal": {"dependency": True, "analyzer": True, "report_repeat": True},
        "authority": authority,
    }, raw_bodies


def project(f):
    return P.project_unit(**f)


def complete(profile, prefix="/fixed"):
    projections, bodies = [], {}
    for i in range(P.PROFILES[profile][1]):
        f, raw = fixture(profile, i, prefix)
        projected = project(f)
        projections.append(projected)
        for route in projected["unit"]["routes"]:
            bodies[route["path"]] = raw[route["path"]]
    return projections, bodies


def context(profile, head="a", run="7"):
    width = P.PROFILES[profile][0]
    return {
        "repository": "strmt7/FlitzZip" if profile == P.ZIP else "strmt7/FlitzRAM",
        "profile": profile,
        "head": head * width,
        "tree": "b" * width,
        "run": run,
        "material_sha256": "c" * 64,
        "policy_sha256": "d" * 64,
        "clang_version": "23.1.8",
    }


def reencode(f, edit):
    doc = P.closed_json(f["raw"])
    edit(doc)
    f["raw"] = P.canonical(doc)
    f["joined"]["raw"] = P.identity(f["raw"])


class TestCompletedProjection(unittest.TestCase):
    def test_complete_zip_mixed_denominator_and_multiplicity(self):
        projected, bodies = complete(P.ZIP)
        units, pins, routed = P.finish(P.ZIP, projected, bodies)
        category, doc = G.build(context(P.ZIP), units, pins, routed)
        props = doc["runs"][0]["properties"]
        self.assertEqual(
            (
                props["selectedUnitCount"],
                props["producerFindings"],
                props["firstPartyResults"],
                props["outsideSelectedFirstPartyScope"],
            ),
            (17, 59, 34, 25),
        )
        self.assertEqual(len(pins), 10)
        self.assertEqual(
            P.source_counts(P.ZIP, projected),
            {"ORIGINAL_IN_SCOPE": 9, "ORIGINAL_OUTSIDE_SCOPE": 1, "TRACKED_THIRD_PARTY": 7, "GENERATED": 0},
        )
        self.assertEqual(doc["runs"][0]["results"][0]["ruleId"], "core.Fixed")
        self.assertEqual(doc["runs"][0]["results"][1]["ruleId"], "core.Fixed")
        self.assertTrue(category.startswith(G.CATEGORY_PREFIX))
        self.assertEqual(props["repositoryCoverage"], "UNASSESSED")

    def test_complete_ram_exact_seven_twelve_native(self):
        projected, bodies = complete(P.RAM)
        units, pins, routed = P.finish(P.RAM, projected, bodies)
        category, doc = G.build(context(P.RAM), units, pins, routed)
        props = doc["runs"][0]["properties"]
        self.assertEqual(
            (
                props["selectedUnitCount"],
                props["producerFindings"],
                props["firstPartyResults"],
                props["outsideSelectedFirstPartyScope"],
                len(pins),
            ),
            (7, 21, 14, 7, 12),
        )
        self.assertTrue(all(len(pin["native"]) == 64 for pin in pins.values()))
        self.assertEqual(
            P.source_counts(P.RAM, projected),
            {"ORIGINAL_IN_SCOPE": 7, "ORIGINAL_OUTSIDE_SCOPE": 0, "TRACKED_THIRD_PARTY": 0, "GENERATED": 0},
        )
        self.assertTrue(category.startswith(G.CATEGORY_PREFIX))

    def test_semantic_basis_not_run_or_workspace(self):
        a, raw_a = complete(P.ZIP, "/fixed")
        b, raw_b = complete(P.ZIP, "/other")
        x, _ = G.build(context(P.ZIP), *P.finish(P.ZIP, a, raw_a))
        y, _ = G.build(context(P.ZIP, "e", "8"), *P.finish(P.ZIP, b, raw_b))
        self.assertEqual(x, y)
        f, _ = fixture(P.ZIP, 9)
        f["row"]["argv"][1] = "-O3"
        self.assertNotEqual(project(f)["unit"]["basis_sha256"], a[9]["unit"]["basis_sha256"])
        f, _ = fixture(P.RAM, 0)
        f["row"]["argv"][1] = "-std=c++23"
        with self.assertRaisesRegex(ValueError, "RAM_COMMAND"):
            project(f)

    def test_rights_unknown_and_exact_checkout(self):
        f, _ = fixture(P.ZIP, 9)
        del f["authority"]["third_party/vendor/header.h"]
        with self.assertRaisesRegex(ValueError, "RIGHTS_UNKNOWN"):
            project(f)
        f, _ = fixture(P.ZIP, 9)
        f["authority"]["include/flitz/shared.hpp"]["canonical"]["sha256"] = "0" * 64
        with self.assertRaisesRegex(ValueError, "CHECKOUT_NATIVE_EQUALITY"):
            project(f)
        f, _ = fixture(P.ZIP, 9)
        f["authority"]["include/flitz/shared.hpp"]["checkout"]["sha256"] = "0" * 64
        f["authority"]["include/flitz/shared.hpp"]["canonical"]["sha256"] = "0" * 64
        with self.assertRaisesRegex(ValueError, "DEPENDENCY_MATERIAL"):
            project(f)

    def test_direct_and_join_refusals(self):
        for key in ("dependency", "analyzer", "report_repeat"):
            f, _ = fixture(P.RAM, 0)
            f["terminal"][key] = False
            with self.assertRaisesRegex(ValueError, "TERMINAL"):
                project(f)
        for key, value in (("state", "HOLD_INDEX_ORDER_DISAGREEMENT"), ("index_order_conflicts", 1)):
            f, _ = fixture(P.ZIP, 0)
            f["joined"][key] = value
            with self.assertRaisesRegex(ValueError, "JOIN"):
                project(f)
        f, _ = fixture(P.ZIP, 0)
        f["raw"] += b" "
        with self.assertRaisesRegex(ValueError, "REPORT_IDENTITY"):
            project(f)
        f, _ = fixture(P.ZIP, 0)
        f["joined"]["primary_counts"]["system"] = 2
        with self.assertRaisesRegex(ValueError, "PRIMARY_COUNTS"):
            project(f)

    def test_explicit_report_columns_and_exact_index(self):
        f, _ = fixture(P.ZIP, 0)
        reencode(f, lambda doc: doc["runs"][0].update(columnKind="utf16CodeUnits"))
        with self.assertRaisesRegex(ValueError, "REPORT"):
            project(f)
        f, _ = fixture(P.RAM, 0)
        f["index"] = 1
        with self.assertRaisesRegex(ValueError, "REPORT_ROLE"):
            project(f)
        f, _ = fixture(P.ZIP, 9)

        # The public header sorts after the external system path? Choose the
        # opposite exact index instead of relying on that lexical relation.
        def opposite(doc):
            row = doc["runs"][0]["results"][0]["locations"][0]["physicalLocation"]["artifactLocation"]
            row["index"] = (row["index"] + 1) % len(doc["runs"][0]["artifacts"])

        reencode(f, opposite)
        with self.assertRaisesRegex(ValueError, "LOCATION"):
            project(f)

    def test_bounded_json_and_uri(self):
        for raw in (
            b'{"x":0,"x":1}',
            b'{"a":1e9999}',
            b'{"a":' + b"[" * 129 + b"0" + b"]" * 129 + b"}",
            b" " * (P.MAX_REPORT + 1),
        ):
            with self.assertRaises(ValueError):
                P.closed_json(raw)
        for value in ("file://other/fixed", "file:///a/../b", "file:///a/%62", "file:///a//b"):
            with self.assertRaises(ValueError):
                P.artifact_uri(value)
        self.assertEqual(P.artifact_uri("file:///fixed/a%20b"), "/fixed/a b")

    def test_complete_scope_and_routed_body_custody(self):
        projected, bodies = complete(P.RAM)
        with self.assertRaisesRegex(ValueError, "COMPLETE_SCOPE"):
            P.finish(P.RAM, projected[:-1], bodies)
        with self.assertRaisesRegex(ValueError, "UNIT"):
            P.finish(P.RAM, projected[::-1], bodies)
        duplicate = copy.deepcopy(projected)
        duplicate[1]["unit"]["source"] = duplicate[0]["unit"]["source"]
        duplicate[1]["unit"]["target"] = duplicate[0]["unit"]["target"]
        with self.assertRaisesRegex(ValueError, "UNIT_DUPLICATE"):
            P.finish(P.RAM, duplicate, bodies)
        bad = dict(bodies)
        bad[next(iter(bad))] += b"!"
        with self.assertRaisesRegex(ValueError, "BODY_IDENTITY"):
            P.finish(P.RAM, projected, bad)
        bad = dict(bodies)
        del bad[next(iter(bad))]
        with self.assertRaisesRegex(ValueError, "BODY_ROSTER"):
            P.finish(P.RAM, projected, bad)
        bad = copy.deepcopy(projected)
        shared = next(iter(set(bad[0]["pins"]) & set(bad[1]["pins"])))
        bad[1]["pins"][shared]["native"] = "0" * 64
        with self.assertRaisesRegex(ValueError, "PIN_CONFLICT"):
            P.finish(P.RAM, bad, bodies)

    def test_no_truncated_finding_cap_or_report_total(self):
        projected, bodies = complete(P.ZIP)
        bad = copy.deepcopy(projected)
        for item in bad:
            item["report_bytes"] = P.MAX_REPORT
        with self.assertRaisesRegex(ValueError, "REPORT_TOTAL"):
            P.finish(P.ZIP, bad, bodies)
        bad = copy.deepcopy(projected)
        row = bad[0]["unit"]["routes"][0]
        bad[0]["unit"]["routes"] = [dict(row) for _ in range(P.MAX_FINDINGS)]
        bad[0]["unit"]["producer_findings"] = P.MAX_FINDINGS + bad[0]["unit"]["outside_scope"]
        with self.assertRaisesRegex(ValueError, "FINDING_CAP"):
            P.finish(P.ZIP, bad, bodies)

    def test_primitive_before_custom_comparison(self):
        class Tripwire:
            def __eq__(self, _):
                raise AssertionError("comparison executed")

        with self.assertRaisesRegex(ValueError, "NATIVE"):
            P.native(b"fixed", Tripwire())
        f, _ = fixture(P.RAM, 0)
        f["joined"]["state"] = Tripwire()
        with self.assertRaisesRegex(ValueError, "JOIN"):
            project(f)
        f, _ = fixture(P.ZIP, 0)
        f["terminal"]["analyzer"] = Tripwire()
        with self.assertRaisesRegex(ValueError, "TERMINAL"):
            project(f)
        f, _ = fixture(P.ZIP, 0)
        f["authority"][next(iter(f["authority"]))]["classification"] = Tripwire()
        with self.assertRaisesRegex(ValueError, "RIGHTS"):
            project(f)


if __name__ == "__main__":
    unittest.main()
