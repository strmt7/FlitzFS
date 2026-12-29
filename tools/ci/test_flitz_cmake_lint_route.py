"""Original CMake-lint route contract tests; no Git, supplier or filesystem actual."""
from dataclasses import replace
import json
import unittest

import flitz_cmake_lint_route as m


ZIP = "strmt7/FlitzZip"
FS = "strmt7/FlitzFS"
RAM = "strmt7/FlitzRAM"
H40 = "a" * 40
B40 = "b" * 40
H64 = "a" * 64
B64 = "b" * 64
REF = "refs/heads/main"


def wire_event(repo=FS, head=H40, before=B40, **updates):
    event = {"repository": {"full_name": repo, "private": False},
             "ref": REF, "after": head, "before": before,
             "forced": False, "created": False, "deleted": False}
    event.update(updates)
    return json.dumps(event).encode("ascii")


def row(path, size=17, *, width=40, mode=b"100644", role=b"blob", oid=None):
    value = oid if oid is not None else (b"a" * width)
    return (mode + b" " + role + b" " + value + b" " + str(size).encode("ascii").rjust(7) +
            b"\t" + path + b"\0")


def ordinary_roster(width=40):
    return m.tree_roster(row(b"z/CMakeLists.txt", width=width) +
                         row(b"CMakeLists.txt", width=width) +
                         row(b"cmake/local.cmake", width=width) +
                         row(b"src/code.cpp", width=width) +
                         row(b"third_party/vendor/CMakeLists.txt", width=width), width)


def report(paths, records=(), summary=()):
    lines = []
    for path in paths:
        lines.extend((path, "=" * len(path)))
        lines.extend(line for name, line in records if name == path)
        lines.append("")
    lines.extend(("Summary", "=======", f"files scanned: {len(paths)}", "found lint:"))
    lines.extend("  " + name.rjust(10) + ": " + str(count) for name, count in summary)
    lines.append("")
    return ("\n".join(lines) + "\n").encode("utf-8")


class RouteTests(unittest.TestCase):
    def test_exact_push_and_object_formats(self):
        self.assertEqual(m.event_mode(wire_event(), FS, "push", REF, H40, H40), ("CHANGED", B40))
        self.assertEqual(m.event_mode(wire_event(RAM, H64, B64), RAM, "push", REF, H64, H64),
                         ("CHANGED", B64))
        self.assertEqual(m.event_mode(wire_event(ZIP), ZIP, "push", REF, H40, H40), ("CHANGED", B40))

    def test_forced_created_manual_schedule_full(self):
        cases = ((wire_event(forced=True), "push", "FULL_FORCED"),
                 (wire_event(created=True), "push", "FULL_NEW"),
                 (wire_event(before="0" * 40), "push", "FULL_NEW"),
                 (wire_event(), "workflow_dispatch", "FULL_MANUAL"),
                 (wire_event(), "schedule", "FULL_SCHEDULE"))
        for raw, event, reason in cases:
            self.assertEqual(m.event_mode(raw, FS, event, REF, H40, H40), (reason, None))

    def test_event_fail_closed(self):
        bad = ((wire_event(repository={"full_name": FS, "private": True}), FS, "push", REF, H40, H40),
               (wire_event(repository={"full_name": RAM, "private": False}), FS, "push", REF, H40, H40),
               (wire_event(locked=True, ref="refs/heads/other"), FS, "push", REF, H40, H40),
               (wire_event(after=B40), FS, "push", REF, H40, H40),
               (wire_event(forced="false"), FS, "push", REF, H40, H40),
               (wire_event(created=0), FS, "push", REF, H40, H40),
               (wire_event(deleted=True), FS, "push", REF, H40, H40),
               (wire_event(before="x" * 40), FS, "push", REF, H40, H40),
               (wire_event(before=H40), FS, "push", REF, H40, H40),
               (wire_event(), FS, "pull_request", REF, H40, H40),
               (wire_event(), FS, "push", REF, H40, B40),
               (wire_event(), FS, "push", "refs/heads/other", H40, H40))
        for args in bad:
            with self.assertRaises(m.Hold):
                m.event_mode(*args)
        for raw in (b'{"repository":{},"repository":{}}', b'{"a":NaN}', b'[]', b'\xff'):
            with self.assertRaises(m.Hold):
                m.strict_json(raw, m.EVENT_CAP)

    def test_tree_scoped_and_sorted(self):
        for width in (40, 64):
            entries = ordinary_roster(width)
            self.assertEqual([x.path for x in entries], ["CMakeLists.txt", "cmake/local.cmake", "z/CMakeLists.txt"])
            self.assertTrue(all(x.native == "a" * width and x.size == 17 for x in entries))

    def test_tree_reject_changed_scope_shapes(self):
        base = row(b"CMakeLists.txt")
        malformed = (base + base,
                     base + row(b"x/cmakelists.txt"),
                     base + row(b"dir/thing.CMAKE"),
                     base + row(b"Third_Party/vendor/CMakeLists.txt"),
                     base + row(b"x/CMakeLists.txt", mode=b"120000"),
                     base + row(b"link.cmake", mode=b"160000", role=b"commit"),
                     base + row(b"x/../bad.cmake"),
                     base + row(b"-file.cmake"),
                     base + row(b"a b.cmake"),
                     base + row(b"x/CMakeLists.txt", mode=b"100755"),
                     base + row(b"x/.cmake-format.py"),
                     base + row(b"x/cmake-format.json"),
                     base + row(b"huge.cmake", size=m.SOURCE_CAP + 1),
                     base + row(b"empty.cmake", size=0),
                     base + row(b"wrong.cmake", oid=b"b" * 64),
                     base[:-1])
        for data in malformed:
            with self.assertRaises(m.Hold):
                m.tree_roster(data, 40)
        with self.assertRaises(m.Hold):
            m.tree_roster(base + row(b"X/local.cmake") + row(b"x/LOCAL.cmake"), 40)

    def test_changed_deleted_and_no_selected(self):
        entries = ordinary_roster()
        route = m.route(entries, "CHANGED", m.changed_set(b"cmake/local.cmake\0src/code.cpp\0old.cmake\0"))
        self.assertEqual((route.reason, route.all_count, route.deleted_cmake), ("CHANGED", 3, 1))
        self.assertEqual([x.path for x in route.selected], ["cmake/local.cmake"])
        route = m.route(entries, "CHANGED", m.changed_set(b"src/code.cpp\0old.cmake\0"))
        self.assertEqual((route.reason, route.deleted_cmake), ("NOT_RUN_NO_SELECTED_CMAKE_FILES", 1))
        self.assertFalse(route.should_run)
        route = m.route(entries, "CHANGED", m.changed_set(b"third_party/vendor/CMakeLists.txt\0"))
        self.assertFalse(route.should_run)

    def test_full_scope_on_route_config_or_unavailable_base(self):
        entries = ordinary_roster()
        for control in sorted(m.CONTROL) + [b"x/.cmake-format.py"]:
            mode = m.route(entries, "CHANGED", frozenset({control}))
            self.assertEqual((mode.reason, mode.selected), ("FULL_ROUTE_CHANGED", entries))
        for reason in m.FULL_REASONS:
            mode = m.route(entries, reason, frozenset())
            self.assertEqual(mode.selected, entries)
        with self.assertRaises(m.Hold):
            m.route(entries, "FULL_FORCED", frozenset({b"x.cmake"}))
        with self.assertRaises(m.Hold):
            m.changed_set(b"old.cmake\0old.cmake\0")
        with self.assertRaises(m.Hold):
            m.changed_set(b"bad.CMAKE\0")

    def test_selection_closed_exact_roundtrip(self):
        for width in (40, 64):
            entries = ordinary_roster(width)
            raw = m.selection_bytes(entries)
            self.assertEqual(m.parse_selection(raw, width), entries)
            self.assertEqual(m.parse_selection(b"", width), ())
            for bad in (raw[:-1], raw + raw, raw.replace(b"17\0", b"0\0", 1),
                        raw.replace(b"CMakeLists.txt", b"../CMakeLists.txt", 1),
                        raw.replace(b"CMakeLists.txt", b"third_party/CMakeLists.txt", 1)):
                with self.assertRaises(m.Hold):
                    m.parse_selection(bad, width)

    def test_report_exact_full_clean_and_closed_findings(self):
        paths = ("CMakeLists.txt", "cmake/local.cmake")
        self.assertEqual(m.parse_report(report(paths), b"", 0, paths), ())
        records = ((paths[0], paths[0] + ":04,05: [E1126] invented error"),
                   (paths[0], paths[0] + ":05: [C0301] invented line"),
                   (paths[1], paths[1] + ":: [W0101] invented unknown location"),
                   (paths[1], paths[1] + ": [C0103] invented absent location"))
        raw = report(paths, records, (("Convention", 2), ("Error", 1), ("Warning", 1)))
        got = m.parse_report(raw, b"", 1, paths)
        self.assertEqual(tuple((x.path, x.line, x.column, x.code) for x in got),
                         ((paths[0], 4, 5, "E1126"), (paths[0], 5, 0, "C0301"),
                          (paths[1], 0, 0, "W0101"), (paths[1], 0, 0, "C0103")))

    def test_report_indent_single_line_source_bound(self):
        path = "CMakeLists.txt"
        paths = (path,)
        source = b"if(X)\n    message(hello)\n  arg\nendif()\n"
        records = (
            (path, path + ":02,04: [C0307] Bad indentation:"),
            (path, "    message"),
            (path, "  ^----BodyNode: 1:0->StatementNode: 2:4->FunctionNameNode: 2:4"),
            (path, ""),
            (path, path + ":03,02: [C0307] Bad indentation:"),
            (path, "  arg"),
            (path, "    ^---->"),
            (path, ""),
            (path, path + ":04,00: [C0301] ordinary neighboring diagnostic"),
        )
        raw = report(paths, records, (("Convention", 3),))
        got = m.parse_report(raw, b"", 1, paths, (source,))
        self.assertEqual(tuple((r.path, r.line, r.column, r.code) for r in got),
                         ((path, 2, 4, "C0307"), (path, 3, 2, "C0307"),
                          (path, 4, 0, "C0301")))
        bad = (
            (raw, None),
            (raw, (b"if(X)\n    other\n  arg\nendif()\n",)),
            (raw, (source, source)),
            (raw, (bytearray(source),)),
            (raw.replace(b"Bad indentation:", b"Other message:", 1), (source,)),
            (raw.replace(b"    message\n", b"    other\n", 1), (source,)),
            (raw.replace(b"    message\n", b"CMakeLists.txt:02,04: [C0301] other\n", 1), (source,)),
            (raw.replace(b"    message\n", b"    message\n    hello\n", 1), (source,)),
            (raw.replace(b":02,04:", b":02,03:", 1), (source,)),
            (raw.replace(b"  ^----BodyNode", b" ^----BodyNode", 1), (source,)),
            (raw.replace(b"  ^----BodyNode", b"    ^----BodyNode", 1), (source,)),
            (raw.replace(b"BodyNode: 1:0", b"OtherPath: 1:0", 1), (source,)),
            (raw.replace(b"BodyNode: 1:0", b"BodyNode: 99:0", 1), (source,)),
            (raw.replace(b"FunctionNameNode: 2:4", b"FunctionNameNode: 2:3", 1), (source,)),
            (raw.replace(b"Node: 2:4\n\n", b"Node: 2:4\n", 1), (source,)),
            (raw.replace(b"    ^---->", b"^---->", 1), (source,)),
            (raw.replace(b"  Convention: 3", b" Convention: 3", 1), (source,)),
            (raw.replace(b"  Convention: 3", b"  Convention: 2", 1), (source,)),
        )
        for body, sources in bad:
            with self.assertRaises(m.Hold):
                m.parse_report(body, b"", 1, paths, sources)

    def test_indent_shape_first_refusal_closed_no_acceptance(self):
        paths = ("CMakeLists.txt", "cmake/local.cmake")
        sources = (b"message(x)\n", b'if(X)\n    "red\nblue"\nendif()\n')
        p, q = paths
        records = (
            (p, p + ":01,02: [C0301] ordinary"),
            (q, q + ":02,04: [C0307] Bad indentation:"),
            (q, '    "red'),
            (q, 'blue"'),
            (q, "  ^----BodyNode: 1:0->StatementNode: 2:4"),
            (q, ""),
        )
        raw = report(paths, records, (("Convention", 2),))
        with self.assertRaises(m.Hold) as held:
            m.parse_report(raw, b"", 1, paths, sources)
        text = str(held.exception)
        self.assertEqual(
            text,
            "LINT_INDENT_SHAPE pathOrdinal=1 diagnosticOrdinal=1 reportRowOrdinal=7 "
            "line=2 column=4 reason=EXPECTED_BLANK "
            "probe=SOURCE_EXACT,SOURCE_EXACT,CARET,EMPTY,EMPTY,OTHER,OTHER,OTHER",
        )
        for forbidden in ('red', 'blue', p, q, 'BodyNode'):
            self.assertNotIn(forbidden, text)
        for changed, selected, reason in (
            (raw, None, "SOURCE_NONE"),
            (raw.replace(b"Bad indentation:", b"untrusted string"), sources, "HEADER_MESSAGE"),
            (raw.replace(b'    "red\nblue"\n', b' x\n'), sources, "SNIPPET_SHORT"),
            (raw.replace(b'    "red\nblue"\n', b'abcde\n'), sources, "SPACE_PREFIX"),
            (raw.replace(b'    "red\nblue"\n', b'     x\n'), sources, "COLUMN_SPACE"),
        ):
            with self.subTest(reason=reason):
                with self.assertRaises(m.Hold) as held:
                    m.parse_report(changed, b"", 1, paths, selected)
                self.assertIn("reason=" + reason + " ", str(held.exception))
                self.assertNotIn("untrusted string", str(held.exception))
        # TAIL_SHORT is a separate finite internal shape (the outer parser
        # can reject some truncated inputs before the C0307 continuation).
        self.assertIn(
            "reason=TAIL_SHORT probe=EOF",
            str(m.closed_indent_shape([], 0, 2, 4, sources[1], "Bad indentation:", 0, 0)),
        )

    def test_exact_late_closer_source_binding_conserves_diagnostic(self):
        path = "CMakeLists.txt"
        paths = (path,)
        source = (b"function(f)\n  set_target_properties(x PROPERTIES RUNTIME_OUTPUT_DIRECTORY\n"
                  b'    "${binary_dir}")\nendfunction()\n')
        rows = (
            (path, path + ":03,19: [C0307] Bad indentation:"),
            (path, "    )"),
            (path, "  ^----BodyNode: 1:0->StatementNode: 2:2->TreeNode: 3:19"),
            (path, ""),
            (path, path + ":04,00: [C0301] ordinary"),
        )
        raw = report(paths, rows, (("Convention", 2),))
        got = m.parse_report(raw, b"", 1, paths, (source,))
        self.assertEqual(tuple((r.path, r.line, r.column, r.code, r.late_closer) for r in got),
                         ((path, 3, 19, "C0307", True), (path, 4, 0, "C0301", False)))
        wrong = raw.replace(b"    )\n", b"    x\n", 1)
        with self.assertRaises(m.Hold) as held:
            m.parse_report(wrong, b"", 1, paths, (source,))
        text = str(held.exception)
        self.assertIn("lateRelation=SNIPPET_NOT_EXACT leadingChars=4 "
                      "expectedSnippetChars=5 observedSnippetChars=5 sourceLineChars=20", text)
        self.assertNotIn("binary_dir", text)
        for body, src in (
            (raw.replace(b":03,19:", b":03,18:", 1), source),
            (raw.replace(b"    )\n", b"     )\n", 1), source),
            (raw.replace(b"  ^----BodyNode: 1:0->StatementNode: 2:2->TreeNode: 3:19",
                         b"      ^---->", 1), source),
            (raw.replace(b"TreeNode: 3:19", b"FunctionNameNode: 3:19", 1), source),
            (raw.replace(b"TreeNode: 3:19", b"TreeNode: 3:18", 1), source),
            (raw.replace(b"  ^----BodyNode", b"    ^----BodyNode", 1), source),
            (raw.replace(b"TreeNode: 3:19\n\n", b"TreeNode: 3:19\n", 1), source),
            (raw.replace(b"  Convention: 2", b"  Convention: 1", 1), source),
            (raw, source.replace(b'")\n', b'") \n', 1)),
            (raw, source.replace(b'")\n', b'" x)\n', 1)),
            (raw, source.replace(b'${binary_dir}', b'${bi"ary_dir}', 1)),
            (raw, source.replace(b'${binary_dir}', b'${bi\\ary_dir}', 1)),
        ):
            with self.assertRaises(m.Hold):
                m.parse_report(body, b"", 1, paths, (src,))

    def test_report_never_fake_green_or_hidden_operational(self):
        paths = ("CMakeLists.txt", "cmake/local.cmake")
        clean = report(paths)
        found = report(paths, ((paths[0], paths[0] + ":01,02: [C0301] line"),),
                       (("Convention", 1),))
        bad = ((b"", b"", 0), (b"usage\n", b"", 0), (clean, b"warning", 0), (clean, b"", 1),
               (found, b"", 0), (found, b"", 2),
               (clean.replace(b"files scanned: 2", b"files scanned: 1"), b"", 0),
               (found.replace(b"Convention: 1", b"Convention: 2"), b"", 1),
               (found.replace(b"C0301", b"F0301"), b"", 1),
               (found.replace(b"line", b"line\x1b"), b"", 1),
               (found.replace(b"CMakeLists.txt:01", b"other.cmake:01"), b"", 1),
               (clean[:-1], b"", 0), (clean + b"unexpected\n", b"", 0))
        for raw, stderr, rc in bad:
            with self.assertRaises(m.Hold):
                m.parse_report(raw, stderr, rc, paths)

    def test_primitive_before_lookup_and_path_alias(self):
        class Trap:
            def __eq__(self, _other):
                raise AssertionError("equal callback")
            def __hash__(self):
                raise AssertionError("hash callback")
        with self.assertRaises(m.Hold):
            m.event_mode(wire_event(), Trap(), "push", REF, H40, H40)
        with self.assertRaises(m.Hold):
            m.event_mode(wire_event(), FS, Trap(), REF, H40, H40)
        entries = ordinary_roster()
        with self.assertRaises(m.Hold):
            m.route((replace(entries[0], path=Trap()),) + entries[1:], "CHANGED", frozenset())
        with self.assertRaises(m.Hold):
            m.parse_report(report(("CMakeLists.txt",)), b"", True, ("CMakeLists.txt",))
        with self.assertRaises(m.Hold):
            m.tree_roster(row(b"CMakeLists.txt"), Trap())

    def test_fixed_source_suppression_policy_and_caps(self):
        self.assertIsNone(m.SUPPRESSION_RE.search(b"# ordinary CMake comment\n"))
        for raw in (b"# cmake-lint: disable=C0301", b"# CMake-Lint: enable=C0301", b"# cmake-format: off"):
            self.assertIsNotNone(m.SUPPRESSION_RE.search(raw))
        self.assertEqual(m.ROLE_CAP, 256)
        self.assertGreaterEqual(m.SOURCE_CAP, 137_983)
        self.assertGreaterEqual(m.TOTAL_CAP, 259_941)


if __name__ == "__main__":
    unittest.main()
