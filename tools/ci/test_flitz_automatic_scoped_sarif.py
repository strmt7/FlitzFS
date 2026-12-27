"""Original deterministic controls for the common completed-scope SARIF output."""

import copy
import hashlib
import unittest

from tools.ci import flitz_automatic_scoped_sarif as m


def context(profile):
    repository, width, _, _, _ = m.PROFILES[profile]
    return {
        "repository": repository,
        "profile": profile,
        "head": "1" * width,
        "tree": "2" * width,
        "run": "123",
        "material_sha256": "3" * 64,
        "policy_sha256": "4" * 64,
        "clang_version": m.VERSION,
    }


def unit(index, target, source, deps):
    return {
        "index": index,
        "target": target,
        "source": source,
        "basis_sha256": "5" * 64,
        "report_sha256": "6" * 64,
        "state": "OBSERVED_PRODUCER_LOCATION_JOIN",
        "column_kind": "unicodeCodePoints",
        "dependency_closed": True,
        "analyzer_closed": True,
        "public_dependencies": sorted(deps),
        "producer_findings": 0,
        "outside_scope": 0,
        "routes": [],
    }


def pin(raw, width):
    object_body = b"blob " + str(len(raw)).encode() + b"\0" + raw
    native = (
        hashlib.sha1(object_body, usedforsecurity=False) if width == 40 else hashlib.sha256(object_body)
    ).hexdigest()
    return {"bytes": len(raw), "sha256": hashlib.sha256(raw).hexdigest(), "native": native}


def fs_fixture():
    ctx = context("fs-configured-pilot-v1")
    body = b"first\tline\r\nsecond\rthird\vline\n"
    header = "include/flitzfs/check.hpp"
    test = "tests/test_block_iscsi_controlled_authority_v1.cpp"
    source = "src/native_security.cpp"
    units = [
        unit(3, "flitzfs_blake3", "third_party/blake3/c/blake3.c", []),
        unit(17, "flitzfs_block_iscsi_controlled_authority_tests", test, [header, test]),
        unit(128, "flitzfs_core", source, [header, source]),
    ]
    pins = {header: pin(body, 40), test: pin(b"int main(){}\n", 40), source: pin(b"int a;\n", 40)}
    return ctx, units, pins, {}, header, body


def reported_fixture():
    ctx, units, pins, bodies, header, body = fs_fixture()
    finding = {"path": header, "line": 1, "column": 11, "rule": "core.NullDereference"}
    units[0]["producer_findings"] = units[0]["outside_scope"] = 1
    units[1]["producer_findings"] = 3
    units[1]["outside_scope"] = 1
    units[1]["routes"] = [dict(finding), dict(finding)]
    units[2]["producer_findings"] = 1
    units[2]["routes"] = [{**finding, "line": 3, "rule": "unix.Malloc"}]
    bodies[header] = body
    return ctx, units, pins, bodies, header, body


class TestAutomaticScopedSarif(unittest.TestCase):
    def assert_hold(self, reason, fixture):
        ctx, units, pins, bodies, _, _ = fixture
        with self.assertRaisesRegex(ValueError, "^" + reason + "$"):
            m.build(ctx, units, pins, bodies)

    def test_complete_zero_not_repository_clean(self):
        ctx, units, pins, bodies, _, _ = fs_fixture()
        category, doc = m.build(ctx, units, pins, bodies)
        run = doc["runs"][0]
        self.assertRegex(category, "^flitz-clang-auto-v1-[a-z2-7]{52}$")
        self.assertEqual(run["automationDetails"]["id"], category + "/")
        self.assertEqual(run["columnKind"], "unicodeCodePoints")
        self.assertEqual(run["newlineSequences"], ["\r\n", "\r", "\n"])
        self.assertEqual(run["defaultEncoding"], "UTF-8")
        self.assertEqual(run["results"], [])
        self.assertEqual(run["properties"]["selectedUnitCount"], 3)
        self.assertEqual(run["properties"]["producerFindings"], 0)
        self.assertEqual(run["properties"]["repositoryCoverage"], "UNASSESSED")

    def test_exact_multiplicity_and_outside_scope(self):
        ctx, units, pins, bodies, header, body = reported_fixture()
        category, doc = m.build(ctx, units, pins, bodies)
        run = doc["runs"][0]
        prop = run["properties"]
        self.assertEqual(
            (prop["producerFindings"], prop["firstPartyResults"], prop["outsideSelectedFirstPartyScope"]), (5, 3, 2)
        )
        self.assertEqual([x["properties"]["producerUnit"] for x in run["results"]], [17, 17, 128])
        self.assertEqual([x["properties"]["retainedRouteOrdinal"] for x in run["results"]], [0, 1, 0])
        self.assertTrue(
            all(x["locations"][0]["physicalLocation"]["artifactLocation"]["uri"] == header for x in run["results"])
        )
        self.assertNotIn(body, m.canonical(doc))
        self.assertNotIn(b"level", m.canonical(doc))
        self.assertEqual(category, run["automationDetails"]["id"][:-1])

    def test_ordinary_current_edit_keeps_scope_category(self):
        ctx, units, pins, bodies, header, _ = fs_fixture()
        first, _ = m.build(ctx, units, pins, bodies)
        ctx.update(head="a" * 40, tree="b" * 40, run="124", material_sha256="7" * 64, policy_sha256="8" * 64)
        units[1]["report_sha256"] = "9" * 64
        units[1]["index"] += 1
        pins[header] = pin(b"updated source\n", 40)
        second, doc = m.build(ctx, units, pins, bodies)
        self.assertEqual(first, second)
        self.assertEqual(doc["runs"][0]["properties"]["sourceCommit"], "a" * 40)

    def test_basis_or_dependency_change_different_category(self):
        ctx, units, pins, bodies, _, _ = fs_fixture()
        first, _ = m.build(ctx, units, pins, bodies)
        units[1]["basis_sha256"] = "8" * 64
        second, _ = m.build(ctx, units, pins, bodies)
        self.assertNotEqual(first, second)
        units[1]["basis_sha256"] = "5" * 64
        extra = "src/added_scope.hpp"
        pins[extra] = pin(b"int x;\n", 40)
        units[1]["public_dependencies"].append(extra)
        units[1]["public_dependencies"].sort()
        third, _ = m.build(ctx, units, pins, bodies)
        self.assertNotEqual(first, third)
        self.assertNotEqual(second, third)

    def test_held_or_incomplete_unit_never_outputs(self):
        for key, value in (
            ("state", "HOLD"),
            ("dependency_closed", False),
            ("analyzer_closed", 1),
            ("report_sha256", "z" * 64),
        ):
            with self.subTest(key=key):
                data = fs_fixture()
                data[1][1][key] = value
                self.assert_hold("UNIT_NOT_COMPLETE", data)
        data = fs_fixture()
        data[1].pop()
        self.assert_hold("UNIT_COUNT", data)

    def test_count_truncation_or_bad_routed_part_never_outputs(self):
        data = reported_fixture()
        data[1][1]["routes"].pop()
        self.assert_hold("FINDING_ROSTER", data)
        data = reported_fixture()
        data[1][1]["outside_scope"] = 99
        self.assert_hold("FINDING_ROSTER", data)
        data = reported_fixture()
        data[1][1]["routes"][0]["path"] = "src/foreign.cpp"
        self.assert_hold("ROUTE", data)
        data = reported_fixture()
        data[1][1]["producer_findings"] = 258
        data[1][1]["outside_scope"] = 0
        data[1][1]["routes"] = [data[1][1]["routes"][0]] * 258
        self.assert_hold("FINDING_ROSTER", data)

    def test_source_geometry_exact_crlf_tab_and_unicode_control(self):
        data = reported_fixture()
        m.build(*data[:4])
        data[1][2]["routes"][0]["column"] = 12
        self.assert_hold("SOURCE_GEOMETRY", data)
        data = reported_fixture()
        data[1][2]["routes"][0]["line"] = 4
        data[1][2]["routes"][0]["column"] = 2
        self.assert_hold("SOURCE_GEOMETRY", data)
        data = reported_fixture()
        data[2][data[4]] = pin(b"\xff", 40)
        data[3][data[4]] = b"\xff"
        self.assert_hold("SOURCE_UTF8", data)

    def test_non_bmp_and_tab_code_points_not_utf16_or_bytes(self):
        data = reported_fixture()
        raw = b"\xf0\x9f\x98\x80\tX\r\nY\rZ\n"
        data[2][data[4]] = pin(raw, 40)
        data[3][data[4]] = raw
        for row in data[1][1]["routes"]:
            row["line"], row["column"] = 1, 4
        data[1][2]["routes"][0]["line"], data[1][2]["routes"][0]["column"] = 3, 2
        _, doc = m.build(*data[:4])
        self.assertEqual(doc["runs"][0]["columnKind"], "unicodeCodePoints")
        self.assertEqual(
            doc["runs"][0]["results"][0]["locations"][0]["physicalLocation"]["region"],
            {"startLine": 1, "startColumn": 4},
        )
        # The non-BMP character is one column rather than two UTF-16
        # code units or four UTF-8 bytes; the tab is one.
        data[1][1]["routes"][0]["column"] = 5
        self.assert_hold("SOURCE_GEOMETRY", data)
        data = fs_fixture()
        data[1][0]["column_kind"] = "utf16CodeUnits"
        self.assert_hold("COLUMN_KIND", data)

    def test_exact_source_identity_and_roster(self):
        data = reported_fixture()
        data[2][data[4]]["native"] = "a" * 40
        self.assert_hold("SOURCE_IDENTITY", data)
        data = reported_fixture()
        data[2][data[4]]["sha256"] = "a" * 64
        self.assert_hold("SOURCE_IDENTITY", data)
        data = reported_fixture()
        data[3].clear()
        self.assert_hold("BODY_ROSTER", data)
        data = fs_fixture()
        data[2]["src/unjoined.cpp"] = pin(b"int x;\n", 40)
        self.assert_hold("PIN_ROSTER", data)

    def test_closed_paths_roles_and_native_context(self):
        for name in ("../src/x.hpp", "src/../x.hpp", "/src/x.hpp", "src/x%20.hpp"):
            with self.subTest(name=name):
                data = fs_fixture()
                data[2][name] = pin(b"x", 40)
                self.assert_hold("PATH", data)
        data = fs_fixture()
        data[2]["src/vendor/x.hpp"] = pin(b"x", 40)
        self.assert_hold("PIN", data)
        data = fs_fixture()
        data[0]["head"] = "1" * 64
        self.assert_hold("NATIVE", data)
        data = fs_fixture()
        data[0]["repository"] = "strmt7/FlitzZip"
        self.assert_hold("PROFILE", data)
        data = fs_fixture()
        data[1][1]["public_dependencies"] = [data[4]]
        self.assert_hold("UNIT_SOURCE_NOT_JOINED", data)
        data = fs_fixture()
        data[1][0]["source"] = "third_party/blake3/c/other.c"
        self.assert_hold("FS_PILOT", data)

    def test_zip_and_ram_native_formats_distinct_actual_profiles(self):
        categories = []
        for profile in ("zip-configured-shard0-v1", "ram-direct7-v1", "ram-configured7-v1"):
            with self.subTest(profile=profile):
                ctx = context(profile)
                _, width, count, prefixes, _ = m.PROFILES[profile]
                units, pins = [], {}
                if profile.startswith("ram-"):
                    for index, (path, deps) in enumerate(sorted(m.RAM_DEPENDENCIES.items())):
                        units.append(unit(index, "original-selected", path, deps))
                        pins.update({name: pin(b"int x;\n", width) for name in deps})
                else:
                    for index in range(count):
                        path = prefixes[0] + f"unit{index:02}.cpp"
                        units.append(unit(index, "original-selected", path, [path]))
                        pins[path] = pin(b"int x;\n", width)
                path = units[0]["source"]
                units[0]["producer_findings"] = 1
                units[0]["routes"] = [{"path": path, "line": 1, "column": 1, "rule": "core.DivideZero"}]
                bodies = {path: b"int x;\n"}
                category, doc = m.build(ctx, units, pins, bodies)
                categories.append(category)
                self.assertEqual(doc["runs"][0]["properties"]["selectedUnitCount"], count)
                self.assertEqual(len(doc["runs"][0]["properties"]["sourceCommit"]), width)
                wrong = copy.deepcopy(units)
                wrong[-1]["index"] += 1
                with self.assertRaisesRegex(ValueError, "^UNIT_IDENTITY$"):
                    m.build(ctx, wrong, pins, bodies)
        self.assertEqual(len(set(categories)), 3)

    def test_exact_zip_research_and_ram_role_boundaries(self):
        names = m.ZIP_RESEARCH
        self.assertEqual(len(names), 10)
        self.assertTrue(all(m.first_party(name, m.ZIP_PREFIXES) for name in names))
        self.assertFalse(m.first_party("tools/research/unadmitted.cpp", m.ZIP_PREFIXES))
        selected = {name for deps in m.RAM_DEPENDENCIES.values() for name in deps}
        self.assertEqual((len(m.RAM_DEPENDENCIES), len(selected)), (7, 12))
        self.assertTrue(all(m.first_party(name, ("research/adaptive_page/",)) for name in selected))
        self.assertFalse(m.first_party("research/adaptive_page/untested.cpp", ("research/adaptive_page/",)))
        ctx = context("ram-direct7-v1")
        units, pins = [], {}
        for index, (path, deps) in enumerate(sorted(m.RAM_DEPENDENCIES.items())):
            units.append(unit(index, "ram-direct-cpu-selected", path, deps))
            pins.update({name: pin(b"x", 64) for name in deps})
        m.build(ctx, units, pins, {})
        units[0]["public_dependencies"].remove("research/adaptive_page/adaptive_page.hpp")
        with self.assertRaisesRegex(ValueError, "^RAM_SCOPE$"):
            m.build(ctx, units, pins, {})


if __name__ == "__main__":
    unittest.main()
