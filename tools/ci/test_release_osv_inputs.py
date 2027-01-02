"""Original regression controls for the current SHA-1 OSV input visibility reader.

No external scanner, dependency query, subprocess, actual repository or network.
"""
import unittest
from pathlib import Path

import release_osv_inputs as subject


HEAD = "a" * 40
TREE = "b" * 40
BLOB = "c" * 40
ROOT = Path(__file__).parent.resolve()


def row(path, oid=BLOB, mode="100644", kind="blob", size="17"):
    return f"{mode} {kind} {oid} {size}\t{path}\0".encode("utf-8")


def declared(project):
    return b"".join(row(path) for path in sorted(subject.REQUIRED[project]))


class CurrentObjectFormat(unittest.TestCase):
    def observe(self, project, tree=None, **kw):
        args = dict(commit=HEAD, tree_oid=TREE, object_format="sha1",
                    tree_data=declared(project) if tree is None else tree)
        args.update(kw)
        return subject.source_visibility(project, **args)

    def test_ram_current_sha1_scope(self):
        report = self.observe("FlitzRAM")
        self.assertEqual(report["object_format"], "sha1")
        self.assertEqual(report["commit_git_oid"], HEAD)
        self.assertEqual(report["tree_git_oid"], TREE)
        self.assertEqual(report["tracked_entries"], len(subject.REQUIRED["FlitzRAM"]))
        self.assertEqual(report["provider"], {
            "advisories": "not-queried", "finding_count": None, "coverage": "unassessed"})
        self.assertFalse(report["release_authorized"])

    def test_fs_existing_sha1_scope(self):
        report = self.observe("FlitzFS")
        self.assertEqual(report["object_format"], "sha1")
        self.assertEqual(report["native"]["custom_sdk_or_tool_locks"], 5)
        self.assertEqual(report["native"]["status"], "requires-independent-dependency-evidence")
        self.assertFalse(report["release_authorized"])

    def test_old_ram_address_format_rejected(self):
        tree = b"".join(row(path, oid="c" * 64) for path in sorted(subject.REQUIRED["FlitzRAM"]))
        with self.assertRaisesRegex(subject.Hold, "^wrong-repository-or-object-format$"):
            self.observe("FlitzRAM", tree, commit="a" * 64, tree_oid="b" * 64,
                         object_format="sha256")

    def test_legacy_or_invalid_head_rejected(self):
        for value in ("a" * 64, "A" * 40, "0" * 40, "a" * 39, HEAD + "\n", None):
            with self.subTest(value=value), self.assertRaisesRegex(subject.Hold, "^wrong-release-source$"):
                self.observe("FlitzRAM", commit=value)

    def test_invalid_tree_identity_rejected(self):
        for value in ("b" * 64, "B" * 40, "0" * 40, TREE + "\n"):
            with self.subTest(value=value), self.assertRaisesRegex(subject.Hold, "^wrong-release-source$"):
                self.observe("FlitzRAM", tree_oid=value)

    def test_legacy_blob_width_rejected_even_with_current_head(self):
        tree = declared("FlitzRAM") + row("package-lock.json", oid="d" * 64)
        with self.assertRaisesRegex(subject.Hold, "^unqualified-tree-entry$"):
            self.observe("FlitzRAM", tree)

    def test_required_profile_must_be_present(self):
        incomplete = row("RELEASE-DEPENDENCIES.md")
        with self.assertRaisesRegex(subject.Hold, "^required-project-profile-changed$"):
            self.observe("FlitzRAM", incomplete)

    def test_duplicate_and_unsafe_paths_refuse(self):
        for suffix in (row("RELEASE-DEPENDENCIES.md"), row("../requirements.txt"), row("a//b")):
            with self.subTest(suffix=suffix), self.assertRaisesRegex(subject.Hold, "^unqualified-tree-entry$"):
                self.observe("FlitzRAM", declared("FlitzRAM") + suffix)

    def test_manifest_and_native_roles_not_reported_as_findings(self):
        tree = (declared("FlitzRAM") + row("package-lock.json") +
                row("empty/requirements.txt", size="0") +
                row("third_party/vendor/c.c") +
                row("third_party/vendor/symlink.hpp", mode="120000") +
                row("third_party/external", mode="160000", kind="commit", size="-"))
        report = self.observe("FlitzRAM", tree)
        self.assertEqual(report["manifest_profile"]["ecosystem_path_counts"], {"npm": 1})
        self.assertEqual(report["manifest_profile"]["unqualified_manifest_shapes"], 1)
        self.assertEqual(report["native"]["vendored_code_path_count"], 1)
        self.assertEqual(report["native"]["unqualified_vendor_symlinks"], 1)
        self.assertEqual(report["gitlinks"], 1)
        self.assertIsNone(report["provider"]["finding_count"])
        self.assertFalse(report["release_authorized"])

    def test_exact_capture_uses_current_immutable_tree(self):
        expected = [
            (("rev-parse", "--show-toplevel"), subject.META_CAP, (str(ROOT) + "\n").encode()),
            (("rev-parse", "--verify", "HEAD"), subject.META_CAP, (HEAD + "\n").encode()),
            (("rev-parse", "--show-object-format=storage"), subject.META_CAP, b"sha1\n"),
            (("rev-parse", "--verify", HEAD + "^{tree}"), subject.META_CAP, (TREE + "\n").encode()),
            (("ls-tree", "-r", "-l", "-z", "--full-tree", TREE), subject.TREE_CAP, declared("FlitzRAM")),
        ]
        seen = []

        def fake(words, cap):
            self.assertLess(len(seen), len(expected))
            ewords, ecap, out = expected[len(seen)]
            self.assertEqual((words, cap), (ewords, ecap))
            seen.append((words, cap))
            return out

        out = subject.capture_exact_source("FlitzRAM", HEAD, ROOT, fake)
        self.assertEqual(len(seen), len(expected))
        self.assertEqual(out["tree_git_oid"], TREE)
        self.assertFalse(out["release_authorized"])

    def test_wrong_actual_format_stops_before_tree_read(self):
        seen = []

        def fake(words, cap):
            seen.append((words, cap))
            responses = [(str(ROOT) + "\n").encode(), (HEAD + "\n").encode(), b"sha256\n"]
            self.assertLessEqual(len(seen), len(responses))
            return responses[len(seen) - 1]

        with self.assertRaisesRegex(subject.Hold, "^wrong-repository-or-object-format$"):
            subject.capture_exact_source("FlitzRAM", HEAD, ROOT, fake)
        self.assertEqual(len(seen), 3)
        self.assertEqual(seen[-1][0], ("rev-parse", "--show-object-format=storage"))

    def test_old_expected_sha_rejects_before_any_git_operation(self):
        def never(words, cap):
            self.fail(f"unexpected Git request: {words} {cap}")

        with self.assertRaisesRegex(subject.Hold, "^wrong-release-source$"):
            subject.capture_exact_source("FlitzRAM", "a" * 64, ROOT, never)

    def test_scope_and_exit_contradiction_never_authorize(self):
        base = dict(exit_code=0, offline=True, approved_actor=True, approved_db=True,
                    fresh_db=True, complete_inventory=True,
                    expected_identities={"pkg-a"}, seen_identities={"pkg-a"},
                    raw_count=0)
        report = subject.offline_observation(**base)
        self.assertEqual(report["state"], "scoped-offline-observation")
        self.assertEqual(report["observed_open"], 0)
        self.assertFalse(report["release_authorized"])
        bad = subject.offline_observation(**dict(base, seen_identities=set(), raw_count=3))
        self.assertEqual(bad["state"], "held")
        self.assertIsNone(bad["observed_open"])
        self.assertEqual(bad["unattributed_signals"], 3)
        self.assertIn("exit-body-contradiction", bad["reasons"])
        self.assertIn("package-scope-missing-or-different", bad["reasons"])
        self.assertFalse(bad["release_authorized"])


if __name__ == "__main__":
    unittest.main()
