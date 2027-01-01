"""Independent neutral input grammar/merging and file-owner controls."""

import argparse
import hashlib
import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import flitz_coverage_validate as cv

A = b"a\nb\nc\nd\n"
B = b"b\n"
C = b"c\n"
OBJECT = b"INVENTED-NOT-AN-EXECUTABLE\n"
PROFILE = b"INVENTED-NOT-A-COMPILER-PROFILE\n"
TOOLS = {"cc": {"version": "neutral", "binary": {"bytes": 1, "sha256": "3" * 64}}}


def SHA(b):
    return hashlib.sha256(b).hexdigest()


def fixture(compiler="clang"):
    rows = [("src/a.cpp", A), ("src/b.hpp", B), ("src/c.cpp", C)]
    return {
        "schema": "flitz-native-coverage-scope-v1",
        "repo": "FlitzZip",
        "head": "1" * 40,
        "lane": "neutral",
        "run": {"id": "local-neutral", "attempt": 1, "job": "controls"},
        "compiler": {
            "id": compiler,
            "version": "neutral",
            "flags_sha256": "2" * 64,
            "toolchain_sha256": SHA(cv.canonical(TOOLS)),
        },
        "source_files": [
            {"path": p, "bytes": len(b), "sha256": SHA(b), "lines": b.count(b"\n"), "class": "maintained"}
            for p, b in rows
        ],
        "compiled_sources": ["src/a.cpp", "src/b.hpp"],
        "uncompiled_sources": ["src/c.cpp"],
        "objects": [{"path": "test.o", "bytes": len(OBJECT), "sha256": SHA(OBJECT)}],
        "profile_inputs": [{"path": "fresh.profile", "bytes": len(PROFILE), "sha256": SHA(PROFILE)}],
        "registered_tests": ["contract", "expected_skip"],
        "passed_tests": ["contract"],
        "skipped_tests": ["expected_skip"],
    }


def producer_fixture(scope, empty, observed):
    return {
        "schema": cv.PRODUCER_SCHEMA,
        "state": "CAPTURE_COMPLETE",
        "repo": scope["repo"],
        "head": scope["head"],
        "lane": scope["lane"],
        "config_sha256": "4" * 64,
        "tools": TOOLS,
        "profile_count": 1,
        "profile_bytes": len(PROFILE),
        "profdata": {k: scope["profile_inputs"][0][k] for k in ("bytes", "sha256")},
        "scope_sha256": SHA(cv.canonical(scope)),
        "empty": {"bytes": len(empty), "sha256": SHA(empty)},
        "observed": {"bytes": len(observed), "sha256": SHA(observed)},
        "tests": {key: len(scope[key + "_tests"]) for key in ("registered", "passed", "skipped")},
        "actual_mount": False,
        "physical_gpu": False,
        "upload": False,
    }


def validated(scope, empty, observed):
    return cv.validate_reports(scope, empty, observed, cv.canonical(producer_fixture(scope, empty, observed)))


def record(l1=0, l2=0, b1=None, b2=None, call=0, path="src/a.cpp"):
    def b(value):
        return "-" if value is None else str(value)

    return (
        f"SF:{path}\nFN:1,private/source.cpp:example\nFNDA:{call},private/source.cpp:example\n"
        f"FNF:1\nFNH:{int(call > 0)}\nDA:1,{l1}\nDA:2,{l2}\n"
        f"BRDA:2,0,0,{b(b1)}\nBRDA:2,0,1,{b(b2)}\nBRF:2\n"
        f"BRH:{int((b1 or 0) > 0) + int((b2 or 0) > 0)}\n"
        f"LF:2\nLH:{int(l1 > 0) + int(l2 > 0)}\nend_of_record\n"
    ).encode()


BASE = record()
FIRST = record(3, 0, 3, 0, 3)
SECOND = record(1, 5, 0, 5, 1)
MERGED = b"SF:src/a.cpp\nDA:1,3\nDA:2,5\nLF:2\nLH:2\nend_of_record\n"


class ScopeTests(unittest.TestCase):
    def test_exact_canonical(self):
        data = fixture()
        self.assertEqual(cv.parse_scope(cv.canonical(data)), data)
        for repo in ("FlitzFS", "FlitzRAM"):
            data = fixture()
            data.update(repo=repo, head="1" * 40)
            self.assertEqual(cv.parse_scope(cv.canonical(data)), data)

    def test_invalid_scope_controls(self):
        mutations = (
            ("unknown-key", lambda x: x.update(extra=True)),
            ("empty-passed", lambda x: x.update(passed_tests=[])),
            ("overlap-tests", lambda x: x.update(passed_tests=["contract", "expected_skip"])),
            ("bad-head", lambda x: x.update(head="x" * 40)),
            ("zip-head-width", lambda x: x.update(head="1" * 64)),
            ("fs-head-width", lambda x: x.update(repo="FlitzFS", head="1" * 64)),
            ("ram-head-width", lambda x: x.update(repo="FlitzRAM", head="1" * 64)),
            ("bool-extent", lambda x: x["source_files"][0].update(bytes=True)),
            ("bad-digest", lambda x: x["source_files"][0].update(sha256="0" * 63)),
            ("uncompiled-missing", lambda x: x.update(uncompiled_sources=[])),
            ("compiled-overlap", lambda x: x.update(compiled_sources=["src/a.cpp", "src/b.hpp", "src/c.cpp"])),
            ("source-case-alias", lambda x: x["source_files"].insert(0, dict(x["source_files"][0], path="src/A.cpp"))),
            ("role-class", lambda x: x["source_files"][0].update({"class": "vendor"})),
            ("unknown-compiler", lambda x: x["compiler"].update(id="unsupported")),
            ("run-attempt", lambda x: x["run"].update(attempt=0)),
            ("source-cap", lambda x: x["source_files"][0].update(bytes=cv.SOURCE_CAP + 1)),
            ("empty-object", lambda x: x["objects"][0].update(bytes=0)),
            ("empty-profile-list", lambda x: x.update(profile_inputs=[])),
            ("profile-alias", lambda x: x["profile_inputs"][0].update(path="TEST.O")),
            (
                "llvm-two-profiles",
                lambda x: x["profile_inputs"].append(dict(x["profile_inputs"][0], path="second.profile")),
            ),
            ("profile-nohash", lambda x: x["profile_inputs"][0].update(sha256="x" * 64)),
            ("reserved-file", lambda x: x["objects"][0].update(path="NUL.o")),
            ("path-traversal", lambda x: x["objects"][0].update(path="../test.o")),
            ("duplicate-source", lambda x: x["source_files"].insert(0, dict(x["source_files"][0]))),
            ("unsorted-tests", lambda x: x.update(registered_tests=["expected_skip", "contract"])),
        )
        for name, mutate in mutations:
            with self.subTest(name=name):
                value = fixture()
                mutate(value)
                with self.assertRaises(cv.Refusal):
                    cv.parse_scope(cv.canonical(value))
        raw = cv.canonical(fixture())
        for bad in (
            raw[:-1],
            raw.replace(b'"schema":', b'"schema":"duplicate","schema":', 1),
            raw.replace(b'"bytes":8', b'"bytes":NaN', 1),
            raw.replace(b"{", b"{ ", 1),
        ):
            with self.assertRaises(cv.Refusal):
                cv.parse_scope(bad)


class ReportTests(unittest.TestCase):
    def test_exact_max_union_and_unmapped(self):
        wire, receipt = validated(fixture(), BASE + BASE, FIRST + SECOND)
        self.assertEqual(wire, MERGED)
        result = json.loads(receipt)
        self.assertEqual(result["empty_records"], 2)
        self.assertEqual(result["measured_records"], 2)
        self.assertEqual(
            result["totals"],
            dict(lines=2, lines_hit=2, branches=None, branches_hit=None, function_rows=1, function_rows_hit=1),
        )
        self.assertEqual(result["compiled_without_mapping"], ["src/b.hpp"])
        self.assertEqual(result["uncompiled_sources"], ["src/c.cpp"])
        self.assertEqual(result["report_sha256"], SHA(MERGED))
        self.assertEqual(result["coverage_mode"], "line-only-unique-da")
        self.assertFalse(result["branches_uploaded"])
        self.assertEqual(result["summary_discrepancy_paths"], [])
        self.assertEqual(result["mapped_without_uploaded_lines"], [])
        evidence = result["native_and_detail_files"][0]
        self.assertEqual(evidence["path"], "src/a.cpp")
        self.assertEqual(evidence["measured_unique"], {"LF": 2, "LH": 2, "BRF": 2, "BRH": 2})
        self.assertEqual([row["native"]["BRH"] for row in evidence["measured_records"]], [1, 1])
        self.assertEqual(result["profile_inputs"], fixture()["profile_inputs"])
        self.assertEqual(result["profile_inputs_sha256"], SHA(cv.canonical(fixture()["profile_inputs"])))
        self.assertNotIn(b"private/source.cpp", wire)
        self.assertNotIn(b"private/source.cpp", receipt)
        self.assertFalse(result["freshness_verified_here"])
        self.assertFalse(result["upload_performed"])

    def test_explicit_compiled_without_line_branch_mapping(self):
        empty_record = b"SF:src/b.hpp\nFNF:0\nFNH:0\nBRF:0\nBRH:0\nLF:0\nLH:0\nend_of_record\n"
        wire, receipt = validated(fixture(), BASE + empty_record, FIRST + SECOND + empty_record)
        self.assertEqual(wire, MERGED)
        result = json.loads(receipt)
        self.assertEqual(result["compiled_without_mapping"], ["src/b.hpp"])
        self.assertEqual([row["path"] for row in result["files"]], ["src/a.cpp"])
        self.assertEqual(result["uncompiled_sources"], ["src/c.cpp"])
        with self.assertRaises(cv.Refusal):
            validated(fixture(), BASE + empty_record, FIRST + SECOND)
        uncompiled = empty_record.replace(b"src/b.hpp", b"src/c.cpp")
        with self.assertRaises(cv.Refusal):
            validated(fixture(), BASE + uncompiled, FIRST + SECOND + uncompiled)
        different = empty_record.replace(b"LF:0\nLH:0", b"DA:1,1\nLF:1\nLH:1")
        with self.assertRaises(cv.Refusal):
            validated(fixture(), BASE + empty_record, FIRST + SECOND + different)

    def test_reorder_same_result_and_profile_scoped(self):
        scope = fixture()
        first, first_receipt = validated(scope, BASE, FIRST + SECOND)
        second, second_receipt = validated(scope, BASE, SECOND + FIRST)
        self.assertEqual(first, second)
        a, b = json.loads(first_receipt), json.loads(second_receipt)
        self.assertEqual(a["profile_sha256"], b["profile_sha256"])
        self.assertNotEqual(a["measured_sha256"], b["measured_sha256"])
        scope["compiler"]["flags_sha256"] = "4" * 64
        _, another = validated(scope, BASE, FIRST + SECOND)
        self.assertNotEqual(a["profile_sha256"], json.loads(another)["profile_sha256"])
        scope = fixture()
        scope["profile_inputs"][0]["sha256"] = "5" * 64
        _, another = validated(scope, BASE, FIRST + SECOND)
        altered = json.loads(another)
        self.assertEqual(a["profile_sha256"], altered["profile_sha256"])
        self.assertNotEqual(a["profile_inputs_sha256"], altered["profile_inputs_sha256"])

    def test_gcc_normalized_zero_numeric(self):
        gcc_base = record(b1=0, b2=0)
        output, receipt = validated(fixture("gcc"), gcc_base, FIRST)
        self.assertIn(b"BRDA:2,0,1,0\n", output)
        self.assertEqual(json.loads(receipt)["totals"]["branches_hit"], 1)

    def test_absent_function_rows_gcc(self):
        def no_functions(row):
            return b"\n".join(line for line in row.split(b"\n") if not line.startswith(b"FN"))

        wire, receipt = validated(fixture("gcc"), no_functions(BASE), no_functions(FIRST))
        self.assertIn(b"LF:2\nLH:1\n", wire)
        self.assertEqual(json.loads(receipt)["totals"]["function_rows"], 0)

    def test_report_refusals(self):
        bad = {
            "empty": b"",
            "no-lf": FIRST[:-1],
            "crlf": FIRST.replace(b"\n", b"\r\n"),
            "absolute": FIRST.replace(b"SF:src/a.cpp", b"SF:/src/a.cpp"),
            "backslash": FIRST.replace(b"SF:src/a.cpp", b"SF:src\\a.cpp"),
            "parent": FIRST.replace(b"SF:src/a.cpp", b"SF:src/../a.cpp"),
            "uncompiled": FIRST.replace(b"SF:src/a.cpp", b"SF:src/c.cpp"),
            "untracked": FIRST.replace(b"SF:src/a.cpp", b"SF:vendor/a.cpp"),
            "outside": b"LF:2\n" + FIRST,
            "unknown": FIRST.replace(b"LF:2", b"XX:2"),
            "duplicate-line": FIRST.replace(b"DA:1,3\n", b"DA:1,3\nDA:1,3\n"),
            "duplicate-branch": FIRST.replace(b"BRDA:2,0,0,3\n", b"BRDA:2,0,0,3\nBRDA:2,0,0,3\n"),
            "duplicate-fn": FIRST.replace(
                b"FN:1,private/source.cpp:example\n",
                b"FN:1,private/source.cpp:example\nFN:1,private/source.cpp:example\n",
            ),
            "duplicate-summary": FIRST.replace(b"LF:2\n", b"LF:2\nLF:2\n"),
            "wrong-line-total": FIRST.replace(b"LF:2", b"LF:3"),
            "wrong-branch-hit": FIRST.replace(b"BRH:1", b"BRH:3"),
            "wrong-line-hit": FIRST.replace(b"LH:1", b"LH:3"),
            "wrong-function-hit": FIRST.replace(b"FNH:1", b"FNH:2"),
            "out-of-bounds": FIRST.replace(b"DA:2,0", b"DA:5,0"),
            "zero-line": FIRST.replace(b"DA:1,3", b"DA:0,3"),
            "leading-zero": FIRST.replace(b"DA:1,3", b"DA:1,03"),
            "negative": FIRST.replace(b"DA:1,3", b"DA:1,-1"),
            "uint-overflow": FIRST.replace(b"DA:1,3", b"DA:1,18446744073709551616"),
            "pair-hole": FIRST.replace(b"BRDA:2,0,1,0", b"BRDA:2,1,1,0"),
            "branch-id": FIRST.replace(b"BRDA:2,0,1,0", b"BRDA:2,0,2,0"),
            "partial-pair": FIRST.replace(b"BRDA:2,0,1,0", b"BRDA:2,0,1,-"),
            "function-name": FIRST.replace(b"FNDA:3,private/source.cpp:example", b"FNDA:3,other"),
            "trailing": FIRST + b"extra\n",
            "missing-end": FIRST.replace(b"end_of_record\n", b""),
            "nested": FIRST.replace(b"LF:2\n", b"SF:src/b.hpp\nLF:2\n"),
            "control": FIRST.replace(b"LF:2", b"LF:\x002"),
            "utf8": FIRST.replace(b"LF:2", b"LF:\xff"),
            "no-count-lines": BASE,
            "different-profile": FIRST.replace(b"DA:2,0", b"DA:3,0"),
            "duplicate-geometry": FIRST + SECOND.replace(b"DA:2,5", b"DA:3,5"),
            "missing-branch-summary": FIRST.replace(b"BRF:2\n", b""),
        }
        for name, raw in bad.items():
            with self.subTest(name=name), self.assertRaises(cv.Refusal):
                validated(fixture(), BASE, raw)
        for empty in (
            FIRST,
            BASE + FIRST,
            BASE.replace(b"FNDA:0", b"FNDA:1"),
            BASE.replace(b"LH:0", b"LH:1"),
            BASE.replace(b"BRH:0", b"BRH:1"),
        ):
            with self.assertRaises(cv.Refusal):
                validated(fixture(), empty, FIRST)

    def test_folded_outcome_stable_whole_lane_line_only(self):
        empty = BASE.replace(b"BRF:2", b"BRF:1")
        measured = FIRST.replace(b"BRF:2", b"BRF:1").replace(b"BRH:1", b"BRH:0")
        other_empty = b"SF:src/b.hpp\nDA:1,0\nBRF:0\nBRH:0\nLF:1\nLH:0\nend_of_record\n"
        other_measured = other_empty.replace(b"DA:1,0", b"DA:1,7").replace(b"LH:0", b"LH:1")
        wire, receipt = validated(fixture(), empty + other_empty, measured + other_measured)
        normal, normal_receipt = validated(fixture(), BASE + other_empty, FIRST + other_measured)
        self.assertEqual(wire, normal)
        self.assertEqual(
            wire,
            b"SF:src/a.cpp\nDA:1,3\nDA:2,0\nLF:2\nLH:1\nend_of_record\n"
            b"SF:src/b.hpp\nDA:1,7\nLF:1\nLH:1\nend_of_record\n",
        )
        result = json.loads(receipt)
        self.assertEqual(result["coverage_mode"], "line-only-unique-da")
        self.assertEqual(json.loads(normal_receipt)["coverage_mode"], result["coverage_mode"])
        self.assertFalse(result["branches_uploaded"])
        self.assertEqual(result["summary_discrepancy_paths"], ["src/a.cpp"])
        self.assertEqual(result["compiled_without_mapping"], [])
        self.assertEqual(result["mapped_without_uploaded_lines"], [])
        self.assertIsNone(result["totals"]["branches"])
        self.assertIsNone(result["totals"]["branches_hit"])
        self.assertTrue(all(row["branches"] is None and row["branches_hit"] is None for row in result["files"]))
        a, b = result["native_and_detail_files"]
        self.assertEqual(a["measured_records"][0]["native"], {"LF": 2, "LH": 1, "BRF": 1, "BRH": 0})
        self.assertEqual(a["measured_unique"], {"LF": 2, "LH": 1, "BRF": 2, "BRH": 1})
        self.assertTrue(a["summary_discrepancy"])
        self.assertFalse(b["summary_discrepancy"])
        with self.assertRaises(cv.Refusal):
            validated(fixture("gcc"), empty, measured)

    def test_instantiation_summary_and_explicit_branch_only_file(self):
        empty = BASE.replace(b"LF:2", b"LF:3")
        measured = FIRST.replace(b"LF:2", b"LF:3").replace(b"LH:1", b"LH:2")
        branch_only = b"SF:src/b.hpp\nBRDA:1,0,0,-\nBRDA:1,0,1,-\nBRF:2\nBRH:0\nLF:0\nLH:0\nend_of_record\n"
        wire, receipt = validated(fixture(), empty + branch_only, measured + branch_only)
        self.assertEqual(wire, b"SF:src/a.cpp\nDA:1,3\nDA:2,0\nLF:2\nLH:1\nend_of_record\n")
        result = json.loads(receipt)
        self.assertEqual(result["mapped_without_uploaded_lines"], ["src/b.hpp"])
        self.assertEqual(result["compiled_without_mapping"], [])
        self.assertEqual(result["summary_discrepancy_paths"], ["src/a.cpp"])
        a, b = result["native_and_detail_files"]
        self.assertEqual(a["measured_records"][0]["native"]["LF"], 3)
        self.assertEqual(a["measured_unique"]["LF"], 2)
        self.assertEqual(a["measured_unique"]["LH"], 1)
        self.assertEqual(b["measured_unique"]["BRF"], 2)
        self.assertFalse(b["summary_discrepancy"])
        with self.assertRaises(cv.Refusal):
            validated(fixture(), BASE, measured)
        with self.assertRaises(cv.Refusal):
            validated(fixture(), empty + BASE, measured)
        with self.assertRaises(cv.Refusal):
            validated(fixture(), empty, measured.replace(b"DA:2,0", b"DA:3,0"))

    def test_producer_exact_raw_identity_before_normalization(self):
        scope = fixture()
        measured = FIRST.replace(b"LH:1", b"LH:2")
        producer = producer_fixture(scope, BASE, measured)
        raw = cv.canonical(producer)
        self.assertIn(b"LF:2\nLH:1\n", cv.validate_reports(scope, BASE, measured, raw)[0])
        for before, after in (
            (BASE.replace(b"LF:2", b"LF:3"), measured),
            (BASE, measured.replace(b"DA:1,3", b"DA:1,4")),
            (BASE, FIRST),
        ):
            with self.assertRaisesRegex(cv.Refusal, "producer-report-identity"):
                cv.validate_reports(scope, before, after, raw)
        for key, value in (
            ("state", "HOLD"),
            ("head", "0" * 40),
            ("scope_sha256", "0" * 64),
            ("tools", {"cc": {"version": "altered"}}),
            ("profdata", {"bytes": len(PROFILE), "sha256": "0" * 64}),
            ("tests", {"registered": 2, "passed": 0, "skipped": 1}),
        ):
            altered = dict(producer, **{key: value})
            with self.assertRaises(cv.Refusal):
                cv.validate_reports(scope, BASE, measured, cv.canonical(altered))


class PhysicalControls(unittest.TestCase):
    def prepare(self, path):
        source, build, evidence = (path / x for x in ("source", "build", "evidence"))
        (source / "src").mkdir(parents=True)
        build.mkdir()
        evidence.mkdir()
        for name, data in (("a.cpp", A), ("b.hpp", B), ("c.cpp", C)):
            (source / "src" / name).write_bytes(data)
        (build / "test.o").write_bytes(OBJECT)
        (build / "fresh.profile").write_bytes(PROFILE)
        (evidence / "scope.json").write_bytes(cv.canonical(fixture()))
        (evidence / "empty.lcov").write_bytes(BASE)
        (evidence / "measured.lcov").write_bytes(FIRST + SECOND)
        (evidence / "producer.json").write_bytes(cv.canonical(producer_fixture(fixture(), BASE, FIRST + SECOND)))
        return argparse.Namespace(
            scope=str(evidence / "scope.json"),
            source_root=str(source),
            build_root=str(build),
            empty=str(evidence / "empty.lcov"),
            measured=str(evidence / "measured.lcov"),
            producer=str(evidence / "producer.json"),
            output=str(evidence / "coverage.lcov"),
            receipt=str(evidence / "receipt.json"),
        )

    def test_physical_success_and_refuse_overwrite(self):
        with tempfile.TemporaryDirectory() as name:
            args = self.prepare(Path(name).resolve())
            cv.run(args)
            self.assertEqual(Path(args.output).read_bytes(), MERGED)
            self.assertEqual(json.loads(Path(args.receipt).read_bytes())["report_sha256"], SHA(MERGED))
            with self.assertRaises(cv.Refusal):
                cv.run(args)
            self.assertEqual(Path(args.output).read_bytes(), MERGED)

    def test_physical_mutation_prevents_output(self):
        for role in (
            "source/src/a.cpp",
            "source/src/c.cpp",
            "build/test.o",
            "build/fresh.profile",
            "evidence/measured.lcov",
            "evidence/producer.json",
        ):
            with self.subTest(role=role), tempfile.TemporaryDirectory() as name:
                root = Path(name).resolve()
                args = self.prepare(root)
                (root / role).write_bytes(b"changed\n")
                with self.assertRaises(cv.Refusal):
                    cv.run(args)
                self.assertFalse(Path(args.output).exists())
                self.assertFalse(Path(args.receipt).exists())

    def test_physical_refuse_source_output(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name).resolve()
            args = self.prepare(root)
            args.output = str(root / "source/src/coverage.lcov")
            args.receipt = str(root / "source/src/receipt.json")
            with self.assertRaises(cv.Refusal):
                cv.run(args)
            self.assertFalse(Path(args.output).exists())

    def test_symlink_refusal_without_os_privilege(self):
        info = mock.Mock(st_mode=0o120777, st_file_attributes=0)
        self.assertTrue(cv.is_link(info))
        with tempfile.TemporaryDirectory() as name:
            root = Path(name).resolve()
            args = self.prepare(root)
            original = cv.regular

            def simulated(path):
                if Path(path).name == "a.cpp":
                    raise cv.Refusal("file-type")
                return original(path)

            with mock.patch.object(cv, "regular", side_effect=simulated), self.assertRaises(cv.Refusal):
                cv.run(args)
            self.assertFalse(Path(args.output).exists())


def invented_elf(build_id, duplicate=False):
    """Metadata-only ELF note fixture, never executed or claimed as a binary."""
    note = struct.pack("<III", 4, 20, 3) + b"GNU\0" + bytes.fromhex(build_id)
    if duplicate:
        note += note
    ident = b"\x7fELF\x02\x01\x01" + bytes(9)
    header = struct.pack("<16sHHIQQQIHHHHHH", ident, 3, 62, 1, 0, 64, 0, 0, 64, 56, 1, 0, 0, 0)
    phdr = struct.pack("<IIQQQQQQ", 4, 4, 120, 0, 0, len(note), len(note), 4)
    return header + phdr + note


NATIVE_METRICS = ("branches", "functions", "instantiations", "lines", "mcdc", "regions")


def native_fixture_counts(lcov, measured):
    # Invented independent fixture summaries from the LCOV scalar tags, not
    # its unique DA/branch detail. Add genuinely separate excluded test/vendor/
    # generated map rows even when the maintained LCOV is empty.
    result = {}
    name = None
    tags = {}
    for line in lcov.decode().splitlines():
        if line.startswith("SF:"):
            name = line[3:]
            tags = {}
        elif line == "end_of_record" and name is not None:
            functions = [tags.get("FNF", 0), tags.get("FNH", 0)]
            lines = [tags.get("LF", 0), tags.get("LH", 0)]
            result[name] = {
                "branches": [tags.get("BRF", 0), tags.get("BRH", 0)],
                "functions": functions,
                "instantiations": functions.copy(),
                "lines": lines,
                "mcdc": [0, 0],
                "regions": lines.copy(),
            }
            name = None
        elif ":" in line:
            tag, value = line.split(":", 1)
            if tag in ("FNF", "FNH", "LF", "LH", "BRF", "BRH"):
                tags[tag] = int(value)
    for path in ("generated/opaque.hpp", "tests/only.cpp", "vendor/opaque.cpp"):
        result[path] = {k: [0, 0] if k in ("branches", "mcdc") else [1, int(measured)] for k in NATIVE_METRICS}
    return result


def native_fixture_document(rows):
    def summary(counts):
        out = {}
        for kind in NATIVE_METRICS:
            count, covered = counts[kind]
            value = {"count": count, "covered": covered, "percent": 100.0 * covered / count if count else 100}
            if kind in ("branches", "mcdc", "regions"):
                value["notcovered"] = count - covered
            out[kind] = value
        return out

    totals = {k: [sum(r[k][i] for r in rows.values()) for i in (0, 1)] for k in NATIVE_METRICS}
    return {
        "data": [
            {"files": [{"filename": p, "summary": summary(rows[p])} for p in sorted(rows)], "totals": summary(totals)}
        ],
        "type": "llvm.coverage.json.export",
        "version": "3.1.0",
    }


def grouped_fixture(pairs=((BASE, FIRST), (BASE, SECOND))):
    scope = fixture()
    del scope["profile_inputs"]
    ids = ("12" * 20, "34" * 20)
    binaries = {"bin/a": invented_elf(ids[0]), "bin/b": invented_elf(ids[1]), "lib/static.a": OBJECT}
    scope.update(
        schema=cv.GROUP_SCOPE_SCHEMA,
        test_attribution=cv.GROUP_ATTRIBUTION,
        static_objects=["lib/static.a"],
        objects=[{"path": path, "bytes": len(body), "sha256": SHA(body)} for path, body in binaries.items()],
        group_roster=[
            {"binary_path": path, "binary_pin4": cv.group_data_pin4(binaries[path]), "build_id": bid}
            for path, bid in zip(("bin/a", "bin/b"), ids, strict=True)
        ],
    )
    files = []
    attrs = {"text": "set", "eol": "lf"}
    source_data = {
        "src/a.cpp": A,
        "src/b.hpp": B,
        "src/c.cpp": C,
        "tests/only.cpp": b"test\n",
        "vendor/opaque.cpp": b"opaque\n",
        "generated/opaque.hpp": b"generated\n",
    }
    for row in scope["source_files"]:
        body = source_data[row["path"]]
        files.append(
            {
                **row,
                "git": cv.group_data_pin4(body)[2],
                "language": "native",
                "git_attributes": attrs,
                "normalization": "raw",
                "native_sha256": row["sha256"],
                "native_bytes": row["bytes"],
            }
        )
    files.append(
        {
            "path": "vendor/opaque.cpp",
            "git": "5" * 40,
            "language": "native",
            "class": "vendor",
            "sha256": None,
            "bytes": None,
            "lines": None,
            "git_attributes": {"text": "unset", "eol": "unset"},
            "normalization": None,
            "native_sha256": None,
            "native_bytes": None,
        }
    )
    files.append({**files[-1], "path": "generated/opaque.hpp", "git": "7" * 40, "class": "generated"})
    test_body = source_data["tests/only.cpp"]
    files.append(
        {
            "path": "tests/only.cpp",
            "git": cv.group_data_pin4(test_body)[2],
            "language": "native",
            "class": "test",
            "sha256": SHA(test_body),
            "bytes": len(test_body),
            "lines": 1,
            "git_attributes": attrs,
            "normalization": "raw",
            "native_sha256": SHA(test_body),
            "native_bytes": len(test_body),
        }
    )
    files.sort(key=lambda row: row["path"])
    tracked = [{k: row[k] for k in ("path", "git", "language", "class")} | {"mode": "100644"} for row in files]
    tracked.append(
        {"path": "docs/read me.md", "git": "6" * 40, "language": None, "class": "suffix-exempt", "mode": "100644"}
    )
    tracked.sort(key=lambda row: row["path"])
    graph = {
        "input_count": 4,
        "input_sha256": "7" * 64,
        "build_ninja_sha256": "8" * 64,
        "instrumented_targets": [
            {"target_sha256": digit * 64, "source_roles": ["src/a.cpp"], "artifact_count": 1, "status": "default-built"}
            for digit in "123"
        ],
        "counts": {"default-built": 3, "configured-not-default": 0, "object-library-deps-only": 0},
    }
    inventory = {
        **{k: scope[k] for k in ("repo", "head", "lane", "run")},
        "schema": cv.GROUP_INVENTORY_SCHEMA,
        "files": files,
        "compiled_maintained_native": scope["compiled_sources"],
        "uncompiled_maintained_native": scope["uncompiled_sources"],
        "default_build_graph": graph,
        "tracked_source_universe": {
            "schema": "flitz-tracked-source-universe-v1",
            "head": scope["head"],
            "tree": "9" * 40,
            "tree_roster_sha256": "a" * 64,
            "index_roster_sha256": "b" * 64,
            "tracked": len(tracked),
            "classified": len(files),
            "suffix_exempt": 1,
            "rows": tracked,
            "all_tracked_head_index_exact": True,
        },
        "all_other_languages_and_platforms_not_counted": True,
    }
    payload = {}
    groups = []
    whitelist = [{"path": row["path"], "sha256": row["sha256"]} for row in scope["source_files"][:2]]

    def reference(path, data):
        payload[path] = data
        return {"path": path, "pin4": cv.group_data_pin4(data)}

    inventory_by_path = {r["path"]: r for r in files}
    for index, (role, (empty, measured)) in enumerate(zip(scope["group_roster"], pairs, strict=True)):
        bid = role["build_id"]
        raw = reference(f"profiles/{bid}-{index + 1}_0-{index + 100}.profraw", PROFILE + bytes((index,)))
        folder = f"profile-groups/group-{index:03d}/"
        before, after = native_fixture_counts(empty, False), native_fixture_counts(measured, True)
        names = sorted(before.keys() | after.keys())
        zero = {k: [0, 0] for k in NATIVE_METRICS}
        partition = [
            {k: inventory_by_path[p][k] for k in ("path", "git", "class", "language")}
            | {"empty": before.get(p, zero), "measured": after.get(p, zero)}
            for p in names
        ]
        mapped = [r["path"] for r in partition if r["class"] == "maintained"]
        groups.append(
            {
                **role,
                "raw_profiles": [{**raw, "build_id": bid}],
                "merged_profile": reference(folder + "merged.profdata", PROFILE + bytes((index + 2,))),
                "empty_lcov": reference(folder + "empty.lcov", empty),
                "measured_lcov": reference(folder + "measured.lcov", measured),
                "source_whitelist": whitelist,
                "native_summary_empty": reference(
                    folder + "empty.native.json", cv.canonical(native_fixture_document(before))
                ),
                "native_summary_measured": reference(
                    folder + "measured.native.json", cv.canonical(native_fixture_document(after))
                ),
                "native_source_partition": partition,
                "mapped_maintained_sources": mapped,
                "no_maintained_mapping": not mapped,
            }
        )
    producer = {
        **{k: scope[k] for k in ("repo", "head", "lane", "run", "compiler")},
        "schema": cv.GROUP_PRODUCER_SCHEMA,
        "state": "CAPTURE_COMPLETE",
        "config_sha256": "4" * 64,
        "tools": TOOLS,
        "profile_count": 2,
        "profile_bytes": sum(len(payload[g["raw_profiles"][0]["path"]]) for g in groups),
        "guard_accounted_bytes": sum(map(len, binaries.values())) + sum(map(len, payload.values())),
        "scope_sha256": SHA(cv.canonical(scope)),
        "inventory_sha256": SHA(cv.canonical(inventory)),
        "groups": groups,
        "tests": {"registered": 2, "passed": 1, "skipped": 1},
        "actual_mount": False,
        "physical_gpu": False,
        "upload": False,
        "test_attribution": cv.GROUP_ATTRIBUTION,
    }
    return scope, inventory, producer, payload, binaries, source_data


def grouped_validated(scope, inventory, producer, payload):
    parsed = cv.parse_group_scope(cv.canonical(scope))
    return cv.validate_group_reports(
        parsed,
        cv.canonical(producer),
        cv.canonical(inventory),
        lambda ref, cap, minimum: payload[ref["path"]],
        Path("/fixture-source"),
    )


def line_record(rows, path="src/a.cpp"):
    return (
        f"SF:{path}\n"
        + "".join(f"DA:{line},{count}\n" for line, count in rows)
        + f"BRF:0\nBRH:0\nLF:{len(rows)}\nLH:{sum(count > 0 for _, count in rows)}\nend_of_record\n"
    ).encode()


class GroupedCoverageTests(unittest.TestCase):
    def test_exact_max_union_not_sum_or_branch_fusion(self):
        scope, inventory, producer, payload, _, _ = grouped_fixture()
        report, raw = grouped_validated(scope, inventory, producer, payload)
        receipt = json.loads(raw)
        self.assertEqual(report, MERGED)
        self.assertEqual(receipt["schema"], "flitz-native-coverage-receipt-v3")
        self.assertEqual(
            receipt["totals"],
            {
                "lines": 2,
                "lines_hit": 2,
                "branches": None,
                "branches_hit": None,
                "function_rows": None,
                "function_rows_hit": None,
            },
        )
        self.assertEqual(receipt["compiled_without_mapping"], ["src/b.hpp"])
        self.assertEqual(receipt["uncompiled_sources"], ["src/c.cpp"])
        self.assertEqual(receipt["group_roster_sha256"], SHA(cv.canonical(scope["group_roster"])))
        self.assertFalse(receipt["counts_scoped_to_one_profile"])
        self.assertFalse(receipt["branches_uploaded"])
        self.assertEqual(receipt["test_attribution"], "LANE_ONLY_NOT_PER_TEST")
        self.assertEqual(
            [g["native_and_detail_files"][0]["measured_unique"] for g in receipt["groups"]],
            [{"LF": 2, "LH": 1, "BRF": 2, "BRH": 1}, {"LF": 2, "LH": 2, "BRF": 2, "BRH": 1}],
        )

    def test_distinct_group_geometry_and_native_discrepancy(self):
        pairs = (
            (line_record([(1, 0), (2, 0)]), line_record([(1, 4), (2, 0)])),
            (
                line_record([(2, 0), (3, 0)]).replace(b"LF:2", b"LF:3"),
                line_record([(2, 7), (3, 0)]).replace(b"LF:2", b"LF:3"),
            ),
        )
        scope, inventory, producer, payload, _, _ = grouped_fixture(pairs)
        report, raw = grouped_validated(scope, inventory, producer, payload)
        self.assertEqual(report, b"SF:src/a.cpp\nDA:1,4\nDA:2,7\nDA:3,0\nLF:3\nLH:2\nend_of_record\n")
        receipt = json.loads(raw)
        self.assertEqual(receipt["summary_discrepancy_paths"], ["src/a.cpp"])
        self.assertEqual(receipt["groups"][1]["native_and_detail_files"][0]["measured_records"][0]["native"]["LF"], 3)
        self.assertEqual(receipt["groups"][1]["native_and_detail_files"][0]["measured_unique"]["LF"], 2)

    def test_explicit_empty_group_and_branch_only_complement(self):
        for other in (
            b"",
            b"SF:src/b.hpp\nBRDA:1,0,0,-\nBRDA:1,0,1,-\nBRF:2\nBRH:0\nLF:0\nLH:0\nend_of_record\n",
            b"SF:src/b.hpp\nBRF:0\nBRH:0\nLF:0\nLH:0\nend_of_record\n",
        ):
            with self.subTest(empty=not other):
                scope, inventory, producer, payload, _, _ = grouped_fixture(((BASE, FIRST), (other, other)))
                report, raw = grouped_validated(scope, inventory, producer, payload)
                receipt = json.loads(raw)
                self.assertEqual(report, b"SF:src/a.cpp\nDA:1,3\nDA:2,0\nLF:2\nLH:1\nend_of_record\n")
                self.assertEqual(receipt["groups"][1]["empty_records"], int(bool(other)))
                self.assertEqual(receipt["groups"][1]["raw_profiles"], producer["groups"][1]["raw_profiles"])
                self.assertIs(receipt["groups"][1]["no_maintained_mapping"], not other)
                self.assertEqual(
                    [r["path"] for r in receipt["groups"][1]["native_source_partition"] if r["class"] != "maintained"],
                    ["generated/opaque.hpp", "tests/only.cpp", "vendor/opaque.cpp"],
                )
                self.assertEqual(receipt["mapped_without_uploaded_lines"], ["src/b.hpp"] if other else [])
                self.assertEqual(receipt["compiled_without_mapping"], [] if other else ["src/b.hpp"])

    @staticmethod
    def repin_native(producer, payload, group_index, key, body):
        ref = producer["groups"][group_index][key]
        path = ref["path"]
        producer["guard_accounted_bytes"] += len(body) - len(payload[path])
        payload[path] = body
        ref["pin4"] = cv.group_data_pin4(body)

    def test_native_absolute_spelling_and_exact_excluded_roster(self):
        scope, inventory, producer, payload, _, _ = grouped_fixture()
        for key in ("native_summary_empty", "native_summary_measured"):
            ref = producer["groups"][0][key]
            value = json.loads(payload[ref["path"]])
            for row in value["data"][0]["files"]:
                row["filename"] = "/fixture-source/" + row["filename"]
            self.repin_native(producer, payload, 0, key, cv.canonical(value))
        report, raw = grouped_validated(scope, inventory, producer, payload)
        receipt = json.loads(raw)
        self.assertEqual(report, MERGED)
        self.assertEqual(receipt["groups"][0]["mapped_paths"], ["src/a.cpp"])
        self.assertEqual(
            receipt["groups"][0]["native_source_partition"], producer["groups"][0]["native_source_partition"]
        )
        self.assertEqual(
            [r["class"] for r in receipt["groups"][0]["native_source_partition"]],
            ["generated", "maintained", "test", "vendor"],
        )
        self.assertIsNone(receipt["totals"]["branches"])

    def test_native_unbound_alias_and_non_native_never_ignored(self):
        for replacement in ("/outside/a.cpp", "unknown/x.cpp", "./src/a.cpp", "src/c.cpp", "docs/read me.md"):
            scope, inventory, producer, payload, _, _ = grouped_fixture()
            for key, measured in (("native_summary_empty", False), ("native_summary_measured", True)):
                rows = native_fixture_counts(FIRST if measured else BASE, measured)
                rows[replacement] = rows.pop("src/a.cpp")
                self.repin_native(producer, payload, 0, key, cv.canonical(native_fixture_document(rows)))
            with self.assertRaises(cv.Refusal):
                grouped_validated(scope, inventory, producer, payload)
        scope, inventory, producer, payload, _, _ = grouped_fixture()
        for key, measured in (("native_summary_empty", False), ("native_summary_measured", True)):
            rows = native_fixture_counts(FIRST if measured else BASE, measured)
            rows["/fixture-source/src/a.cpp"] = rows["src/a.cpp"]
            self.repin_native(producer, payload, 0, key, cv.canonical(native_fixture_document(rows)))
        with self.assertRaisesRegex(cv.Refusal, "group-native-source-alias"):
            grouped_validated(scope, inventory, producer, payload)

    def test_native_summary_lcov_join_not_unique_detail_or_mutable_claim(self):
        scope, inventory, producer, payload, _, _ = grouped_fixture()
        group = producer["groups"][0]
        for key, measured, field in (
            ("native_summary_empty", False, "empty"),
            ("native_summary_measured", True, "measured"),
        ):
            rows = native_fixture_counts(FIRST if measured else BASE, measured)
            rows["src/a.cpp"]["lines"][0] += 1
            r = next(x for x in group["native_source_partition"] if x["path"] == "src/a.cpp")
            r[field]["lines"][0] += 1
            self.repin_native(producer, payload, 0, key, cv.canonical(native_fixture_document(rows)))
        with self.assertRaisesRegex(cv.Refusal, "group-native-lcov-summary"):
            grouped_validated(scope, inventory, producer, payload)

    def test_native_invalid_wire_identity_and_compact_claim_refusals(self):
        for mutation in (
            "version",
            "denominator",
            "total",
            "boolean",
            "nonzero",
            "percent",
            "extra",
            "duplicate",
            "pin",
        ):
            scope, inventory, producer, payload, _, _ = grouped_fixture()
            key = "native_summary_empty"
            ref = producer["groups"][0][key]
            value = json.loads(payload[ref["path"]])
            row = value["data"][0]["files"][0]["summary"]["lines"]
            if mutation == "version":
                value["version"] = "2.0.0"
            elif mutation == "denominator":
                row["count"] += 1
            elif mutation == "total":
                value["data"][0]["totals"]["lines"]["count"] += 1
            elif mutation == "boolean":
                row["count"] = True
            elif mutation == "nonzero":
                rows = native_fixture_counts(BASE, False)
                rows["tests/only.cpp"]["lines"][1] = 1
                value = native_fixture_document(rows)
            elif mutation == "percent":
                row["percent"] = -1
            elif mutation == "extra":
                row["unexpected"] = 0
            elif mutation == "duplicate":
                self.repin_native(
                    producer,
                    payload,
                    0,
                    key,
                    cv.canonical(value).replace(b'"version":', b'"version":"3.1.0","version":'),
                )
                with self.assertRaises(cv.Refusal):
                    grouped_validated(scope, inventory, producer, payload)
                continue
            elif mutation == "pin":
                payload[ref["path"]] += b" "
                with self.assertRaises(cv.Refusal):
                    grouped_validated(scope, inventory, producer, payload)
                continue
            self.repin_native(producer, payload, 0, key, cv.canonical(value))
            with self.assertRaises(cv.Refusal):
                grouped_validated(scope, inventory, producer, payload)
        for mutation in ("omit", "class", "git", "flag", "bool-count"):
            scope, inventory, producer, payload, _, _ = grouped_fixture()
            group = producer["groups"][0]
            row = group["native_source_partition"][0]
            if mutation == "omit":
                group["native_source_partition"].pop(0)
            elif mutation == "class":
                row["class"] = "vendor"
            elif mutation == "git":
                row["git"] = "f" * 40
            elif mutation == "flag":
                group["no_maintained_mapping"] = True
            else:
                row["empty"]["lines"][0] = True
            with self.assertRaises(cv.Refusal):
                grouped_validated(scope, inventory, producer, payload)

    def test_group_scope_identity_and_static_partition_refusals(self):
        for mutate in (
            lambda s: s["group_roster"][1].update(build_id=s["group_roster"][0]["build_id"]),
            lambda s: s["group_roster"][1].update(binary_path="bin/a"),
            lambda s: s["group_roster"][0].update(binary_pin4=s["group_roster"][1]["binary_pin4"]),
            lambda s: s.update(static_objects=[]),
            lambda s: s.update(static_objects=["bin/a", "lib/static.a"]),
            lambda s: s.update(test_attribution="PER_TEST"),
            lambda s: s["compiler"].update(id="gcc"),
        ):
            scope, _, _, _, _, _ = grouped_fixture()
            mutate(scope)
            with self.assertRaises(cv.Refusal):
                cv.parse_group_scope(cv.canonical(scope))

    def test_group_producer_orphan_alias_and_budget_refusals(self):
        for mutate in (
            lambda p: p["groups"][0].update(raw_profiles=[]),
            lambda p: p["groups"][0]["raw_profiles"][0].update(build_id="34" * 20),
            lambda p: p["groups"][1]["raw_profiles"][0].update(path=p["groups"][0]["raw_profiles"][0]["path"]),
            lambda p: p["groups"][0]["raw_profiles"].append(dict(p["groups"][0]["raw_profiles"][0])),
            lambda p: p["groups"][0].update(source_whitelist=[]),
            lambda p: p["groups"][0]["merged_profile"].update(path="profile-groups/group-001/merged.profdata"),
            lambda p: p["groups"][0]["binary_pin4"].__setitem__(1, "f" * 64),
            lambda p: p.update(profile_count=True),
            lambda p: p.update(profile_bytes=0),
            lambda p: p.update(guard_accounted_bytes=1),
            lambda p: p.update(scope_sha256="f" * 64),
            lambda p: p.update(inventory_sha256="f" * 64),
        ):
            scope, inventory, producer, payload, _, _ = grouped_fixture()
            mutate(producer)
            with self.assertRaises(cv.Refusal):
                grouped_validated(scope, inventory, producer, payload)

    def test_full_inventory_and_exact_graph_refusals(self):
        for mutate in (
            lambda i: i["files"].pop(0),
            lambda i: i["files"][-1].update(sha256="f" * 64),
            lambda i: i["tracked_source_universe"]["rows"][0].update(path=".git/config"),
            lambda i: i["tracked_source_universe"].update(suffix_exempt=0),
            lambda i: i["tracked_source_universe"].update(all_tracked_head_index_exact=False),
            lambda i: i["default_build_graph"]["counts"].update(**{"configured-not-default": False}),
            lambda i: i["default_build_graph"]["counts"].update(**{"default-built": 2}),
            lambda i: i["default_build_graph"]["instrumented_targets"][0].update(source_roles=["vendor/opaque.cpp"]),
        ):
            scope, inventory, producer, payload, _, _ = grouped_fixture()
            mutate(inventory)
            producer["inventory_sha256"] = SHA(cv.canonical(inventory))
            with self.assertRaises(cv.Refusal):
                grouped_validated(scope, inventory, producer, payload)

    def test_unpaired_maps_nonzero_baseline_and_geometry_refusals(self):
        for bad_pair in (
            (b"", FIRST),
            (FIRST, FIRST),
            (BASE, FIRST.replace(b"DA:2,0", b"DA:3,0")),
            (BASE, FIRST.replace(b"BRF:2", b"BRF:1")),
            (BASE, FIRST.replace(b"src/a.cpp", b"src/c.cpp")),
        ):
            scope, inventory, producer, payload, _, _ = grouped_fixture((bad_pair, (BASE, SECOND)))
            with self.assertRaises(cv.Refusal):
                grouped_validated(scope, inventory, producer, payload)
        scope, inventory, producer, payload, _, _ = grouped_fixture()
        ref = producer["groups"][0]["measured_lcov"]
        payload[ref["path"]] += b"\n"
        with self.assertRaises(cv.Refusal):
            grouped_validated(scope, inventory, producer, payload)

    def test_elf_note_identity_and_shape(self):
        bid = "12" * 20
        good = invented_elf(bid)
        self.assertEqual(cv.group_elf_id(lambda off, n: good[off : off + n], len(good)), bid)
        for bad in (
            good[:-1],
            b"\0" + good[1:],
            invented_elf(bid, True),
            invented_elf("00" * 20),
            good[:124] + b"\xff\xff\xff\xff" + good[128:],
        ):
            with self.assertRaises(cv.Refusal):
                cv.group_elf_id(lambda off, n, data=bad: data[off : off + n], len(bad))

    @unittest.skipUnless(sys.platform == "linux", "group file custody is Linux-specific")
    def test_group_read_known_git_identity_and_zero_extent(self):
        with tempfile.TemporaryDirectory() as name:
            path = Path(name).resolve() / "data"
            data = b"hello\n"
            path.write_bytes(data)
            expected = cv.group_data_pin4(data)
            self.assertEqual(expected[2], "ce013625030ba8dba906f756967f9e9ca394464a")
            self.assertEqual(expected[:2], [6, SHA(data)])
            observed, _ = cv.group_read(path, expected, 6, True)
            self.assertEqual(observed, data)
            wrong = list(expected)
            wrong[2] = "f" * 40
            with self.assertRaises(cv.Refusal):
                cv.group_read(path, wrong, 6, True)
            path.write_bytes(b"")
            self.assertEqual(cv.group_read(path, cv.group_data_pin4(b""), 0, True, minimum=0)[0], b"")

    @unittest.skipUnless(sys.platform == "linux", "group file custody is Linux-specific")
    def test_physical_group_pair_and_refuse_changed_or_extra_role(self):
        for mutation in (
            "none",
            "raw",
            "binary",
            "source",
            "extra",
            "alias",
            "report",
            "native",
            "test-source",
            "missing-vendor",
            "vendor-alias",
        ):
            with self.subTest(mutation=mutation), tempfile.TemporaryDirectory() as name:
                root = Path(name).resolve()
                scope, inventory, producer, payload, binaries, sources = grouped_fixture()
                source, work = root / "source", root / "work"
                build = work / "build"
                for base, rows in ((source, sources), (build, binaries), (work, payload)):
                    for path, body in rows.items():
                        role = base / path
                        role.parent.mkdir(parents=True, exist_ok=True)
                        role.write_bytes(body)
                for doc, value in (
                    ("scope.json", scope),
                    ("producer.json", producer),
                    ("coverage-inventory.json", inventory),
                ):
                    (work / doc).write_bytes(cv.canonical(value))
                args = argparse.Namespace(
                    scope=str(work / "scope.json"),
                    source_root=str(source),
                    build_root=str(build),
                    work_root=str(work),
                    inventory=str(work / "coverage-inventory.json"),
                    producer=str(work / "producer.json"),
                    output=str(work / "coverage.lcov"),
                    receipt=str(work / "coverage.receipt.json"),
                )
                raw = work / producer["groups"][0]["raw_profiles"][0]["path"]
                if mutation == "raw":
                    raw.write_bytes(b"changed")
                elif mutation == "binary":
                    (build / "bin/a").write_bytes(invented_elf("56" * 20))
                elif mutation == "source":
                    (source / "src/c.cpp").write_bytes(b"changed")
                elif mutation == "extra":
                    (work / "profiles/extra.profraw").write_bytes(b"extra")
                elif mutation == "alias":
                    (work / "profiles/alias.profraw").hardlink_to(raw)
                elif mutation == "report":
                    (work / producer["groups"][1]["measured_lcov"]["path"]).write_bytes(FIRST)
                elif mutation == "native":
                    p = work / producer["groups"][0]["native_summary_measured"]["path"]
                    p.write_bytes(p.read_bytes() + b" ")
                elif mutation == "test-source":
                    (source / "tests/only.cpp").write_bytes(b"changed")
                elif mutation == "missing-vendor":
                    (source / "vendor/opaque.cpp").unlink()
                elif mutation == "vendor-alias":
                    (source / "vendor/opaque.cpp").unlink()
                    (source / "vendor/opaque.cpp").hardlink_to(source / "generated/opaque.hpp")
                if mutation == "none":
                    self.assertEqual(cv.run_group(args), ("line-only-unique-da", 0))
                    self.assertEqual(Path(args.output).read_bytes(), MERGED)
                    with self.assertRaises(cv.Refusal):
                        cv.run_group(args)
                    self.assertEqual(Path(args.output).read_bytes(), MERGED)
                else:
                    with self.assertRaises(cv.Refusal):
                        cv.run_group(args)
                    self.assertFalse(Path(args.output).exists())
                    self.assertFalse(Path(args.receipt).exists())


if __name__ == "__main__":
    unittest.main()
