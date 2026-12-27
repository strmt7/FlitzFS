"""Original inert prepack byte-relation controls only."""

from __future__ import annotations

import hashlib
import json
import unittest

import flitzfs_private_msix_assets as assets
import flitzfs_private_msix_fixture as fixture
import flitzfs_private_msix_prepack as prepack
import test_flitzfs_private_msix_fixture as synthetic


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def compact(obj):
    return json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def pins(rows):
    return {path: {"bytes": len(body), "sha256": sha(body)} for path, body in rows.items()}


def source_text(e):
    return (
        "PRIVATE UNSIGNED STRUCTURAL TEST FIXTURE; NOT A RELEASE\n"
        "Source: https://github.com/strmt7/FlitzFS/tree/" + e["head"] + "\n"
        "Native SHA-1 tree: " + e["tree"] + "\n"
        "Architecture: x64; maintained flitzfs_volume_app; Release\n"
        "Profile: provider-free raw-only CPU; no Zstandard or LZ4 runtime claim.\n"
        "No mounted drive, driver, signing, install, Store approval or distribution.\n"
        "Authority: external receipts; this byte relation does not approve their origin.\n"
        "Input kind: " + e["kind"] + "\n" + "".join(key + ": " + e[key] + "\n" for key in prepack.HASH_FIELDS)
    ).encode("ascii")


def setup(kind="AUTHORED_SYNTHETIC"):
    rows = synthetic.payload("x64")
    notices = {p: rows[p] for p in prepack.NOTICES}
    e = dict(prepack.FIXED, head="1" * 40, tree="2" * 40, kind=kind)
    for i, key in enumerate(prepack.HASH_FIELDS):
        e[key] = sha(("synthetic receipt " + str(i)).encode("ascii"))
    e["peSHA256"] = sha(rows[fixture.GUI])
    e["embeddedManifestSHA256"] = sha(synthetic.embedded("x64"))
    n = {"schema": "flitzfs-private-msix-notice-source/1", "kind": kind, "head": e["head"], "rows": []}
    for path in sorted(notices):
        repo, revision, source = prepack.NOTICE_SOURCE[path]
        body = notices[path]
        n["rows"].append(
            {
                "role": path,
                "repository": repo,
                "revision": revision or e["head"],
                "path": source,
                "bytes": len(body),
                "sha256": sha(body),
            }
        )
    e["noticeSourceReceiptSHA256"] = sha(compact(n))
    all_rows = {
        fixture.MANIFEST: rows[fixture.MANIFEST],
        fixture.GUI: rows[fixture.GUI],
        **assets.payload(),
        **notices,
        prepack.SOURCE: source_text(e),
    }
    return e, n, rows, notices, all_rows


def joined(e, n, rows, notices, expected=None):
    raw_e, raw_n = compact(e), compact(n)
    if expected is None:
        expected = pins(
            {
                fixture.MANIFEST: rows[fixture.MANIFEST],
                fixture.GUI: rows[fixture.GUI],
                **assets.payload(),
                **notices,
                prepack.SOURCE: source_text(e),
            }
        )
    return prepack.prepare(
        raw_e,
        fixture.pin(raw_e),
        raw_n,
        fixture.pin(raw_n),
        rows[fixture.MANIFEST],
        rows[fixture.GUI],
        notices,
        expected,
    )


class PrepackTests(unittest.TestCase):
    def assert_hold(self, reason, action):
        with self.assertRaises(prepack.PrepackHold) as caught:
            action()
        self.assertEqual(str(caught.exception), reason)

    def test_exact_synthetic_relation(self):
        e, n, rows, notices, wanted = setup()
        payload, result = joined(e, n, rows, notices, pins(wanted))
        self.assertEqual(payload, wanted)
        self.assertEqual(result["state"], "AUTHORED_SYNTHETIC_PREPACK_RELATION")
        self.assertEqual(result["payloadRoles"], 16)
        self.assertEqual(result["payloadBytes"], sum(map(len, wanted.values())))
        self.assertEqual(result["payloadPinSHA256"], sha(compact(pins(wanted))))
        self.assertEqual(result["embeddedManifestSHA256"], e["embeddedManifestSHA256"])
        self.assertEqual(result["head"], e["head"])
        for role in ("actualPack", "packageReady", "install", "sign", "submit", "provider", "mount", "device"):
            self.assertIs(result[role], False)
        for role in ("noticeRights", "stockMakeAppx", "runtimeClosure"):
            self.assertEqual(result[role], "UNASSESSED")
        self.assertEqual(result["actualBuildAuthority"], "EXTERNAL_PRECONDITION")

    def test_input_identity_and_shape(self):
        e, n, rows, notices, _ = setup()
        for key, bad in (
            ("architecture", "arm64"),
            ("target", "flitzfs"),
            ("head", "0" * 40),
            ("tree", True),
            ("kind", "PASS"),
            ("buildReceiptSHA256", "0" * 64),
            ("objectFormat", "sha256"),
            ("actualBuildAuthority", True),
        ):
            with self.subTest(key=key):
                b = dict(e, **{key: bad})
                raw = compact(b)
                self.assert_hold("input-identity", lambda raw=raw: prepack.input_receipt(raw, fixture.pin(raw)))
        b = dict(e, extra=False)
        raw = compact(b)
        self.assert_hold("input-shape", lambda: prepack.input_receipt(raw, fixture.pin(raw)))
        del b["extra"]
        del b["head"]
        raw = compact(b)
        self.assert_hold("input-shape", lambda: prepack.input_receipt(raw, fixture.pin(raw)))

    def test_canonical_bounded_json(self):
        for raw, reason in (
            (b'{"x":1,"x":2}', "receipt-duplicate"),
            (b'{"x":1.0}', "receipt-number"),
            (b'{"x":NaN}', "receipt-number"),
            (b'{"x": 1}', "receipt-canonical"),
            (b"[]", "receipt-canonical"),
            (b'{"x":"\xff"}', "receipt-json"),
            (b"", "receipt-extent"),
        ):
            with self.subTest(raw=raw):
                self.assert_hold(reason, lambda raw=raw: prepack.pinned_json(raw, fixture.pin(raw)))
        raw = b"{}"
        self.assert_hold("receipt-pin", lambda: prepack.pinned_json(raw, {"bytes": True, "sha256": sha(raw)}))
        self.assert_hold("receipt-pin", lambda: prepack.pinned_json(raw, {"bytes": 2, "sha256": "1" * 64}))

    def test_notice_source_and_order(self):
        e, n, rows, notices, _ = setup()
        for key, bad in (
            ("repository", "someone/other"),
            ("revision", "3" * 40),
            ("path", "../LICENSE"),
            ("role", "notices/other.txt"),
            ("bytes", True),
        ):
            with self.subTest(key=key):
                b = dict(n, rows=[dict(n["rows"][0], **{key: bad}), *n["rows"][1:]])
                raw = compact(b)
                self.assert_hold(
                    "notice-source", lambda raw=raw: prepack.notice_receipt(raw, fixture.pin(raw), e, notices)
                )
        raw = compact(dict(n, rows=list(reversed(n["rows"]))))
        self.assert_hold("notice-source", lambda: prepack.notice_receipt(raw, fixture.pin(raw), e, notices))
        raw = compact(n)
        changed = dict(notices)
        changed[next(iter(changed))] += b"changed"
        self.assert_hold("notice-body", lambda: prepack.notice_receipt(raw, fixture.pin(raw), e, changed))
        changed["extra"] = b"no"
        self.assert_hold("notice-roster", lambda: prepack.notice_receipt(raw, fixture.pin(raw), e, changed))

    def test_retained_agpl_notice_path_cannot_be_substituted(self):
        e, n, rows, notices, _ = setup()
        role = "notices/FlitzFS-LICENSE.txt"
        self.assertEqual(prepack.NOTICE_SOURCE[role], ("strmt7/FlitzFS", None, "LICENSES/AGPL-3.0.txt"))
        self.assertEqual(prepack.NOTICE_SHA[role],
                         "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef")
        for bad in ("LICENSE", "LICENSING.md", "LICENSES/Flitz-Noncommercial-1.0.txt"):
            changed = dict(n, rows=[dict(row, path=bad) if row["role"] == role else row for row in n["rows"]])
            raw = compact(changed)
            self.assert_hold("notice-source", lambda raw=raw: prepack.notice_receipt(raw, fixture.pin(raw), e, notices))

    def test_real_kind_never_accepts_synthetic_notice_bytes(self):
        e, n, rows, notices, _ = setup("EXTERNAL_ACTUAL_BUILD")
        self.assert_hold("notice-current-exact", lambda: joined(e, n, rows, notices))
        self.assertEqual(set(prepack.NOTICE_SHA), prepack.NOTICES)
        self.assertEqual(len(prepack.NOTICE_SHA), 10)
        self.assertTrue(all(prepack.strong(x) for x in prepack.NOTICE_SHA.values()))

    def test_receipt_and_pe_joins(self):
        e, n, rows, notices, _ = setup()
        bad = dict(e, noticeSourceReceiptSHA256="3" * 64)
        self.assert_hold("notice-receipt-join", lambda: joined(bad, n, rows, notices))
        bad = dict(e, peSHA256="3" * 64)
        self.assert_hold("pe-join", lambda: joined(bad, n, rows, notices))
        bad = dict(e, embeddedManifestSHA256="3" * 64)
        self.assert_hold("embedded-join", lambda: joined(bad, n, rows, notices))

    def test_complete_external_payload_pins(self):
        e, n, rows, notices, wanted = setup()
        for role in (fixture.GUI, prepack.SOURCE, next(iter(fixture.ASSETS))):
            b = pins(wanted)
            b[role] = dict(b[role], sha256="3" * 64)
            self.assert_hold("payload-structure", lambda b=b: joined(e, n, rows, notices, b))
        b = pins(wanted)
        del b[fixture.GUI]
        self.assert_hold("payload-structure", lambda: joined(e, n, rows, notices, b))
        b = pins(wanted)
        b["unexpected.exe"] = {"bytes": 1, "sha256": "4" * 64}
        self.assert_hold("payload-structure", lambda: joined(e, n, rows, notices, b))

    def test_input_bytes_modified_not_reauthorized(self):
        e, n, rows, notices, wanted = setup()
        modified = dict(rows)
        modified[fixture.MANIFEST] += b" "
        self.assert_hold("payload-structure", lambda: joined(e, n, modified, notices, pins(wanted)))
        self.assertEqual(prepack.source_notice(e), source_text(e))
        self.assertIn(b"Authority: external receipts", prepack.source_notice(e))
        self.assertIn(b"NOT A RELEASE", prepack.source_notice(e))


if __name__ == "__main__":
    unittest.main()
