"""Independent finite pure controls for the source-policy shadow.

No filesystem, process, real Git, scanner, actual receipt or execution authority.
"""

import copy
import hashlib
import json
import unittest
from dataclasses import replace
from types import MappingProxyType, SimpleNamespace

import flitz_source_policy_v2 as subject


def oid(raw, fmt, kind="blob"):
    prefix = f"{kind} {len(raw)}\0".encode("ascii")
    return hashlib.new(fmt, prefix + raw).hexdigest()


def pins(raw, fmt):
    return [len(raw), hashlib.sha256(raw).hexdigest(), oid(raw, fmt)]


def tree(rows, fmt):
    dirs = {""}
    for path in rows:
        parts = path.split("/")
        dirs.update("/".join(parts[:i]) for i in range(1, len(parts)))
    out = {}
    for folder in sorted(dirs, key=lambda x: (x.count("/") + bool(x), x), reverse=True):
        prefix = folder + "/" if folder else ""
        entries = []
        for p, (mode, native, _) in rows.items():
            if p.startswith(prefix) and "/" not in p[len(prefix) :]:
                name = p[len(prefix) :]
                entries.append((name, mode, native, name))
        for p, native in out.items():
            if p.startswith(prefix) and "/" not in p[len(prefix) :] and p != folder:
                name = p[len(prefix) :]
                entries.append((name, "40000", native, name + "/"))
        complete = b"".join(
            (m + " " + n + "\0").encode("ascii") + bytes.fromhex(h)
            for n, m, h, _ in sorted(entries, key=lambda x: x[3])
        )
        out[folder] = oid(complete, fmt, "tree")
    return out[""]


def snapshot(files, held, fmt, parents=(), modes=None, nonce="fixture"):
    modes = {} if modes is None else modes
    rows = {p: (modes.get(p, "100644"), oid(b, fmt), len(b)) for p, b in files.items()}
    root = tree(rows, fmt)
    commit = (
        "tree "
        + root
        + "\n"
        + "".join("parent " + p + "\n" for p in parents)
        + "author Fixture <f@example.invalid> 1 +0000\n"
        + "committer Fixture <f@example.invalid> 1 +0000\n\n"
        + nonce
        + "\n"
    ).encode("ascii")
    return subject.Snapshot(
        oid(commit, fmt, "commit"),
        root,
        commit,
        tuple((p, *rows[p]) for p in sorted(rows)),
        tuple((p, files[p]) for p in sorted(held)),
    )


def notice(paths):
    return (
        "\n## Original-only source enrollment (conditional)\n\n"
        "The following newly enrolled original source paths are subject to the existing original-only terms, "
        "only to the extent the applicable copyright holder owns and may grant those rights:\n"
        + "".join("- " + p + "\n" for p in paths)
        + "\nNo prior grant, third-party material, service, supplier binary, title, combined work, "
        "release, Store, commercial distribution, or execution authority is changed by this enrollment.\n"
    ).encode("ascii")


class Fixture:
    def __init__(self, fmt, other_execution=False, repository=None):
        self.fmt = fmt
        self.lic = b"Immutable historic grants.\n"
        self.files = {
            "LICENSING.md": self.lic,
            "README.md": b"old\n",
            "src/a.cpp": b"old material\n",
            "tools/ci/old.py": b"fixed executable proof\n",
            "data/example.txt": b"other\n",
        }
        self.held = {"LICENSING.md", "tools/ci/old.py"}
        fixed = [("tools/ci/old.py", *pins(self.files["tools/ci/old.py"], fmt))]
        if other_execution:
            helper = subject.OTHER_EXECUTION_ROLE[1]
            self.files[helper] = b"existing fixed other helper proof\n"
            self.held.add(helper)
            fixed.append((helper, *pins(self.files[helper], fmt)))
        self.base = snapshot(self.files, self.held, fmt)
        self.anchor = subject.Anchor(
            repository if repository is not None else ("strmt7/FlitzRAM" if fmt == "sha256" else "strmt7/FlitzFS"),
            fmt,
            self.base.head,
            self.base.tree,
            "1" * 64,
            "2" * 64,
            "3" * 64,
            tuple(pins(self.lic, fmt)),
            (
                ("LICENSING.md", "100644", "GATE_INPUT"),
                ("README.md", "100644", "DOC_ONLY"),
                ("src/a.cpp", "100644", "MATERIAL"),
                ("tools/ci/old.py", "100644", "GATE_INPUT"),
            ),
            tuple(sorted(fixed)),
        )
        self.doc = {
            "schema": "flitz-source-policy/2",
            "repository": self.anchor.repository,
            "objectFormat": fmt,
            "generation": 1,
            "previous": None,
            "genesis": {
                "commit": self.base.head,
                "tree": self.base.tree,
                "v1PolicySHA256": "1" * 64,
                "historicalSHA256": "2" * 64,
                "verifierSHA256": "3" * 64,
                "licensePin": list(self.anchor.license_pin),
            },
            "retained": {
                "special": [list(x) for x in self.anchor.special],
                "executionPins": [list(x) for x in self.anchor.execution_pins],
            },
            "enrollment": {
                "authority": "SHADOW_ONLY",
                "default": "OTHER_SELECTED",
                "unknown": "HOLD_OR_FULL",
                "materialChange": False,
                "executionChange": False,
                "historicalRearm": False,
            },
            "notices": [],
            "lastTransition": {
                "kind": "GENESIS_SHADOW",
                "added": [subject.MANIFEST],
                "changed": [],
                "removed": [],
                "noticeIndex": None,
            },
        }
        self.first_files = dict(self.files)
        self.first_files[subject.MANIFEST] = subject.canonical(self.doc)
        self.first = snapshot(self.first_files, self.held | {subject.MANIFEST}, fmt, (self.base.head,))
        self.new = ".github/workflows/new.yml"
        self.new_bytes = b"original workflow source\n"

    def append(self, path=None, body=None, parent=None, prior=None):
        path = self.new if path is None else path
        body = self.new_bytes if body is None else body
        parent = self.first if parent is None else parent
        prior = self.first if prior is None else prior
        doc = copy.deepcopy(self.doc)
        doc["generation"] = 2
        old_pin = pins(self.first_files[subject.MANIFEST], self.fmt)
        doc["previous"] = {
            "generation": 1,
            "blob": old_pin[2],
            "sha256": old_pin[1],
            "commit": prior.head,
            "tree": prior.tree,
        }
        raw = notice([path])
        doc["notices"] = [
            {
                "kind": "ORIGINAL_ONLY_CONDITIONAL",
                "paths": [path],
                "noticePin": pins(raw, self.fmt),
                "sourcePins": [[path, *pins(body, self.fmt)]],
            }
        ]
        doc["lastTransition"] = {
            "kind": "APPEND_ORIGINAL_OTHER",
            "added": [path],
            "changed": [],
            "removed": [],
            "noticeIndex": 0,
        }
        files = dict(self.first_files)
        files[path] = body
        files["LICENSING.md"] = self.lic + raw
        files[subject.MANIFEST] = subject.canonical(doc)
        result = snapshot(files, self.held | {subject.MANIFEST, path}, self.fmt, (parent.head,))
        return doc, files, result

    def candidate(self, doc, files, parent=None, held=None, modes=None, raw=None):
        parent = self.first if parent is None else parent
        files = dict(files)
        files[subject.MANIFEST] = subject.canonical(doc) if raw is None else raw
        held = self.held | {subject.MANIFEST, self.new} if held is None else held
        return snapshot(files, held, self.fmt, (parent.head,), modes)

    def verify(self, *chain):
        return subject.check_shadow(self.anchor, self.base, chain)

    def verify_historical(self, *chain):
        # The extinct RAM SHA-256 controls are synthetic historical fixtures,
        # not admission under the active post-migration repository profiles.
        # Use a distinct test-only view of the same pure route primitives;
        # never mutate the active production PROFILES map.
        if self.fmt != "sha256" or self.anchor.repository != "strmt7/FlitzRAM":
            raise AssertionError("historical fixture identity")
        current = subject.route
        active = {
            "strmt7/FlitzZip": ("sha1", 40),
            "strmt7/FlitzFS": ("sha1", 40),
            "strmt7/FlitzRAM": ("sha1", 40),
        }
        if active != current.PROFILES:
            raise AssertionError("current canonical profile")
        frozen = {**active, "strmt7/FlitzRAM": ("sha256", 64)}
        primitive_names = (
            "Hold",
            "MAX_PATH",
            "MAX_ROWS",
            "ORDINARY",
            "POLICY_NAMES",
            "canonical",
            "census_rows",
            "oid",
            "row_value",
            "safe_path",
            "strong",
            "suffix",
        )
        historical = SimpleNamespace(
            PROFILES=MappingProxyType(frozen),
            **{name: getattr(current, name) for name in primitive_names},
        )
        subject.route = historical
        try:
            return subject.check_shadow(self.anchor, self.base, chain)
        finally:
            subject.route = current
            if subject.route is not current or active != current.PROFILES:
                raise AssertionError("historical fixture escaped current profile")


class ShadowTests(unittest.TestCase):
    def assert_hold(self, reason, call, *args):
        with self.assertRaisesRegex(subject.Hold, "^" + reason + "$"):
            call(*args)

    def test_exact_native_both_formats_genesis_and_append(self):
        for fmt in ("sha1", "sha256"):
            f = Fixture(fmt)
            doc, files, v = f.append()
            self.assertEqual(subject.render_notice([f.new]), notice([f.new]))
            self.assertEqual(subject.pin(files[f.new], fmt), pins(files[f.new], fmt))
            verify = f.verify_historical if fmt == "sha256" else f.verify
            a = verify(f.first)
            b = verify(f.first, v)
            self.assertEqual((a["generation"], b["generation"], b["lastDiff"]), (1, 2, 3))
            self.assertEqual(
                b["counts"], {"DOC_ONLY": 1, "GATE_INPUT": 2, "LOCKED": 0, "MATERIAL": 1, "OTHER_SELECTED": 3}
            )
            self.assertEqual(b["coverage"], "UNASSESSED")
            self.assertEqual(b["sourceAuthority"], "EXTERNAL_PRECONDITION")
            self.assertEqual(b["rights"], "UNASSESSED")
            self.assertTrue(
                all(
                    b[k] is False
                    for k in ("invocationAuthorized", "uploadAuthorized", "newSkipAuthorized", "historicalRearm")
                )
            )
            self.assertEqual(doc["notices"][0]["sourcePins"][0][1:], pins(f.new_bytes, fmt))

    def test_current_ram_sha1_accepts_only_current_native_and_refuses_other_execution(self):
        current = subject.route
        expected = {
            "strmt7/FlitzZip": ("sha1", 40),
            "strmt7/FlitzFS": ("sha1", 40),
            "strmt7/FlitzRAM": ("sha1", 40),
        }
        self.assertEqual(current.PROFILES, expected)
        ram = Fixture("sha1", repository="strmt7/FlitzRAM")
        _, _, selected = ram.append()
        positive = ram.verify(ram.first, selected)
        self.assertEqual(positive["generation"], 2)
        self.assertEqual(len(selected.head), 40)
        self.assertFalse(positive["invocationAuthorized"])
        self.assertFalse(positive["historicalRearm"])

        historical = Fixture("sha256")
        self.assert_hold("ANCHOR_NATIVE", historical.verify, historical.first)
        denied = Fixture("sha1", other_execution=True, repository="strmt7/FlitzRAM")
        self.assert_hold("ANCHOR_EXECUTION", denied.verify, denied.first)
        self.assertEqual(historical.verify_historical(historical.first)["generation"], 1)
        self.assertIs(subject.route, current)
        self.assertEqual(current.PROFILES, expected)
        self.assert_hold("ANCHOR_NATIVE", historical.verify, historical.first)

    def test_zip_native_identity_same_profile_not_reused(self):
        f = Fixture("sha1")
        _, _, v = f.append()
        z = replace(f.anchor, repository="strmt7/FlitzZip")
        self.assert_hold("MANIFEST_IDENTITY", subject.check_shadow, z, f.base, (f.first, v))
        doc = copy.deepcopy(f.doc)
        doc["repository"] = z.repository
        first = f.candidate(doc, f.first_files, f.base, f.held | {subject.MANIFEST})
        self.assertEqual(subject.check_shadow(z, f.base, (first,))["generation"], 1)

    def test_unchanged_manifest_broad_and_later_checkpoint(self):
        f = Fixture("sha1")
        files = dict(f.first_files)
        files["data/example.txt"] = b"changed unrelated\n"
        unrelated = snapshot(files, f.held | {subject.MANIFEST}, f.fmt, (f.first.head,))
        self.assertEqual(f.verify(f.first, unrelated)["state"], "BROAD_PENDING")
        doc, later_files, _ = f.append(parent=unrelated)
        later_files["data/example.txt"] = files["data/example.txt"]
        next_view = f.candidate(doc, later_files, unrelated)
        self.assertEqual(f.verify(f.first, unrelated, next_view)["generation"], 2)
        doc["previous"]["commit"] = unrelated.head
        wrong = f.candidate(doc, later_files, unrelated)
        self.assert_hold("PREVIOUS_MANIFEST", f.verify, f.first, unrelated, wrong)

    def test_canonical_json_duplicate_float_bool_and_unknown(self):
        f = Fixture("sha1")
        raw = f.first_files[subject.MANIFEST]
        for b, reason in (
            (raw[:-1], "MANIFEST_CANONICAL"),
            (b'{"x":1,"x":2}\n', "JSON_DUPLICATE"),
            (b'{"x":1.0}\n', "JSON_NUMBER"),
            (b'{"x":NaN}\n', "JSON_NUMBER"),
            (b'{"x":1}\n', "MANIFEST_SHAPE"),
            (b"\xff\n", "MANIFEST_JSON"),
        ):
            self.assert_hold(reason, subject.decode, b)
        for key, value in (
            ("generation", True),
            ("generation", -1),
            ("objectFormat", "sha256"),
            ("schema", "flitz-source-policy/3"),
        ):
            doc = copy.deepcopy(f.doc)
            doc[key] = value
            v = f.candidate(doc, f.first_files, f.base, f.held | {subject.MANIFEST})
            self.assert_hold("MANIFEST_IDENTITY", f.verify, v)

    def test_immutable_authority_exact_types(self):
        f = Fixture("sha256")
        for group, key, value, reason in (
            ("genesis", "verifierSHA256", "9" * 64, "IMMUTABLE_POLICY"),
            ("enrollment", "authority", "EXECUTE", "IMMUTABLE_POLICY"),
            ("enrollment", "historicalRearm", True, "IMMUTABLE_POLICY"),
            ("enrollment", "executionChange", 0, "IMMUTABLE_TYPES"),
            ("retained", "special", [], "IMMUTABLE_POLICY"),
        ):
            doc = copy.deepcopy(f.doc)
            doc[group][key] = value
            v = f.candidate(doc, f.first_files, f.base, f.held | {subject.MANIFEST})
            self.assert_hold(reason, f.verify_historical, v)

    def test_native_tree_commit_and_held_body_mismatch(self):
        f = Fixture("sha256")
        _, _, v = f.append()
        self.assert_hold("TREE_NATIVE", f.verify_historical, f.first, replace(v, tree="1" * 64))
        self.assert_hold("COMMIT_BODY", f.verify_historical, f.first, replace(v, head="2" * 64))
        rows = list(v.held_bodies)
        rows[0] = (rows[0][0], rows[0][1] + b"bad")
        self.assert_hold("BODY_NATIVE", f.verify_historical, f.first, replace(v, held_bodies=tuple(rows)))

    def test_chain_parent_and_multi_parent_refusal(self):
        f = Fixture("sha1")
        _, files, v = f.append()
        held = f.held | {subject.MANIFEST, f.new}
        wrong = snapshot(files, held, f.fmt, (f.base.head,))
        merge = snapshot(files, held, f.fmt, (f.first.head, f.base.head))
        duplicate = snapshot(files, held, f.fmt, (f.first.head, f.first.head))
        for snap, reason in ((wrong, "CHAIN_PARENT"), (merge, "CHAIN_NONLINEAR"), (duplicate, "CHAIN_NONLINEAR")):
            self.assert_hold(reason, f.verify, f.first, snap)
        self.assert_hold("CHAIN_PARENT", f.verify, f.first, v, v)

    def test_lic_prefix_notice_and_source_binding(self):
        f = Fixture("sha1")
        doc, files, _ = f.append()
        for b in (
            b"foreign old grant\n" + notice([f.new]),
            files["LICENSING.md"] + b"extra\n",
            f.lic,
            f.lic.replace(b"\n", b"\r\n") + notice([f.new]),
        ):
            changed = dict(files)
            changed["LICENSING.md"] = b
            self.assert_hold("LICENSE_APPEND_ONLY", f.verify, f.first, f.candidate(doc, changed))
        changed = dict(files)
        changed[f.new] += b"mutation"
        self.assert_hold("NOTICE_SOURCE", f.verify, f.first, f.candidate(doc, changed))
        self.assert_hold("NOTICE_PATHS", f.verify, f.first, f.candidate(doc, files, held=f.held | {subject.MANIFEST}))

    def test_notice_kind_pin_and_transition_shape(self):
        f = Fixture("sha1")
        doc, files, _ = f.append()
        for key, value, reason in (
            ("kind", "THIRD_PARTY", "NOTICE_KIND"),
            ("noticePin", [False, "1" * 64, "2" * 40], "PIN_SHAPE"),
            ("sourcePins", [[f.new, len(f.new_bytes), "2" * 64, "3" * 40]], "NOTICE_SOURCE"),
        ):
            changed = copy.deepcopy(doc)
            changed["notices"][0][key] = value
            self.assert_hold(reason, f.verify, f.first, f.candidate(changed, files))
        changed = copy.deepcopy(doc)
        changed["lastTransition"]["noticeIndex"] = False
        self.assert_hold("TRANSITION_SHAPE", f.verify, f.first, f.candidate(changed, files))

    def test_existing_special_and_material_enrollment_refused(self):
        f = Fixture("sha256")
        for p in (
            "src/new.cpp",
            "tools/ci/old.py",
            "README.md",
            "CMakeLists.txt",
            "tools/ci/new.ps1",
            "tools/ci/new unsafe.yml",
        ):
            _, _, v = f.append(path=p)
            reason = "FIXED_EXECUTION_PIN" if p == "tools/ci/old.py" else "NOTICE_PATHS"
            self.assert_hold(reason, f.verify_historical, f.first, v)

    def test_new_path_and_existing_diff_only(self):
        f = Fixture("sha1")
        doc, files, _ = f.append()
        changed = dict(files)
        changed["data/example.txt"] += b"extra"
        self.assert_hold("NARROW_DIFF", f.verify, f.first, f.candidate(doc, changed))
        same = dict(files)
        same["data/unlisted.py"] = b"not enrolled\n"
        self.assert_hold("NARROW_DIFF", f.verify, f.first, f.candidate(doc, same))

    def test_protected_execution_and_missing_special(self):
        f = Fixture("sha1")
        doc, files, _ = f.append()
        changed = dict(files)
        changed["tools/ci/old.py"] += b"new executable"
        self.assert_hold("FIXED_EXECUTION_PIN", f.verify, f.first, f.candidate(doc, changed))
        removed = dict(files)
        del removed["src/a.cpp"]
        self.assert_hold("SPECIAL_MODE_OR_ABSENT", f.verify, f.first, f.candidate(doc, removed))
        self.assert_hold(
            "SPECIAL_MODE_OR_ABSENT", f.verify, f.first, f.candidate(doc, files, modes={"src/a.cpp": "100755"})
        )

    def test_exact_existing_other_execution_pin_remains_other(self):
        f = Fixture("sha1", other_execution=True)
        helper = subject.OTHER_EXECUTION_ROLE[1]
        doc, files, v = f.append()
        positive = f.verify(f.first, v)
        self.assertEqual(positive["counts"]["OTHER_SELECTED"], 4)
        self.assertEqual(positive["sourceAuthority"], "EXTERNAL_PRECONDITION")
        self.assertFalse(positive["invocationAuthorized"])
        self.assertFalse(positive["historicalRearm"])
        self.assertNotIn(helper, {row[0] for row in f.anchor.special})

        changed = dict(files)
        changed[helper] += b"modified helper"
        self.assert_hold("FIXED_EXECUTION_PIN", f.verify, f.first, f.candidate(doc, changed))
        self.assert_hold("FIXED_EXECUTION_PIN", f.verify, f.first, f.candidate(doc, files, modes={helper: "100755"}))
        removed = dict(files)
        del removed[helper]
        held = (f.held - {helper}) | {subject.MANIFEST, f.new}
        self.assert_hold("FIXED_EXECUTION_PIN", f.verify, f.first, f.candidate(doc, removed, held=held))
        changed = copy.deepcopy(doc)
        changed["retained"]["executionPins"] = [row for row in changed["retained"]["executionPins"] if row[0] != helper]
        self.assert_hold("IMMUTABLE_POLICY", f.verify, f.first, f.candidate(changed, files))
        changed = copy.deepcopy(doc)
        changed["retained"]["special"].append([helper, "100644", "GATE_INPUT"])
        self.assert_hold("IMMUTABLE_POLICY", f.verify, f.first, f.candidate(changed, files))

        root = f.anchor
        other = "data/example.txt"
        unauthorized = replace(
            root, execution_pins=tuple(sorted(root.execution_pins + ((other, *pins(f.files[other], f.fmt)),)))
        )
        self.assert_hold("ANCHOR_EXECUTION", subject.check_shadow, unauthorized, f.base, (f.first,))
        self.assert_hold(
            "ANCHOR_EXECUTION",
            subject.check_shadow,
            replace(
                root, execution_pins=tuple(sorted(root.execution_pins + ((subject.MANIFEST, 1, "1" * 64, "2" * 40),)))
            ),
            f.base,
            (f.first,),
        )
        wrong = replace(
            root,
            execution_pins=tuple(
                sorted((row[0], row[1], "0" * 64, row[3]) if row[0] == helper else row for row in root.execution_pins)
            ),
        )
        self.assert_hold("FIXED_EXECUTION_PIN", subject.check_shadow, wrong, f.base, (f.first,))
        absent = dict(f.files)
        del absent[helper]
        missing = snapshot(absent, f.held - {helper}, f.fmt)
        self.assert_hold(
            "BASE_ROSTER",
            subject.check_shadow,
            replace(root, head=missing.head, tree=missing.tree),
            missing,
            (f.first,),
        )
        ram = Fixture("sha256", other_execution=True)
        self.assert_hold("ANCHOR_EXECUTION", ram.verify_historical, ram.first)

    def test_alias_mode_and_roster_fail_closed(self):
        f = Fixture("sha1")
        doc, files, v = f.append()
        for path in ("README.MD", "data/EXAMPLE.txt", "data/example.txt/x", "new/CON.txt", "new/odd."):
            if path == "data/example.txt/x":
                extra = (path, "100644", "1" * 40, 1)
                rows = tuple(sorted(v.rows + (extra,)))
                self.assert_hold("CENSUS_SHAPE", f.verify, f.first, replace(v, rows=rows))
                continue
            changed = dict(files)
            changed[path] = b"new alias"
            candidate = f.candidate(doc, changed)
            self.assert_hold("CENSUS_SHAPE", f.verify, f.first, candidate)
        self.assert_hold("CENSUS_NONREGULAR", f.verify, f.first, f.candidate(doc, files, modes={f.new: "120000"}))
        self.assert_hold("NOTICE_SOURCE", f.verify, f.first, f.candidate(doc, files, modes={f.new: "100755"}))

    def test_historical_and_stale_generation(self):
        f = Fixture("sha256")
        doc, files, v = f.append()
        changed = copy.deepcopy(doc)
        changed["generation"] = 3
        self.assert_hold("GENERATION_SEQUENCE", f.verify_historical, f.first, f.candidate(changed, files))
        changed = copy.deepcopy(doc)
        changed["previous"]["blob"] = "f" * 64
        self.assert_hold("PREVIOUS_MANIFEST", f.verify_historical, f.first, f.candidate(changed, files))
        changed = copy.deepcopy(doc)
        changed["retained"]["executionPins"] = []
        self.assert_hold("IMMUTABLE_POLICY", f.verify_historical, f.first, f.candidate(changed, files))
        self.assertEqual(f.verify_historical(f.first, v)["historicalRearm"], False)
        # Reverting manifest and notice after an accepted transition is not legacy fallback.
        revert = snapshot(f.first_files, f.held | {subject.MANIFEST}, f.fmt, (v.head,))
        self.assert_hold("GENERATION_SEQUENCE", f.verify_historical, f.first, v, revert)

    def test_caps_and_closed_external_inputs(self):
        f = Fixture("sha1")
        self.assert_hold("MANIFEST_CAP", subject.decode, b"")
        self.assert_hold("MANIFEST_CAP", subject.decode, b"x" * (subject.MAX_MANIFEST + 1))
        self.assert_hold("CHAIN_CAP", f.verify)
        self.assert_hold("CHAIN_CAP", f.verify, *((f.first,) * (subject.MAX_COMMITS + 1)))
        wrong = replace(f.anchor, object_format="sha256")
        self.assert_hold("ANCHOR_NATIVE", subject.check_shadow, wrong, f.base, (f.first,))
        self.assert_hold("GENESIS_BASE", subject.check_shadow, replace(f.anchor, head="1" * 40), f.base, (f.first,))

    def test_aggregate_held_source_cap_and_precanonical_row_shape(self):
        f = Fixture("sha1")
        _, _, v = f.append()
        base_total = sum(len(raw) for _, raw in f.base.held_bodies)
        first_total = sum(len(raw) for _, raw in f.first.held_bodies)
        cap = subject.MAX_CHAIN_SOURCE
        try:
            subject.MAX_CHAIN_SOURCE = base_total + first_total
            self.assertEqual(f.verify(f.first)["generation"], 1)
            self.assert_hold("CHAIN_SOURCE_CAP", f.verify, f.first, v)
            subject.MAX_CHAIN_SOURCE -= 1
            self.assert_hold("CHAIN_SOURCE_CAP", f.verify, f.first)
        finally:
            subject.MAX_CHAIN_SOURCE = cap
        # Invalid nested row values must be rejected before canonical serialization.
        rows = list(f.first.rows)
        row = rows[0]
        rows[0] = (row[0], row[1], {"nested": ["a" * 2048]}, row[3])
        self.assert_hold("CENSUS_SHAPE", f.verify, replace(f.first, rows=tuple(rows)))

    def test_base_census_and_genesis_no_unrelated_change(self):
        f = Fixture("sha1")
        wrong = dict(f.first_files)
        wrong["data/example.txt"] += b"unrelated"
        v = snapshot(wrong, f.held | {subject.MANIFEST}, f.fmt, (f.base.head,))
        self.assert_hold("GENESIS_TRANSITION", f.verify, v)
        self.assert_hold(
            "ANCHOR_LICENSE",
            subject.check_shadow,
            replace(f.anchor, license_pin=(1, "3" * 64, "4" * 40)),
            f.base,
            (f.first,),
        )


def fs_canonical(value):
    return (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")


class FsProjectionFixture:
    def __init__(self, extra=None, policy_change=None):
        self.files = {
            subject.LICENSE: b"Historical grants; unchanged.\n",
            subject.FS_HELPER: b"Exact helper proof source\n",
            subject.FS_VERIFIER: b"Exact verifier proof source\n",
            "README.md": b"historic doc\n",
            "src/file.cpp": b"historic material\n",
            "third_party/locked.cpp": b"historic locked\n",
            "data/other.txt": b"historic other\n",
        }
        self.roles = {
            subject.LICENSE: "GATE_INPUT",
            subject.FS_V1: "GATE_INPUT",
            subject.FS_HELPER: "OTHER_SELECTED",
            subject.FS_VERIFIER: "OTHER_SELECTED",
            "README.md": "DOC_ONLY",
            "src/file.cpp": "MATERIAL",
            "third_party/locked.cpp": "LOCKED_EXCLUDED",
            "data/other.txt": "OTHER_SELECTED",
        }
        self.files.update(extra or {})
        self.roles.update({p: "OTHER_SELECTED" for p in (extra or {})})
        policy = {
            "schema": "flitz-fs-clang-public-push-route-policy/1",
            "rows": [[p, "100644", role] for p, role in sorted(self.roles.items())],
            "transition": {
                "before_shape_sha256": "1" * 64,
                "current_shape_sha256": hashlib.sha256(
                    fs_canonical([[p, "100644", "blob"] for p in sorted(self.roles)])
                ).hexdigest(),
                "added": [subject.FS_HELPER],
                "removed": [],
                "mode_changes": [],
            },
        }
        if policy_change is not None:
            policy_change(policy)
        self.files[subject.FS_V1] = json.dumps(policy, indent=2, ensure_ascii=True).encode("ascii")
        self.base = snapshot(self.files, set(subject.FS_FIXED_BODIES), "sha1")
        records = []
        counts = {}
        dirs = {""}
        unique = {}
        for p, mode, native, size in self.base.rows:
            tags = ["rights_notice"] if p == subject.LICENSE else ["other_tracked"]
            if p.endswith(".cpp"):
                tags = ["native_source"] + (["vendored"] if p.startswith("third_party/") else [])
            elif p.startswith("tools/"):
                tags = {
                    ".ps1": ["script_source", "tooling"],
                    ".py": ["python_source", "tooling"],
                    ".json": ["tooling"],
                }.get("." + p.rsplit(".", 1)[-1], ["tooling"])
            for tag in tags:
                counts[tag] = counts.get(tag, 0) + 1
            dirs.update("/".join(p.split("/")[:i]) for i in range(1, len(p.split("/"))))
            unique[native] = size
            records.append(
                {
                    "path": p,
                    "mode": mode,
                    "native": native,
                    "classes": tags,
                    "bytes": size,
                    "sha256": hashlib.sha256(self.files[p]).hexdigest(),
                }
            )
        self.census = {
            "schema": "flitz-native-source-census/1",
            "repository": subject.FS_REPO,
            "format": "sha1",
            "head": self.base.head,
            "ref": "refs/heads/main",
            "tree": self.base.tree,
            "treeObjects": len(dirs),
            "trackedLeaves": len(records),
            "uniqueBlobs": len(unique),
            "uniqueBytes": sum(unique.values()),
            "roleBytes": sum(row["bytes"] for row in records),
            "classCounts": counts,
            "rows": records,
            "analyzerCoverage": "UNASSESSED",
            "rawTransport": "NO",
        }
        self.relation = {
            "schema": "flitz-native-current-held-snapshot/1",
            "state": "HELD_SNAPSHOT_RELATION",
            "repository": subject.FS_REPO,
            "objectFormat": "sha1",
            "head": self.base.head,
            "tree": self.base.tree,
            "run": "123",
            "attempt": 1,
            "receiptSHA256": "2" * 64,
            "censusSHA256": None,
            "privateLeaves": 37,
            "privateBytes": 1234,
            "sourceLeaves": 10,
            "sourceBytes": 567,
            "declaredDistinctObjects": 54,
            "physicalAuthority": "EXTERNAL_PRECONDITION",
            "sourceAuthority": "EXTERNAL_PRECONDITION",
            "actualCoverage": "UNASSESSED",
            "scannerExecution": False,
            "invocationAuthorized": False,
            "uploadAuthorized": False,
            "newSkipAuthorized": False,
        }
        self.history = {
            "schema": "flitz-fs-v1-historical-source-anchor/1",
            "repository": subject.FS_REPO,
            "objectFormat": "sha1",
            "head": "3" * 40,
            "tree": "4" * 40,
            "v1PolicySHA256": "5" * 64,
            "recordSHA256": "6" * 64,
        }

    def inputs(self):
        census = dict(self.census)
        census["censusSHA256"] = hashlib.sha256(fs_canonical(census)).hexdigest()
        relation = dict(self.relation)
        relation["censusSHA256"] = census["censusSHA256"]
        raw = fs_canonical(census)
        held_raw = fs_canonical(relation)
        history_raw = fs_canonical(self.history)
        names = ("DOC_ONLY", "GATE_INPUT", "LOCKED_EXCLUDED", "MATERIAL", "OTHER_SELECTED")
        approval = subject.FsShadowApproval(
            subject.FS_REPO,
            "sha1",
            self.base.head,
            self.base.tree,
            "123",
            1,
            hashlib.sha256(held_raw).hexdigest(),
            census["censusSHA256"],
            hashlib.sha256(raw).hexdigest(),
            "2" * 64,
            hashlib.sha256(history_raw).hexdigest(),
            "6" * 64,
            tuple((p, *pins(b, "sha1")) for p, b in self.base.held_bodies),
            tuple(sum(role == name for role in self.roles.values()) for name in names),
        )
        return approval, held_raw, raw, self.base.commit, history_raw, self.base.held_bodies


class FsSameJobProjectionTests(unittest.TestCase):
    def assert_hold(self, reason, inputs):
        with self.assertRaisesRegex(subject.Hold, "^" + reason + "$"):
            subject.project_fs_v1_shadow(*inputs)

    def test_exact_v1_and_synthetic_generation_without_actual_genesis(self):
        f = FsProjectionFixture()
        a, *raw = f.inputs()
        result = subject.project_fs_v1_shadow(a, *raw)
        self.assertEqual(result["head"], f.base.head)
        self.assertEqual(result["tree"], f.base.tree)
        self.assertEqual(result["trackedLeaves"], 8)
        self.assertEqual(result["treeObjects"], 6)
        self.assertEqual(
            result["v1Counts"],
            {"DOC_ONLY": 1, "GATE_INPUT": 2, "LOCKED": 1, "MATERIAL": 1, "OTHER_SELECTED": 3},
        )
        self.assertEqual(result["actualManifest"], "V2_MANIFEST_ABSENT")
        self.assertEqual(result["actualV2Authority"], "HOLD")
        self.assertEqual(result["syntheticGeneration"], 2)
        self.assertEqual(result["syntheticLastDiff"], 3)
        self.assertEqual(result["syntheticMissingManifest"], "CONTROL_ROSTER")
        self.assertEqual(result["physicalAuthority"], "EXTERNAL_PRECONDITION")
        self.assertEqual(result["sourceAuthority"], "EXTERNAL_PRECONDITION")
        self.assertEqual((result["coverage"], result["rights"]), ("UNASSESSED", "UNASSESSED"))
        for flag in (
            "scannerExecution",
            "invocationAuthorized",
            "uploadAuthorized",
            "newSkipAuthorized",
            "historicalRearm",
        ):
            self.assertIs(result[flag], False)
        roots = (f.base.tree, result["syntheticGenesisTree"], result["syntheticAppendTree"])
        self.assertEqual(len(set(roots)), 3)
        # Independently express the proposed full manifest and expected native
        # trees, rather than accepting two merely different synthetic IDs.
        retained = [
            [p, "100644", "LOCKED" if role == "LOCKED_EXCLUDED" else role]
            for p, role in sorted(f.roles.items())
            if role != "OTHER_SELECTED"
        ]
        doc = {
            "schema": "flitz-source-policy/2",
            "repository": subject.FS_REPO,
            "objectFormat": "sha1",
            "generation": 1,
            "previous": None,
            "genesis": {
                "commit": f.base.head,
                "tree": f.base.tree,
                "v1PolicySHA256": hashlib.sha256(f.files[subject.FS_V1]).hexdigest(),
                "historicalSHA256": a.historical_sha256,
                "verifierSHA256": hashlib.sha256(f.files[subject.FS_VERIFIER]).hexdigest(),
                "licensePin": pins(f.files[subject.LICENSE], "sha1"),
            },
            "retained": {
                "special": retained,
                "executionPins": [[subject.FS_HELPER, *pins(f.files[subject.FS_HELPER], "sha1")]],
            },
            "enrollment": {
                "authority": "SHADOW_ONLY",
                "default": "OTHER_SELECTED",
                "unknown": "HOLD_OR_FULL",
                "materialChange": False,
                "executionChange": False,
                "historicalRearm": False,
            },
            "notices": [],
            "lastTransition": {
                "kind": "GENESIS_SHADOW",
                "added": [subject.MANIFEST],
                "changed": [],
                "removed": [],
                "noticeIndex": None,
            },
        }
        files = f.files | {subject.MANIFEST: fs_canonical(doc)}
        first_tree = tree({p: ("100644", oid(b, "sha1"), len(b)) for p, b in files.items()}, "sha1")
        self.assertEqual(first_tree, result["syntheticGenesisTree"])
        first_commit_raw = (
            f"tree {first_tree}\nparent {f.base.head}\n"
            "author Flitz Shadow <shadow@example.invalid> 0 +0000\n"
            "committer Flitz Shadow <shadow@example.invalid> 0 +0000\n\n"
            "Pure synthetic projection only\n"
        ).encode("ascii")
        manifest1 = files[subject.MANIFEST]
        appended_notice = notice([subject.FS_PROBE])
        files[subject.LICENSE] += appended_notice
        files[subject.FS_PROBE] = b"FLITZ M2 PROJECTION ONLY\n"
        doc.update(
            generation=2,
            previous={
                "generation": 1,
                "blob": oid(manifest1, "sha1"),
                "sha256": hashlib.sha256(manifest1).hexdigest(),
                "commit": oid(first_commit_raw, "sha1", "commit"),
                "tree": first_tree,
            },
            notices=[
                {
                    "kind": "ORIGINAL_ONLY_CONDITIONAL",
                    "paths": [subject.FS_PROBE],
                    "noticePin": pins(appended_notice, "sha1"),
                    "sourcePins": [[subject.FS_PROBE, *pins(files[subject.FS_PROBE], "sha1")]],
                }
            ],
            lastTransition={
                "kind": "APPEND_ORIGINAL_OTHER",
                "added": [subject.FS_PROBE],
                "changed": [],
                "removed": [],
                "noticeIndex": 0,
            },
        )
        files[subject.MANIFEST] = fs_canonical(doc)
        second_tree = tree({p: ("100644", oid(b, "sha1"), len(b)) for p, b in files.items()}, "sha1")
        self.assertEqual(second_tree, result["syntheticAppendTree"])
        self.assertEqual(result, subject.project_fs_v1_shadow(a, *raw))
        self.assertNotIn("Historical grants", str(result))
        self.assertNotIn(subject.FS_HELPER, str(result))

    def test_foreign_context_and_prior_observer_are_not_authority(self):
        f = FsProjectionFixture()
        values = f.inputs()
        for change in (
            {"repository": "strmt7/FlitzZip"},
            {"object_format": "sha256"},
            {"attempt": True},
            {"run": "0123"},
            {"head": "0" * 64},
        ):
            with self.subTest(change=change):
                self.assert_hold("FS_CONTEXT", (replace(values[0], **change), *values[1:]))
        self.assert_hold("FS_RELATION_BINDING", (replace(values[0], observer_sha256="7" * 64), *values[1:]))
        for key, value in (
            ("run", "124"),
            ("attempt", True),
            ("physicalAuthority", "ACTUAL"),
            ("scannerExecution", True),
        ):
            q = FsProjectionFixture()
            q.relation[key] = value
            self.assert_hold("FS_RELATION_BINDING", q.inputs())

    def test_stale_census_body_commit_and_historical_binding(self):
        f = FsProjectionFixture()
        a, relation, census, commit, history, fixed = f.inputs()
        self.assert_hold("FS_RELATION_BINDING", (a, relation + b" ", census, commit, history, fixed))
        self.assert_hold("FS_CENSUS_BINDING", (a, relation, census + b" ", commit, history, fixed))
        self.assert_hold("COMMIT_BODY", (a, relation, census, commit + b" ", history, fixed))
        self.assert_hold("FS_HISTORY_BINDING", (a, relation, census, commit, history + b" ", fixed))
        self.assert_hold(
            "FS_HISTORY_BINDING",
            (replace(a, historical_proof_sha256="7" * 64), relation, census, commit, history, fixed),
        )

    def test_closed_native_rows_and_census_arithmetic(self):
        for key, value, reason in (
            ("mode", "120000", "FS_CENSUS_ROW"),
            ("bytes", True, "FS_CENSUS_ROW"),
            ("path", {"bad": ["nested"]}, "FS_CENSUS_ROW"),
            ("classes", ["outside"], "FS_CENSUS_CLASS"),
            ("native", "f" * 40, "FS_CENSUS_TREE"),
        ):
            f = FsProjectionFixture()
            f.census["rows"][0][key] = value
            self.assert_hold(reason, f.inputs())
        for key in ("treeObjects", "trackedLeaves", "uniqueBlobs", "uniqueBytes", "roleBytes"):
            f = FsProjectionFixture()
            f.census[key] += 1
            self.assert_hold("FS_CENSUS_SUMMARY", f.inputs())
        f = FsProjectionFixture()
        f.census["rows"].reverse()
        self.assert_hold("FS_CENSUS_ORDER", f.inputs())

    def test_fixed_source_body_native_strong_and_roster(self):
        f = FsProjectionFixture()
        a, *raw = f.inputs()
        fixed = raw[-1]
        helper_at = next(i for i, row in enumerate(fixed) if row[0] == subject.FS_HELPER)
        broken = list(fixed)
        broken[helper_at] = (subject.FS_HELPER, b"tampered proof\n")
        self.assert_hold("FS_FIXED_BINDING", (a, *raw[:-1], tuple(broken)))
        self.assert_hold("FS_FIXED_ROSTER", (a, *raw[:-1], fixed[:-1]))
        self.assert_hold("FS_FIXED_ROSTER", (a, *raw[:-1], tuple(reversed(fixed))))
        self.assert_hold("FS_FIXED_ALIAS", FsProjectionFixture({"dup.txt": f.files[subject.FS_HELPER]}).inputs())

    def test_v1_roster_roles_and_exact_shape(self):
        def wrong_role(doc):
            for row in doc["rows"]:
                if row[0] == subject.FS_HELPER:
                    row[2] = "MATERIAL"

        def wrong_path(doc):
            doc["rows"][0][0] = "wrong.md"

        def wrong_shape(doc):
            doc["transition"]["current_shape_sha256"] = "0" * 64

        def wrong_removed(doc):
            doc["transition"]["removed"] = ["README.md"]

        for change, reason in (
            (wrong_role, "FS_V1_COUNTS"),
            (wrong_path, "FS_V1_ROW"),
            (wrong_shape, "FS_V1_TRANSITION"),
            (wrong_removed, "FS_V1_TRANSITION"),
        ):
            self.assert_hold(reason, FsProjectionFixture(policy_change=change).inputs())
        f = FsProjectionFixture()
        a, *raw = f.inputs()
        self.assert_hold("FS_V1_COUNTS", (replace(a, expected_counts=(0, 2, 1, 1, 4)), *raw))

    def test_actual_manifest_and_reserved_synthetic_probe_are_not_overwritten(self):
        self.assert_hold("FS_ACTUAL_MANIFEST_PRESENT", FsProjectionFixture({subject.MANIFEST: b"present"}).inputs())
        self.assert_hold("FS_PROBE_PRESENT", FsProjectionFixture({subject.FS_PROBE: b"already exists"}).inputs())

    def test_closed_resource_limits_and_approval_types(self):
        f = FsProjectionFixture()
        a, *raw = f.inputs()
        self.assert_hold("FS_EXPECTED_COUNTS", (replace(a, expected_counts=(True, 2, 1, 1, 3)), *raw))
        self.assert_hold("FS_APPROVAL_PIN", (replace(a, relation_sha256="x"), *raw))
        f.relation["privateBytes"] = subject.MAX_SOURCE + 1
        self.assert_hold("FS_RELATION_CAP", f.inputs())
        f = FsProjectionFixture()
        a, relation, census, commit, history, fixed = f.inputs()
        self.assert_hold("FS_CENSUS_JSON", (a, relation, b"x" * (subject.FS_CENSUS_CAP + 1), commit, history, fixed))
        cap = subject.FS_FIXED_CAP
        try:
            subject.FS_FIXED_CAP = sum(len(b) for _, b in fixed)
            self.assertEqual(
                subject.project_fs_v1_shadow(a, relation, census, commit, history, fixed)["syntheticGeneration"], 2
            )
            subject.FS_FIXED_CAP -= 1
            self.assert_hold("FS_FIXED_CAP", (a, relation, census, commit, history, fixed))
        finally:
            subject.FS_FIXED_CAP = cap


class HistoricalFreezeShadowTests(unittest.TestCase):
    def make_base(self):
        files = {subject.LICENSE: b"Historical grants.\n", "src/a.cpp": b"old material\n"}
        for workflow, helper in subject.M4_HISTORICAL_JOBS:
            files[workflow] = (
                f'name: historical\n"on":\n  push:\n    branches:\n      - main\n'
                f"    paths:\n      - '{workflow}'\njobs:\n  old:\n    name: {helper}\n"
            ).encode("ascii")
            files[helper] = ("old helper " + helper + "\n").encode("ascii")
        held = set(subject.M4_HISTORICAL) | {subject.LICENSE}
        base = snapshot(files, held, "sha1")
        approval = subject.HistoricalFreezeApproval(
            "strmt7/FlitzFS",
            "sha1",
            base.head,
            base.tree,
            tuple(pins(files[subject.LICENSE], "sha1")),
            tuple((p, *pins(files[p], "sha1")) for p in subject.M4_HISTORICAL),
        )
        return files, held, base, approval

    def project(self, files, held, base, *, edit=None, parents=None, modes=None, drop_held=None):
        next_files = dict(files)
        next_files[subject.LICENSE] += notice([subject.M4_PROBE])
        next_files[subject.M4_PROBE] = subject.M4_PROBE_BODY
        if edit is not None:
            edit(next_files)
        next_held = held | {subject.M4_PROBE}
        if drop_held is not None:
            next_held.remove(drop_held)
        return snapshot(next_files, next_held, "sha1", (base.head,) if parents is None else parents, modes)

    def test_exact_frozen_roles_and_separate_broad_selected_append(self):
        files, held, base, approval = self.make_base()
        after = self.project(files, held, base)
        result = subject.check_fs_historical_freeze_shadow(approval, base, after)
        self.assertEqual(
            (result["historicalWorkflows"], result["historicalHelpers"], result["historicalRoles"]), (15, 10, 25)
        )
        self.assertEqual(result["nativePathDelta"], 2)
        self.assertEqual(result["sourceBytes"], sum(len(v) for _, v in base.held_bodies + after.held_bodies))
        self.assertEqual((result["newRoute"], result["selection"]), ("OTHER_SELECTED", "BROAD_SELECTED"))
        self.assertEqual(result["sourceAuthority"], "EXTERNAL_PRECONDITION")
        self.assertEqual(result["callGraph"], "EXTERNAL_PRECONDITION")
        for key in ("historicalRearm", "invocationAuthorized", "newSkipAuthorized", "uploadAuthorized"):
            self.assertIs(result[key], False)

    def test_historical_edit_and_mode_refused(self):
        files, held, base, approval = self.make_base()
        p = subject.M4_HISTORICAL[0]
        for kwargs, expected in (
            ({"edit": lambda x: x.__setitem__(p, x[p] + b"changed")}, "M4_HISTORICAL_ROW"),
            ({"modes": {p: "100755"}}, "M4_HISTORICAL_ROW"),
            ({"drop_held": p}, "M4_BODY_ROSTER"),
        ):
            with self.subTest(expected=expected), self.assertRaisesRegex(subject.Hold, "^" + expected + "$"):
                subject.check_fs_historical_freeze_shadow(approval, base, self.project(files, held, base, **kwargs))

    def test_extra_delta_and_noncanonical_license_refused(self):
        files, held, base, approval = self.make_base()
        controls = (
            (lambda x: x.__setitem__("new.md", b"unapproved"), "M4_PATH_DELTA"),
            (lambda x: x.pop("src/a.cpp"), "M4_PATH_DELTA"),
            (lambda x: x.__setitem__("src/a.cpp", b"changed"), "M4_PATH_DELTA"),
            (lambda x: x.__setitem__(subject.LICENSE, b"wrong"), "M4_LICENSE_APPEND"),
            (lambda x: x.__setitem__(subject.M4_PROBE, b"wrong"), "M4_PROBE_BODY"),
        )
        for edit, expected in controls:
            with self.subTest(expected=expected), self.assertRaisesRegex(subject.Hold, "^" + expected + "$"):
                subject.check_fs_historical_freeze_shadow(approval, base, self.project(files, held, base, edit=edit))

    def test_wrong_parent_and_external_authority_refused(self):
        files, held, base, approval = self.make_base()
        after = self.project(files, held, base)
        for a, b, expected in (
            (replace(approval, repository="strmt7/FlitzZip"), after, "M4_APPROVAL"),
            (replace(approval, historical_pins=approval.historical_pins[:-1]), after, "M4_APPROVAL_ROSTER"),
            (replace(approval, head="f" * 40), after, "M4_BASE"),
            (approval, self.project(files, held, base, parents=("f" * 40,)), "M4_PARENT"),
            (approval, self.project(files, held, base, parents=(base.head, "f" * 40)), "CHAIN_NONLINEAR"),
        ):
            with self.subTest(expected=expected), self.assertRaisesRegex(subject.Hold, "^" + expected + "$"):
                subject.check_fs_historical_freeze_shadow(a, base, b)

    def test_historical_trigger_witness_is_not_actual_execution(self):
        files, held, _, _ = self.make_base()
        path = subject.M4_HISTORICAL_JOBS[0][0]
        files[path] = files[path].replace(b"  push:", b"  workflow_dispatch:")
        base = snapshot(files, held, "sha1")
        approval = subject.HistoricalFreezeApproval(
            "strmt7/FlitzFS",
            "sha1",
            base.head,
            base.tree,
            tuple(pins(files[subject.LICENSE], "sha1")),
            tuple((p, *pins(files[p], "sha1")) for p in subject.M4_HISTORICAL),
        )
        with self.assertRaisesRegex(subject.Hold, "^M4_HISTORICAL_TRIGGER$"):
            subject.check_fs_historical_freeze_shadow(approval, base, self.project(files, held, base))


class C1EnrollmentFixture:
    """Authored synthetic native-shaped relation, never an actual old/current receipt."""

    parent = "a" * 40

    def __init__(self, *, evaluator=True, edit=None, parent=None, drop=None, role_swap=False, mixed_fixture=False):
        self.prefix = b"Historical original-only grants.\n"
        self.prior_license = self.prefix + b"\nPrior conditional append.\n"
        hist_license = {}
        for label, body in (("lf", self.prefix), ("crlf", self.prefix.replace(b"\n", b"\r\n"))):
            hist_license[label] = {
                "bytes": len(body),
                "sha256": hashlib.sha256(body).hexdigest(),
                "git": oid(body, "sha1"),
                "nativeSha256": oid(body, "sha256"),
            }
        historical = {}
        relations = []
        for workflow, helper in subject.M4_HISTORICAL_JOBS:
            historical[workflow] = (
                f'name: synthetic historical\n"on":\n  push:\n    branches:\n      - main\n'
                f"    paths:\n      - '{workflow}'\n\njobs:\n  old:\n    name: {helper.rsplit('/', 1)[1]}\n"
            ).encode("ascii")
            historical[helper] = (
                "synthetic old helper "
                + helper
                + "\nGITHUB_WORKFLOW_REF GITHUB_EVENT_NAME\n"
                + hist_license["lf"]["sha256"]
                + "\n"
                + hist_license["crlf"]["sha256"]
                + "\n"
            ).encode("ascii")
            relations.append(
                {"workflow": workflow, "helper": helper, "event": "push", "branch": "main", "soleChangedPath": workflow}
            )
        registry = {
            "schema": "flitz-fs-historical-source-reference/1",
            "anchor": {
                "head": "f8daaf2fd34400bb0d4779ee3c262c7b5c2d1ac3",
                "tree": "021f6ae8861847e3a9deab4e7174a8d2eb560b29",
                "leaves": 2064,
                "workflows": 55,
                "controls": 352,
                "controlBytes": 6810175,
                "lexicalReferralPairs": 202,
                "reusableWorkflowJobs": 0,
                "scope": "STATIC_SOURCE_RELATION_ONLY",
            },
            "license": hist_license,
            "relations": relations,
            "roles": [
                {
                    "path": p,
                    "mode": "100644",
                    "bytes": len(b),
                    "sha256": hashlib.sha256(b).hexdigest(),
                    "nativeSha1": oid(b, "sha1"),
                    "nativeSha256": oid(b, "sha256"),
                }
                for p, b in sorted(historical.items())
            ],
            "authority": {
                "historicalReferenceOnly": True,
                "currentExecution": False,
                "automaticRearm": False,
                "newSkip": False,
                "scanner": False,
                "rights": "UNASSESSED",
            },
        }
        self.registry = json.dumps(registry, separators=(",", ":"), ensure_ascii=True).encode("ascii")
        self.registry_pin = tuple(pins(self.registry, "sha1"))
        files = dict(historical)
        files.update(
            {
                subject.LICENSE: self.prior_license,
                subject.C1_REGISTRY: self.registry,
                subject.FS_VERIFIER: b"synthetic prior verifier\n",
                "tools/ci/test_flitz_source_policy_v2.py": b"synthetic prior test\n",
                "README.md": b"synthetic prior README\n",
                "src/file.cpp": b"synthetic prior material\n",
                "third_party/locked.cpp": b"synthetic prior fixed source\n",
                "data/other.txt": b"synthetic unheld unchanged source\n",
            }
        )
        for path in subject.C1_POLICY_CONSUMERS:
            files[path] = ("synthetic prior active source " + path + "\n").encode("ascii")
        if mixed_fixture:
            files[subject.C2_ROOT_LICENSE] = b"synthetic verbatim historical license text\n"
            files[subject.C2_COUNT_PATH] += b"\n".join(old for old, _ in subject.C2_COUNT_MARKER_CHANGES) + b"\n"
        self.roles = dict.fromkeys(files, "OTHER_SELECTED")
        self.roles.update(
            {
                subject.LICENSE: "GATE_INPUT",
                "README.md": "DOC_ONLY",
                "src/file.cpp": "MATERIAL",
                "third_party/locked.cpp": "LOCKED_EXCLUDED",
            }
        )
        self.roles.update(dict.fromkeys(subject.C1_POLICY_CONSUMERS, "GATE_INPUT"))
        old_shape = self.shape(self.roles)
        prior_policy = self.policy(self.roles, "1" * 64, old_shape, [subject.FS_HELPER])
        files[subject.FS_V1] = prior_policy
        self.changed = {subject.LICENSE, *subject.C1_POLICY_CONSUMERS}
        if evaluator:
            self.changed.update(subject.C1_EVALUATOR_ROLES)
        self.held = set(historical) | set(subject.FS_FIXED_BODIES) | {subject.C1_REGISTRY} | self.changed
        self.old_files = files
        self.predecessor = snapshot(files, self.held, "sha1", (self.parent,), nonce="synthetic prior C1")
        self.history = fs_canonical(
            {
                "schema": "flitz-fs-v1-historical-source-anchor/1",
                "repository": subject.FS_REPO,
                "objectFormat": "sha1",
                "head": "3" * 40,
                "tree": "4" * 40,
                "v1PolicySHA256": "5" * 64,
                "recordSHA256": "6" * 64,
            }
        )
        new_files = dict(files)
        for path in self.changed - {subject.LICENSE, subject.FS_V1}:
            new_files[path] += ("synthetic exact reviewed change " + path + "\n").encode("ascii")
        new_files[subject.LICENSE] += notice([subject.MANIFEST])
        self.new_roles = dict(self.roles, **{subject.MANIFEST: "OTHER_SELECTED"})
        if role_swap:
            self.new_roles["README.md"], self.new_roles["src/file.cpp"] = (
                self.new_roles["src/file.cpp"],
                self.new_roles["README.md"],
            )
        new_files[subject.FS_V1] = self.policy(
            self.new_roles, old_shape, self.shape(self.new_roles), [subject.MANIFEST]
        )
        special = [
            [p, "100644", "LOCKED" if role == "LOCKED_EXCLUDED" else role]
            for p, role in sorted(self.roles.items())
            if role != "OTHER_SELECTED"
        ]
        historical_binding = hashlib.sha256(
            fs_canonical(
                {
                    "m3HistoricalSHA256": hashlib.sha256(self.history).hexdigest(),
                    "m3HistoricalProofSHA256": "6" * 64,
                    "registryPin": list(self.registry_pin),
                }
            )
        ).hexdigest()
        self.manifest = fs_canonical(
            {
                "schema": "flitz-source-policy/2",
                "repository": subject.FS_REPO,
                "objectFormat": "sha1",
                "generation": 1,
                "previous": None,
                "genesis": {
                    "commit": self.predecessor.head,
                    "tree": self.predecessor.tree,
                    "v1PolicySHA256": hashlib.sha256(prior_policy).hexdigest(),
                    "historicalSHA256": historical_binding,
                    "verifierSHA256": hashlib.sha256(new_files[subject.FS_VERIFIER]).hexdigest(),
                    "licensePin": pins(self.prior_license, "sha1"),
                },
                "retained": {
                    "special": special,
                    "executionPins": [[subject.FS_HELPER, *pins(files[subject.FS_HELPER], "sha1")]],
                },
                "enrollment": {
                    "authority": "SHADOW_ONLY",
                    "default": "OTHER_SELECTED",
                    "unknown": "HOLD_OR_FULL",
                    "materialChange": False,
                    "executionChange": False,
                    "historicalRearm": False,
                },
                "notices": [],
                "lastTransition": {
                    "kind": "GENESIS_V1_ENROLLMENT_SHADOW",
                    "added": [subject.MANIFEST],
                    "changed": sorted(self.changed),
                    "removed": [],
                    "noticeIndex": None,
                },
            }
        )
        new_files[subject.MANIFEST] = self.manifest
        if edit is not None:
            edit(new_files)
        self.current_files = new_files
        new_held = self.held | {subject.MANIFEST}
        if drop is not None:
            new_held.remove(drop)
        self.current = snapshot(
            new_files,
            new_held,
            "sha1",
            (self.predecessor.head,) if parent is None else parent,
            nonce="synthetic current C1",
        )
        self.old_approval, self.prior_relation, self.old_census = self.make_observation(
            self.predecessor, files, self.roles, "123", "2" * 64
        )
        self.current_approval, self.current_relation, self.current_census = self.make_observation(
            self.current, new_files, self.new_roles, "124", "7" * 64
        )
        self.approval = subject.FsV1EnrollmentApproval(
            self.old_approval,
            self.current_approval,
            self.parent,
            tuple(
                (
                    p,
                    "100644",
                    None if p == subject.MANIFEST else tuple(pins(files[p], "sha1")),
                    tuple(pins(new_files[p], "sha1")),
                )
                for p in sorted(self.changed | {subject.MANIFEST})
            ),
        )

    @staticmethod
    def shape(roles):
        return hashlib.sha256(fs_canonical([[p, "100644", "blob"] for p in sorted(roles)])).hexdigest()

    @staticmethod
    def policy(roles, before, current, added):
        return json.dumps(
            {
                "schema": "flitz-fs-clang-public-push-route-policy/1",
                "rows": [[p, "100644", r] for p, r in sorted(roles.items())],
                "transition": {
                    "before_shape_sha256": before,
                    "current_shape_sha256": current,
                    "added": added,
                    "removed": [],
                    "mode_changes": [],
                },
            },
            indent=2,
            ensure_ascii=True,
        ).encode("ascii")

    def make_observation(self, snap, files, roles, run, observer):
        rows = []
        dirs = {""}
        unique = {}
        for path, mode, native, size in snap.rows:
            rows.append(
                {
                    "path": path,
                    "mode": mode,
                    "native": native,
                    "classes": ["other_tracked"],
                    "bytes": size,
                    "sha256": hashlib.sha256(files[path]).hexdigest(),
                }
            )
            dirs.update("/".join(path.split("/")[:i]) for i in range(1, len(path.split("/"))))
            unique[native] = size
        census = {
            "schema": "flitz-native-source-census/1",
            "repository": subject.FS_REPO,
            "format": "sha1",
            "head": snap.head,
            "ref": "refs/heads/main",
            "tree": snap.tree,
            "treeObjects": len(dirs),
            "trackedLeaves": len(rows),
            "uniqueBlobs": len(unique),
            "uniqueBytes": sum(unique.values()),
            "roleBytes": sum(r["bytes"] for r in rows),
            "classCounts": {"other_tracked": len(rows)},
            "rows": rows,
            "analyzerCoverage": "UNASSESSED",
            "rawTransport": "NO",
        }
        census["censusSHA256"] = hashlib.sha256(fs_canonical(census)).hexdigest()
        census_raw = fs_canonical(census)
        relation = {
            "schema": "flitz-native-current-held-snapshot/1",
            "state": "HELD_SNAPSHOT_RELATION",
            "repository": subject.FS_REPO,
            "objectFormat": "sha1",
            "head": snap.head,
            "tree": snap.tree,
            "run": run,
            "attempt": 1,
            "receiptSHA256": observer,
            "censusSHA256": census["censusSHA256"],
            "privateLeaves": 37,
            "privateBytes": 1234,
            "sourceLeaves": 10,
            "sourceBytes": 567,
            "declaredDistinctObjects": 54,
            "physicalAuthority": "EXTERNAL_PRECONDITION",
            "sourceAuthority": "EXTERNAL_PRECONDITION",
            "actualCoverage": "UNASSESSED",
            "scannerExecution": False,
            "invocationAuthorized": False,
            "uploadAuthorized": False,
            "newSkipAuthorized": False,
        }
        relation_raw = fs_canonical(relation)
        role_names = ("DOC_ONLY", "GATE_INPUT", "LOCKED_EXCLUDED", "MATERIAL", "OTHER_SELECTED")
        a = subject.FsShadowApproval(
            subject.FS_REPO,
            "sha1",
            snap.head,
            snap.tree,
            run,
            1,
            hashlib.sha256(relation_raw).hexdigest(),
            census["censusSHA256"],
            hashlib.sha256(census_raw).hexdigest(),
            observer,
            hashlib.sha256(self.history).hexdigest(),
            "6" * 64,
            tuple((p, *pins(files[p], "sha1")) for p in subject.FS_FIXED_BODIES),
            tuple(sum(role == name for role in roles.values()) for name in role_names),
        )
        return a, relation_raw, census_raw

    def inputs(self):
        return (
            self.approval,
            self.predecessor,
            self.current,
            self.prior_relation,
            self.current_relation,
            self.old_census,
            self.current_census,
            self.history,
        )


class FsV1EnrollmentMigrationTests(unittest.TestCase):
    def setUp(self):
        # The production registry pin is fixed. Temporarily replace it only
        # inside these authored synthetic fixtures; restore it on every exit.
        real = subject.C1_REGISTRY_PIN
        self.assertEqual(
            real,
            (
                12447,
                "63b1da839d2aba360a35f8f78932ed1c935ca96b55d41cb4ad0ff410f782aa4b",
                "5a921c22642b930cf184931cd5b3d4793689313d",
            ),
        )
        self.addCleanup(setattr, subject, "C1_REGISTRY_PIN", real)
        subject.C1_REGISTRY_PIN = C1EnrollmentFixture().registry_pin

    def check(self, fixture):
        return subject.verify_fs_v1_enrollment_migration(*fixture.inputs())

    def hold(self, fixture, code=None):
        with self.assertRaises(subject.Hold) as err:
            self.check(fixture)
        if code is not None:
            self.assertEqual(str(err.exception), code)

    def test_c1_exact_distinct_real_enrollment_relation_shape(self):
        for evaluator in (False, True):
            with self.subTest(evaluator=evaluator):
                f = C1EnrollmentFixture(evaluator=evaluator)
                report = self.check(f)
                self.assertEqual(report["state"], "BOUND_NATIVE_RELATION_SHADOW_ONLY")
                self.assertEqual(report["historicalPreserved"], 25)
                self.assertEqual(report["deltaRoles"], 12 + 2 * evaluator)
                self.assertEqual(report["priorHead"], f.predecessor.head)
                self.assertEqual(report["head"], f.current.head)
                self.assertEqual(report["manifestPin"], pins(f.manifest, "sha1"))
                self.assertEqual(report["currentCounts"]["OTHER_SELECTED"], report["priorCounts"]["OTHER_SELECTED"] + 1)
                self.assertEqual(report["sourceAuthority"], "EXTERNAL_PRECONDITION")
                self.assertEqual(report["rights"], "UNASSESSED")
                for key in (
                    "scannerExecution",
                    "invocationAuthorized",
                    "uploadAuthorized",
                    "newSkipAuthorized",
                    "historicalRearm",
                ):
                    self.assertIs(report[key], False)

    def test_c1_prior_parent_and_current_native_relation_refused(self):
        self.hold(C1EnrollmentFixture(parent=("f" * 40,)), "C1_NATIVE_PARENT")
        self.hold(C1EnrollmentFixture(parent=("f" * 40, "e" * 40)), "CHAIN_NONLINEAR")
        f = C1EnrollmentFixture()
        f.approval = replace(f.approval, predecessor_parent="e" * 40)
        self.hold(f, "C1_NATIVE_PARENT")
        for field in ("prior_relation", "current_relation", "old_census", "current_census", "history"):
            f = C1EnrollmentFixture()
            setattr(f, field, getattr(f, field) + b" ")
            self.hold(f)

    def test_c1_closed_individual_delta_and_prior_held_pin(self):
        f = C1EnrollmentFixture()
        f.approval = replace(f.approval, delta=f.approval.delta[:-1])
        self.hold(f, "C1_DELTA_ROSTER")
        f = C1EnrollmentFixture()
        row = f.approval.delta[0]
        bad = (row[0], row[1], row[2], (row[3][0], "f" * 64, row[3][2]))
        f.approval = replace(f.approval, delta=(bad, *f.approval.delta[1:]))
        self.hold(f, "C1_CURRENT_PIN")
        f = C1EnrollmentFixture(drop=subject.C1_REGISTRY)
        self.hold(f, "C1_REGISTRY_BODY")
        self.hold(
            C1EnrollmentFixture(edit=lambda files: files.update({"new-foreign.py": b"unapproved"})),
            "C1_NATIVE_ADDITION",
        )
        self.hold(
            C1EnrollmentFixture(edit=lambda files: files.__setitem__("data/other.txt", b"changed")), "C1_NATIVE_DELTA"
        )

    def test_c1_historical_and_source_role_immutability(self):
        path = subject.M4_HISTORICAL[0]
        self.hold(
            C1EnrollmentFixture(edit=lambda files: files.__setitem__(path, files[path] + b"changed")), "C1_NATIVE_DELTA"
        )
        self.hold(C1EnrollmentFixture(role_swap=True), "C1_POLICY_DELTA")

    def test_c1_strict_license_and_exact_manifest(self):
        self.hold(
            C1EnrollmentFixture(edit=lambda files: files.__setitem__(subject.LICENSE, b"wrong")), "C1_LICENSE_APPEND"
        )
        for field, value in (("generation", 2), ("previous", {}), ("notices", [{}]), ("repository", "x")):

            def edit(files, field=field, value=value):
                doc = json.loads(files[subject.MANIFEST])
                doc[field] = value
                files[subject.MANIFEST] = fs_canonical(doc)

            self.hold(C1EnrollmentFixture(edit=edit), "C1_MANIFEST")
        for key in ("authority", "unknown", "historicalRearm"):

            def edit(files, key=key):
                doc = json.loads(files[subject.MANIFEST])
                doc["enrollment"][key] = True
                files[subject.MANIFEST] = fs_canonical(doc)

            self.hold(C1EnrollmentFixture(edit=edit), "C1_MANIFEST")

    def test_c1_absence_and_presence_are_distinct_modes(self):
        f = C1EnrollmentFixture()
        with self.assertRaisesRegex(subject.Hold, "^FS_ACTUAL_MANIFEST_PRESENT$"):
            subject._fs_census(f.current_approval, f.current_census, f.current.commit)
        with self.assertRaisesRegex(subject.Hold, "^C1_MANIFEST_ABSENT$"):
            subject._fs_census_enrolled(f.old_approval, f.old_census, f.predecessor.commit)

    def test_c1_cumulative_held_source_cap(self):
        f = C1EnrollmentFixture()
        cap = subject.MAX_CHAIN_SOURCE
        self.addCleanup(setattr, subject, "MAX_CHAIN_SOURCE", cap)
        subject.MAX_CHAIN_SOURCE = sum(len(b) for _, b in f.predecessor.held_bodies + f.current.held_bodies)
        self.assertEqual(self.check(f)["generation"], 1)
        subject.MAX_CHAIN_SOURCE -= 1
        self.hold(f, "CHAIN_SOURCE_CAP")


class C2ContinuationFixture:
    """Synthetic hosted-result-shaped external witness; no real source authority."""

    edit_path = "data/other.txt"
    new_path = ".github/workflows/p0-new-original.yml"

    def __init__(self, kinds=(subject.C2_REBIND, subject.C2_APPEND, subject.C2_REBIND)):
        f = C1EnrollmentFixture(mixed_fixture=subject.C2_MIXED in kinds)
        self.c1 = f
        self.kinds = kinds
        files = dict(f.current_files)
        roles = dict(f.new_roles)
        initial = subject.verify_fs_v1_enrollment_migration(*f.inputs())
        self.common = (
            set(subject.FS_FIXED_BODIES) | set(subject.M4_HISTORICAL) | {subject.C1_REGISTRY, subject.MANIFEST}
        )
        self.plans = []
        enrolled = False
        for kind in kinds:
            if kind == subject.C2_REBIND:
                self.plans.append((kind, self.new_path if enrolled else self.edit_path))
            elif kind == subject.C2_MIXED:
                self.plans.append((kind, subject.C2_ARCHIVE_PATH))
            elif kind == subject.C2_COUNT64:
                self.plans.append((kind, subject.C2_COUNT_PATH))
            else:
                self.plans.append((kind, self.new_path if not enrolled else "tools/ci/another-original.py"))
                enrolled = True
        files[self.edit_path] += b"synthetic host event body\n"
        self.base_files = dict(files)
        self.base_roles = dict(roles)
        base_old_paths = self.old_paths(self.plans[0])
        self.host = snapshot(
            files,
            self.common | base_old_paths,
            "sha1",
            (f.current.head,),
            nonce="synthetic host C1 continuation",
        )
        host, self.host_relation, self.host_census = f.make_observation(self.host, files, roles, "200", "8" * 64)
        self.proof = {
            **initial,
            "actualV2Authority": "HOLD",
            "archiveBytes": 123,
            "archiveSHA256": "1" * 64,
            "auditRegistration": 1,
            "currentSelectedBytes": initial["heldBodyBytes"] - 123,
            "currentSelectedRoles": 40,
            "hostCensusSHA256": host.census_sha256,
            "hostHead": host.head,
            "hostTree": host.tree,
            "hostRun": host.run,
            "interimCensusSHA256": "2" * 64,
            "interimHead": "3" * 40,
            "knownClose": True,
            "priorObjectRoles": 22,
            "priorPacketSHA256": "4" * 64,
            "priorSelectedBytes": 123,
            "priorSelectedRoles": 39,
            "protectedStockBytes": 123456,
            "protectedStockFiles": 78,
            "protectedStockSHA256": "5" * 64,
            "seals": 47,
            "staticImports": 7,
            "stockRepeat": True,
            "physicalAuthority": "OBSERVED_SAME_JOB_HELD_BYTES",
            "sourceAuthority": "OBSERVED_CURRENT_NATIVE_SOURCE_RELATION",
            "successor": "NO",
        }
        self.proof_raw = fs_canonical(self.proof)
        self.history = f.history
        self.chain = []
        self.steps = []
        self.snap_files = []
        self.snap_roles = []
        self.snap_held = []
        self.fixed_profiles = {}
        self.archive_suffix = b"\nSynthetic historical scope clarification, no new grant.\n"
        self.manifest_at = (f.current.head, f.current.tree)
        self.old_proof = initial
        parent = self.host.head
        checkpoint = (f.current.head, f.current.tree)
        noticed = set()
        archived = set()
        for i, (kind, path) in enumerate(self.plans):
            next_files = dict(files)
            next_roles = dict(roles)
            before = self.old_paths((kind, path))
            changed = set(before)
            if kind == subject.C2_REBIND:
                next_files[path] += ("revision " + str(i) + "\n").encode("ascii")
            elif kind == subject.C2_COUNT64:
                for old, new in subject.C2_COUNT_MARKER_CHANGES:
                    next_files[path] = next_files[path].replace(old, new, 1)
            elif kind == subject.C2_MIXED:
                self.assert_absent(path, files)
                next_files[path] = files[subject.C2_ROOT_LICENSE]
                next_files[subject.C2_ROOT_LICENSE] = b"synthetic mixed root index\n"
                next_roles[path] = "OTHER_SELECTED"
                next_files[subject.LICENSE] += self.archive_suffix
                next_files[subject.FS_V1] = f.policy(next_roles, f.shape(roles), f.shape(next_roles), [path])
                for p in before - {subject.C2_ROOT_LICENSE, subject.LICENSE, subject.FS_V1}:
                    next_files[p] += b"synthetic exact historical reference correction\n"
                changed.add(path)
                archived.add(path)
            else:
                self.assert_absent(path, files)
                next_files[path] = ("new authored fixture source " + path + "\n").encode("ascii")
                next_roles[path] = "OTHER_SELECTED"
                next_files[subject.LICENSE] += notice([path])
                for p in subject.C1_POLICY_CONSUMERS:
                    if p != subject.FS_V1:
                        next_files[p] += ("new exact fixture control " + str(i) + " " + p + "\n").encode("ascii")
                next_files[subject.FS_V1] = f.policy(next_roles, f.shape(roles), f.shape(next_roles), [path])
                old_doc = json.loads(files[subject.MANIFEST])
                old_pin = pins(files[subject.MANIFEST], "sha1")
                next_files[subject.MANIFEST] = fs_canonical(
                    {
                        **old_doc,
                        "generation": old_doc["generation"] + 1,
                        "previous": {
                            "generation": old_doc["generation"],
                            "blob": old_pin[2],
                            "sha256": old_pin[1],
                            "commit": checkpoint[0],
                            "tree": checkpoint[1],
                        },
                        "notices": [
                            *old_doc["notices"],
                            {
                                "kind": "ORIGINAL_ONLY_CONDITIONAL",
                                "paths": [path],
                                "noticePin": pins(notice([path]), "sha1"),
                                "sourcePins": [[path, *pins(next_files[path], "sha1")]],
                            },
                        ],
                        "lastTransition": {
                            "kind": "APPEND_ORIGINAL_OTHER",
                            "added": [path],
                            "changed": sorted(before),
                            "removed": [],
                            "noticeIndex": len(old_doc["notices"]),
                        },
                    }
                )
                changed.add(path)
                noticed.add(path)
            future = self.old_paths(self.plans[i + 1]) if i + 1 < len(self.plans) else set()
            held = self.common | noticed | archived | changed | future
            snap = snapshot(next_files, held, "sha1", (parent,), nonce=f"synthetic continuation {i}")
            approval, relation, census = f.make_observation(snap, next_files, next_roles, str(201 + i), "9" * 64)
            delta = tuple(
                (
                    p,
                    "100644",
                    tuple(pins(files[p], "sha1")) if p in files else None,
                    tuple(pins(next_files[p], "sha1")),
                )
                for p in sorted(changed)
            )
            if kind in (subject.C2_MIXED, subject.C2_COUNT64):
                prior_tree = self.host.tree if i == 0 else self.chain[-1][0].tree
                full = tuple(
                    (
                        p,
                        None if p not in files else (*pins(files[p], "sha1"), oid(files[p], "sha256")),
                        (*pins(next_files[p], "sha1"), oid(next_files[p], "sha256")),
                    )
                    for p in sorted(changed)
                )
                self.fixed_profiles[kind] = ((parent, prior_tree, snap.head, snap.tree), full)
            self.steps.append(subject.FsContinuationStep(approval, kind, delta))
            self.chain.append((snap, relation, census))
            self.snap_files.append(dict(next_files))
            self.snap_roles.append(dict(next_roles))
            self.snap_held.append(set(held))
            if kind == subject.C2_APPEND:
                checkpoint = (snap.head, snap.tree)
            files, roles, parent = next_files, next_roles, snap.head
        self.approval = subject.FsContinuationApproval(
            host,
            hashlib.sha256(self.proof_raw).hexdigest(),
            "a" * 64,
            tuple(self.steps),
        )

    @staticmethod
    def assert_absent(path, files):
        if path in files:
            raise AssertionError("fixture path already present")

    @staticmethod
    def old_paths(plan):
        kind, path = plan
        if kind in (subject.C2_REBIND, subject.C2_COUNT64):
            return {path}
        if kind == subject.C2_MIXED:
            return {subject.C2_ROOT_LICENSE, subject.LICENSE, subject.FS_V1, "README.md"}
        return {subject.LICENSE, subject.MANIFEST, *subject.C1_POLICY_CONSUMERS}

    def inputs(self):
        return (
            self.approval,
            self.proof_raw,
            self.history,
            self.host,
            self.host_relation,
            self.host_census,
            tuple(self.chain),
        )

    def refresh_proof(self):
        self.proof_raw = fs_canonical(self.proof)
        self.approval = replace(self.approval, host_result_sha256=hashlib.sha256(self.proof_raw).hexdigest())

    def change_step(self, *, index=0, edit=None, parent=None, held=None, approved_delta=False):
        files = dict(self.snap_files[index])
        roles = dict(self.snap_roles[index])
        previous = self.base_files if index == 0 else self.snap_files[index - 1]
        previous_head = self.host.head if index == 0 else self.chain[index - 1][0].head
        if edit is not None:
            edit(files, roles)
        held = self.snap_held[index] if held is None else held
        snap = snapshot(files, held, "sha1", (previous_head if parent is None else parent,), nonce="changed fixture")
        current, relation, census = self.c1.make_observation(snap, files, roles, str(201 + index), "9" * 64)
        steps = list(self.approval.steps)
        delta = steps[index].delta
        if approved_delta:
            delta = tuple(
                (
                    p,
                    "100644",
                    tuple(pins(previous[p], "sha1")) if p in previous else None,
                    tuple(pins(files[p], "sha1")),
                )
                for p in sorted(files)
                if previous.get(p) != files[p]
            )
        steps[index] = replace(steps[index], current=current, delta=delta)
        self.approval = replace(self.approval, steps=tuple(steps))
        self.chain[index] = (snap, relation, census)


class FsC1ContinuationTests(unittest.TestCase):
    def setUp(self):
        real = subject.C1_REGISTRY_PIN
        self.addCleanup(setattr, subject, "C1_REGISTRY_PIN", real)
        subject.C1_REGISTRY_PIN = C1EnrollmentFixture().registry_pin

    def check(self, f):
        return subject.verify_fs_c1_continuation(*f.inputs())

    def hold(self, f, code=None):
        with self.assertRaises(subject.Hold) as err:
            self.check(f)
        if code is not None:
            self.assertEqual(str(err.exception), code)

    def test_existing_other_rebind_remains_shadow_only(self):
        f = C2ContinuationFixture((subject.C2_REBIND,))
        result = self.check(f)
        self.assertEqual(result["head"], f.chain[-1][0].head)
        self.assertEqual(result["checkpointHead"], f.c1.current.head)
        self.assertEqual((result["generation"], result["steps"], result["lastDeltaRoles"]), (1, 1, 1))
        self.assertEqual(result["historicalPreserved"], 25)
        self.assertEqual(result["activeV2Authority"], "HOLD")
        self.assertEqual(result["coverage"], result["rights"])
        for flag in (
            "scannerExecution",
            "invocationAuthorized",
            "uploadAuthorized",
            "newSkipAuthorized",
            "historicalRearm",
        ):
            self.assertIs(result[flag], False)

    def test_append_after_rebind_and_explicit_rebind_of_enrolled_source(self):
        f = C2ContinuationFixture()
        result = self.check(f)
        self.assertEqual(result["generation"], 2)
        self.assertEqual(result["steps"], 3)
        self.assertEqual(result["newOtherRoles"], 1)
        self.assertEqual(result["lastDeltaRoles"], 1)
        self.assertEqual(result["checkpointHead"], f.chain[1][0].head)
        self.assertEqual(result["manifestPin"], pins(f.snap_files[-1][subject.MANIFEST], "sha1"))
        doc = json.loads(f.snap_files[-1][subject.MANIFEST])
        self.assertEqual(doc["previous"]["commit"], f.c1.current.head)
        self.assertNotEqual(doc["previous"]["commit"], f.host.head)
        self.assertEqual(doc["notices"][0]["sourcePins"][0][1:], pins(f.snap_files[1][f.new_path], "sha1"))
        self.assertNotEqual(f.snap_files[-1][f.new_path], f.snap_files[1][f.new_path])

    def test_two_append_generations_keep_exact_checkpoint(self):
        f = C2ContinuationFixture((subject.C2_APPEND, subject.C2_APPEND))
        result = self.check(f)
        self.assertEqual((result["generation"], result["newOtherRoles"]), (3, 2))
        doc = json.loads(f.snap_files[-1][subject.MANIFEST])
        self.assertEqual(doc["previous"]["commit"], f.chain[0][0].head)
        self.assertEqual(len(doc["notices"]), 2)

    def test_prior_host_facts_and_custody_cannot_be_promoted(self):
        for key, wrong in (
            ("hostHead", "f" * 40),
            ("hostCensusSHA256", "f" * 64),
            ("actualV2Authority", "PASS"),
            ("newSkipAuthorized", True),
            ("knownClose", 1),
            ("historicalPreserved", 24),
        ):
            with self.subTest(key=key):
                f = C2ContinuationFixture((subject.C2_REBIND,))
                f.proof[key] = wrong
                f.refresh_proof()
                self.hold(f, "C2_HOST_BINDING")
        f = C2ContinuationFixture((subject.C2_REBIND,))
        f.proof_raw += b" "
        self.hold(f, "C2_HOST_BINDING")

    def test_host_manifest_pin_and_actual_historical_checkpoint(self):
        f = C2ContinuationFixture((subject.C2_REBIND,))
        f.proof["manifestPin"][1] = "f" * 64
        f.refresh_proof()
        self.hold(f, "C2_BASE_MANIFEST")

    def test_wrong_parent_and_unapproved_difference(self):
        f = C2ContinuationFixture((subject.C2_REBIND,))
        f.change_step(parent="f" * 40)
        self.hold(f, "C2_PARENT")
        f = C2ContinuationFixture((subject.C2_REBIND,))
        f.change_step(edit=lambda files, _: files.__setitem__("README.md", b"unapproved"))
        self.hold(f, "C2_NATIVE_DELTA")

    def test_explicit_historical_delta_still_refused(self):
        f = C2ContinuationFixture((subject.C2_REBIND,))
        path = subject.M4_HISTORICAL[0]
        f.change_step(
            edit=lambda files, _: files.__setitem__(path, files[path] + b"bad"),
            approved_delta=True,
        )
        # The exact approval does not grant historical edit authority.
        self.hold(f, "C2_HISTORICAL")

    def test_exact_delta_pin_and_held_roster(self):
        f = C2ContinuationFixture((subject.C2_REBIND,))
        step = f.approval.steps[0]
        p, mode, old, current = step.delta[0]
        bad = (p, mode, old, (current[0], "f" * 64, current[2]))
        f.approval = replace(f.approval, steps=(replace(step, delta=(bad,)),))
        self.hold(f, "C2_NEW_PIN")
        f = C2ContinuationFixture((subject.C2_REBIND,))
        f.change_step(held=f.snap_held[0] - {f.edit_path})
        self.hold(f, "C2_NEW_PIN")

    def test_append_manifest_previous_is_enrollment_not_host(self):
        f = C2ContinuationFixture((subject.C2_APPEND,))

        def edit(files, _):
            obj = json.loads(files[subject.MANIFEST])
            obj["previous"]["commit"] = f.host.head
            obj["previous"]["tree"] = f.host.tree
            files[subject.MANIFEST] = fs_canonical(obj)

        f.change_step(edit=edit, approved_delta=True)
        self.hold(f, "C2_APPEND_MANIFEST")

    def test_strict_append_license_even_when_delta_reviewed(self):
        f = C2ContinuationFixture((subject.C2_APPEND,))
        f.change_step(edit=lambda files, _: files.__setitem__(subject.LICENSE, files[subject.LICENSE] + b"bad"))
        self.hold(f, "C2_NEW_PIN")
        f = C2ContinuationFixture((subject.C2_APPEND,))
        f.change_step(
            edit=lambda files, _: files.__setitem__(subject.LICENSE, files[subject.LICENSE] + b"bad"),
            approved_delta=True,
        )
        self.hold(f, "C2_LICENSE_APPEND")

    def test_current_native_census_and_chain_cap(self):
        f = C2ContinuationFixture((subject.C2_REBIND,))
        snap, relation, census = f.chain[0]
        f.chain[0] = (snap, relation, census + b" ")
        self.hold(f, "FS_CENSUS_BINDING")
        f = C2ContinuationFixture((subject.C2_REBIND,))
        old = subject.C2_MAX_STEPS
        self.addCleanup(setattr, subject, "C2_MAX_STEPS", old)
        subject.C2_MAX_STEPS = 0
        self.hold(f, "C2_APPROVAL")

    def install_fixed_profiles(self, fixture):
        # Only synthetic tests replace the production exact constants.
        for kind, (context, roster) in fixture.fixed_profiles.items():
            name = "C2_MIXED" if kind == subject.C2_MIXED else "C2_COUNT"
            for suffix, value in (("_CONTEXT", context), ("_ROLES", roster)):
                attr = name + suffix
                self.addCleanup(setattr, subject, attr, getattr(subject, attr))
                setattr(subject, attr, value)
        self.addCleanup(setattr, subject, "C2_MIXED_SUFFIX", subject.C2_MIXED_SUFFIX)
        subject.C2_MIXED_SUFFIX = (*pins(fixture.archive_suffix, "sha1"), oid(fixture.archive_suffix, "sha256"))

    @staticmethod
    def repin_synthetic_fixed_profile(fixture, i):
        # Give the rejected fixture even a consistent synthetic external pin and
        # exact historical-profile pin, to exercise the content relation itself.
        step = fixture.approval.steps[i]
        snap = fixture.chain[i][0]
        prior = fixture.host if i == 0 else fixture.chain[i - 1][0]
        ob, nb = dict(prior.held_bodies), dict(snap.held_bodies)
        roster = tuple(
            (
                p,
                None if old is None else (*pins(ob[p], "sha1"), oid(ob[p], "sha256")),
                (*pins(nb[p], "sha1"), oid(nb[p], "sha256")),
            )
            for p, _, old, _ in step.delta
        )
        name = "C2_MIXED" if step.kind == subject.C2_MIXED else "C2_COUNT"
        setattr(subject, name + "_CONTEXT", (prior.head, prior.tree, snap.head, snap.tree))
        setattr(subject, name + "_ROLES", roster)

    def test_exact_published_archive_and_count_profiles_are_finite(self):
        self.assertEqual(len(subject.C2_MIXED_ROLES), 22)
        self.assertEqual(len(subject.C2_COUNT_ROLES), 1)
        self.assertEqual(
            tuple(p for p, _, _ in subject.C2_MIXED_ROLES), tuple(sorted(p for p, _, _ in subject.C2_MIXED_ROLES))
        )
        self.assertEqual(subject.C2_MIXED_CONTEXT[2], subject.C2_COUNT_CONTEXT[0])
        self.assertEqual(subject.C2_MIXED_CONTEXT[3], subject.C2_COUNT_CONTEXT[1])
        by_path = {p: (old, new) for p, old, new in subject.C2_MIXED_ROLES}
        self.assertEqual(by_path[subject.C2_ARCHIVE_PATH], (None, by_path[subject.C2_ROOT_LICENSE][0]))
        self.assertEqual(subject.C2_COUNT_ROLES[0][0], subject.C2_COUNT_PATH)
        self.assertEqual(subject.C2_COUNT_ROLES[0][1], by_path[subject.C2_COUNT_PATH][1])
        self.assertEqual(sum(old is None for old, _ in by_path.values()), 1)
        self.assertTrue(
            all(
                len(p[1]) == 64 and len(p[2]) == 40 and len(p[3]) == 64
                for old, new in by_path.values()
                for p in (old, new)
                if p is not None
            )
        )

    def test_verbatim_archive_count_and_original_append_keep_distinct_authority(self):
        f = C2ContinuationFixture((subject.C2_MIXED, subject.C2_COUNT64, subject.C2_APPEND, subject.C2_REBIND))
        self.install_fixed_profiles(f)
        result = self.check(f)
        self.assertEqual(
            (result["generation"], result["steps"], result["newOtherRoles"], result["historicalLicenseArchives"]),
            (2, 4, 1, 1),
        )
        self.assertEqual(result["checkpointHead"], f.chain[2][0].head)
        self.assertEqual(result["activeV2Authority"], "HOLD")
        self.assertEqual(result["rights"], "UNASSESSED")
        manifest = json.loads(f.snap_files[-1][subject.MANIFEST])
        self.assertEqual([x["paths"] for x in manifest["notices"]], [[f.new_path]])
        self.assertEqual(f.snap_files[0][subject.MANIFEST], f.snap_files[1][subject.MANIFEST])
        self.assertEqual(f.snap_files[-1][subject.C2_ARCHIVE_PATH], f.base_files[subject.C2_ROOT_LICENSE])

    def test_fixed_transition_requires_exact_published_context_and_dual_native_pin(self):
        f = C2ContinuationFixture((subject.C2_MIXED,))
        self.hold(f, "C2_FIXED_TRANSITION")
        self.install_fixed_profiles(f)
        self.assertEqual(self.check(f)["historicalLicenseArchives"], 1)
        roster = list(subject.C2_MIXED_ROLES)
        p, old, new = roster[-1]
        roster[-1] = (p, old, (*new[:3], "f" * 64))
        subject.C2_MIXED_ROLES = tuple(roster)
        self.hold(f, "C2_FIXED_TRANSITION_PIN")

    def test_nonverbatim_archive_refuses_even_exact_synthetic_pins(self):
        f = C2ContinuationFixture((subject.C2_MIXED,))
        self.install_fixed_profiles(f)
        f.change_step(
            edit=lambda files, _: files.__setitem__(subject.C2_ARCHIVE_PATH, b"wrong archive\n"), approved_delta=True
        )
        self.repin_synthetic_fixed_profile(f, 0)
        self.hold(f, "C2_ARCHIVE_VERBATIM")

    def test_mixed_scope_append_refuses_replaced_prefix_or_different_suffix(self):
        for body, reason in (
            (b"replaced historical prefix\n", "C2_ARCHIVE_VERBATIM"),
            (None, "C2_ARCHIVE_SCOPE_APPEND"),
        ):
            with self.subTest(reason=reason):
                f = C2ContinuationFixture((subject.C2_MIXED,))
                self.install_fixed_profiles(f)
                changed = body if body is not None else f.base_files[subject.LICENSE] + b"wrong suffix\n"
                f.change_step(
                    edit=lambda files, _, changed=changed: files.__setitem__(subject.LICENSE, changed),
                    approved_delta=True,
                )
                self.repin_synthetic_fixed_profile(f, 0)
                self.hold(f, reason)

    def test_count_rebind_refuses_additional_drift_even_exact_synthetic_pins(self):
        f = C2ContinuationFixture((subject.C2_MIXED, subject.C2_COUNT64))
        self.install_fixed_profiles(f)
        f.change_step(
            index=1,
            edit=lambda files, _: files.__setitem__(
                subject.C2_COUNT_PATH, files[subject.C2_COUNT_PATH] + b"unreviewed drift\n"
            ),
            approved_delta=True,
        )
        self.repin_synthetic_fixed_profile(f, 1)
        self.hold(f, "C2_COUNT64_LITERAL")

    def test_historical_archive_cannot_rebind_and_not_a_new_original_grant(self):
        f = C2ContinuationFixture((subject.C2_MIXED, subject.C2_REBIND))
        self.install_fixed_profiles(f)
        f.change_step(
            index=1,
            edit=lambda files, _: files.__setitem__(subject.C2_ARCHIVE_PATH, b"rebound archive\n"),
            approved_delta=True,
        )
        self.hold(f, "C2_HISTORICAL")
        g = C2ContinuationFixture((subject.C2_MIXED,))
        g.approval = replace(g.approval, steps=(replace(g.approval.steps[0], kind=subject.C2_APPEND),))
        self.hold(g, "C2_APPEND_SCOPE")

    def test_verbatim_archive_never_new_original_before_mixed_transition(self):
        old = C2ContinuationFixture.new_path
        self.addCleanup(setattr, C2ContinuationFixture, "new_path", old)
        C2ContinuationFixture.new_path = subject.C2_ARCHIVE_PATH
        f = C2ContinuationFixture((subject.C2_APPEND,))
        self.hold(f, "C2_APPEND_SCOPE")

    def test_measured_gate_rebind_cannot_be_ordinary_other_rebind(self):
        f = C2ContinuationFixture((subject.C2_MIXED, subject.C2_COUNT64))
        self.install_fixed_profiles(f)
        steps = list(f.approval.steps)
        steps[1] = replace(steps[1], kind=subject.C2_REBIND)
        f.approval = replace(f.approval, steps=tuple(steps))
        self.hold(f, "C2_REBIND_SCOPE")


if __name__ == "__main__":
    unittest.main()
