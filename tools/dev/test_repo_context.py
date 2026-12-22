"""Regression checks for exact-blob source review ranges."""

import contextlib
import io
import subprocess
import unittest
from unittest.mock import call, patch

import repo_context


class CheckoutCheck(unittest.TestCase):
    pin = "f" * 40
    root_scope = b"true\n\n"

    def issue_with(self, replies, pin=None):
        with patch.dict(repo_context.os.environ, {}, clear=True), \
             patch.object(repo_context, "checkout_git", side_effect=replies) as git:
            issue = repo_context.checkout_issue(self.pin if pin is None else pin)
        return issue, git

    def test_requires_full_oid_and_reads_exact_clean_head_without_mutation(self):
        for other in (self.pin[:12], "main", "f" * 39, "g" * 40, "", "f" * 65):
            with self.subTest(other=other):
                issue, git = self.issue_with([], other)
                self.assertIn("full", issue)
                git.assert_not_called()
        for pin in (self.pin, "e" * 64):
            line = (pin + "\n").encode()
            issue, git = self.issue_with([self.root_scope, line, b"H owned\0", b"", line],
                                         pin.upper())
            self.assertIsNone(issue)
            self.assertEqual(git.call_args_list, [
                call("rev-parse", "--is-inside-work-tree", "--show-prefix"),
                call("rev-parse", "--verify", "HEAD"),
                call("ls-files", "-v", "-z"),
                call("status", "--porcelain=v1", "-z", "--untracked-files=all",
                     "--ignore-submodules=none"),
                call("rev-parse", "--verify", "HEAD"),
            ])

    def test_rejects_mismatch_hidden_changes_dirty_untracked_and_head_move(self):
        line = (self.pin + "\n").encode()
        foreign = b"a" * 40 + b"\n"
        for replies, message in (
            ([b"true\nnested/\n"], "worktree"),
            ([self.root_scope, foreign], "differs"),
            ([self.root_scope, line, b"S owned\0"], "hides"),
            ([self.root_scope, line, b"h owned\0"], "hides"),
            ([self.root_scope, line, b"H owned\0", b" M private\0"], "tracked changes"),
            ([self.root_scope, line, b"H owned\0", b"?? private\0"], "untracked"),
            ([self.root_scope, line, b"H owned\0", b"", foreign], "changed"),
        ):
            with self.subTest(message=message):
                issue, git = self.issue_with(replies)
                self.assertIn(message, issue)
                self.assertEqual(git.call_count, len(replies))
        with patch.dict(repo_context.os.environ, {"GIT_INDEX_FILE": "private"}, clear=True), \
             patch.object(repo_context, "checkout_git") as git:
            self.assertIn("overridden", repo_context.checkout_issue(self.pin))
        git.assert_not_called()

    def test_early_result_and_git_warning_do_not_emit_private_arguments_or_paths(self):
        argv = ["repo_context.py", "--check-checkout", self.pin]
        for extra, error in (([], 1), (["private-path"], 2)):
            out, err = io.StringIO(), io.StringIO()
            warning = subprocess.CompletedProcess([], 0, b"", b"warning: private-path")
            with self.subTest(error=error), patch("sys.argv", argv + extra), \
                 patch.dict(repo_context.os.environ, {}, clear=True), \
                 patch.object(repo_context, "load") as load, \
                 patch.object(repo_context.subprocess, "run", return_value=warning) as run, \
                 contextlib.redirect_stdout(out), contextlib.redirect_stderr(err), \
                 self.assertRaises(SystemExit) as exit:
                repo_context.main()
            self.assertEqual(exit.exception.code, error)
            self.assertEqual(out.getvalue(), "")
            self.assertTrue(err.getvalue().startswith("FlitzFS checkout check failed: "))
            self.assertNotIn("private-path", err.getvalue())
            load.assert_not_called()
            if extra:
                run.assert_not_called()
            else:
                run.assert_called_once_with(
                    ["git", "--no-optional-locks", "--no-lazy-fetch", "--no-replace-objects",
                     "-c", "core.fsmonitor=false", "rev-parse", "--is-inside-work-tree", "--show-prefix"],
                    cwd=repo_context.ROOT, stdin=subprocess.DEVNULL, capture_output=True, timeout=5,
                )


    def test_clean_checkout_result_bypasses_ledger_lookup(self):
        out, err = io.StringIO(), io.StringIO()
        with patch("sys.argv", ["repo_context.py", "--check-checkout", self.pin]), \
             patch.object(repo_context, "checkout_issue", return_value=None) as verify, \
             patch.object(repo_context, "load") as load, \
             contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            repo_context.main()
        verify.assert_called_once_with(self.pin)
        self.assertEqual(out.getvalue(), repo_context.CHECKOUT_OK + "\n")
        self.assertEqual(err.getvalue(), "")
        load.assert_not_called()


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


class ReviewRevision(unittest.TestCase):
    def test_review_lookup_reuses_the_local_only_git_flags(self):
        blob = "a" * 40
        with patch.object(repo_context.subprocess, "check_output", return_value=b"source\n") as read:
            self.assertEqual(repo_context.git("cat-file", "blob", blob), b"source\n")
        read.assert_called_once_with(
            ["git", "--no-optional-locks", "--no-lazy-fetch", "--no-replace-objects",
             "cat-file", "blob", blob],
            cwd=repo_context.ROOT, stdin=subprocess.DEVNULL, timeout=5,
        )

    def test_current_window_uses_head_without_opening_a_baseline_receipt(self):
        commit, tree, blob = "1" * 40, "2" * 40, "3" * 40
        state = {"cloud_initial_release_code_review": "historical.json"}
        output = io.StringIO()
        replies = [f"{commit}\n{tree}\n".encode(),
                   f"100644 blob {blob}\tsrc/example.cpp\0".encode(), b"current source\n"]
        with patch("sys.argv", ["repo_context.py", "--review-current", "src/example.cpp:1"]), \
             patch.object(repo_context, "load", return_value=state) as load, \
             patch.object(repo_context, "git", side_effect=replies) as git, \
             contextlib.redirect_stdout(output):
            repo_context.main()
        load.assert_called_once_with(repo_context.STATE)
        self.assertEqual(git.call_args_list, [call("rev-parse", "HEAD", "HEAD^{tree}"),
                                              call("ls-tree", "-r", "-z", tree),
                                              call("cat-file", "blob", blob)])
        self.assertEqual(output.getvalue(),
                         f"src/example.cpp:1-1 of 1 | blob {blob} | current {commit}\n"
                         "     1  current source\n")

    def test_baseline_still_requires_the_recorded_tree(self):
        commit, tree = "1" * 40, "2" * 40
        state = {"cloud_initial_release_code_review": "historical.json"}
        receipt = {"source_commit": commit, "source_tree": tree}
        for seen in (tree, "3" * 40):
            with self.subTest(seen=seen), \
                 patch.object(repo_context, "load", return_value=receipt) as load, \
                 patch.object(repo_context, "git", return_value=f"{commit}\n{seen}\n".encode()) as git:
                if seen == tree:
                    self.assertEqual(repo_context.review_revision(state, current=False), (commit, tree))
                else:
                    with self.assertRaisesRegex(ValueError, "baseline tree differs"):
                        repo_context.review_revision(state, current=False)
                load.assert_called_once_with("historical.json")
                git.assert_called_once_with("rev-parse", commit, f"{commit}^{{tree}}")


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
        reply = f"{blob} blob 5\na\nb\nc\n".encode()
        with patch.object(repo_context, "review_revision", return_value=("commit", "tree")), \
             patch.object(repo_context, "review_sources", return_value=iter([(path, blob)])), \
             patch.object(repo_context.subprocess, "run", return_value=subprocess.CompletedProcess([], 0, reply)), \
             patch.object(repo_context.Path, "read_text", return_value=ledger), \
             patch.object(repo_context, "print_source_window") as show:
            repo_context.print_review_source({"release_code_review": "ledger.md"}, path)
        show.assert_called_once()
        self.assertEqual(show.call_args.args, (path, blob, "commit", 1, "baseline", [(1, 2)]))

    def test_pending_alias_reuses_the_validated_blob(self):
        blob, empty, tail = "a" * 40, "b" * 40, "c" * 40
        path = "tests/a.cpp"
        inventory = [("src/done.cpp", blob), ("src/empty.cpp", empty), (path, blob), ("tools/later.py", tail)]
        ledger = (f"| [Source](../../src/done.cpp) | `{blob}` | 1–3 | Done |\n"
                  f"| [Source](../../{path}) | `{blob}` | 1–2 | Short row |\n")
        source = "one\r\ntwo\nlast λ".encode()
        batch = (f"{blob} blob {len(source)}\n".encode() + source + b"\n" +
                 f"{empty} blob 0\n\n{tail} blob 4\nend\n\n".encode())
        output = io.StringIO()
        with patch.object(repo_context, "review_revision", return_value=("commit", "tree")), \
             patch.object(repo_context, "review_sources", return_value=iter(inventory)), \
             patch.object(repo_context.subprocess, "run", return_value=subprocess.CompletedProcess([], 0, batch)) as run, \
             patch.object(repo_context.Path, "read_text", return_value=ledger), \
             patch.object(repo_context, "git", return_value=source) as reread, \
             patch.object(repo_context, "print_source_window", wraps=repo_context.print_source_window) as show, \
             contextlib.redirect_stdout(output):
            repo_context.print_review_source({"release_code_review": "ledger.md"}, ".")
        self.assertEqual(output.getvalue(),
                         f"{path}:3-3 of 3 | blob {blob} | baseline commit\n"
                         "     3  last λ\n")
        run.assert_called_once_with(
            ["git", "--no-optional-locks", "--no-lazy-fetch", "--no-replace-objects",
             "cat-file", "--batch"], cwd=repo_context.ROOT, timeout=5,
            check=True, input=f"{blob}\n{empty}\n{tail}\n".encode(), stdout=subprocess.PIPE,
        )
        reread.assert_not_called()
        show.assert_called_once_with(path, blob, "commit", 1, "baseline", [(1, 2)], source=source)

    def test_pending_window_waits_for_the_whole_batch(self):
        blob, tail = "a" * 40, "b" * 40
        inventory = [("src/first.cpp", blob), ("src/second.cpp", tail)]
        batch = f"{blob} blob 1\nx\n{tail} blob 1\ny\n".encode()
        for extra in (False, True):
            reply = batch + f"{tail} blob 1\ny\n".encode() if extra else batch[:-1]
            output = io.StringIO()
            with self.subTest(extra=extra), \
                 patch.object(repo_context, "review_revision", return_value=("commit", "tree")), \
                 patch.object(repo_context, "review_sources", return_value=iter(inventory)), \
                 patch.object(repo_context.subprocess, "run", return_value=subprocess.CompletedProcess([], 0, reply)), \
                 patch.object(repo_context.Path, "read_text", return_value=""), \
                 patch.object(repo_context, "git") as reread, contextlib.redirect_stdout(output):
                message = "Unexpected object data" if extra else "Incomplete canonical source"
                with self.assertRaisesRegex(ValueError, message):
                    repo_context.print_review_source({"release_code_review": "ledger.md"}, "src")
                reread.assert_not_called()
                self.assertEqual(output.getvalue(), "")


class EvidencePaths(unittest.TestCase):
    def test_commit_paths_do_not_require_working_tree_state(self):
        commit, parent = "a" * 40, "b" * 40
        output = io.StringIO()
        replies = [f"{commit}\n".encode(), f"tree {'c' * 40}\nparent {parent}\n\nmessage\n".encode(),
                   b"docs/evidence/z.json\0docs/evidence/note.md\0docs/evidence/a.json\0"]
        with patch("sys.argv", ["repo_context.py", "--evidence-paths", commit[:7]]), \
             patch.object(repo_context, "load") as load, \
             patch.object(repo_context, "git", side_effect=replies) as git, \
             contextlib.redirect_stdout(output):
            repo_context.main()
        load.assert_not_called()
        self.assertEqual([request.args for request in git.call_args_list], [
            ("rev-parse", "--verify", f"{commit[:7]}^{{commit}}"),
            ("cat-file", "-p", commit),
            ("diff-tree", "--no-commit-id", "--name-only", "-r", "-z",
             "--diff-filter=AM", "--no-renames", parent, commit, "--", "docs/evidence"),
        ])
        self.assertEqual(output.getvalue(), f"{commit}\ndocs/evidence/a.json\ndocs/evidence/z.json\n")


if __name__ == "__main__":
    unittest.main()
