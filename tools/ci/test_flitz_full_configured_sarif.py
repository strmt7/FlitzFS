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

    def fixture(self, extended, *, receipt_dashboard=False, current_v29=False, current_full8=False):
        self.module = M
        self.selected = SELECTED
        self.assertIsNotNone(self.module)
        self.assertIsNotNone(self.selected)
        self.extended = extended
        self.receipt_dashboard = receipt_dashboard
        self.current_v29 = current_v29
        self.current_full8 = current_full8
        self.profile = self.module.scope(extended, receipt_dashboard, current_v29, current_full8)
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
            "route_shape": (self.module.FULL8_ROUTE_SHAPE if current_full8 else self.module.V29_ROUTE_SHAPE if current_v29 else "6" * 64),
            "census": hashlib.sha256(self.module.canonical(self.census)).hexdigest(),
            "run": "123456",
            "attempt": 1,
        }
        self.rows = []
        for shard in range(self.profile.shards):
            indices = self.module.shard_indices(shard, extended=self.extended, receipt_dashboard=self.receipt_dashboard, current_v29=self.current_v29, current_full8=self.current_full8)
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
        if current_v29 or current_full8:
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
            self.module.encode_shard(row, self.binding, census, self.selected, extended=self.extended, receipt_dashboard=self.receipt_dashboard, current_v29=self.current_v29, current_full8=self.current_full8)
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
        if self.current_v29 or self.current_full8:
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
            "indices": self.module.shard_indices(shard, extended=self.extended, receipt_dashboard=self.receipt_dashboard, current_v29=self.current_v29, current_full8=self.current_full8),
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
        self.assertEqual(self.profile.roster, (166, 158, 166, 325))
        self.assertEqual((self.profile.targets, self.profile.census_rows, self.profile.material_rows,
                          self.profile.tu_count, self.profile.shards), (107, 649, 684, 324, 8))
        self.assertEqual(run["automationDetails"]["id"], self.module.FULL8_CATEGORY + "/")
        self.assertNotEqual(run["automationDetails"]["id"], self.module.V29_CATEGORY + "/")
        props = run["properties"]
        self.assertEqual((props["configuredUnitCount"], props["distinctTranslationUnits"],
                          props["unconfiguredPotentialTUs"], props["headersUnassessed"],
                          props["producerFindings"], props["routedOccurrences"],
                          props["outsideSelectedFirstPartyScope"]), (166, 158, 166, 325, 5, 4, 1))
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
