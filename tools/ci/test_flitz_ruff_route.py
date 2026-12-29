"""Closed synthetic fixtures for the source-only common Ruff route."""

import hashlib
import unittest
from dataclasses import replace

if "M" not in globals():
    import flitz_ruff_route as M


def object_hash(kind, raw, width):
    # Independent byte framing, not the candidate native() function.
    framed = b"%s %d\x00%s" % (kind.encode("ascii"), len(raw), raw)
    return hashlib.new("sha1" if width == 40 else "sha256", framed, usedforsecurity=False).hexdigest()


def fixture_files():
    return {
        ".ruff.toml": b'line-length = 120\ntarget-version = "py313"\n\n[lint]\n'
        b'select = ["E", "F", "I", "B", "UP", "SIM", "PLW1510"]\n\n[format]\nline-ending = "lf"\n',
        ".github/requirements/requirements-ruff-linux.txt": (
            b"ruff==0.17.8 --hash=sha256:c7bd5ecaa7d7546b337e0219be60a935b1bb9ef390fa337c7879b691bc022824\n"
        ),
        ".github/workflows/flitz-ruff.yml": b"name: synthetic only\n",
        "tools/ci/flitz_ruff_route.py": b"pass\n",
        "tools/ci/test_flitz_ruff_route.py": b"pass\n",
        "tools/ci/flitz_zizmor_scope.py": b"pass\n",
        "tools/ci/test_flitz_zizmor_scope.py": b"pass\n",
        "src/a.py": b"value = 1\n",
        "src/b.pyi": b"value: int\n",
        "third_party/foreign.py": b"forbidden = 2\n",
        "README.md": b"authored fixture\n",
        "docs/space name.txt": b"unrelated\n",
    }


def independent_metadata(files, width, *, modes=None, extents=None, reverse=False):
    """Build nested dictionaries and recursive postorder native tree bytes."""
    modes = {} if modes is None else modes
    extents = {} if extents is None else extents
    root = {}
    records = []
    for path, body in files.items():
        name_parts = path.split("/")
        cursor = root
        for part in name_parts[:-1]:
            cursor = cursor.setdefault(part, {})
        name = name_parts[-1]
        mode = modes.get(path, "100644")
        object_id = object_hash("blob", body, width)
        cursor[name] = (mode, bytes.fromhex(object_id))
        extent = extents.get(path, len(body))
        records.append(f"{mode} blob {object_id} {extent:>7}\t{path}\0".encode())

    def compute(directory):
        pieces = []
        order = sorted(
            directory,
            key=lambda name: (name + ("/" if isinstance(directory[name], dict) else "")).encode(),
        )
        for name in order:
            value = directory[name]
            mode, digest = (
                ("40000", bytes.fromhex(compute(value))) if isinstance(value, dict) else value
            )
            pieces.append(mode.encode() + b" " + name.encode() + b"\0" + digest)
        return object_hash("tree", b"".join(pieces), width)

    return compute(root), b"".join(reversed(records) if reverse else records)


def plan(files, width=40, event="schedule", **kwargs):
    repository = "strmt7/FlitzRAM" if width == 64 else "strmt7/FlitzFS"
    tree, rows = independent_metadata(files, width)
    return M.route(repository, event, "refs/heads/main", "a" * width, tree, rows, **kwargs)


def prior_inputs(files, width=40):
    tree, rows = independent_metadata(files, width)
    return {"before": "b" * width, "ancestry": "YES", "prior_tree": tree, "prior_raw": rows}


def source_bodies(route, files):
    return {name: files[name] for name in ({row.path for row in route.roles} | set(M.CONTROLS))}


class RuffRouteTests(unittest.TestCase):
    def test_schedule_native_both_widths(self):
        for width in (40, 64):
            files = fixture_files()
            p = plan(files, width)
            self.assertEqual((p.selection, p.reason, p.current_python_roles), ("ALL", "SCHEDULE", 6))
            self.assertEqual(p.selected_bytes, sum(len(files[row.path]) for row in p.roles))
            self.assertNotIn("third_party/foreign.py", [row.path for row in p.roles])
            expected, reversed_rows = independent_metadata(files, width, reverse=True)
            self.assertEqual(M.parse_tree(reversed_rows, expected, width),
                             M.parse_tree(independent_metadata(files, width)[1], expected, width))
            receipt = M.prepare(p, source_bodies(p, files))
            self.assertEqual((receipt["supplier"], receipt["execution"], receipt["repository_coverage"]),
                             ("UNASSESSED", "NOT_RUN", "UNASSESSED"))

    def test_manual_exact_baseline_and_all(self):
        files = fixture_files()
        p = plan(files, event="workflow_dispatch", manual="baseline")
        self.assertEqual(tuple(row.path for row in p.roles), tuple(sorted(M.BASELINE)))
        self.assertEqual(p.selection, "BASELINE")
        self.assertEqual(plan(files, event="workflow_dispatch", manual="all").selection, "ALL")
        for value in ("", "src/a.py", "ALL", "*"):
            with self.assertRaises(ValueError):
                plan(files, event="workflow_dispatch", manual=value)
        del files["tools/ci/flitz_zizmor_scope.py"]
        with self.assertRaises(ValueError):
            plan(files, event="workflow_dispatch", manual="baseline")

    def test_verified_ancestor_exact_changes(self):
        for width in (40, 64):
            old = fixture_files()
            new = dict(old, **{"src/a.py": b"value = 2\n", "src/new.py": b"pass\n", "README.md": b"new\n"})
            p = plan(new, width, "push", **prior_inputs(old, width))
            self.assertEqual((p.selection, p.reason), ("CHANGED", "PYTHON_CHANGED"))
            self.assertEqual(tuple(row.path for row in p.roles), ("src/a.py", "src/new.py"))
            receipt = M.prepare(p, source_bodies(p, new))
            self.assertEqual(receipt["selected"], ("src/a.py", "src/new.py"))
            self.assertEqual(len(receipt["arguments"]), 3)

    def test_unrelated_change_is_not_clean_scan(self):
        old = fixture_files()
        new = dict(old, **{"README.md": b"new", "third_party/foreign.py": b"unknown"})
        p = plan(new, event="push", **prior_inputs(old))
        self.assertEqual((p.selection, p.reason, p.selected_bytes), ("NONE", "NO_CURRENT_PYTHON_CHANGES", 0))
        receipt = M.prepare(p, source_bodies(p, new))
        self.assertEqual(receipt["arguments"], ())
        self.assertEqual(receipt["repository_coverage"], "UNASSESSED")

    def test_unverified_push_routes_all(self):
        files = fixture_files()
        for kwargs, expected in (
            ({"forced": True, "before": "b" * 40}, "FORCED"),
            ({}, "MISSING_BEFORE"),
            ({"before": "0" * 40}, "MISSING_BEFORE"),
            ({"before": "b" * 40, "ancestry": "NO"}, "ANCESTRY_UNAVAILABLE"),
            ({"before": "b" * 40}, "ANCESTRY_UNAVAILABLE"),
        ):
            p = plan(files, event="push", **kwargs)
            self.assertEqual((p.selection, p.reason), ("ALL", expected))
        with self.assertRaises(ValueError):
            plan(files, event="push", forced=True, **prior_inputs(files))
        with self.assertRaises(ValueError):
            plan(files, event="push", before="b" * 40, ancestry="YES")

    def test_prior_identity_and_event_refusals(self):
        files = fixture_files()
        tree, rows = independent_metadata(files, 40)
        for kwargs in (
            {"before": "a" * 40},
            {"before": "z" * 40},
            {"before": "b" * 64},
            {"forced": "false"},
            {"ancestry": "MAYBE"},
            {"manual": "all"},
            {"before": "b" * 40, "ancestry": "YES", "prior_tree": "c" * 40, "prior_raw": rows},
        ):
            with self.assertRaises(ValueError):
                plan(files, event="push", **kwargs)
        for repo, event, ref in (
            ("other/FlitzFS", "schedule", "refs/heads/main"),
            ("strmt7/FlitzFS", "pull_request", "refs/heads/main"),
            ("strmt7/FlitzFS", "schedule", "refs/heads/dev"),
        ):
            with self.assertRaises(ValueError):
                M.route(repo, event, ref, "a" * 40, tree, rows)

    def test_controls_and_nested_config_request_all(self):
        old = fixture_files()
        for path in (*M.CONTROLS, "src/pyproject.toml", "src/ruff.toml"):
            new = dict(old)
            new[path] = b"changed exact metadata"
            p = plan(new, event="push", **prior_inputs(old))
            self.assertEqual((p.selection, p.reason), ("ALL", "POLICY_CHANGED"))
        new = dict(old)
        del new["src/a.py"]
        p = plan(new, event="push", **prior_inputs(old))
        self.assertEqual((p.selection, p.reason), ("ALL", "PYTHON_REMOVED"))

    def test_legacy_windows_lint_controls_preserve_full_scope(self):
        # The old Windows route expanded all tracked Python for any one of
        # these five controls. They must not become required source roles
        # in the other repositories, and unrelated near names stay NONE.
        legacy = (
            ".github/requirements/requirements-lint-windows.in",
            ".github/requirements/requirements-lint-windows.txt",
            ".github/workflows/lint.yml",
            "tools/bootstrap_lint_env.ps1",
            "tools/lint.ps1",
        )
        self.assertEqual(M.LEGACY_WINDOWS_LINT_CONTROLS, legacy)
        def route(repository, width, before, after):
            tree, rows = independent_metadata(after, width)
            return M.route(
                repository,
                "push",
                "refs/heads/main",
                "a" * width,
                tree,
                rows,
                **prior_inputs(before, width),
            )

        for repository, width in (
            ("strmt7/FlitzZip", 40),
            ("strmt7/FlitzFS", 40),
            ("strmt7/FlitzRAM", 64),
        ):
            base = fixture_files()
            for path in legacy:
                previous = dict(base, **{path: b"old exact control\n"})
                changed = dict(previous, **{path: b"new exact control\n"})
                for before, after in ((base, previous), (previous, changed), (previous, base)):
                    with self.subTest(repository=repository, path=path):
                        result = route(repository, width, before, after)
                        self.assertEqual((result.selection, result.reason), ("ALL", "POLICY_CHANGED"))
                        self.assertEqual(result.current_python_roles, 6)
                        self.assertEqual(len(result.controls), len(M.CONTROLS))
                        self.assertNotIn(path, {row.path for row in result.controls})
                near = dict(base, **{path + ".extra": b"unrelated near control\n"})
                result = route(repository, width, base, near)
                self.assertEqual((result.selection, result.reason), ("NONE", "NO_CURRENT_PYTHON_CHANGES"))

    def test_native_tree_identity_and_complete_rows(self):
        files = fixture_files()
        tree, rows = independent_metadata(files, 40)
        for wrong_tree, raw in (
            ("b" * 40, rows),
            (tree, rows[:-1]),
            (tree, rows + rows.split(b"\0", 1)[0] + b"\0"),
            (tree, rows.replace(b"100644 blob ", b"100755 blob ", 1)),
            (tree, rows.replace(b"README.md\0", b"other.md\0")),
        ):
            with self.assertRaises(ValueError):
                M.parse_tree(raw, wrong_tree, 40)

    def test_source_mode_alias_and_path_refusals(self):
        files = fixture_files()
        for path in ("src/A.py", "src/odd.PY", "Third_Party/bad.py", "../bad.py",
                     "src/@bad.py", "src/bad name.py", "SRC/other.txt"):
            new = dict(files)
            new[path] = b"pass\n"
            with self.assertRaises(ValueError):
                plan(new)
        for mode in ("100755", "120000"):
            tree, rows = independent_metadata(files, 40, modes={"src/a.py": mode})
            with self.assertRaises(ValueError):
                M.route("strmt7/FlitzFS", "schedule", "refs/heads/main", "a" * 40, tree, rows)

    def test_extent_and_role_caps(self):
        files = fixture_files()
        tree, rows = independent_metadata(files, 40, extents={"src/a.py": M.MAX_SOURCE_BYTES + 1})
        with self.assertRaises(ValueError):
            M.route("strmt7/FlitzFS", "schedule", "refs/heads/main", "a" * 40, tree, rows)
        larger = dict(files)
        for i in range(17):
            larger[f"src/large{i}.py"] = b"pass\n"
        tree, rows = independent_metadata(
            larger, 40, extents={f"src/large{i}.py": M.MAX_SOURCE_BYTES for i in range(17)}
        )
        with self.assertRaises(ValueError):
            M.route("strmt7/FlitzFS", "schedule", "refs/heads/main", "a" * 40, tree, rows)
        many = dict(files)
        for i in range(513):
            many[f"src/f{i}.py"] = b"pass\n"
        with self.assertRaises(ValueError):
            plan(many)

    def test_exact_body_identity_and_policy_refusals(self):
        files = fixture_files()
        p = plan(files)
        source = source_bodies(p, files)
        self.assertTrue(M.prepare(p, source)["source_sha256"])
        for changed in (
            dict(source, **{"src/a.py": b"value = 9\n"}),
            dict(source, **{".ruff.toml": source[".ruff.toml"] + b"\n"}),
            dict(source, **{M.LOCK: b"ruff==0.0.0\n"}),
            dict(source, **{"third_party/foreign.py": b"forbidden\n"}),
            {name: body for name, body in source.items() if name != "src/a.py"},
        ):
            with self.assertRaises(ValueError):
                M.prepare(p, changed)
        for forged in (replace(p, selected_bytes=0), replace(p, selection="NONE"),
                       replace(p, roles=p.roles[::-1]), replace(p, current_python_roles=999)):
            with self.assertRaises(ValueError):
                M.prepare(forged, source)

    def test_directives_distinguish_strings_and_comments(self):
        self.assertEqual(M.directives(b'value = "# noqa"\n'), ("NONE_OBSERVED", 0))
        raw = b"x = 1  # noqa: E501\n# ruff: ignore[unused-import]\n# fmt: off\n# isort: skip\n"
        self.assertEqual(M.directives(raw), ("PRESENT", 4))
        self.assertEqual(M.directives(b"x = (\n")[0], "TOKENIZATION_UNASSESSED")
        self.assertEqual(M.directives(b"\xff\n")[0], "TOKENIZATION_UNASSESSED")

    def test_exact_command_arguments_and_no_execution(self):
        files = fixture_files()
        p = plan(files, event="workflow_dispatch", manual="baseline")
        result = M.prepare(p, source_bodies(p, files))
        show, lint, formatting = result["arguments"]
        paths = tuple("./" + name for name in sorted(M.BASELINE))
        common = ("--config", "./.ruff.toml", "--no-cache", "--no-respect-gitignore", "--no-force-exclude")
        self.assertEqual(show, ("check", *common, "--no-fix", "--show-files", "--", *paths))
        self.assertEqual(lint, ("check", *common, "--no-fix", "--output-format", "concise", "--", *paths))
        self.assertEqual(formatting, ("format", *common, "--check", "--output-format", "concise", "--", *paths))
        self.assertEqual(result["execution"], "NOT_RUN")
        self.assertEqual(result["supplier"], "UNASSESSED")


if __name__ == "__main__":
    unittest.main()
