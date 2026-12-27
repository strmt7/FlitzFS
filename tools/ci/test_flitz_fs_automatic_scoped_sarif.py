"""Original synthetic FS adapter controls; no analyzer, process, network or upload."""

import copy
import hashlib
import unittest
from pathlib import Path

from tools.ci import clang_compile_admission as guard
from tools.ci import clang_l0_dependency_report as geo
from tools.ci import clang_public_push_gate as gate
from tools.ci import clang_public_push_route as route_gate
from tools.ci import clang_sarif_observation as base
from tools.ci import flitz_automatic_scoped_sarif as common
from tools.ci import flitz_selected_sarif as candidate

HEAD, BEFORE, TREE, RUN = "1" * 40, "2" * 40, "3" * 40, "1234"
BANNER = "clang version 23.1.8"
BODY = b"int x;\n"
NAMES = (
    "src/native_security.cpp",
    "tests/test_block_iscsi_controlled_authority_v1.cpp",
    "third_party/blake3/c/blake3.c",
)
TARGETS = ("flitzfs_core", "flitzfs_block_iscsi_controlled_authority_tests", "flitzfs_blake3")
INDICES = (2, 4, 9)
RULE = "deadcode.DeadStores"


def pin(raw):
    return {"bytes": len(raw), "sha256": hashlib.sha256(raw).hexdigest()}


def known(**extra):
    return {
        "rc": 0,
        "reason": "natural",
        "retired": True,
        "pidfdObservation": True,
        "knownDirectClose": True,
        "descendants": "UNASSESSED",
        **extra,
    }


def report(absolute, count, column_kind="unicodeCodePoints"):
    findings = [
        {
            "ruleIndex": 0,
            "ruleId": RULE,
            "level": "warning",
            "message": {"text": "PRIVATE_SYNTHETIC_PRODUCER_MESSAGE"},
            "partialFingerprints": {"clang/issueHash/v1": "opaque"},
            "locations": [
                {
                    "physicalLocation": {
                        "artifactLocation": {"uri": "file://" + absolute},
                        "region": {"startLine": 1, "startColumn": 1},
                    }
                }
            ],
        }
        for _ in range(count)
    ]
    doc = {
        "$schema": base.SCHEMA,
        "version": "2.1.0",
        "runs": [
            {
                "columnKind": column_kind,
                "artifacts": [],
                "results": findings,
                "tool": {
                    "driver": {
                        "name": "clang",
                        "fullName": "clang static analyzer",
                        "language": "en-US",
                        "version": BANNER,
                        "informationUri": "https://clang.llvm.org/docs/UsersManual.html",
                        "rules": [{"id": RULE, "name": RULE, "defaultConfiguration": {"enabled": True}}]
                        if count
                        else [],
                    }
                },
            }
        ],
    }
    return candidate.canonical_json(doc)


class Fixture:
    def __init__(self, root="/fixture-a", macro="-DVALUE=1"):
        self.source = Path(root) / "configure/source"
        self.configure = self.source.parent
        self.work = Path(root) / "analysis"
        self.files = {}
        self.initial = {name: BODY for name in NAMES}
        self.binding = {
            "manifest": pin(b"manifest"),
            "policy": pin(b"policy"),
            "initial": pin(b"initial"),
            "configuration": pin(b"config"),
            "tree": TREE,
        }
        oid = candidate.source_native(BODY, 40)
        census = [[name, "potential-TU", len(BODY), oid] for name in NAMES]
        self.policy = {
            "sourceCommit": HEAD,
            "sourceTree": TREE,
            "sourceCensus": census,
            "material": [[name, len(BODY), pin(BODY)["sha256"], oid] for name in NAMES],
            "includes": ["include"],
        }
        self.rows = [None] * 166
        compiler = {"c": "/tool/clang", "cxx": "/tool/clang++"}
        self.config = {
            "compiler": compiler,
            "configuration_capture": {
                "configuration": {
                    "admission": {
                        "state": "ADMISSION_CONSISTENCY_ONLY_NO_EXECUTION",
                        "selected_units": 166,
                        "rows": self.rows,
                    }
                }
            },
        }
        units, routes = [], []
        for ordinal, (index, name, target, count) in enumerate(zip(INDICES, NAMES, TARGETS, (2, 0, 1), strict=True)):
            absolute = str(self.source / name)
            output = str(self.configure / "reports" / f"unit-{index:05d}.sarif")
            dep = str(self.work / f"unit-{index:05d}.d")
            directory = str(self.source / "build-portable")
            obj = directory + f"/CMakeFiles/{target}.dir/{name}.o"
            language = "c" if name.endswith(".c") else "cxx"
            prefix = [
                compiler[language],
                "-O2",
                macro,
                "-I",
                str(self.source / "include"),
                "-std=c17" if language == "c" else "-std=c++20",
            ]
            suffix = ["--analyze", "-Xanalyzer", "-analyzer-output=sarif", "-o", output, absolute]
            self.rows[index] = {
                "source": absolute,
                "target": target,
                "object": obj,
                "directory": directory,
                "report": output,
                "argv": prefix + suffix,
            }
            raw = report(absolute, count)
            self.files[Path(output)] = raw
            self.files[Path(absolute)] = BODY
            units.append(
                {
                    "index": index,
                    "target": target,
                    "source": absolute,
                    "object": obj,
                    "state": "OBSERVED",
                    "producer_findings": count,
                    "dependency_command": known(
                        argv=prefix + ["-M", "-MF", dep, "-MT", f"flitz_clang_unit_{index:04d}", absolute],
                        cwd=directory,
                        label=f"unit-{index:05d}-dependency",
                    ),
                    "analyzer_command": known(
                        argv=prefix + ["-fno-caret-diagnostics"] + suffix,
                        cwd=directory,
                        label=f"unit-{index:05d}-analyze",
                    ),
                    "geometry": {"state": "OBSERVED_PRODUCER_LOCATION_JOIN"},
                    "textminimal": {"state": "OBSERVED_TEXTMINIMAL_SARIF_JOIN", "warning_headers": count},
                    "dependencies": {"roles": {absolute: {"kind": "project", "identity": pin(BODY)}}},
                    "report": pin(raw),
                    "base_report": base.report(raw, BANNER),
                }
            )
            kept = count if ordinal < 2 else 0
            routes.append(
                {
                    "unit": index,
                    "state": "OBSERVED_TYPED_ROUTE",
                    "producer_findings": count,
                    "withheld_by_policy": count - kept,
                    "routes": [
                        {"source_role_index": ordinal, "path": name, "line": 1, "column": 1, "rule": RULE}
                        for _ in range(kept)
                    ],
                }
            )
        self.receipt = {
            "schema": "flitz-clang-fs-l0-analyzer-private/2",
            "head": HEAD,
            "run": RUN,
            "selection": "pilot",
            "product_build": False,
            "repository_coverage": "UNASSESSED",
            "material_manifest": self.binding["manifest"],
            "current_policy": self.binding["policy"],
            "initial_material_receipt": self.binding["initial"],
            "configuration_receipt": self.binding["configuration"],
            "current_tree": TREE,
            "indices": list(INDICES),
            "units": units,
            "public_finding_routes": routes,
            "aggregate": {
                "selected": 3,
                "analyzer_attempted": 3,
                "dependency_closed": 3,
                "producer_reports": 3,
                "textminimal_joined": 3,
                "held": 0,
                "reported_findings": 3,
                "textminimal_warning_headers": 3,
            },
        }

    def read(self, path, limit):
        raw = self.files[path]
        if len(raw) > limit:
            raise ValueError("extent")
        return raw, (str(path), len(raw), pin(raw)["sha256"])

    def project(self):
        return candidate.automatic_projection(
            self.receipt,
            self.policy,
            self.source,
            self.work,
            self.configure,
            self.config,
            self.initial,
            HEAD,
            RUN,
            self.binding,
            BANNER,
            common,
            guard,
            base,
            geo,
            read=self.read,
        )


def push_receipt():
    head_raw = (HEAD + "\n").encode("ascii")
    command = {"stdout_bytes": 1, "stdout_sha256": "a" * 64, "stderr_bytes": 0, "rc": 0, "retired": True}
    commands = [dict(command) for _ in range(6)]
    commands[0].update(stdout_bytes=len(head_raw), stdout_sha256=pin(head_raw)["sha256"])
    return {
        "schema": "flitz-fs-clang-public-push/2",
        "scope": "NATIVE_ROUTE_ONLY_BEFORE_SUPPLIER",
        "claim": {"head": HEAD, "before": BEFORE, "commits": 1},
        "result": {
            "subject": "CURRENT_NATIVE_ROUTE_ONLY",
            "head": HEAD,
            "before": BEFORE,
            "tree": TREE,
            "before_tree": "4" * 40,
            "changed": 1,
            "roster": [["src/native_security.cpp", "MATERIAL"]],
            "docs": 0,
            "selected": 1,
            "decision": "PILOT",
            "shape_changed": False,
            "current_shape_sha256": "b" * 64,
            "before_shape_sha256": "b" * 64,
            "current_tree_roster_sha256": "a" * 64,
            "before_tree_roster_sha256": "a" * 64,
            "route_policy_sha256": "c" * 64,
            "material_policy_sha256": "d" * 64,
            "repository_coverage": "UNASSESSED",
        },
        "event_sha256": "e" * 64,
        "git_sha256": "f" * 64,
        "commands": commands,
        "repository_coverage": "UNASSESSED",
    }


class AutomaticFsAdapterTests(unittest.TestCase):
    def test_exact_complete_raw_multiplicity_and_vendor_withholding(self):
        fixture = Fixture()
        category, doc, routed, retained = fixture.project()
        prop = doc["runs"][0]["properties"]
        self.assertRegex(category, r"^flitz-clang-auto-v1-[a-z2-7]{52}$")
        self.assertEqual(
            (
                prop["producerFindings"],
                prop["firstPartyResults"],
                prop["outsideSelectedFirstPartyScope"],
                prop["publicDependencyRoles"],
            ),
            (3, 2, 1, 2),
        )
        self.assertEqual(len(retained), 3)
        self.assertEqual(set(routed), {NAMES[0]})
        self.assertNotIn(b"PRIVATE_SYNTHETIC_PRODUCER_MESSAGE", common.canonical(doc))
        results = doc["runs"][0]["results"]
        self.assertEqual(results[0]["locations"], results[1]["locations"])
        self.assertNotEqual(results[0]["properties"], results[1]["properties"])

    def test_stable_scope_only_normalizes_reviewed_transient_paths(self):
        first = Fixture().project()[0]
        self.assertEqual(first, Fixture("/fixture-b").project()[0])
        self.assertNotEqual(first, Fixture(macro="-DVALUE=2").project()[0])
        with self.assertRaises(ValueError):
            Fixture(macro="-DROOT=/private").project()

    def test_refuse_exact_argv_owner_and_source_gaps(self):
        for mutate in (
            lambda f: f.receipt["units"][0]["analyzer_command"].update(knownDirectClose=False),
            lambda f: f.receipt["units"][0]["dependency_command"].update(pidfdObservation=1),
            lambda f: f.receipt["units"][0]["analyzer_command"].update(descendants="NONE"),
            lambda f: f.receipt["units"][0]["analyzer_command"]["argv"].insert(1, "-O3"),
            lambda f: f.rows[2].update(directory="/wrong"),
            lambda f: f.rows[2]["argv"].insert(2, "-DROOT=/private"),
            lambda f: f.initial.update({NAMES[1]: b"wrong"}),
            lambda f: f.initial.pop(NAMES[1]),
        ):
            fixture = Fixture()
            mutate(fixture)
            with self.assertRaises((ValueError, KeyError)):
                fixture.project()

    def test_raw_report_and_routes_are_not_self_asserted(self):
        fixture = Fixture()
        path = Path(fixture.rows[2]["report"])
        fixture.files[path] = report(str(fixture.source / NAMES[0]), 1)
        with self.assertRaises(ValueError):
            fixture.project()
        for bad in ("utf16CodeUnits", "bytes"):
            fixture = Fixture()
            path = Path(fixture.rows[2]["report"])
            raw = report(str(fixture.source / NAMES[0]), 2, bad)
            fixture.files[path] = raw
            fixture.receipt["units"][0]["report"] = pin(raw)
            with self.assertRaises(ValueError):
                fixture.project()
        fixture = Fixture()
        fixture.receipt["public_finding_routes"][0]["routes"][0]["column"] = 2
        with self.assertRaises(ValueError):
            fixture.project()

    def test_exact_same_job_push_authority_and_known_direct(self):
        push = push_receipt()
        config = {"push_admission": copy.deepcopy(push)}
        receipt = {"push_admission": copy.deepcopy(push)}
        calibration = {
            "schema": "flitz-clang-calibration-private/2",
            "head": HEAD,
            "run": RUN,
            "attempt": 1,
            "coverage": "UNASSESSED",
            "push_admission": copy.deepcopy(push),
            "commands": [known() for _ in range(11)],
        }
        candidate.automatic_authority(receipt, config, calibration, {"tree": TREE}, HEAD, RUN, BEFORE, gate, route_gate)
        for mutate in (
            lambda c: c.update(run="4321"),
            lambda c: c["commands"][4].update(knownDirectClose=False),
            lambda c: c["commands"].pop(),
            lambda c: c["push_admission"]["commands"][3].update(retired=False),
            lambda c: c["push_admission"]["claim"].update(commits=True),
            lambda c: c["push_admission"]["result"].update(tree="5" * 40),
        ):
            altered = copy.deepcopy(calibration)
            mutate(altered)
            with self.assertRaises(ValueError):
                candidate.automatic_authority(
                    receipt, config, altered, {"tree": TREE}, HEAD, RUN, BEFORE, gate, route_gate
                )
        with self.assertRaises(ValueError):
            candidate.automatic_authority(
                receipt, config, calibration, {"tree": TREE}, HEAD, RUN, "5" * 40, gate, route_gate
            )


if __name__ == "__main__":
    unittest.main()
