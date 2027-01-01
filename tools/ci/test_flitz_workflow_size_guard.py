"""Invented Git tree records for the workflow platform byte guard."""

from __future__ import annotations

import unittest

from flitz_workflow_size_guard import (
    FS_CALIBRATION_EXPANSION_BYTES,
    MAX_TREE_WIRE,
    MAX_WORKFLOW_BYTES,
    Hold,
    fs_calibration_expansion,
    parse_tree,
    violations,
)


def row(name: str, size: int, mode: str = "100644", kind: str = "blob", oid: str = "a" * 40) -> bytes:
    return f"{mode} {kind} {oid} {size}\t.github/workflows/{name}\0".encode("ascii")


class WorkflowPlatformLimits(unittest.TestCase):
    def assert_hold(self, wire: bytes, code: str) -> None:
        with self.assertRaisesRegex(Hold, f"^{code}$"):
            parse_tree(wire)

    def test_exact_conservative_boundary_and_full_inventory(self):
        rows = parse_tree(row("b.yml", MAX_WORKFLOW_BYTES + 1) + row("a.yaml", MAX_WORKFLOW_BYTES))
        self.assertEqual([x.path for x in rows], [".github/workflows/a.yaml", ".github/workflows/b.yml"])
        self.assertEqual([x.path for x in violations(rows)], [".github/workflows/b.yml"])

    def test_r4_regression_sizes(self):
        rows = parse_tree(row("old.yml", 474462) + row("oversized.yml", 630106) + row("compact.yml", 489272))
        self.assertEqual([x.size for x in violations(rows)], [630106])

    def test_truncated_oversized_and_empty_tree_refused(self):
        self.assert_hold(row("good.yml", 1)[:-1], "TREE_WIRE")
        self.assert_hold(b"x" * (MAX_TREE_WIRE + 1), "TREE_WIRE")
        self.assert_hold(b"", "TREE_WIRE")

    def test_role_path_and_native_refused(self):
        self.assert_hold(row("bad.yml", 1, mode="120000"), "WORKFLOW_ROLE")
        self.assert_hold(row("nested/bad.yml", 1), "WORKFLOW_PATH")
        self.assert_hold(row("bad.YML", 1), "WORKFLOW_PATH")
        self.assert_hold(row("bad.yml", 1, oid="x" * 40), "TREE_ID_SIZE")
        self.assert_hold(row("bad.yml", -1), "TREE_ID_SIZE")

    def test_duplicate_and_case_alias_refused(self):
        x = row("good.yml", 1)
        self.assert_hold(x + x, "DUPLICATE_PATH")
        self.assert_hold(x + row("GOOD.yml", 1), "WORKFLOW_CASE_ALIAS")

    def test_all_other_records_are_explicitly_outside_workflow_set(self):
        self.assert_hold(row("README.md", 1), "NO_WORKFLOWS")
        self.assertEqual(len(parse_tree(row("README.md", 1) + row("good.yml", 1))), 1)

    def test_tree_count_is_bounded_before_record_allocation(self):
        wire = b"".join(row(f"w{i}.yml", 1) for i in range(513))
        self.assert_hold(wire, "TREE_COUNT")


    @staticmethod
    def expansion_fixture(body=b"      - name: exact\n", aliases=1):
        # The reviewed lexical anchor is followed by exact job-level aliases.
        return (b"jobs:\n  calibration:\n    steps: &calibration_steps\n" +
                body + b"\n  manual-configuration:\n" +
                b"    steps: *calibration_steps\n" * aliases)

    def test_fs_closed_expansion_exact_geometry(self):
        raw = self.expansion_fixture(b"      - name: exact\n", 63)
        block, aliases, estimated = fs_calibration_expansion(raw)
        self.assertEqual(aliases, 63)
        self.assertEqual(block, len(b"      - name: exact\n\n"))
        self.assertEqual(estimated, len(raw) + block * 63)

    def test_fs_expansion_detects_large_aliased_object_below_raw_cap(self):
        raw = self.expansion_fixture(b"      - name: " + b"x" * 80000 + b"\n", 63)
        self.assertLess(len(raw), MAX_WORKFLOW_BYTES)
        self.assertGreater(fs_calibration_expansion(raw)[2], FS_CALIBRATION_EXPANSION_BYTES)

    def test_fs_expansion_refuses_missing_foreign_duplicate_or_bad_order(self):
        raw = self.expansion_fixture(b"      - name: exact\n", 2)
        for candidate in (
            raw.replace(b"&calibration_steps", b"&foreign"),
            raw.replace(b"*calibration_steps", b"*foreign", 1),
            raw.replace(b"  manual-configuration:", b"  foreign:"),
            raw.replace(b"    steps: &calibration_steps\n", b"    steps: &calibration_steps\n" * 2),
            b"    steps: *calibration_steps\n" + raw,
            raw.replace(b"    steps: *calibration_steps\n", b""),
            raw.replace(b"      - name: exact\n", b"  forbidden:\n"),
            raw.replace(b"\n", b"\r\n"),
            raw.replace(b"      - name: exact\n", b"        other: &foreign\n"),
            raw.replace(b"      - name: exact\n", b"            nested: &foreign\n"),
            raw.replace(b"      - name: exact\n", b"            nested: [*calibration_steps]\n"),
            raw.replace(b"      - name: exact\n", b"            nested: {x: &foreign value}\n"),
            raw.replace(b"      - name: exact\n", b"        run: |2\n"),
            raw.replace(b"      - name: exact\n", b"      - run: |\n          echo okay\n        env: *calibration_steps\n"),
            raw.replace(b"      - name: exact\n", b"        foreign: |\n"),
            raw.replace(b"      - name: exact\n", b"\tforeign: &foreign\n"),
        ):
            with self.subTest(candidate_size=len(candidate)), self.assertRaises(Hold):
                fs_calibration_expansion(candidate)

    def test_fs_expansion_ignores_only_reviewed_block_scalar_contents(self):
        body = (b"      - name: exact\n        run: |\n"
                b"          sys.argv = [name, *args]\n"
                b"          echo '&foreign'\n"
                b"          steps: *calibration_steps\n")
        raw = self.expansion_fixture(body, 3)
        block, aliases, estimated = fs_calibration_expansion(raw)
        self.assertEqual(aliases, 3)
        self.assertEqual(block, len(body) + 1)
        self.assertEqual(estimated, len(raw) + block * 3)


if __name__ == "__main__":
    unittest.main()
