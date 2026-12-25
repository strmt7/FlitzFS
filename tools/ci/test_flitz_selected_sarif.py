"""Pure tests for exact selected first-party SARIF projection; no scanner or upload."""

import copy
import hashlib
import tempfile
import unittest
from pathlib import Path

from tools.ci import flitz_selected_sarif as candidate

HEAD = "1" * 40
RUN = "1234"
BODY = b"int x;\n"
NATIVE = candidate.source_native(BODY, 40)
ROWS = [
    ["src/native_security.cpp", "potential-TU", len(BODY), NATIVE],
    ["tests/test_block_iscsi_controlled_authority_v1.cpp", "potential-TU", len(BODY), NATIVE],
    ["third_party/blake3/c/blake3.c", "potential-TU", len(BODY), NATIVE],
]


def route(index=0, line=1, column=1, rule="deadcode.DeadStores"):
    return {"source_role_index": index, "path": ROWS[index][0], "line": line, "column": column, "rule": rule}


def record(unit, findings, withheld, routes, state="OBSERVED_TYPED_ROUTE"):
    return {
        "unit": unit,
        "state": state,
        "producer_findings": findings,
        "withheld_by_policy": withheld,
        "routes": routes,
    }


def projection(records, selected=None):
    if selected is None:
        selected = [2, 4, 9]
    return candidate.sarif_projection(
        candidate.FS_CATEGORY,
        "23.1.8",
        selected,
        records,
        candidate.source_census(ROWS, 40),
        candidate.FS_PUBLIC_ROOTS,
    )


class SelectedFirstPartySarifTests(unittest.TestCase):
    def test_exact_multiplicity_and_outside_scope(self):
        same = route()
        result = projection([record(2, 3, 1, [same, same]), record(4, 1, 0, [route(1)]), record(9, 0, 0, [])])
        run = result["runs"][0]
        self.assertEqual(len(result["runs"]), 1)
        self.assertEqual(result["version"], "2.1.0")
        self.assertEqual(run["automationDetails"]["id"], candidate.FS_CATEGORY + "/")
        self.assertEqual(
            run["properties"],
            {
                "selectedUnitCount": 3,
                "producerFindings": 4,
                "firstPartyResults": 3,
                "outsideSelectedFirstPartyScope": 1,
                "repositoryCoverage": "UNASSESSED",
            },
        )
        self.assertEqual(run["results"][0], run["results"][1])
        self.assertEqual(run["results"][2]["locations"][0]["physicalLocation"]["artifactLocation"]["uri"], ROWS[1][0])
        self.assertNotIn("level", run["results"][0])
        self.assertNotIn("fingerprints", run["results"][0])
        self.assertEqual(run["tool"]["driver"]["rules"][0]["id"], same["rule"])
        self.assertNotIn(BODY, candidate.canonical_json(result))

    def test_complete_zero_is_real_selected_empty(self):
        run = projection([record(2, 0, 0, []), record(4, 0, 0, []), record(9, 1, 1, [])])["runs"][0]
        self.assertEqual(run["results"], [])
        self.assertEqual(run["properties"]["outsideSelectedFirstPartyScope"], 1)

    def test_never_upload_partial_or_held_route(self):
        good = [record(2, 0, 0, []), record(4, 0, 0, []), record(9, 0, 0, [])]
        for mutation in (
            lambda x: x.pop(),
            lambda x: x[0].update(state="HOLD_TYPED_ROUTE"),
            lambda x: x[0].update(state="UNASSESSED"),
            lambda x: x[0].update(producer_findings=1),
            lambda x: x[0].update(withheld_by_policy=1),
            lambda x: x[0].update(unit=3),
            lambda x: x[0].update(unit=True),
            lambda x: x[0].update(producer_findings=True),
            lambda x: x[0].update(raw_private="x"),
        ):
            value = copy.deepcopy(good)
            mutation(value)
            with self.assertRaises(ValueError):
                projection(value)
        for indices in ([2, 2, 9], [9, 4, 2], [2, 4, True]):
            with self.assertRaises(ValueError):
                projection(good, indices)

    def test_exact_source_and_geometry_before_result(self):
        good = route()
        for changes in (
            {"path": "src/../other.cpp"},
            {"path": "/private/source.cpp"},
            {"path": "src/native_security.cpp "},
            {"source_role_index": 1},
            {"source_role_index": True},
            {"line": 0},
            {"column": True},
            {"rule": "private text"},
            {"rule": "x" * 129},
        ):
            with self.assertRaises(ValueError):
                projection([record(2, 1, 0, [good | changes]), record(4, 0, 0, []), record(9, 0, 0, [])])
        with self.assertRaises(ValueError):
            projection([record(2, 1, 0, [route(2)]), record(4, 0, 0, []), record(9, 0, 0, [])])

    def test_closed_extent_and_json_refusals(self):
        with self.assertRaises(ValueError):
            projection([record(2, 65, 0, [route()] * 65), record(4, 0, 0, []), record(9, 0, 0, [])])
        with self.assertRaises(ValueError):
            projection([record(2, 64, 0, [route()] * 64), record(4, 64, 0, [route()] * 64), record(9, 1, 0, [route()])])
        for raw in (b'{"x":1,"x":2}', b'{"x":NaN}', b""):
            with self.assertRaises(ValueError):
                candidate.json_body(raw)
        with self.assertRaises(ValueError):
            candidate.source_census(ROWS + [ROWS[0]], 40)

    def test_exact_utf8_crlf_geometry_not_splitlines(self):
        raw = "a\t\u00e9\r\nb\rc\n".encode("utf-8")
        for line, column in ((1, 4), (2, 2), (3, 2), (4, 1)):
            candidate.source_geometry(raw, line, column)
        for line, column in ((1, 5), (2, 3), (4, 2), (5, 1)):
            with self.assertRaises(ValueError):
                candidate.source_geometry(raw, line, column)
        with self.assertRaises(UnicodeError):
            candidate.source_geometry(b"\xff", 1, 1)

    def fs_receipt(self, source):
        pilots = [
            ("flitzfs_core", ROWS[0][0]),
            ("flitzfs_block_iscsi_controlled_authority_tests", ROWS[1][0]),
            ("flitzfs_blake3", ROWS[2][0]),
        ]
        units = []
        routes = [record(2, 1, 0, [route()]), record(4, 1, 0, [route(1)]), record(9, 1, 1, [])]
        for (target, path), row in zip(pilots, routes, strict=True):
            role = {"kind": "project", "identity": {"bytes": len(BODY), "sha256": hashlib.sha256(BODY).hexdigest()}}
            units.append(
                {
                    "index": row["unit"],
                    "target": target,
                    "source": str(source / path),
                    "state": "OBSERVED",
                    "producer_findings": row["producer_findings"],
                    "dependency_command": {"rc": 0, "reason": "natural"},
                    "analyzer_command": {"rc": 0, "reason": "natural"},
                    "geometry": {"state": "OBSERVED_PRODUCER_LOCATION_JOIN"},
                    "textminimal": {
                        "state": "OBSERVED_TEXTMINIMAL_SARIF_JOIN",
                        "warning_headers": row["producer_findings"],
                    },
                    "dependencies": {"roles": {str(source / path): role}},
                }
            )
        return {
            "schema": "flitz-clang-fs-l0-analyzer-private/1",
            "head": HEAD,
            "run": RUN,
            "selection": "pilot",
            "product_build": False,
            "repository_coverage": "UNASSESSED",
            "indices": [2, 4, 9],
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

    def test_fs_exact_completed_actual_route_shape(self):
        with tempfile.TemporaryDirectory() as temp:
            source = Path(temp).resolve()
            for name, *_ in ROWS:
                p = source / name
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_bytes(BODY)
            receipt = self.fs_receipt(source)
            policy = {"sourceCensus": ROWS}
            sarif, bodies = candidate.fs_projection(receipt, policy, source, HEAD, RUN)
            self.assertEqual(len(sarif["runs"][0]["results"]), 2)
            self.assertEqual(set(bodies), {ROWS[0][0], ROWS[1][0]})
            for mutate in (
                lambda x: x.update(head="0" * 40),
                lambda x: x.update(selection="0"),
                lambda x: x["aggregate"].update(held=1),
                lambda x: x["units"][0].update(state="HOLD_REPORT_SHAPE"),
                lambda x: x["units"][0]["analyzer_command"].update(rc=1),
                lambda x: x["units"][0]["textminimal"].update(state="HOLD_TEXTMINIMAL_CONSISTENCY"),
                lambda x: x["units"][0].update(target="not-pilot"),
                lambda x: x["units"][0]["dependencies"]["roles"].clear(),
                lambda x: x["public_finding_routes"][0]["routes"][0].update(line=3),
                lambda x: x["public_finding_routes"][0]["routes"][0].update(column=99),
            ):
                candidate_receipt = copy.deepcopy(receipt)
                mutate(candidate_receipt)
                with self.assertRaises(ValueError):
                    candidate.fs_projection(candidate_receipt, policy, source, HEAD, RUN)
            (source / ROWS[0][0]).write_bytes(b"int y;\n")
            with self.assertRaises(ValueError):
                candidate.fs_projection(receipt, policy, source, HEAD, RUN)

    def test_fs_dynamic_current_manifest_receipt_binding(self):
        with tempfile.TemporaryDirectory() as temp:
            source = Path(temp).resolve()
            for name, *_ in ROWS:
                p = source / name
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_bytes(BODY)
            pin = lambda byte, digest: {"bytes": byte, "sha256": digest * 64}
            current = {"manifest": pin(12, "a"), "policy": pin(22, "b"),
                       "initial": pin(32, "c"), "configuration": pin(42, "d"),
                       "tree": "2" * 40}
            receipt = self.fs_receipt(source)
            receipt.update(schema="flitz-clang-fs-l0-analyzer-private/2",
                           material_manifest=current["manifest"], current_policy=current["policy"],
                           initial_material_receipt=current["initial"],
                           configuration_receipt=current["configuration"], current_tree=current["tree"])
            policy = {"sourceCensus": ROWS, "sourceCommit": HEAD, "sourceTree": current["tree"]}
            doc, bodies = candidate.fs_projection(receipt, policy, source, HEAD, RUN, current=current)
            self.assertEqual(len(doc["runs"][0]["results"]), 2)
            self.assertEqual(set(bodies), {ROWS[0][0], ROWS[1][0]})
            self.assertEqual(doc["runs"][0]["properties"]["materialManifestSHA256"], "a" * 64)
            self.assertEqual(doc["runs"][0]["properties"]["sourceCommit"], HEAD)
            self.assertEqual(doc["runs"][0]["properties"]["sourceTree"], current["tree"])
            for key, value in (("material_manifest", pin(12, "f")),
                               ("current_policy", pin(22, "f")),
                               ("initial_material_receipt", pin(32, "f")),
                               ("configuration_receipt", pin(42, "f")),
                               ("current_tree", "3" * 40),
                               ("schema", "flitz-clang-fs-l0-analyzer-private/1")):
                changed = copy.deepcopy(receipt)
                changed[key] = value
                with self.subTest(key=key), self.assertRaises(ValueError):
                    candidate.fs_projection(changed, policy, source, HEAD, RUN, current=current)
            with self.assertRaises(ValueError):
                candidate.fs_projection(receipt, {**policy, "sourceCommit": "3" * 40},
                                        source, HEAD, RUN, current=current)


if __name__ == "__main__":
    unittest.main()
