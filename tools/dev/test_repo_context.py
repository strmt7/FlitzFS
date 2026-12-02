"""Regression checks for exact-blob source review ranges."""

import contextlib
import io
import unittest
from unittest.mock import patch

import repo_context


class ReviewRanges(unittest.TestCase):
    path = "src/example.cpp"
    blob = "a" * 40

    def row(self, path, blob, ranges):
        return f"| [Source](../../{path}) | `{blob}` | Ranges {ranges} | Reviewed |\n"

    def window(self, first, covered):
        output = io.StringIO()
        source = b"\n".join(str(n).encode() for n in range(1, 31))
        with patch.object(repo_context, "git", return_value=source), contextlib.redirect_stdout(output):
            shown = repo_context.print_source_window(self.path, self.blob, "revision", first, "baseline", covered)
        return output.getvalue(), shown

    def test_same_path_and_blob_resume_at_the_first_gap(self):
        ledger = self.row(self.path, "b" * 40, "1–30")
        ledger += self.row("src/other.cpp", self.blob, "1–30")
        ledger += self.row(self.path, self.blob, "12–20 · 1–10")
        ledger += self.row(self.path, self.blob, "19–25")
        ranges = repo_context.reviewed_ranges(ledger)[self.path, self.blob]
        output, shown = self.window(1, ranges)
        self.assertTrue(shown)
        self.assertIn(f"{self.path}:11-11 of 30", output)
        self.assertTrue(output.endswith(f"Next source position  {self.path}:26\n"))

    def test_full_coverage_and_explicit_revisit(self):
        self.assertEqual(self.window(1, [(1, 10), (11, 30)]), ("", False))
        output, shown = self.window(10, ())
        self.assertTrue(shown)
        self.assertIn(f"{self.path}:10-30 of 30", output)

    def test_refuses_invalid_bounds(self):
        with self.assertRaisesRegex(ValueError, "Invalid reviewed range"):
            repo_context.reviewed_ranges(self.row(self.path, self.blob, "8–7"))
        with self.assertRaisesRegex(ValueError, "extends past the end"):
            self.window(1, [(1, 31)])


if __name__ == "__main__":
    unittest.main()
