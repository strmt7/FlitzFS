"""Authored pure complete configured SARIF transport and geometry controls."""

import base64
import copy
import hashlib
import unittest

M = None
SELECTED = None


class CompleteConfiguredSarifTests(unittest.TestCase):
    def setUp(self):
        self.fixture(False)

    def fixture(self, extended, *, receipt_dashboard=False, current_v29=False, current_full8=False, current_full8_r2=False):
        self.module = M
        self.selected = SELECTED
        self.assertIsNotNone(self.module)
        self.assertIsNotNone(self.selected)
        self.extended = extended
        self.receipt_dashboard = receipt_dashboard
        self.current_v29 = current_v29
        self.current_full8 = current_full8
        self.current_full8_r2 = current_full8_r2
        self.profile = self.module.scope(extended, receipt_dashboard, current_v29, current_full8, current_full8_r2)
        self.bodies = {"src/a.cpp": b"first\nsecond\n", "include/flitzfs/a.hpp": b"header\r\n"}
        self.census = []
        for name, kind in (
            ("src/a.cpp", "potential-TU"),
            ("include/flitzfs/a.hpp", "header"),
            *((f"src/synthetic{i:03d}.cpp", "potential-TU") for i in range(self.profile.tu_count - 2)),
            *((f"include/flitzfs/synthetic{i:03d}.hpp", "header") for i in range(self.profile.roster[3] - 1)),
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
            "route_shape": (self.module.FULL8_R2_ROUTE_SHAPE if current_full8_r2 else self.module.FULL8_ROUTE_SHAPE
                            if current_full8 else self.module.V29_ROUTE_SHAPE if current_v29 else "6" * 64),
            "census": hashlib.sha256(self.module.canonical(self.census)).hexdigest(),
            "run": "123456",
            "attempt": 1,
        }
        self.rows = []
        for shard in range(self.profile.shards):
            indices = self.module.shard_indices(shard, extended=self.extended, receipt_dashboard=self.receipt_dashboard, current_v29=self.current_v29, current_full8=self.current_full8, current_full8_r2=self.current_full8_r2)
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
                    "schema": self.profile.schema,
                    "binding": self.binding.copy(),
                    "shard": shard,
                    "roster": list(self.profile.roster),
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
        self.location(self.profile.roster[0] - 1, 1, 1, 4, "cplusplus.Move")
        self.rows[0]["routes"][2]["producer_findings"] = 1
        self.rows[0]["routes"][2]["withheld_by_policy"] = 1
        self.rows[0]["aggregate"]["reported_findings"] += 1
        if current_v29 or current_full8 or current_full8_r2:
            for shard in self.rows:
                for record in shard["routes"]:
                    record["scope_exclusions"] = {"vendor_or_external": record["withheld_by_policy"],
                                                    "other_project": 0, "compiler_or_system": 0}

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
        return [
            self.module.encode_shard(row, self.binding, census, self.selected, extended=self.extended, receipt_dashboard=self.receipt_dashboard, current_v29=self.current_v29, current_full8=self.current_full8, current_full8_r2=self.current_full8_r2)
            for row in (rows or self.rows)
        ]

    def merge(self, outputs=None, **changes):
        args = {
            "outputs": self.outputs() if outputs is None else outputs,
            "expected": self.binding,
            "census_rows": self.census,
            "pins": self.pins,
            "read_verified": lambda path: self.bodies[path],
            "selected": self.selected,
            "extended": self.extended,
            "receipt_dashboard": self.receipt_dashboard,
            "current_v29": self.current_v29,
            "current_full8": self.current_full8,
            "current_full8_r2": self.current_full8_r2,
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
        tus = sorted(row[0] for row in self.census if row[1] == "potential-TU")[:self.profile.roster[1]]
        configured = [
            [f"target{i % self.profile.targets:03d}", tus[i % self.profile.roster[1]],
             "cxx", f"object/unit-{i:03d}.o", ["-std=c++20"]]
            for i in range(self.profile.roster[0])
        ]
        expected["graph"] = hashlib.sha256(self.module.canonical(configured)).hexdigest()
        material = []
        for name, _, extent, native in self.census:
            if name != self.module.CENSUS_METADATA_ONLY[0]:
                digest = hashlib.sha256(self.bodies.get(name, b"")).hexdigest()
                material.append([name, extent, digest, native])
        for i in range(self.profile.material_rows - (self.profile.census_rows - 1)):
            name = f"synthetic/material{i:03d}.txt"
            material.append([name, 0, hashlib.sha256(b"").hexdigest(), self.selected.source_native(b"", 40)])
        policy = {
            "sourceCommit": expected["head"],
            "sourceTree": expected["tree"],
            "counts": {
                "configuredRows": self.profile.roster[0],
                "configuredDistinctTU": self.profile.roster[1],
                "configuredTargets": self.profile.targets,
                "notConfiguredTU": self.profile.roster[2],
                "headers": self.profile.roster[3],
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
        if self.current_v29 or self.current_full8 or self.current_full8_r2:
            for unit in units:
                for key in ("dependency_command", "analyzer_command"):
                    unit[key].update(pidfdObservation=True, knownDirectClose=True, descendants="UNASSESSED")
        receipt = {
            "schema": self.profile.receipt_schema,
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
            "indices": self.module.shard_indices(shard, extended=self.extended, receipt_dashboard=self.receipt_dashboard, current_v29=self.current_v29, current_full8=self.current_full8, current_full8_r2=self.current_full8_r2),
            "units": units,
            "public_finding_routes": route["routes"],
            "aggregate": {**aggregate, "textminimal_warning_headers": aggregate["reported_findings"]},
        }
        return receipt, expected, current, policy, source, build, shard, self.module.STATIC_METADATA_ONLY.copy()

    def producer_output(self, args, checkpoint=None):
        receipt, *tail = args
        return self.module.from_verified_receipt(
            self.module.canonical(receipt), *tail, self.selected, checkpoint, extended=self.extended,
            receipt_dashboard=self.receipt_dashboard, current_v29=self.current_v29, current_full8=self.current_full8,
            current_full8_r2=self.current_full8_r2,
        )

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

    def test_explicit_extended_full170_nine_shards_and_exact_dedup(self):
        self.fixture(True)
        self.assertEqual(self.profile.roster, (170, 162, 91, 231))
        self.assertEqual((self.profile.shards, self.profile.targets, self.profile.census_rows,
                          self.profile.material_rows, self.profile.tu_count, self.profile.max_results),
                         (9, 111, 484, 513, 253, 1152))
        self.assertEqual([len(self.module.shard_indices(i, extended=True)) for i in range(9)], [21] * 8 + [2])
        self.assertEqual(self.module.shard_indices(8, extended=True), [168, 169])
        self.location(166, 0, 2, 1, "deadcode.DeadStores")
        self.location(168, 0, 1, 2, "deadcode.DeadStores")
        direct = self.merge()
        run = direct["runs"][0]
        self.assertEqual(run["automationDetails"]["id"], self.module.EXTENDED_CATEGORY + "/")
        props = run["properties"]
        self.assertEqual(
            (
                props["configuredUnitCount"], props["distinctTranslationUnits"], props["unconfiguredPotentialTUs"],
                props["headersUnassessed"], props["producerFindings"], props["routedOccurrences"],
                props["firstPartyResults"], props["deduplicatedOccurrences"], props["outsideSelectedFirstPartyScope"],
            ),
            (170, 162, 91, 231, 7, 6, 3, 3, 1),
        )
        self.assertEqual(props["repositoryCoverage"], "UNASSESSED")
        duplicate = next(row for row in run["results"] if row["properties"]["producerOccurrences"] == 3)
        self.assertEqual(duplicate["properties"]["producerUnits"], [0, 42, 168])
        args = [self.producer_fixture(shard) for shard in range(9)]
        self.assertEqual(args[-1][0]["indices"], [168, 169])
        self.assertEqual(args[-1][0]["schema"], self.profile.receipt_schema)
        complete = self.merge([self.producer_output(row) for row in args], expected=args[0][1])
        self.assertEqual(complete["runs"][0]["results"], run["results"])
        self.assertEqual(complete["runs"][0]["properties"]["configuredGraphSHA256"], args[0][1]["graph"])

    def test_extended_and_historical_receipts_never_mix(self):
        historical = self.producer_fixture(0)
        base_outputs = self.outputs()
        base_census = self.selected.source_census(self.census, 40)
        base_binding = self.binding.copy()
        self.fixture(True)
        outputs = self.outputs()
        census = self.selected.source_census(self.census, 40)
        for bad in (None, 0, 1, "extended", [], {}):
            with self.subTest(mode=bad), self.assertRaises(ValueError):
                self.module.shard_indices(0, extended=bad)
        with self.assertRaises(ValueError):
            self.module.shard_indices(8)
        with self.assertRaises(ValueError):
            self.module.shard_indices(9, extended=True)
        for shard in (True, False, -1):
            with self.subTest(shard=shard), self.assertRaises(ValueError):
                self.module.shard_indices(shard, extended=True)
        with self.assertRaises(ValueError):
            self.module.decode_shard(outputs[0], self.binding, census, self.selected)
        with self.assertRaises(ValueError):
            self.module.decode_shard(base_outputs[0], base_binding, base_census, self.selected, extended=True)
        with self.assertRaises(ValueError):
            self.merge(extended=False)
        with self.assertRaises(ValueError):
            self.producer_output(historical)
        for key, value in (("schema", self.module.SCHEMA), ("roster", list(self.module.ROSTER))):
            bad = copy.deepcopy(self.rows)
            bad[0][key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.outputs(bad)
        args = self.producer_fixture(0)
        args[0]["schema"] = "flitz-clang-fs-l0-analyzer-private/2"
        with self.assertRaises(ValueError):
            self.producer_output(args)
        args = self.producer_fixture(0)
        receipt, *tail = args
        with self.assertRaises(ValueError):
            self.module.from_verified_receipt(self.module.canonical(receipt), *tail, self.selected)

    def test_extended_last_two_and_all_nine_are_mandatory(self):
        self.fixture(True)
        outputs = self.outputs()
        for bad in (outputs[:-1], [*outputs[:7], outputs[8], outputs[7]], [*outputs[:-1], outputs[0]]):
            with self.assertRaises(ValueError):
                self.merge(bad)
        for bad_units in ([168], [169, 168], [168, 170], [True, 169]):
            args = self.producer_fixture(8)
            args[0]["indices"] = bad_units
            with self.subTest(indices=bad_units), self.assertRaises(ValueError):
                self.producer_output(args)
        bad = copy.deepcopy(self.rows)
        bad[-1]["routes"].pop()
        with self.assertRaises(ValueError):
            self.outputs(bad)
        bad = copy.deepcopy(self.rows)
        bad[-1]["aggregate"]["selected"] = 21
        with self.assertRaises(ValueError):
            self.outputs(bad)
        bad = copy.deepcopy(self.rows)
        bad[-1]["receipt"] = bad[0]["receipt"]
        with self.assertRaises(ValueError):
            self.merge(self.outputs(bad))
        rows = copy.deepcopy(self.rows)
        for shard in rows:
            shard["aggregate"]["reported_findings"] = 0
            for record in shard["routes"]:
                record.update(producer_findings=0, withheld_by_policy=0, routes=[])
        complete_zero = self.merge(self.outputs(rows))["runs"][0]
        self.assertEqual(complete_zero["results"], [])
        self.assertEqual(complete_zero["properties"]["configuredUnitCount"], 170)
        self.assertEqual(complete_zero["properties"]["repositoryCoverage"], "UNASSESSED")

    def test_extended_exact_graph_and_locked_material_census(self):
        self.fixture(True)
        for field in ("configuredRows", "configuredDistinctTU", "configuredTargets", "notConfiguredTU", "headers"):
            args = self.producer_fixture(8)
            args[3]["counts"][field] -= 1
            with self.subTest(count=field), self.assertRaises(ValueError):
                self.producer_output(args)
        for field, column in (("extent", 1), ("native", 3)):
            args = self.producer_fixture(8)
            name = self.census[-2][0]
            row = next(item for item in args[3]["material"] if item[0] == name)
            row[column] = row[column] + 1 if column == 1 else "0" * 40
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.producer_output(args)
        args = self.producer_fixture(8)
        del args[-1][self.module.CENSUS_METADATA_ONLY[0]]
        with self.assertRaises(ValueError):
            self.producer_output(args)
        args = self.producer_fixture(8)
        args[3]["material"].pop()
        with self.assertRaises(ValueError):
            self.producer_output(args)
        args = self.producer_fixture(8)
        args[3]["sourceCensus"] = args[3]["sourceCensus"][:-1]
        census_hash = hashlib.sha256(self.module.canonical(args[3]["sourceCensus"])).hexdigest()
        args[1]["census"] = args[2]["census"] = census_hash
        with self.assertRaises(ValueError):
            self.producer_output(args)
        args = self.producer_fixture(8)
        args[3]["configured"][169][0] = "foreign"
        graph_hash = hashlib.sha256(self.module.canonical(args[3]["configured"])).hexdigest()
        args[1]["graph"] = args[2]["graph"] = graph_hash
        with self.assertRaises(ValueError):
            self.producer_output(args)

    def test_explicit_receipt_full172_nine_shards_and_exact_dedup(self):
        self.fixture(False, receipt_dashboard=True)
        self.assertEqual(self.profile.roster, (172, 164, 93, 239))
        self.assertEqual((self.profile.shards, self.profile.targets, self.profile.census_rows,
                          self.profile.material_rows, self.profile.tu_count, self.profile.max_results),
                         (9, 113, 496, 527, 257, 1152))
        self.assertEqual([len(self.module.shard_indices(i, receipt_dashboard=True)) for i in range(9)], [21] * 8 + [4])
        self.assertEqual(self.module.shard_indices(8, receipt_dashboard=True), [168, 169, 170, 171])
        self.location(166, 0, 2, 1, "deadcode.DeadStores")
        self.location(168, 0, 1, 2, "deadcode.DeadStores")
        direct = self.merge()
        run = direct["runs"][0]
        self.assertEqual(run["automationDetails"]["id"], self.module.RECEIPT_CATEGORY + "/")
        props = run["properties"]
        self.assertEqual(
            (
                props["configuredUnitCount"], props["distinctTranslationUnits"], props["unconfiguredPotentialTUs"],
                props["headersUnassessed"], props["producerFindings"], props["routedOccurrences"],
                props["firstPartyResults"], props["deduplicatedOccurrences"], props["outsideSelectedFirstPartyScope"],
            ),
            (172, 164, 93, 239, 7, 6, 3, 3, 1),
        )
        self.assertEqual(props["repositoryCoverage"], "UNASSESSED")
        duplicate = next(row for row in run["results"] if row["properties"]["producerOccurrences"] == 3)
        self.assertEqual(duplicate["properties"]["producerUnits"], [0, 42, 168])
        args = [self.producer_fixture(shard) for shard in range(9)]
        self.assertEqual(args[-1][0]["indices"], [168, 169, 170, 171])
        self.assertEqual(args[-1][0]["schema"], self.profile.receipt_schema)
        complete = self.merge([self.producer_output(row) for row in args], expected=args[0][1])
        self.assertEqual(complete["runs"][0]["results"], run["results"])
        self.assertEqual(complete["runs"][0]["properties"]["configuredGraphSHA256"], args[0][1]["graph"])

    def test_receipt_and_both_historical_profiles_never_mix(self):
        for historical_mode in (False, True):
            self.fixture(historical_mode)
            old_output = self.outputs()[0]
            old_census = self.selected.source_census(self.census, 40)
            old_binding = self.binding.copy()
            old_producer = self.producer_fixture(0)
            self.fixture(False, receipt_dashboard=True)
            output = self.outputs()[0]
            census = self.selected.source_census(self.census, 40)
            with self.assertRaises(ValueError):
                self.module.decode_shard(output, self.binding, census, self.selected, extended=historical_mode)
            with self.assertRaises(ValueError):
                self.module.decode_shard(old_output, old_binding, old_census, self.selected, receipt_dashboard=True)
            with self.assertRaises(ValueError):
                self.producer_output(old_producer)
            with self.assertRaises(ValueError):
                self.module.from_verified_receipt(
                    self.module.canonical(self.producer_fixture(0)[0]), *self.producer_fixture(0)[1:],
                    self.selected, extended=historical_mode,
                )
            for schema, roster in ((self.module.SCHEMA, self.module.ROSTER),
                                   (self.module.EXTENDED_SCHEMA, self.module.EXTENDED_ROSTER)):
                for key, value in (("schema", schema), ("roster", list(roster))):
                    bad = copy.deepcopy(self.rows)
                    bad[0][key] = value
                    with self.assertRaises(ValueError):
                        self.outputs(bad)
        for bad in (None, 0, 1, "receipt", [], {}):
            with self.assertRaises(ValueError):
                self.module.shard_indices(0, receipt_dashboard=bad)
        with self.assertRaises(ValueError):
            self.module.shard_indices(0, extended=True, receipt_dashboard=True)
        for shard in (True, False, -1, 9):
            with self.assertRaises(ValueError):
                self.module.shard_indices(shard, receipt_dashboard=True)

    def test_receipt_last_four_and_all_nine_are_mandatory(self):
        self.fixture(False, receipt_dashboard=True)
        outputs = self.outputs()
        for bad in (outputs[:-1], [*outputs[:7], outputs[8], outputs[7]], [*outputs[:-1], outputs[0]]):
            with self.assertRaises(ValueError):
                self.merge(bad)
        for bad_units in ([168], [169, 168, 170, 171], [168, 169, 170, 172], [True, 169, 170, 171]):
            args = self.producer_fixture(8)
            args[0]["indices"] = bad_units
            with self.subTest(indices=bad_units), self.assertRaises(ValueError):
                self.producer_output(args)
        bad = copy.deepcopy(self.rows)
        bad[-1]["routes"].pop()
        with self.assertRaises(ValueError):
            self.outputs(bad)
        bad = copy.deepcopy(self.rows)
        bad[-1]["aggregate"]["selected"] = 21
        with self.assertRaises(ValueError):
            self.outputs(bad)
        bad = copy.deepcopy(self.rows)
        bad[-1]["receipt"] = bad[0]["receipt"]
        with self.assertRaises(ValueError):
            self.merge(self.outputs(bad))
        rows = copy.deepcopy(self.rows)
        for shard in rows:
            shard["aggregate"]["reported_findings"] = 0
            for record in shard["routes"]:
                record.update(producer_findings=0, withheld_by_policy=0, routes=[])
        complete_zero = self.merge(self.outputs(rows))["runs"][0]
        self.assertEqual(complete_zero["results"], [])
        self.assertEqual(complete_zero["properties"]["configuredUnitCount"], 172)
        self.assertEqual(complete_zero["properties"]["repositoryCoverage"], "UNASSESSED")

    def test_receipt_exact_graph_and_locked_material_census(self):
        self.fixture(False, receipt_dashboard=True)
        for field in ("configuredRows", "configuredDistinctTU", "configuredTargets", "notConfiguredTU", "headers"):
            args = self.producer_fixture(8)
            args[3]["counts"][field] -= 1
            with self.subTest(count=field), self.assertRaises(ValueError):
                self.producer_output(args)
        for field, column in (("extent", 1), ("native", 3)):
            args = self.producer_fixture(8)
            name = self.census[-2][0]
            row = next(item for item in args[3]["material"] if item[0] == name)
            row[column] = row[column] + 1 if column == 1 else "0" * 40
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.producer_output(args)
        args = self.producer_fixture(8)
        del args[-1][self.module.CENSUS_METADATA_ONLY[0]]
        with self.assertRaises(ValueError):
            self.producer_output(args)
        args = self.producer_fixture(8)
        args[3]["material"].pop()
        with self.assertRaises(ValueError):
            self.producer_output(args)
        args = self.producer_fixture(8)
        args[3]["sourceCensus"] = args[3]["sourceCensus"][:-1]
        census_hash = hashlib.sha256(self.module.canonical(args[3]["sourceCensus"])).hexdigest()
        args[1]["census"] = args[2]["census"] = census_hash
        with self.assertRaises(ValueError):
            self.producer_output(args)
        args = self.producer_fixture(8)
        args[3]["configured"][171][0] = "foreign"
        graph_hash = hashlib.sha256(self.module.canonical(args[3]["configured"])).hexdigest()
        args[1]["graph"] = args[2]["graph"] = graph_hash
        with self.assertRaises(ValueError):
            self.producer_output(args)

    def test_explicit_v29_all_configured_and_current_geometry(self):
        self.fixture(False, current_v29=True)
        args = [self.producer_fixture(shard) for shard in range(8)]
        outputs = [self.producer_output(row) for row in args]
        doc = self.merge(outputs, expected=args[0][1])
        run = doc["runs"][0]
        self.assertEqual(self.profile.roster, (166, 158, 126, 258))
        self.assertEqual((self.profile.targets, self.profile.census_rows, self.profile.material_rows,
                          self.profile.tu_count, self.profile.shards), (107, 542, 574, 284, 8))
        self.assertEqual(run["automationDetails"]["id"], self.module.V29_CATEGORY + "/")
        self.assertNotEqual(run["automationDetails"]["id"], self.module.CATEGORY + "/")
        self.assertEqual(run["columnKind"], "unicodeCodePoints")
        self.assertEqual(run["defaultEncoding"], "UTF-8")
        self.assertEqual(run["newlineSequences"], ["\r\n", "\r", "\n"])
        props = run["properties"]
        self.assertEqual((props["configuredUnitCount"], props["distinctTranslationUnits"],
                          props["unconfiguredPotentialTUs"], props["headersUnassessed"],
                          props["producerFindings"], props["routedOccurrences"],
                          props["firstPartyResults"], props["deduplicatedOccurrences"],
                          props["outsideSelectedFirstPartyScope"]), (166, 158, 126, 258, 5, 4, 3, 1, 1))
        self.assertEqual(props["scopeExclusions"], {"vendor_or_external": 1, "other_project": 0,
                                                    "compiler_or_system": 0})
        self.assertEqual(props["workflowRun"], args[0][1]["run"])
        for prop, key in (("compilerInventorySHA256", "compiler"), ("sourceCensusSHA256", "census"),
                          ("routeShapeSHA256", "route_shape")):
            self.assertEqual(props[prop], args[0][1][key])
        self.assertEqual(props["repositoryCoverage"], "UNASSESSED")
        self.assertEqual([len(self.module.shard_indices(i, current_v29=True)) for i in range(8)], [21] * 7 + [19])

    def test_v29_direct_owner_and_scope_counts_fail_closed(self):
        self.fixture(False, current_v29=True)
        args = self.producer_fixture(0)
        for key in ("dependency_command", "analyzer_command"):
            for name, value in (("pidfdObservation", False), ("knownDirectClose", False),
                                ("descendants", "CLOSED")):
                bad = copy.deepcopy(args)
                bad[0]["units"][0][key][name] = value
                with self.subTest(key=key, field=name), self.assertRaises(ValueError):
                    self.producer_output(bad)
                bad = copy.deepcopy(args)
                del bad[0]["units"][0][key][name]
                with self.subTest(key=key, absent=name), self.assertRaises(ValueError):
                    self.producer_output(bad)
        for field, value in (("vendor_or_external", 0), ("other_project", -1),
                              ("compiler_or_system", True), ("foreign", 0)):
            bad = copy.deepcopy(self.rows)
            bad[0]["routes"][2]["scope_exclusions"][field] = value
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.outputs(bad)

    def test_v29_complete_binding_and_historical_profiles_never_mix(self):
        self.fixture(False, current_v29=True)
        outputs = self.outputs()
        for bad in (outputs[:-1], list(reversed(outputs)), outputs[:-1] + [outputs[0]], outputs[:-1] + [""]):
            with self.assertRaises(ValueError):
                self.merge(bad)
        with self.assertRaises(ValueError):
            self.merge(outputs, current_v29=False)
        for extended, receipt in ((True, False), (False, True), (True, True)):
            with self.assertRaises(ValueError):
                self.module.scope(extended, receipt, True)
        for name in ("configuredRows", "configuredDistinctTU", "configuredTargets", "notConfiguredTU", "headers"):
            bad = copy.deepcopy(self.producer_fixture(0))
            bad[3]["counts"][name] -= 1
            with self.subTest(count=name), self.assertRaises(ValueError):
                self.producer_output(bad)

    def test_v29_merge_receipt_rechecks_complete_report_binding_and_counts(self):
        self.fixture(False, current_v29=True)
        args = [self.producer_fixture(shard) for shard in range(8)]
        doc = self.merge([self.producer_output(row) for row in args], expected=args[0][1])
        raw, expected = self.module.canonical(doc), args[0][1]
        text = self.module.encode_v29_merge(raw, expected)
        receipt = self.module.verify_v29_merge(text, raw, expected["head"], expected["run"])
        self.assertEqual(receipt["category"], self.module.V29_CATEGORY)
        self.assertEqual(receipt["sarif"], {"bytes": len(raw), "sha256": hashlib.sha256(raw).hexdigest()})
        self.assertEqual((receipt["producer"], receipt["routed"], receipt["unique"], receipt["outside"]), (5, 4, 3, 1))
        self.assertEqual(receipt["scope_exclusions"], {"vendor_or_external": 1, "other_project": 0,
                                                       "compiler_or_system": 0})
        for bad in ("", text + "\n", "?" + text, "A" * (self.module.V29_MERGE_OUTPUT_LIMIT + 1)):
            with self.assertRaises(ValueError):
                self.module.verify_v29_merge(bad, raw, expected["head"], expected["run"])
        for head, run in (("9" * 40, expected["run"]), (expected["head"], "99")):
            with self.assertRaises(ValueError):
                self.module.verify_v29_merge(text, raw, head, run)
        with self.assertRaises(ValueError):
            self.module.verify_v29_merge(text, raw + b" ", expected["head"], expected["run"])
        for name, value in (("configuredUnitCount", 165), ("producerFindings", 4), ("routedOccurrences", 3),
                            ("firstPartyResults", 2), ("outsideSelectedFirstPartyScope", 0),
                            ("scopeExclusions", {"vendor_or_external": 0, "other_project": 0, "compiler_or_system": 0}),
                            ("sourceCommit", "9" * 40), ("configuredScope", "REPOSITORY"), ("headersUnassessed", 0)):
            bad = copy.deepcopy(doc)
            bad["runs"][0]["properties"][name] = value
            with self.subTest(field=name), self.assertRaises(ValueError):
                self.module.encode_v29_merge(self.module.canonical(bad), expected)
        for key, value in (("automationDetails", {"id": self.module.CATEGORY + "/"}),
                           ("columnKind", "utf16CodeUnits"),
                           ("newlineSequences", ["\n"])):
            bad = copy.deepcopy(doc)
            bad["runs"][0][key] = value
            with self.subTest(field=key), self.assertRaises(ValueError):
                self.module.encode_v29_merge(self.module.canonical(bad), expected)
        bad = copy.deepcopy(doc)
        bad["runs"][0]["results"][0]["locations"][0]["physicalLocation"]["artifactLocation"]["uri"] = "third_party/raw.cpp"
        with self.assertRaises(ValueError):
            self.module.encode_v29_merge(self.module.canonical(bad), expected)
        wrong = copy.deepcopy(receipt)
        wrong["category"] = self.module.CATEGORY
        with self.assertRaises(ValueError):
            self.module.verify_v29_merge(base64.b64encode(self.module.canonical(wrong)).decode(), raw,
                                         expected["head"], expected["run"])

    def test_full8_current_complete_producer_join_scope_and_no_upload(self):
        self.fixture(False, current_full8=True)
        args = [self.producer_fixture(shard) for shard in range(8)]
        outputs = [self.producer_output(row) for row in args]
        doc = self.merge(outputs, expected=args[0][1])
        run = doc["runs"][0]
        self.assertEqual(self.profile.roster, (166, 158, 176, 333))
        self.assertEqual((self.profile.targets, self.profile.census_rows, self.profile.material_rows,
                          self.profile.tu_count, self.profile.shards), (107, 667, 702, 334, 8))
        self.assertEqual(run["automationDetails"]["id"], self.module.FULL8_CATEGORY + "/")
        self.assertNotEqual(run["automationDetails"]["id"], self.module.V29_CATEGORY + "/")
        props = run["properties"]
        self.assertEqual((props["configuredUnitCount"], props["distinctTranslationUnits"],
                          props["unconfiguredPotentialTUs"], props["headersUnassessed"],
                          props["producerFindings"], props["routedOccurrences"],
                          props["outsideSelectedFirstPartyScope"]), (166, 158, 176, 333, 5, 4, 1))
        self.assertEqual(props["configuredScope"], "FS_FULL8_CURRENT_LINUX_CPU_ONLY")
        self.assertEqual([props[name] for name in ("sourceRights", "containment", "repositoryCoverage")],
                         ["UNASSESSED"] * 3)
        self.assertEqual(props["uploadAdmission"], "NO")
        self.assertEqual(props["scopeExclusions"], {"vendor_or_external": 1, "other_project": 0,
                                                    "compiler_or_system": 0})
        self.assertEqual([len(self.module.shard_indices(i, current_full8=True)) for i in range(8)], [21] * 7 + [19])
        with self.assertRaises(ValueError):
            self.module.encode_v29_merge(self.module.canonical(doc), args[0][1])

    def test_full8_current_refuses_mixed_profiles_stale_shape_and_missing_shard(self):
        self.fixture(False, current_full8=True)
        outputs = self.outputs()
        for flags in ({"current_v29": True}, {"extended": True}, {"receipt_dashboard": True},
                      {"current_full8": 1}):
            with self.assertRaises(ValueError):
                self.merge(outputs, **flags)
        with self.assertRaises(ValueError):
            self.merge(outputs, current_full8=False)
        stale = dict(self.binding, route_shape=self.module.V29_ROUTE_SHAPE)
        with self.assertRaises(ValueError):
            self.merge(outputs, expected=stale)
        for incomplete in (outputs[:-1], [outputs[0]] + outputs[:-1], outputs[::-1]):
            with self.assertRaises(ValueError):
                self.merge(incomplete)

    def test_full8_current_requires_known_direct_and_exact_graph_material_counts(self):
        self.fixture(False, current_full8=True)
        args = self.producer_fixture(0)
        self.assertIsInstance(self.producer_output(args), str)
        for mutate in (
            lambda row: row[0]["units"][0]["dependency_command"].update(knownDirectClose=False),
            lambda row: row[0]["units"][0]["analyzer_command"].update(descendants="NONE"),
            lambda row: row[0]["public_finding_routes"][2]["scope_exclusions"].update(vendor_or_external=0),
            lambda row: row[3]["counts"].update(notConfiguredTU=126),
            lambda row: row[3]["counts"].update(headers=258),
            lambda row: row[3]["material"].pop(),
        ):
            changed = copy.deepcopy(args)
            mutate(changed)
            with self.assertRaises(ValueError):
                self.producer_output(changed)

    def test_full8_current_transport_primitive_profile_and_closed_scope(self):
        self.fixture(False, current_full8=True)
        for bad in (None, 0, "yes", []):
            with self.assertRaises(ValueError):
                self.module.scope(current_full8=bad)
        with self.assertRaises(ValueError):
            self.module.shard_indices(8, current_full8=True)
        rows = copy.deepcopy(self.rows)
        rows[0]["routes"][0].pop("scope_exclusions")
        with self.assertRaises(ValueError):
            self.outputs(rows)

    @staticmethod
    def r2_pin(raw):
        header = b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw
        return (len(raw), hashlib.sha256(raw).hexdigest(),
                hashlib.sha1(header, usedforsecurity=False).hexdigest(), hashlib.sha256(header).hexdigest())

    def r2_wires(self, outputs, frozen):
        self.assertEqual(len(outputs), len(frozen))
        for wire, (raw_pin, wire_pin) in zip(outputs, frozen, strict=True):
            raw = base64.b64decode(wire, validate=True)
            self.assertEqual(self.r2_pin(raw), raw_pin)
            self.assertEqual(self.r2_pin(wire.encode("ascii")), wire_pin)

    def test_full8_r2_complete_producer_scope_and_wire(self):
        self.fixture(False, current_full8_r2=True)
        self.assertEqual(self.r2_pin(self.module.canonical(self.census)), R2_CENSUS_PIN)
        self.r2_wires(self.outputs(), R2_WIRE_PINS)
        self.assertEqual([len(self.module.shard_indices(i, current_full8_r2=True)) for i in range(8)],
                         [21] * 7 + [19])
        args = [self.producer_fixture(shard) for shard in range(8)]
        outputs = [self.producer_output(row) for row in args]
        doc = self.merge(outputs, expected=args[0][1])
        run = doc["runs"][0]
        self.assertEqual(self.profile.roster, (166, 158, 176, 333))
        self.assertEqual((self.profile.targets, self.profile.census_rows, self.profile.material_rows,
                          self.profile.tu_count, self.profile.shards), (107, 667, 702, 334, 8))
        self.assertEqual(run["automationDetails"]["id"], self.module.FULL8_R2_CATEGORY + "/")
        self.assertNotEqual(run["automationDetails"]["id"], self.module.FULL8_CATEGORY + "/")
        props = run["properties"]
        keys = ("configuredUnitCount", "distinctTranslationUnits", "unconfiguredPotentialTUs",
                "headersUnassessed", "producerFindings", "routedOccurrences", "firstPartyResults",
                "deduplicatedOccurrences", "outsideSelectedFirstPartyScope")
        self.assertEqual(tuple(props[k] for k in keys), (166, 158, 176, 333, 5, 4, 3, 1, 1))
        self.assertEqual(props["configuredScope"], "FS_FULL8_R2_CURRENT_LINUX_CPU_ONLY")
        self.assertEqual([props[k] for k in ("sourceRights", "containment", "repositoryCoverage")],
                         ["UNASSESSED"] * 3)
        self.assertEqual(props["uploadAdmission"], "NO")
        self.assertEqual(props["scopeExclusions"], {"vendor_or_external": 1, "other_project": 0,
                                                    "compiler_or_system": 0})
        with self.assertRaises(ValueError):
            self.module.encode_v29_merge(self.module.canonical(doc), args[0][1])

    def test_full8_r2_refuses_mixed_profile_shape_and_wires(self):
        self.fixture(False, current_full8=True)
        old_outputs = self.outputs()
        self.r2_wires(old_outputs, R2_LEGACY_WIRE_PINS)
        self.assertEqual(self.merge(old_outputs)["runs"][0]["properties"]["configuredScope"],
                         "FS_FULL8_CURRENT_LINUX_CPU_ONLY")
        self.fixture(False, current_full8_r2=True)
        outputs = self.outputs()
        for flags in ({"extended": True}, {"receipt_dashboard": True}, {"current_v29": True},
                      {"current_full8": True}, {"current_full8_r2": 1}):
            with self.assertRaises(ValueError):
                self.merge(outputs, **flags)
        with self.assertRaises(ValueError):
            self.merge(outputs, current_full8_r2=False, current_full8=True)
        with self.assertRaises(ValueError):
            self.merge(outputs, expected=dict(self.binding, route_shape=self.module.FULL8_ROUTE_SHAPE))
        for wrong in (old_outputs, [old_outputs[0]] + outputs[1:], outputs[:-1],
                      [outputs[0]] + outputs[:-1], outputs[::-1]):
            with self.assertRaises(ValueError):
                self.merge(wrong)

    def test_full8_r2_exact_producer_owner_and_counts(self):
        self.fixture(False, current_full8_r2=True)
        args = self.producer_fixture(0)
        self.assertIsInstance(self.producer_output(args), str)
        for mutate in (
            lambda row: row[0]["units"][0]["dependency_command"].update(knownDirectClose=False),
            lambda row: row[0]["units"][0]["analyzer_command"].update(descendants="NONE"),
            lambda row: row[0]["public_finding_routes"][2]["scope_exclusions"].update(vendor_or_external=0),
            lambda row: row[3]["counts"].update(notConfiguredTU=126),
            lambda row: row[3]["counts"].update(headers=258),
            lambda row: row[3]["material"].pop(),
        ):
            changed = copy.deepcopy(args)
            mutate(changed)
            with self.assertRaises(ValueError):
                self.producer_output(changed)

    def test_full8_r2_closed_primitive_and_wire_refusals(self):
        self.fixture(False, current_full8_r2=True)
        for bad in (None, 0, "yes", []):
            with self.assertRaises(ValueError):
                self.module.scope(current_full8_r2=bad)
        with self.assertRaises(ValueError):
            self.module.shard_indices(8, current_full8_r2=True)
        rows = copy.deepcopy(self.rows)
        rows[0]["routes"][0].pop("scope_exclusions")
        with self.assertRaises(ValueError):
            self.outputs(rows)
        census = self.selected.source_census(self.census, 40)
        for name, path, value, raw_pin, wire_pin in R2_NEGATIVE_WIRE_PINS:
            row = copy.deepcopy(self.rows[0])
            dest = row
            for key in path[:-1]:
                dest = dest[key]
            dest[path[-1]] = value
            raw = self.module.canonical(row)
            wire = base64.b64encode(raw)
            with self.subTest(case=name):
                self.assertEqual(self.r2_pin(raw), raw_pin)
                self.assertEqual(self.r2_pin(wire), wire_pin)
                with self.assertRaises(ValueError):
                    self.module.decode_shard(wire.decode("ascii"), self.binding, census, self.selected,
                                             current_full8_r2=True)


R2_CENSUS_PIN = (58698,
 '8d50d7d14e14901331ee9c12ed2138dc93b80cfa31aa9de35c0db418026b0a37',
 '6157df16edcd43eee9d1df006eeaa95afc27f57f',
 '74cfd4ae07f9f5989fd68e6106aa6f51d2aca74a1eabb0666fd30fc8243a7bdd')
R2_WIRE_PINS = (((4908,
   '65c9bfdfd310c60fe23cf410d4cf9d0cdbb1e7b9c1fbffa77dbc18662a87db73',
   'c4ee1f46b8a2edd400fcecdfd43bc539e8557252',
   '1d95b9d9465b9c468064313218d449510a6c4ccf447cea6f66522440f7ae58cf'),
  (6544,
   'd0650f0584b30e2ab1305980b48c395523acac14269307a55bdbf300b7856f51',
   '5bb65a844f2c4a2fe07b7fb94eb5b281819ca6e7',
   '47c8de4e8073ba5eedda639aaff7dc34896265ccd4601e62ce724868d97bc622')),
 ((4736,
   '509259473eb350ea7f2110952426eac787470052128bcc302aad8d52df73df20',
   '904a790975a82d10a82505ce66636404ebf891ab',
   '8072159ac1a0cc77f4cf62508de9e8a2e403b932fcde3f8100f22eda548042e1'),
  (6316,
   'a88c99180aedc770769ccc690b29b33a6fa7a52657b9d08a78152feeede96846',
   'ad17517b4348697949c0deba75e311d3f7872f64',
   'e63432a03a0db631e98941d2358ba61534b41969652fb83b52e0592f024e3c54')),
 ((4827,
   '216a9f93001f2c248fc27d93f9acfb686c4007874222cf73a55bc95d5e0e73b5',
   '4c653e4fefb3835017831e797209c57a2b1e4558',
   '40bac6989f2b901f419a47a83c168133d06b47d1f205aff27a88dcf2e8fd9175'),
  (6436,
   'a4f0c61c6176d046043fcfc948fa5543e3aa0042b9ba975b92ba2bee74f25542',
   '6da2932341ee8aaf51b3f4dbeacdbce07139f4b6',
   '7ff1824db964f3d7c1639bb1eb6a3de6d85204156067f0d7d53c425b804dd39b')),
 ((4736,
   'ef053ed203ddab56e5c952f8e7322c43cf217d4def55501fe67267044910aec1',
   '5883bb372bf73badb593270959f5f1b986dc9331',
   'a2534aeffea973b31c48298fcc36512e46b2c7ed6152a64571d7c92dc06ce62b'),
  (6316,
   '738201ba99e3a80b951e8f0ed155df1ff0aed5084762c272cb4916fae49c29bb',
   '965372e75df588c3f3c22652ed41de8eccb614bc',
   'cf6a95ebf632967188ff21ae8a1c82ea1e8421337bd2c9448f99041af8ac8e2a')),
 ((4741,
   'cea8c92c371a20b698739b9d6cef7c3c07612c673a81be6c5f02c484bb72226e',
   '3a15fc0a12c21efaaa7d9f223e2ab3a15358139f',
   '75bea474b12eaf231286ec75af0d47e3d00af3da430e16f362dfaba519798231'),
  (6324,
   '7f86fd5bd3dc558b5dc4453a3df31e4a882d551b64df3bca7aba9ad8f346f194',
   '778c1b25bc7837b0645bc6cce2dd423a73323451',
   '1418ab4b3f1449ff0c9650a5f3ea0273591550b513b1d3a208eed1b04cd8df86')),
 ((4757,
   '334fb0a5861451ea0ea2b3d58299d9e9cdf3ca9617b7807c7885736acdee9292',
   'f0345a4a4a0beccd4f2fcc83c74234660a40ab84',
   '4bc4a14fc9110b5aeb4b7399cf4fe0ef86d85040c5740eb53b73816656d600f6'),
  (6344,
   '6f683b38a0fa005fc9dd46d0978b5dfccd084e1ecd4a17cf23b2f516dcf55b03',
   '5ae40686b70f6df8d77d0104747b5187c54153b5',
   '5b7ba55ba9e7431f336a749440e65bb3393e2ce5385daff12b4851320bc2e2ce')),
 ((4757,
   '34ab2593edd9b22d21c6f7eae1356622cf8ce9774b29c799577349b3c3b0a061',
   'd97ebba61d3471abdf0cb1b83c7ded7183fe3e09',
   'ea43709c6658c574ff3269096f4973e45564c684ab1f05461b5f11d9e8380f01'),
  (6344,
   'c5ccd84512c8aab8cde97550a5bcaf2cc2cecbe55edf6a8e8e8bfb62c759c416',
   '251f4dd7a657b0f5a106dfbfb68febb2315c3c13',
   'c98ece5b92240a7f20d88391540c11a68937fa189b4052ba14684f934541697f')),
 ((4483,
   'e5f37900035d22c64119a14c021ae8c95494867beb3d4307712087464dd6eeea',
   '7610ad7e3b4d994b06b4370a6a08d0d6de94c06d',
   '3ccb2b4df7ceb3389c98479c36711b3371d56aeea11979f2f69170a370310921'),
  (5980,
   '4d7f9ca37f1aaccc97b4a60374e0102841928b3a6409d4baf6f9e8401af1678f',
   '4366a2363a71499b4fcba9e9419a7f4f184daddc',
   'fa59f8406741b0cccc83a7ec35f94d8a9a189b9dccd431c54514b4dd42d81c51')))
R2_LEGACY_WIRE_PINS = (((4908,
   '2c3b0d9d3b19605c19c2840b022ade78efd195c9085d7c2eeb01b053cc12150a',
   '33c651071546db3f61d547619fb38a6827806af1',
   '034aeb21f3bd9d7cb1f90787b5ef48a6f30b67d7eaeceea7d08fd33b72853eed'),
  (6544,
   'c5c1b0d9e897c8f263a9b4444fdbfe1392a2ccff99b6417aa77a500aec23b2ef',
   '8d0f2eb9c6e6fff2df35fe71d6be488f39516f1d',
   '723f37b15841af62650d7cd906efcb75b58cd3fd70c863d6bcf9e7a59af8d9f6')),
 ((4736,
   'b428566959bef3b9e113384c164ab220cc6fb525d7a48c54417ca137c8eb05c1',
   '7313d334648050085610452ec0a2e2f68f085265',
   'db19048473fcbdd06e30108b4936814be1059341f2115393598a88704892af5f'),
  (6316,
   '8cad3c316b7eefc0ddccc17a7e91a28bbf6480215f9a4bba3d5d5867458d03d4',
   '41079dc1d23211bac7e85515f42d7836c4578657',
   'ac6980212ad0e0a3b96a2c91aba9ba420176fe70d71607ce7bc5f367d3f82973')),
 ((4827,
   'ddd01ecba7c29bdfc16654b4e3bbbd4a7c35b8ec5def874389760badb4ddd3a7',
   'def755275c0512e479907a2a7b0acbb2b8eaf014',
   'bfbfea165cb8d42993420d4fcc7e13d1d8b568f98f691526ec306172fbdcf7b6'),
  (6436,
   'd449638ab13a087ada744baffbf267651919f357ebdba8b25c1047ce05d2139f',
   'f7aebd79da58438f3ce4c835e42f3cb64e5a6f62',
   'ab273ab593fa09267693536765dd67202ab95798c6e07a1a910214c349ef8a0f')),
 ((4736,
   '549710836ddde7fbc7c15b3c7a1b8d75d47f97b2afb77604df727d42da570364',
   'ec6133b3142ac3441fd109330632bc72bba4df90',
   'fd4e2f5cdfc30735864f888c1ed1a3e8441fbf842158e5229d7c23067ed51a05'),
  (6316,
   '4a643221f04192f5579ebd27421125697f94606f3e3e40176c69b873d5a79b43',
   '67fd7c557a2a5d9088c20f1e83e37028a16c7a9b',
   'b81db31a4ae66811dc806161d2d2629bca3db0a195ab8d9e481e86cae7be8cb5')),
 ((4741,
   '16f4e34601349543420fec081482c54c1f9fa9ce5530057510c458b718f16f6c',
   'e349d586546123a86166d76f6fcabd822648ab67',
   '04f3e6f8c7e46bfa6eaa36f22fbe3a9ee62489c7953a97cd6aec35809f70235d'),
  (6324,
   '63beadbe03154bfeb72fd409445bb705d835bc9dd19fe89eaaae345f378b2f8c',
   'a61b4cdb5a0689971784f1c01170b767861825c2',
   '1dff31442c5627a8aabcaeff5503fd0ccb161e180de811ed2fc869b5ff757df1')),
 ((4757,
   'e9c3822f2d9ddfff0dcbe6fa9ac262a92899374e7ae55d2b8548b6152402b31f',
   'ae3e2e9d47b35c7f50b9e807ad3fe702f21c4f93',
   '241d25ab45e27526b4aab7292c59718b3bb4e12f52903cf77d23bdecd725e165'),
  (6344,
   'a81a619902f804cc4059877bd3919f1c3f36b4b3c55504b1fe258ddfc5a6e28d',
   'f4097382d789ef11cd2aafcc204f902c5aee236a',
   'bb048954b9f1ce298b291ccd71063e23c6312f36477f56c8ed54e11c31943455')),
 ((4757,
   'eac6d5fbc3fc7664b5c78cf508d5600a64f13ae3d956f40bca055cc58f6b8aed',
   'b4eac651550f47a26cd01adb8e0d78fb5e363b02',
   'de0b6f71fab500fd8e0307f3ad22cea29710850b4d2bc98e6198cf60f8ab431c'),
  (6344,
   'ee0c67d420d2f7ff7c019743e58b1165ea38ad8a37f37f65ae10cf51da13e2e7',
   '75c09cb9a02a4388cc7bbec0a08f79dc59995dc9',
   'bb6446f8daad7e4b1dce4005e87810084e7f4084519c8daa531f847b6f2d8e97')),
 ((4483,
   '51c3efd189020f007b0e52b75ea9d00f8e978db6f9d93ce1ae81cbc43f438b4f',
   'b4a6f4866d468f9792c7ca7c5fecefe25fdd60d2',
   '690c2807f20423caf644ca2b2f040eb9435aff818e9807eb2ed5df7d915722ec'),
  (5980,
   'bc483d53f634421b1f9279ffc8a21f49fc7143c8a89b999c2299bfd685bead41',
   '17d8980773ef71dd044c632a6a5071929c79a8a1',
   '21a97df816af612d622ba87b7043fba341c1b469b2edf74e305188153d11d4de')))
R2_NEGATIVE_WIRE_PINS = (('N01_old_schema',
  ('schema',),
  'flitz-fs-configured-clang-shard/5',
  (4908,
   '75c2de7eefb9a5b66c2f39c8317045e651fedd3b83288b3da65f2ca2589f8352',
   'd403ef40559243bf2ecf0fc899753a7193498a85',
   'bd7b2b8f710aa42372c1e518ff377c471834106064040d8a47dcb89f3439a72f'),
  (6544,
   '3fa2de048e14d53cf0876d622584fb267434fbe5eb5ef37f5055e5c25ba6c773',
   '8cc05dd8eb535e0194847b1b653f77ed6e7972a4',
   '041e01586bfb5e7483bd5ef0741a412af148147aac6b331f06d4dfac61db84ef')),
 ('N02_old_shape',
  ('binding', 'route_shape'),
  'b5a452931883ac64060621b826a74f76552db1fd4398157b32caac93f0c8e7aa',
  (4908,
   'e448762984c67240d3a9f8e4ef19baa7a1885e45931702b589d987c6c86e278a',
   'd7e17214db9054cb40d07efae50113eab47fe97a',
   '75d771f334e3dd47600e5fc1dc0f57634f9c42a6e30fca91052987abdbef14a7'),
  (6544,
   '1a86029e79e9dc4284718ca294cabc276ac3d4b52cb7b3619a7c75f7c933714a',
   'c10e45b66a45b4c266c3b4d98b6d21fd8751f9e1',
   '99b8e86a150869abaa9d3935635410a49d9853e42357c365829638f522d532b6')),
 ('N03_v29_shape',
  ('binding', 'route_shape'),
  '2a63fc96057c47fa6d5e0fea57d0852fd9c1210809d988015cbb484e87bacbed',
  (4908,
   'd0ef576de2d7dc3228be2dc3bbf95ef6b0d2a56bf58fe0fbb30e5b0f898a92c7',
   '86da1b1f121c4e0f231219ca6077722ef7e6812e',
   '23120a6618d5010513bbd0f097204df617f4ca0b5e71f53ba54881f308c5050f'),
  (6544,
   '698b80ce4ca91e6116a3735eae64ca1f1d0716f456e0248775d36d75ee2bfe40',
   'e2113dc98662303a6c0c1f20871b98391b64dd8e',
   'fb481920894a28456366e5a269064b76febc6bb4e22af77eb7c78051980ba9e8')),
 ('N04_head',
  ('binding', 'head'),
  '9999999999999999999999999999999999999999',
  (4908,
   '53dc7b8f9c5aa3fe70d04610cbecb5d3c9b231f9d81a83b7d09bb38086fef202',
   'b87e5a8fef8e7a5584eb947b5f7e467330b55492',
   'a7feb998e67048bd0645b2b9951a0405af6d7c0dbd8635605f43b57c3b706ba3'),
  (6544,
   'eaabcdd0e7f6b77bcfe4d88b33d5513a07ee467ef457bb9efed6e5f4292f596b',
   'c32eb3da8112a20dbc0e49d930a1c8a1dece48ca',
   'd43b3e69ca66eb36675a3ccaedb653494f16bfaeb276d1fcdadaa4a47b44aba5')),
 ('N05_tree',
  ('binding', 'tree'),
  '9999999999999999999999999999999999999999',
  (4908,
   'd1b647d334ffe6974bc5ed75187f0bc547eb2b48c463628e42ac48c5f6528904',
   '41c7390f06afd2c8a5736001392f9b084cb1279a',
   '3dae7a131d83c4e4c28fe952cee859b98f0a49221c3bda7eeb6cdb819762d799'),
  (6544,
   'bfa15c8fa64908fdb61642621c85db3763f844b89a985e7f673429917585dc32',
   'bcd5253f7237a9590d01a93724503e87b0fdef0d',
   '3abf4aa232114fbbb56bd8f6ca3bf20808a7e2b14100d7335185223aa4fc4690')),
 ('N06_manifest',
  ('binding', 'manifest'),
  '9999999999999999999999999999999999999999999999999999999999999999',
  (4908,
   '48858ae96466d3d6c0dbaf9506f78b0ae2b9f576cd79f0389f872be7a8e43e54',
   '6d35a9312edc11c17eb436c25214c00ffd2bb50f',
   'b3d8ba8969930397dbfc14563c5a42adaa6d6b15044ecedcf71aec05d9323f8b'),
  (6544,
   '51cecbc0af10109b26413f529f7dda276ab1957184e4d400339f6f04df39add1',
   '2e8ad301b87ebc48ff7de48707d6aea2086c4748',
   'b45d316652b5d1d0801dc3ae0f140c7175cf160c7c562fc79989539f2e53129a')),
 ('N07_graph',
  ('binding', 'graph'),
  '9999999999999999999999999999999999999999999999999999999999999999',
  (4908,
   '51ff8cdf7127261b6286a4dbf661ee273c55e4810390a230d8f6a8c4ed0c5069',
   '46ad0a9e258536a99f375a40bf91345861c63ba4',
   'cd2a0006e4375f585ff2cb90699438c24b822995f67f93184830d181fbc438a7'),
  (6544,
   'a6ba2d074104d60a452a757d9f17a4b81e4a226b9e0c76cad1c279cf57919bc5',
   '88356585761f10ab866c9f7cc6eda626451b7b58',
   '546f117e6e64f70bde3babc9e7fa66b797fbca4cde0246e5e80f17353412a160')),
 ('N08_compiler',
  ('binding', 'compiler'),
  '9999999999999999999999999999999999999999999999999999999999999999',
  (4908,
   '04e2288a6acb44f72a6db4949ee64b01639bb6547e6c5d82306408c18e1b137e',
   'ffe931e016cb042b3e1a9e25fdd79d73dfaa4cb0',
   '5c8a3e83cea6bae87f83245c93e520904ae2ee43fb4065eb5c036eee892dae31'),
  (6544,
   '2905d0c183b7afefa69322e4dc3e9a4a933a4a535898a9017f450b80f7cbfc8c',
   'd1f1637c0d32e419dcddf40c196ac6669e6f0b37',
   '7ac7d457434bf2768fb28cd55c1eec3b5e528aa7a2ee4a927895280a1920dd93')),
 ('N09_census',
  ('binding', 'census'),
  '9999999999999999999999999999999999999999999999999999999999999999',
  (4908,
   '79f2f56b84cb5669cfd558d247dff034629c98974f0cc15be4e8da6736c85bcc',
   '95d9b7c16e5ef5c160b89dfc11c1a8dc4ff72185',
   '18105aa68469296697b95de382c08ed70b4774e2e53c84b707401540da8d19ab'),
  (6544,
   '7b54531e63562da6f0d050196a6e6272228c4d1161f3d517893a758932017f80',
   'b95a12c70bab3dadb28abdd7b4a3f11fbe99c59d',
   'ec18193ee6f7d6cec556bfd88a5acb5491bbe774685edc3b027e82f8a8f9573d')),
 ('N10_run',
  ('binding', 'run'),
  '123457',
  (4908,
   'ef81e4a3f21623ffada2a0d19b2a971ea187d49729883b952dfbbf6dcda9609e',
   'a4fdb7425d3fd5ade4c7beb5830b94def5f070aa',
   '149f793c7dd9f25fc91f69349512b289ec5154c94f90b0343b6550accecc9dfc'),
  (6544,
   '9d0d3aeb5156527967e8eacc1936df1ba6251ac66da8179aa800675b5a599d6d',
   '5cfdd09587d898cac7411ae64db2c672f5a2d8c9',
   'e3de5b93bc612e8ee8b8a409ae4485b54d142bd787ccb2645a981feadf430d75')),
 ('N11_attempt',
  ('binding', 'attempt'),
  2,
  (4908,
   'fc90cffe6278c3400986982081bf9d8976f869967ab01b8c7a85230fbc3d2b70',
   '9c34bdf2a4a346b609bfc9777d36488d6b8c385b',
   'b67753d6af3d705f7885e61e9a78cdac1e8e355134085f3235316dc5bc29fdcc'),
  (6544,
   '6ac5374b8efe2926b0d2c2107fccf06a7fd9076c2a71cdb794331a7ff63472e8',
   'bac3af38ed65fabcb73dd9f6fbc293ddb0b7677c',
   '89a89ec6729b925c02260b0100a675c1770645a2f9cec5823bcfe015653e6906')),
 ('N12_attempt_bool',
  ('binding', 'attempt'),
  True,
  (4911,
   '9147479ed26e762f6f2b67e82c3fa8d26872e254097560096ad031f67e521ae8',
   'e2e497bb49add29c2c91c5b2d09cb93d028489e9',
   'f7948283b7a89ca4124cba8e2cb9e1ce8066ad4fb2563e87007c48b5190d6ebf'),
  (6548,
   '731d815b9f2c08edcf4899e0e805171b0d72bc1d51e33e277fea9303f6027917',
   '689e64bc66506bd68cbee0ad140949ec13411405',
   '70200bb8218f6efad1af54cd82f3f548213e01cd9e28df3c0e25f4cf2dc7b12a')),
 ('N13_shard_mismatch',
  ('shard',),
  1,
  (4908,
   'c204847bfa6d549b8cefd66d91ee509c9a4636d20bafb38b13c2eeb9fcf9971b',
   '4e1824f356f5439c5752861ff6b00c6c162fb33b',
   'd041fdc1ce4e98be738da46430d728807f3269901b3584b15b88fa637cc9140c'),
  (6544,
   'fd1be3d5b980e48173444aad2cf9d6e7bfe1d183f4395167efe55681802a74c0',
   '5d4de520f754817e6ba80984245f0bd653aebb48',
   '5102d61fde59abd20fb5ff0ec761e20a7d75e1ebcfb21f764e4cfa18a07ccb61')),
 ('N14_held',
  ('aggregate', 'held'),
  1,
  (4908,
   '1a17c3a1e2a5088de37167220dcc7621e60db386d61d623deeb0fb118038c0f9',
   'd7452fe2f4aa8e0d6451bcf5a776981c3b3abb1b',
   '7a75d831414ef5c07fce471c9ae3b2f73712fb943705ee618ba82d220f6f576a'),
  (6544,
   '9bcdebd8cb327eb0ae6ef06e8430e40b32b8ece7705cc1024eb9e74f46aad281',
   '57d4a46d8f0d02bbdf7e2c972c2918d2b88ddb86',
   'e55c27f765ec386d163209310a55a62f3c782da600210fce2d7c499c71a1b0e0')),
 ('N15_closed_bool',
  ('aggregate', 'dependency_closed'),
  True,
  (4910,
   '38d99ef47ec513831e1f40dc96ff3a3c589e445968cb4374956dba4c6c9970e5',
   'd2dfe0db13344f283a77dbd5d94f6b10dade6841',
   '4243db2808d71baa3986f158940d8b40620092fafe694e34dcba346241ba41d5'),
  (6548,
   'ba3617f32488571462de69f427fff95c6c69f7943f7a94c4b19c4ddd9792f27a',
   '5713fde896c1809dad791f06f568d257a4113af0',
   '3d55fe5b4538a1f1cd1bef596ec202f10d86043e9baf1a417750fc540d074440')),
 ('N16_roster_header',
  ('roster', 3),
  258,
  (4908,
   'eef277669d828e979fb0f8dfa6baf3a07da26d3f1148f888cf4c911ec819d03a',
   '1042df72a388cdf4a7f31467c0598e4b14733b67',
   'bb2ca3b47e89f0c30d2cc47f15f284ab9721719ec31ef3faefb7d2d20caf0dd3'),
  (6544,
   '84d61b2a7c3aff4495508a54f4ecad5e4cf38b2fbf1368e8cc494fd31d5efcee',
   '806333afc9eb4f7450c34422e1ded558fc2f0320',
   '11c1259fa2285504c01ec55884c5e4432e80eb2b8bd4e9d80de62c50f2a0dd3c')),
 ('N17_unit_order',
  ('routes', 0, 'unit'),
  1,
  (4908,
   '7d2448294db64002a52327609da5342cae6c744b8390e1b9218076b37db78ea7',
   '1fc36178779c83e273eb3ccaa6d3e0159734f682',
   'a868c8c4871dcbafc258d474ffe4d61477d8772874566fc8e7d28223b371ba06'),
  (6544,
   '21543e19b0f274ae7f4e25736ea2d5c7e53fe325758a64c56507a7bd5e0450bd',
   'd72f9cea9a85b24b0fc740502d31ba04a46a9e83',
   'cc22e9fd3ff9ded968c52ff1bd05466a03d45dc2b73b503cff1d1dfb2f4adc4d')),
 ('N18_excluded_sum',
  ('routes', 2, 'scope_exclusions', 'vendor_or_external'),
  0,
  (4908,
   '4bf5960a70665d93e3b1013398ab5bfcdeda5cf27da75b4810706ca09be25cda',
   '5f9b010854ff60ad1d14e5668aed65b9eb23e9c4',
   '00a11c01fb738d5b3ed1ae408f9cf4aaf6b20c0f020bde183961091c0c7d867a'),
  (6544,
   'a8013100af815168eb94bdf8ef0d6a6a6af761fef62cbe6ae433d5e899ff3e93',
   'e27b58f59eb34cc799dc5cca27c5f65fbf9c8be9',
   'bbe21e7a17e332fff7811c90516880810750aa07e268bae3f5ed3058707d4e52')),
 ('N19_route_state',
  ('routes', 0, 'state'),
  'UNASSESSED',
  (4898,
   'e4ac228f09abf050cc29e034313fe071f80131f02b9bbb716e6f54517ba192c3',
   'e3398c1dd9c333c697dc77433c5499614634042d',
   'f33926ce1da7fc32f1e36f8b4c348daec88aaff44904d7d819169bf3e01e6a66'),
  (6532,
   '18d5a234a2d1ef66a4ae897d7b6bf3dea97f971a18970a8faf13f8a25922bc4a',
   '31bc12042ba3364cb4c26be21ce7999e8e7b7ce7',
   'dcd3e62cd0c5de31c3b3a6619bd84ad4af6d31be5a57bf83967c053c229987c1')))
