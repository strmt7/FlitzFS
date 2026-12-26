"""Authored pure complete configured SARIF transport and geometry controls."""

import base64
import copy
import hashlib
import unittest

M = None
SELECTED = None


class CompleteConfiguredSarifTests(unittest.TestCase):
    def setUp(self):
        self.module = M
        self.selected = SELECTED
        self.assertIsNotNone(self.module)
        self.assertIsNotNone(self.selected)
        self.bodies = {"src/a.cpp": b"first\nsecond\n", "include/flitzfs/a.hpp": b"header\r\n"}
        self.census = []
        for name, kind in (
            ("src/a.cpp", "potential-TU"),
            ("include/flitzfs/a.hpp", "header"),
            *((f"src/synthetic{i:03d}.cpp", "potential-TU") for i in range(251)),
            *((f"include/flitzfs/synthetic{i:03d}.hpp", "header") for i in range(222)),
        ):
            raw = self.bodies.get(name, b"")
            self.census.append([name, kind, len(raw), self.selected.source_native(raw, 40)])
        name, extent, native = self.module.CENSUS_METADATA_ONLY
        self.census.append([name, "potential-TU", extent, native])
        self.pins = {
            name: {"bytes": len(raw), "sha256": hashlib.sha256(raw).hexdigest()} for name, raw in self.bodies.items()
        }
        self.binding = {
            "head": "1" * 40,
            "tree": "2" * 40,
            "manifest": "3" * 64,
            "graph": "4" * 64,
            "compiler": "5" * 64,
            "route_shape": "6" * 64,
            "census": hashlib.sha256(self.module.canonical(self.census)).hexdigest(),
            "run": "123456",
            "attempt": 1,
        }
        self.rows = []
        for shard in range(8):
            indices = self.module.shard_indices(shard)
            records = [
                {
                    "unit": i,
                    "state": "OBSERVED_TYPED_ROUTE",
                    "producer_findings": 0,
                    "withheld_by_policy": 0,
                    "routes": [],
                }
                for i in indices
            ]
            self.rows.append(
                {
                    "schema": self.module.SCHEMA,
                    "binding": self.binding.copy(),
                    "shard": shard,
                    "roster": list(self.module.ROSTER),
                    "receipt": hashlib.sha256(f"fixture-shard-{shard}".encode()).hexdigest(),
                    "aggregate": {
                        **dict.fromkeys(
                            (
                                "selected",
                                "analyzer_attempted",
                                "dependency_closed",
                                "producer_reports",
                                "textminimal_joined",
                            ),
                            len(indices),
                        ),
                        "reported_findings": 0,
                        "held": 0,
                    },
                    "routes": records,
                }
            )
        self.location(0, 0, 1, 2, "deadcode.DeadStores")
        self.location(1, 0, 2, 1, "deadcode.DeadStores")
        self.location(42, 0, 1, 2, "deadcode.DeadStores")
        self.location(165, 1, 1, 4, "cplusplus.Move")
        self.rows[0]["routes"][2]["producer_findings"] = 1
        self.rows[0]["routes"][2]["withheld_by_policy"] = 1
        self.rows[0]["aggregate"]["reported_findings"] += 1

    def location(self, unit, index, line, column, rule):
        shard, offset = divmod(unit, 21)
        row = self.rows[shard]["routes"][offset]
        row["routes"].append(
            {"source_role_index": index, "path": self.census[index][0], "line": line, "column": column, "rule": rule}
        )
        row["producer_findings"] += 1
        self.rows[shard]["aggregate"]["reported_findings"] += 1

    def outputs(self, rows=None):
        census = self.selected.source_census(self.census, 40)
        return [self.module.encode_shard(row, self.binding, census, self.selected) for row in (rows or self.rows)]

    def merge(self, outputs=None, **changes):
        args = {
            "outputs": self.outputs() if outputs is None else outputs,
            "expected": self.binding,
            "census_rows": self.census,
            "pins": self.pins,
            "read_verified": lambda path: self.bodies[path],
            "selected": self.selected,
        }
        return self.module.merge_shards(**(args | changes))

    def test_exact_complete_dedup_and_counts(self):
        doc = self.merge()
        run = doc["runs"][0]
        self.assertEqual(run["automationDetails"]["id"], self.module.CATEGORY + "/")
        self.assertEqual(run["tool"]["driver"]["name"], "Clang Static Analyzer")
        self.assertEqual(len(run["results"]), 3)
        props = run["properties"]
        self.assertEqual(
            (
                props["configuredUnitCount"],
                props["distinctTranslationUnits"],
                props["unconfiguredPotentialTUs"],
                props["headersUnassessed"],
                props["producerFindings"],
                props["routedOccurrences"],
                props["firstPartyResults"],
                props["deduplicatedOccurrences"],
                props["outsideSelectedFirstPartyScope"],
            ),
            (166, 158, 95, 223, 5, 4, 3, 1, 1),
        )
        self.assertEqual(props["repositoryCoverage"], "UNASSESSED")
        duplicate = next(row for row in run["results"] if row["properties"]["producerOccurrences"] == 2)
        self.assertEqual(duplicate["properties"]["producerUnits"], [0, 42])
        self.assertNotIn("partialFingerprints", duplicate)
        self.assertEqual(self.module.canonical(doc), self.module.canonical(self.merge()))

    def test_no_partial_or_reordered_shards(self):
        outputs = self.outputs()
        for bad in (outputs[:-1], list(reversed(outputs)), outputs[:-1] + [outputs[0]], outputs[:-1] + [""]):
            with self.subTest(count=len(bad)), self.assertRaises(ValueError):
                self.merge(bad)

    def test_closed_transport_and_unique_names(self):
        outputs = self.outputs()
        first = base64.b64decode(outputs[0])
        for bad in (
            outputs[0] + "\n",
            "?" + outputs[0],
            "A" * (self.module.OUTPUT_LIMIT + 1),
            base64.b64encode(first + b" ").decode(),
            base64.b64encode(first.replace(b'"schema":', b'"schema":"wrong","schema":', 1)).decode(),
        ):
            with self.assertRaises(ValueError):
                self.merge([bad, *outputs[1:]])

    def test_binding_and_geometry_mutations_refuse(self):
        for key in self.binding:
            bad = copy.deepcopy(self.rows)
            bad[0]["binding"][key] = "0" * len(self.binding[key]) if type(self.binding[key]) is str else 2
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.outputs(bad)
        bad = copy.deepcopy(self.rows)
        bad[0]["roster"][2] -= 1
        with self.assertRaises(ValueError):
            self.outputs(bad)
        bad = copy.deepcopy(self.rows)
        bad[1]["receipt"] = bad[0]["receipt"]
        with self.assertRaises(ValueError):
            self.merge(self.outputs(bad))

    def test_closed_receipt_counts_and_roles(self):
        for key in (
            "selected",
            "analyzer_attempted",
            "dependency_closed",
            "producer_reports",
            "textminimal_joined",
            "reported_findings",
            "held",
        ):
            bad = copy.deepcopy(self.rows)
            bad[0]["aggregate"][key] += 1
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.outputs(bad)
        for key, value in (
            ("unit", 1),
            ("state", "HOLD_TYPED_ROUTE"),
            ("withheld_by_policy", 2),
            ("producer_findings", 2),
        ):
            bad = copy.deepcopy(self.rows)
            bad[0]["routes"][0][key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.outputs(bad)
        for key, value in (
            ("path", "../private"),
            ("path", "src/untracked.cpp"),
            ("source_role_index", 1),
            ("rule", "private raw message"),
            ("line", 0),
            ("column", False),
        ):
            bad = copy.deepcopy(self.rows)
            bad[0]["routes"][0]["routes"][0][key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.outputs(bad)

    def test_current_source_identity_and_coordinates_required(self):
        pins = copy.deepcopy(self.pins)
        pins["src/a.cpp"]["sha256"] = "0" * 64
        with self.assertRaises(ValueError):
            self.merge(pins=pins)
        with self.assertRaises(ValueError):
            self.merge(read_verified=lambda path: self.bodies[path] + b"changed")
        bad = copy.deepcopy(self.rows)
        bad[0]["routes"][0]["routes"][0]["line"] = 999
        with self.assertRaises(ValueError):
            self.merge(self.outputs(bad))
        bad = copy.deepcopy(self.rows)
        bad[0]["routes"][0]["routes"][0]["column"] = 999
        with self.assertRaises(ValueError):
            self.merge(self.outputs(bad))
        calls = {}

        def changed(path):
            calls[path] = calls.get(path, 0) + 1
            return self.bodies[path] if calls[path] == 1 else self.bodies[path] + b"changed"

        with self.assertRaises(ValueError):
            self.merge(read_verified=changed)

    def test_complete_zero_is_not_partial_zero(self):
        rows = copy.deepcopy(self.rows)
        for shard in rows:
            shard["aggregate"]["reported_findings"] = 0
            for record in shard["routes"]:
                record.update(producer_findings=0, withheld_by_policy=0, routes=[])
        doc = self.merge(self.outputs(rows))
        self.assertEqual(doc["runs"][0]["results"], [])
        self.assertEqual(doc["runs"][0]["properties"]["configuredUnitCount"], 166)
        self.assertEqual(doc["runs"][0]["properties"]["repositoryCoverage"], "UNASSESSED")
        rows[-1]["routes"].pop()
        with self.assertRaises(ValueError):
            self.outputs(rows)

    def test_transport_bound_never_truncates(self):
        old = self.module.OUTPUT_LIMIT
        try:
            self.module.OUTPUT_LIMIT = 128
            with self.assertRaises(ValueError):
                self.outputs()
        finally:
            self.module.OUTPUT_LIMIT = old

    def producer_fixture(self, shard):
        expected = self.binding.copy()
        tus = sorted(row[0] for row in self.census if row[1] == "potential-TU")[:158]
        configured = [
            [f"target{i % 107:03d}", tus[i % 158], "cxx", f"object/unit-{i:03d}.o", ["-std=c++20"]] for i in range(166)
        ]
        expected["graph"] = hashlib.sha256(self.module.canonical(configured)).hexdigest()
        material = []
        for name, _, extent, native in self.census:
            if name != self.module.CENSUS_METADATA_ONLY[0]:
                digest = hashlib.sha256(self.bodies.get(name, b"")).hexdigest()
                material.append([name, extent, digest, native])
        for i in range(29):
            name = f"synthetic/material{i:03d}.txt"
            material.append([name, 0, hashlib.sha256(b"").hexdigest(), self.selected.source_native(b"", 40)])
        policy = {
            "sourceCommit": expected["head"],
            "sourceTree": expected["tree"],
            "counts": {
                "configuredRows": 166,
                "configuredDistinctTU": 158,
                "configuredTargets": 107,
                "notConfiguredTU": 95,
                "headers": 223,
            },
            "sourceCensus": self.census,
            "configured": configured,
            "material": material,
        }

        def pin(name):
            return {"bytes": 1, "sha256": hashlib.sha256(name.encode()).hexdigest()}

        current = {
            "tree": expected["tree"],
            "manifest": {"bytes": 1, "sha256": expected["manifest"]},
            "policy": pin("policy"),
            "initial": pin("initial"),
            "configuration": pin("configuration"),
            **{name: expected[name] for name in ("graph", "compiler", "route_shape", "census")},
        }
        source = "/fixture/current/source"
        build = source + "/build-portable"
        route = copy.deepcopy(self.rows[shard])
        aggregate = route["aggregate"]
        units = []
        for record in route["routes"]:
            i = record["unit"]
            target, path, _, obj, _ = configured[i]
            deps = {
                source + "/" + loc["path"]: {"kind": "project", "identity": self.pins[loc["path"]].copy()}
                for loc in record["routes"]
            }
            units.append(
                {
                    "index": i,
                    "target": target,
                    "source": source + "/" + path,
                    "object": build + "/" + obj,
                    "state": "OBSERVED",
                    "producer_findings": record["producer_findings"],
                    "dependency_command": {"reason": "natural", "retired": True, "rc": 0},
                    "analyzer_command": {"reason": "natural", "retired": True, "rc": 0},
                    "report": pin(f"report-{i}"),
                    "geometry": {"state": "OBSERVED_PRODUCER_LOCATION_JOIN"},
                    "textminimal": {
                        "state": "OBSERVED_TEXTMINIMAL_SARIF_JOIN",
                        "warning_headers": record["producer_findings"],
                    },
                    "dependencies": {"roles": deps},
                }
            )
        receipt = {
            "schema": "flitz-clang-fs-l0-analyzer-private/2",
            "head": expected["head"],
            "run": expected["run"],
            "current_tree": expected["tree"],
            "material_manifest": current["manifest"],
            "current_policy": current["policy"],
            "initial_material_receipt": current["initial"],
            "configuration_receipt": current["configuration"],
            "selection": str(shard),
            "product_build": False,
            "repository_coverage": "UNASSESSED",
            "indices": self.module.shard_indices(shard),
            "units": units,
            "public_finding_routes": route["routes"],
            "aggregate": {**aggregate, "textminimal_warning_headers": aggregate["reported_findings"]},
        }
        return receipt, expected, current, policy, source, build, shard, self.module.STATIC_METADATA_ONLY.copy()

    def producer_output(self, args, checkpoint=None):
        receipt, *tail = args
        return self.module.from_verified_receipt(self.module.canonical(receipt), *tail, self.selected, checkpoint)

    def test_exact_complete_producer_receipt_join_and_dry_merge(self):
        args = [self.producer_fixture(shard) for shard in range(8)]
        outputs = [self.producer_output(row) for row in args]
        doc = self.merge(outputs, expected=args[0][1])
        properties = doc["runs"][0]["properties"]
        self.assertEqual(
            (
                properties["producerFindings"],
                properties["routedOccurrences"],
                properties["firstPartyResults"],
                properties["outsideSelectedFirstPartyScope"],
            ),
            (5, 4, 3, 1),
        )
        self.assertEqual(properties["configuredGraphSHA256"], args[0][1]["graph"])

    def test_producer_join_refuses_stale_current_and_unit_receipts(self):
        for key in ("material_manifest", "current_policy", "initial_material_receipt", "configuration_receipt"):
            args = self.producer_fixture(0)
            args[0][key] = {"bytes": 1, "sha256": "0" * 64}
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.producer_output(args)
        for key, value in (
            ("current_tree", "0" * 40),
            ("selection", "off"),
            ("product_build", True),
            ("repository_coverage", "CLEAN"),
            ("head", "0" * 40),
            ("run", "0"),
        ):
            args = self.producer_fixture(0)
            args[0][key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.producer_output(args)
        for field in ("target", "source", "object"):
            args = self.producer_fixture(0)
            args[0]["units"][0][field] += ".foreign"
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.producer_output(args)
        for key in ("dependency_command", "analyzer_command"):
            args = self.producer_fixture(0)
            args[0]["units"][0][key]["retired"] = False
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.producer_output(args)
        for key, value in (
            ("state", "HOLD"),
            ("geometry", {"state": "HOLD_INDEX_ORDER_DISAGREEMENT"}),
            ("textminimal", {"state": "OBSERVED_TEXTMINIMAL_SARIF_JOIN", "warning_headers": 0}),
        ):
            args = self.producer_fixture(0)
            args[0]["units"][0][key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.producer_output(args)
        args = self.producer_fixture(0)
        args[0]["units"][0]["dependencies"]["roles"].clear()
        with self.assertRaises(ValueError):
            self.producer_output(args)
        args = self.producer_fixture(0)
        args[3]["configured"][0][4] = ["-different"]
        with self.assertRaises(ValueError):
            self.producer_output(args)
        args = self.producer_fixture(0)
        args[2]["compiler"] = "0" * 64
        with self.assertRaises(ValueError):
            self.producer_output(args)
        args = self.producer_fixture(0)
        args[0]["aggregate"]["textminimal_warning_headers"] += 1
        with self.assertRaises(ValueError):
            self.producer_output(args)
        args = self.producer_fixture(0)
        args[0]["units"].pop()
        with self.assertRaises(ValueError):
            self.producer_output(args)
        for index, value in ((0, False), (1, True)):
            args = self.producer_fixture(0)
            args[0]["indices"][index] = value
            with self.subTest(index=index), self.assertRaises(ValueError):
                self.producer_output(args)
        for column, difference in ((1, 1), (3, "0" * 40)):
            args = self.producer_fixture(0)
            name = self.census[-2][0]
            row = next(item for item in args[3]["material"] if item[0] == name)
            row[column] = row[column] + difference if column == 1 else difference
            with self.subTest(column=column), self.assertRaises(ValueError):
                self.producer_output(args)
        args = self.producer_fixture(0)
        args[3]["material"].pop()
        with self.assertRaises(ValueError):
            self.producer_output(args)

    def test_exact_metadata_only_census_authority_and_first_predicate(self):
        name, extent, native = self.module.CENSUS_METADATA_ONLY
        trace = []
        self.producer_output(self.producer_fixture(0), lambda label, unit: trace.append((label, unit)))
        self.assertIn(("material-census", -1), trace)
        self.assertIn(("unit-identity", 0), trace)
        self.assertEqual(trace[-1], ("encode", -1))
        for field, value in ((0, "tools/dev/foreign.cpp"), (1, "header"), (2, extent + 1), (3, "0" * 40)):
            args = self.producer_fixture(0)
            args[3]["sourceCensus"] = copy.deepcopy(args[3]["sourceCensus"])
            args[3]["sourceCensus"][-1][field] = value
            digest = hashlib.sha256(self.module.canonical(args[3]["sourceCensus"])).hexdigest()
            args[1]["census"] = args[2]["census"] = digest
            trace = []
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.producer_output(args, lambda label, unit: trace.append((label, unit)))
            self.assertEqual(trace[-1], ("material-census", -1))
        args = self.producer_fixture(0)
        del args[-1][name]
        with self.assertRaises(ValueError):
            self.producer_output(args)
        for field, value in ((0, "header"), (1, "100755"), (2, "0" * 40)):
            args = self.producer_fixture(0)
            row = list(args[-1][name])
            row[field] = value
            args[-1][name] = tuple(row)
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.producer_output(args)
        args = self.producer_fixture(0)
        args[-1]["src/foreign.cpp"] = ("potential-TU", "100644", "0" * 40)
        with self.assertRaises(ValueError):
            self.producer_output(args)
        args = self.producer_fixture(0)
        args[3]["material"][-1] = [name, extent, "0" * 64, native]
        with self.assertRaises(ValueError):
            self.producer_output(args)
        args = self.producer_fixture(0)
        args[3]["material"][0] = ["synthetic/extra.txt", 0, "0" * 64, "0" * 40]
        with self.assertRaises(ValueError):
            self.producer_output(args)
