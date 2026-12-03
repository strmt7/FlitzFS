"""Regression checks for exact-blob source review ranges."""

import contextlib
import io
import subprocess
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


class ReviewSummary(unittest.TestCase):
    def test_batch_counts_canonical_lines_for_one_read_per_blob(self):
        first,second,empty="a"*40,"b"*40,"c"*40
        inventory=[("src/a.cpp",first),("include/a.hpp",first),("tools/t.py",second),("tests/empty.cpp",empty)]
        objects=[(first,b"one\r\ntwo\n"),(second,b"last line without newline"),(empty,b"")]
        stdout=b"".join(f"{blob} blob {len(data)}\n".encode()+data+b"\n" for blob,data in objects)
        with patch.object(repo_context.subprocess,"run",return_value=subprocess.CompletedProcess([],0,stdout)) as run:
            self.assertEqual(dict(repo_context.blob_line_counts(inventory)),{first:2,second:1,empty:0})
        self.assertEqual(run.call_args.kwargs["input"],f"{first}\n{second}\n{empty}\n".encode())
        with patch.object(repo_context.subprocess,"run",return_value=subprocess.CompletedProcess([],0,stdout[:-1])):
            with self.assertRaisesRegex(ValueError,"Incomplete canonical source"):
                dict(repo_context.blob_line_counts(inventory))

    def test_summary_counts_unique_checked_lines_for_the_exact_path_and_blob(self):
        first,second="a"*40,"b"*40
        inventory=[("src/a.cpp",first),("src/b.cpp",second),("tests/a.cpp",first)]
        ledger=(f"| [Source](../../src/a.cpp) | `{first}` | 1–2 | Exact |\n"
                f"| [Source](../../src/a.cpp) | `{first}` | Ranges 1–1 · 2–2 | Overlap |\n"
                f"| [Source](../../src/b.cpp) | `{first}` | 1–2 | Previous blob |\n"
                f"| [Source](../../tests/a.cpp) | `{first}` | Ranges 1–1 | Partial |\n")
        output=io.StringIO()
        with patch.object(repo_context,"review_revision",return_value=("commit","tree")), \
             patch.object(repo_context,"review_sources",return_value=iter(inventory)), \
             patch.object(repo_context,"blob_line_counts",return_value=iter([(first,2),(second,3)])), \
             patch.object(repo_context.Path,"read_text",return_value=ledger), \
             contextlib.redirect_stdout(output):
            repo_context.print_review_summary({"release_code_review":"ledger.md"})
        self.assertIn("src\t1\t1\t2\t3\n",output.getvalue())
        self.assertIn("tests\t0\t1\t1\t1\n",output.getvalue())
        self.assertIn("Total\t1\t2\t3\t4\n",output.getvalue())

    def test_short_review_row_leaves_a_pending_source_window(self):
        blob = "a" * 40
        path = "tests/a.cpp"
        ledger = f"| [Source](../../{path}) | `{blob}` | 1–2 | Short row |\n"
        with patch.object(repo_context,"review_revision",return_value=("commit","tree")), \
             patch.object(repo_context,"review_sources",return_value=iter([(path,blob)])), \
             patch.object(repo_context,"blob_line_counts",return_value=iter([(blob,3)])), \
             patch.object(repo_context.Path,"read_text",return_value=ledger), \
             patch.object(repo_context,"print_source_window") as show:
            repo_context.print_review_source({"release_code_review":"ledger.md"},path)
        show.assert_called_once_with(path,blob,"commit",1,"baseline",[(1,2)])


if __name__ == "__main__":
    unittest.main()
