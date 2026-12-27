"""Synthetic role graph controls; no file, Git, YAML runner or shell execution."""

import base64
import gzip
import hashlib
import json
import unittest
from dataclasses import replace

import flitz_nested_source_consistency as gate


def pin(name, kind, raw, **kwargs):
    return gate.Role(name, kind, len(raw), hashlib.sha256(raw).hexdigest(), **kwargs)


def pair(raw):
    return str(len(raw)).encode() + b',"' + hashlib.sha256(raw).hexdigest().encode() + b'"'


def r3_fixture(boot=b"print(1)\n", stale_parent=None):
    parent = b"SOURCE=(" + pair(boot) + b")\n"
    pinned_parent = parent if stale_parent is None else stale_parent
    root = (
        b"env:\n  ACTOR: |\n    " + parent + b"run: |\n  PARENT=(" + pair(pinned_parent) + b")\n"
        b"  verify boot " + str(len(boot)).encode() + b" " + hashlib.sha256(boot).hexdigest().encode() + b"\n"
        b"  verify boot " + str(len(boot)).encode() + b" " + hashlib.sha256(boot).hexdigest().encode() + b"\n"
    )
    roles = (
        pin("WORKFLOW", gate.Kind.ROOT, root, forbid_expression=False),
        pin("BOOTSTRAP", gate.Kind.EXTERNAL, boot),
        pin(
            "PARENT",
            gate.Kind.YAML_LITERAL,
            parent,
            parent="WORKFLOW",
            marker=b"  ACTOR: |",
            marker_count=1,
            occurrence=1,
            content_indent=4,
        ),
    )
    sites = (
        gate.Site("WORKFLOW", "PARENT", gate.SiteKind.PAIR, b"  PARENT=(", b'")\n', b',"'),
        gate.Site("PARENT", "BOOTSTRAP", gate.SiteKind.PAIR, b"SOURCE=(", b'")\n', b',"'),
        gate.Site("WORKFLOW", "BOOTSTRAP", gate.SiteKind.PAIR, b"  verify boot ", b"\n", b" ", 2),
    )
    # SHA is not itself quoted by a Site; suffix owns the exact closing quote.
    data = {"WORKFLOW": root, "BOOTSTRAP": boot}
    return roles, sites, data, parent


def derived_fixture(stale_crlf=False):
    a1, a2 = b"first\n", b"second\n"
    c1, c2 = a1.replace(b"\n", b"\r\n"), a2.replace(b"\n", b"\r\n")
    combined = a1 + a2

    def plain(raw):
        return str(len(raw)).encode() + b"," + hashlib.sha256(raw).hexdigest().encode()

    wrapper = (
        b"A1=(" + plain(a1) + b"," + plain(c1) + b")\n"
        b"A2=(" + plain(a2) + b"," + plain(c2) + b")\n"
        b"ALL=(" + plain(combined) + b")\n"
    )
    if stale_crlf:
        wrapper = wrapper.replace(hashlib.sha256(c1).hexdigest().encode(), b"0" * 64)
    root = (
        b"  ACTOR_1: |\n    "
        + a1
        + b"  ACTOR_2: |\n    "
        + a2
        + b"  run: |\n"
        + b"".join(b"    " + line for line in wrapper.splitlines(keepends=True))
    )
    roles = (
        pin("WORKFLOW", gate.Kind.ROOT, root, forbid_expression=False),
        pin(
            "ACTOR_1",
            gate.Kind.YAML_LITERAL,
            a1,
            parent="WORKFLOW",
            marker=b"  ACTOR_1: |",
            marker_count=1,
            occurrence=1,
            content_indent=4,
        ),
        pin(
            "ACTOR_2",
            gate.Kind.YAML_LITERAL,
            a2,
            parent="WORKFLOW",
            marker=b"  ACTOR_2: |",
            marker_count=1,
            occurrence=1,
            content_indent=4,
        ),
        pin(
            "WRAPPER",
            gate.Kind.YAML_LITERAL,
            wrapper,
            parent="WORKFLOW",
            marker=b"  run: |",
            marker_count=1,
            occurrence=1,
            content_indent=4,
        ),
        pin("ACTOR_1_CRLF", gate.Kind.CRLF, c1, parent="ACTOR_1"),
        pin("ACTOR_2_CRLF", gate.Kind.CRLF, c2, parent="ACTOR_2"),
        pin("COMBINED_ACTOR", gate.Kind.CONCAT, combined, parents=("ACTOR_1", "ACTOR_2")),
    )
    sites = (
        gate.PairTuple("WRAPPER", ("ACTOR_1", "ACTOR_1_CRLF"), b"A1=(", b")\n", b",", b","),
        gate.PairTuple("WRAPPER", ("ACTOR_2", "ACTOR_2_CRLF"), b"A2=(", b")\n", b",", b","),
        gate.Site("WRAPPER", "COMBINED_ACTOR", gate.SiteKind.PAIR, b"ALL=(", b")\n", b","),
        gate.RootAnchor("WORKFLOW", "WRAPPER", roles[0].sha256, roles[3].bytes, roles[3].sha256, b"  run: |", 1),
    )
    return roles, sites, {"WORKFLOW": root}


class NestedSourceTests(unittest.TestCase):
    def test_exact_nested_parent_and_child(self):
        roles, sites, data, _ = r3_fixture()
        self.assertEqual(gate.verify(roles, sites, data).status, "CONSISTENT_DECLARED_SOURCE_PLAN")
        self.assertEqual(gate.verify(roles, sites, data).actual_authority, "EXTERNAL_PRECONDITION")

    def test_stale_enclosing_digest_measured_pattern(self):
        _, _, _, old = r3_fixture()
        roles, sites, data, new = r3_fixture(b"print(2)\n", stale_parent=old)
        self.assertEqual(len(old), len(new))
        with self.assertRaisesRegex(gate.Refusal, "SITE_PIN"):
            gate.verify(roles, sites, data)
        roles, sites, data, _ = r3_fixture(b"print(2)\n")
        self.assertEqual(gate.verify(roles, sites, data).sites, 3)

    def test_clip_strip_keep_and_unique_marker(self):
        for style, want in ((b"|", b"alpha\n"), (b"|-", b"alpha"), (b"|+", b"alpha\n\n\n")):
            marker = b"  BODY: " + style
            root = b"env:\n" + marker + b"\n    alpha\n\n\nnext: true\n"
            role = pin(
                "BODY",
                gate.Kind.YAML_LITERAL,
                want,
                parent="WORKFLOW",
                marker=marker,
                marker_count=1,
                occurrence=1,
                content_indent=4,
            )
            self.assertEqual(gate.yaml_literal(root, role), want)
        root = b"one:\n  run: |\n    first\ntwo:\n  run: |\n    second\n"
        role = pin(
            "SECOND",
            gate.Kind.YAML_LITERAL,
            b"second\n",
            parent="WORKFLOW",
            marker=b"  run: |",
            marker_count=2,
            occurrence=2,
            content_indent=4,
        )
        self.assertEqual(gate.yaml_literal(root, role), b"second\n")

    def test_explicit_indent_chomp_and_deeper_first_line(self):
        for style, want in (
            (b"|2", b"  deeper\nbase\n"),
            (b"|2-", b"  deeper\nbase"),
            (b"|-2", b"  deeper\nbase"),
            (b"|2+", b"  deeper\nbase\n\n"),
            (b"|+2", b"  deeper\nbase\n\n"),
        ):
            marker = b"  BODY: " + style
            raw = b"env:\n" + marker + b"\n      deeper\n    base\n\nnext: true\n"
            role = pin(
                "BODY",
                gate.Kind.YAML_LITERAL,
                want,
                parent="WORKFLOW",
                marker=marker,
                marker_count=1,
                occurrence=1,
                content_indent=4,
            )
            self.assertEqual(gate.yaml_literal(raw, role), want)
        marker = b"  BODY: |"
        raw = b"env:\n" + marker + b"\n      deeper\n    base\n"
        role = pin(
            "BODY",
            gate.Kind.YAML_LITERAL,
            b"  deeper\nbase\n",
            parent="WORKFLOW",
            marker=marker,
            marker_count=1,
            occurrence=1,
            content_indent=4,
        )
        with self.assertRaisesRegex(gate.Refusal, "LITERAL_IMPLICIT_INDENT"):
            gate.yaml_literal(raw, role)
        with self.assertRaisesRegex(gate.Refusal, "LITERAL_INDENT"):
            gate.yaml_literal(raw.replace(b"BODY: |", b"BODY: |3"), replace(role, marker=b"  BODY: |3"))
        with self.assertRaisesRegex(gate.Refusal, "LITERAL_MARKER"):
            gate.yaml_literal(raw.replace(b"BODY: |", b"BODY: |0"), replace(role, marker=b"  BODY: |0"))

    def test_literal_refusals(self):
        role = pin(
            "BODY",
            gate.Kind.YAML_LITERAL,
            b"alpha\n",
            parent="WORKFLOW",
            marker=b"  BODY: |",
            marker_count=1,
            occurrence=1,
            content_indent=4,
        )
        bad = (
            b"env:\r\n  BODY: |\r\n    alpha\r\n",
            b"env:\n  BODY: |\n      alpha\n",
            b"env:\n  BODY: |\n   alpha\n",
            b"env:\n  BODY: |\n    alpha\n    \n",
            b"env:\n  BODY: |\n    \n",
            b"env:\n  BODY: |\n    alpha\n  BODY: |\n    beta\n",
            b"env:\n  BODY: >\n    alpha\n",
            b"env:\n  BODY: |\n    alpha",
            b"env:\n  BODY: |\n    alpha\0\n",
        )
        for ordinal, body in enumerate(bad):
            with self.subTest(ordinal=ordinal), self.assertRaises(gate.Refusal):
                gate.yaml_literal(body, role)

    def test_quoted_heredoc(self):
        body = b"print(1)\n"
        source = b"cat <<'PY'\n" + body + b"PY\n"
        role = pin(
            "BODY",
            gate.Kind.HEREDOC,
            body,
            parent="RUN",
            marker=b"cat <<'PY'",
            marker_count=1,
            occurrence=1,
            terminator=b"PY",
        )
        self.assertEqual(gate.heredoc(source, role), body)
        for bad in (source.replace(b"<<'", b"<<-'"), source.replace(b"PY\n", b" PY\n"), source + b"PY\n"):
            with self.assertRaises(gate.Refusal):
                gate.heredoc(bad, role)

    def test_bounded_base64_gzip_and_trailing_refusal(self):
        data = b"synthetic actor only\n"
        packed = gzip.compress(data, mtime=0)
        encoded = base64.b64encode(packed)
        ro = pin("PACKED", gate.Kind.BASE64, packed, parent="ENCODED")
        gz = pin("ACTOR", gate.Kind.GZIP, data, parent="PACKED")
        self.assertEqual(gate.decode_base64(encoded, ro), packed)
        self.assertEqual(gate.decode_gzip(packed, gz), data)
        wrapped = b"\n".join(encoded[i : i + 16] for i in range(0, len(encoded), 16)) + b"\n"
        self.assertEqual(gate.decode_base64(wrapped, replace(ro, base64_width=16)), packed)
        for bad in (encoded + b"\n", encoded + b"=", b" " + encoded):
            with self.assertRaises(gate.Refusal):
                gate.decode_base64(bad, ro)
        for bad in (packed + packed, packed + b"tail", packed[:-1]):
            with self.assertRaises(gate.Refusal):
                gate.decode_gzip(bad, gz)
        with self.assertRaises(gate.Refusal):
            gate.decode_gzip(packed, replace(gz, bytes=1))

    def test_plan_and_site_fail_closed(self):
        roles, sites, data, _ = r3_fixture()
        with self.assertRaisesRegex(gate.Refusal, "UNCOVERED_ROLE"):
            gate.verify(roles, sites[1:], data)
        with self.assertRaisesRegex(gate.Refusal, "SITE_DUPLICATE"):
            gate.verify(roles, sites + (sites[0],), data)
        with self.assertRaisesRegex(gate.Refusal, "SITE_ROSTER"):
            gate.verify(roles, sites[:-1] + (replace(sites[-1], count=1),), data)
        with self.assertRaisesRegex(gate.Refusal, "INPUT_ROSTER"):
            gate.verify(roles, sites, {**data, "EXTRA": b"untrusted"})
        with self.assertRaisesRegex(gate.Refusal, "ROLE_PARENT"):
            gate.verify((roles[2], roles[0], roles[1]), sites, data)
        with self.assertRaisesRegex(gate.Refusal, "ROLE_DIGEST"):
            gate.verify(roles, sites, {**data, "BOOTSTRAP": b"print(2)\n"})
        with self.assertRaisesRegex(gate.Refusal, "ROLE_EXPRESSION"):
            gate.pinned(b"${{ x }}", pin("EXPR", gate.Kind.EXTERNAL, b"${{ x }}"))
        with self.assertRaisesRegex(gate.Refusal, "PLAN_ROSTER"):
            gate.verify(roles + (roles[1],), sites, data)

    def test_overlap_caps_and_root_pin_before_parse(self):
        with self.assertRaisesRegex(gate.Refusal, "SITE_ROSTER"):
            gate.all_occurrences(b"aaaa", b"aaa", 1)
        self.assertEqual(gate.all_occurrences(b"aaaa", b"aaa", 2), [0, 1])
        with self.assertRaisesRegex(gate.Refusal, "TEXT_LINES"):
            gate.text_lines(b"\n" * (gate.MAX_LINES + 1))
        roles, sites, data, _ = r3_fixture()
        with self.assertRaisesRegex(gate.Refusal, "ROLE_EXTENT"):
            gate.verify(roles, sites, {**data, "WORKFLOW": b"X"})

    def test_reciprocal_extent_pin_cycle_holds(self):
        a, b = b"B=4\n", b"A=4\n"
        root = b"A=4\nB=4\n"
        roles = (
            pin("ROOT", gate.Kind.ROOT, root, forbid_expression=False),
            pin("A", gate.Kind.EXTERNAL, a),
            pin("B", gate.Kind.EXTERNAL, b),
        )
        sites = (
            gate.Site("ROOT", "A", gate.SiteKind.EXTENT, b"A=", b"\n"),
            gate.Site("ROOT", "B", gate.SiteKind.EXTENT, b"B=", b"\n"),
            gate.Site("A", "B", gate.SiteKind.EXTENT, b"B=", b"\n"),
            gate.Site("B", "A", gate.SiteKind.EXTENT, b"A=", b"\n"),
        )
        with self.assertRaisesRegex(gate.Refusal, "SITE_CYCLE"):
            gate.verify(roles, sites, {"ROOT": root, "A": a, "B": b})

    def test_exact_derived_graph_and_explicit_root_anchor(self):
        for member, enum_type, value in (
            (gate.Kind.CONCAT, gate.Kind, "CONCAT"),
            (gate.SiteKind.PAIR, gate.SiteKind, "PAIR"),
        ):
            self.assertIs(type(member), enum_type)
            self.assertIs(enum_type(value), member)
            self.assertEqual(member, value)
            self.assertEqual(member.value, value)
            self.assertEqual(str(member), value)
            self.assertEqual(json.dumps(member), json.dumps(value))
        roles, sites, data = derived_fixture()
        result = gate.verify(roles, sites, data)
        self.assertEqual((result.roles, result.sites, result.embedded_sites, result.structural_sites), (7, 4, 3, 1))
        self.assertEqual(result.status, "CONSISTENT_DECLARED_SOURCE_PLAN")
        self.assertEqual(result.actual_authority, "EXTERNAL_PRECONDITION")

    def test_derived_concat_and_crlf_refusals(self):
        roles, sites, data = derived_fixture()
        for parents, reason in (
            (("ACTOR_2", "ACTOR_1"), "ROLE_DIGEST"),
            (("ACTOR_1", "ACTOR_1"), "CONCAT_SHAPE"),
            (("ACTOR_1", "UNKNOWN"), "ROLE_PARENT"),
        ):
            with self.subTest(parents=parents), self.assertRaisesRegex(gate.Refusal, reason):
                gate.verify(roles[:-1] + (replace(roles[-1], parents=parents),), sites, data)
        with self.assertRaisesRegex(gate.Refusal, "CONCAT_EXTENT"):
            gate.verify(roles[:-1] + (replace(roles[-1], bytes=roles[-1].bytes + 1),), sites, data)
        with self.assertRaisesRegex(gate.Refusal, "CRLF_EXTENT"):
            gate.crlf_role(b"first\n", replace(roles[4], bytes=roles[4].bytes + 1))
        for bad in (b"first\r\n", b"first\0\n", b"\xff\n"):
            with self.assertRaisesRegex(gate.Refusal, "TEXT_CANONICAL"):
                gate.crlf_role(bad, roles[4])

    def test_paired_tuple_stale_or_reordered_pin_refusals(self):
        roles, sites, data = derived_fixture(True)
        with self.assertRaisesRegex(gate.Refusal, "SITE_PIN"):
            gate.verify(roles, sites, data)
        roles, sites, data = derived_fixture()
        with self.assertRaisesRegex(gate.Refusal, "SITE_PIN"):
            gate.verify(roles, (replace(sites[0], targets=("ACTOR_1_CRLF", "ACTOR_1")),) + sites[1:], data)
        for targets in (
            ("ACTOR_1", "ACTOR_1"),
            ("ACTOR_1", "ACTOR_1_CRLF", "ACTOR_2"),
            ("ACTOR_1", "ACTOR_1_CRLF", "ACTOR_2", "ACTOR_2_CRLF"),
        ):
            with self.subTest(targets=targets), self.assertRaisesRegex(gate.Refusal, "SITE_TUPLE"):
                gate.verify(roles, (replace(sites[0], targets=targets),) + sites[1:], data)
        with self.assertRaisesRegex(gate.Refusal, "SITE_DUPLICATE"):
            gate.verify(roles, sites + (sites[0],), data)

    def test_structural_anchor_is_explicit_not_a_site_exemption(self):
        roles, sites, data = derived_fixture()
        with self.assertRaisesRegex(gate.Refusal, "UNCOVERED_ROLE"):
            gate.verify(roles, sites[:-1], data)
        for anchor in (
            replace(sites[-1], target="ACTOR_1"),
            replace(sites[-1], root_sha256="0" * 64),
            replace(sites[-1], target_bytes=True),
            replace(sites[-1], target_sha256="0" * 64),
            replace(sites[-1], marker=b"  ACTOR_1: |"),
            replace(sites[-1], occurrence=2),
        ):
            with self.assertRaisesRegex(gate.Refusal, "ROOT_ANCHOR"):
                gate.verify(roles, sites[:-1] + (anchor,), data)
        with self.assertRaisesRegex(gate.Refusal, "ROOT_ANCHOR_DUPLICATE"):
            gate.verify(roles, sites + (sites[-1],), data)
        with self.assertRaisesRegex(gate.Refusal, "ROOT_ANCHOR_DUPLICATE"):
            gate.verify(roles, sites + (gate.Site("WORKFLOW", "WRAPPER", gate.SiteKind.EXTENT, b"X=", b"\n"),), data)
        with self.assertRaisesRegex(gate.Refusal, "ROLE_EXTRACTION_DUPLICATE"):
            gate.verify(roles + (replace(roles[1], name="ALIAS"),), sites, data)

    def test_wrapped_base64_line_budget_before_split(self):
        spec = pin("DECODED", gate.Kind.BASE64, b"x", parent="ENCODED", base64_width=4)
        with self.assertRaisesRegex(gate.Refusal, "BASE64_LINES"):
            gate.decode_base64(b"AAAA\n" * (gate.MAX_LINES + 1), spec)


if __name__ == "__main__":
    unittest.main()
