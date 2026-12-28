"""Synthetic parser checks for the original FS heavy shadow preflight.

No subprocess, filesystem, runner event, or repository is touched.
"""

import errno
import hashlib
import unittest

from tools.ci import flitz_fs_heavy_trigger_shadow as shadow
from tools.ci import flitz_fs_heavy_trigger_shadow_probe as probe

BEFORE = "1" * 40
AFTER = "2" * 40
PATH = shadow.EXACT_METADATA
RAW = (":100644 100644 " + BEFORE + " " + AFTER + " M\0" + PATH + "\0").encode()


class ProbeTests(unittest.TestCase):
    def test_exact_diff(self):
        self.assertEqual(probe.diff_row(RAW), (BEFORE, AFTER))
        for bad in (
            b"",
            RAW + RAW,
            RAW[:-1],
            RAW.replace(b" M\0", b" A\0"),
            RAW.replace(b"100644", b"100755"),
            RAW.replace(BEFORE.encode(), b"1"),
            RAW.replace(PATH.encode(), b"\xff"),
            RAW.replace(AFTER.encode(), BEFORE.encode()),
        ):
            with self.assertRaises(probe.Refuse):
                probe.diff_row(bad)

    def test_exact_tree(self):
        row = ("100644 blob " + BEFORE + "\t" + PATH + "\0").encode()
        self.assertEqual(probe.tree_row(row, PATH), BEFORE)
        for bad in (
            row + row,
            row[:-1],
            row.replace(b"blob", b"tree"),
            row.replace(b"100644", b"100755"),
            row.replace(PATH.encode(), b"bad"),
        ):
            with self.assertRaises(probe.Refuse):
                probe.tree_row(bad, PATH)

    def test_native_parent(self):
        self.assertEqual(probe.line_sha((BEFORE + "\n").encode()), BEFORE)
        probe.parent_row((AFTER + " " + BEFORE + "\n").encode(), BEFORE, AFTER)
        with self.assertRaises(probe.Refuse):
            probe.line_sha(b"0" * 40 + b"\n")
        with self.assertRaises(probe.Refuse):
            probe.parent_row((AFTER + " " + BEFORE + " " + AFTER + "\n").encode(), BEFORE, AFTER)

    def test_blob(self):
        raw = b"x"
        native = hashlib.sha1(b"blob 1\0x", usedforsecurity=False).hexdigest()
        self.assertEqual(
            probe.blob_pin(raw, native),
            {
                "bytes": 1,
                "sha256": hashlib.sha256(raw).hexdigest(),
                "git1": native,
                "git256": hashlib.sha256(b"blob 1\0x").hexdigest(),
            },
        )
        with self.assertRaises(probe.Refuse):
            probe.blob_pin(raw, BEFORE)

    def test_event_json(self):
        self.assertEqual(probe.event_body(b'{"x":1}'), {"x": 1})
        for bad in (b"", b"[]", b'{"x":1,"x":2}', b'{"x":', b"\xff", b"x" * (probe.EVENT_CAP + 1)):
            with self.assertRaises(probe.Refuse):
                probe.event_body(bad)

    def test_event_normal(self):
        event = {
            "before": BEFORE,
            "after": AFTER,
            "ref": "refs/heads/main",
            "forced": False,
            "created": False,
            "deleted": False,
            "repository": {"full_name": shadow.REPOSITORY, "visibility": "public", "private": False},
            "commits": [{"id": AFTER}],
            "head_commit": {"id": AFTER},
        }
        env = {
            "GITHUB_EVENT_NAME": "push",
            "GITHUB_REPOSITORY": shadow.REPOSITORY,
            "GITHUB_REF": "refs/heads/main",
            "GITHUB_SHA": AFTER,
            "GITHUB_WORKFLOW_SHA": AFTER,
            "GITHUB_ACTOR": "strmt7",
            "GITHUB_TRIGGERING_ACTOR": "strmt7",
            "GITHUB_RUN_ATTEMPT": "1",
        }
        projected = probe.current_event(event, env)
        shadow.exact_live_event(projected, BEFORE, AFTER)
        projected = probe.current_event(dict(event, forced=True), env)
        with self.assertRaises(shadow.Hold):
            shadow.exact_live_event(projected, BEFORE, AFTER)
        with self.assertRaises(probe.Refuse):
            probe.current_event(dict(event, commits=[]), env)
        with self.assertRaises(probe.Refuse):
            probe.current_event(event, dict(env, GITHUB_SHA=BEFORE))
        for ref in (None, "refs/heads/other", "refs/tags/main"):
            with self.assertRaises(probe.Refuse):
                probe.current_event(dict(event, ref=ref), env)
        missing = dict(event)
        del missing["ref"]
        with self.assertRaises(probe.Refuse):
            probe.current_event(missing, env)

    def test_owner_known_close(self):
        book = probe.FdBook()
        acquired = book.acquire("SYNTHETIC", lambda: 5)
        calls = []

        def close(fd):
            calls.append(("close", fd))

        def fstat(fd):
            calls.append(("stat", fd))
            raise OSError(errno.EBADF, "synthetic")

        self.assertEqual(book.fd(acquired), 5)
        book.retire(acquired, close, fstat)
        self.assertTrue(book.all_known())
        self.assertEqual(calls, [("close", 5), ("stat", 5)])
        with self.assertRaises(probe.Refuse):
            book.retire(acquired, close, fstat)
        self.assertEqual(len(calls), 2)

    def test_owner_alias_and_unknown_acquire(self):
        book = probe.FdBook()
        slot = book.acquire("FIRST", lambda: 5)
        with self.assertRaises(probe.Refuse):
            book.acquire("ALIAS", lambda: 5)
        self.assertTrue(book.sticky)
        self.assertEqual(slot["state"], "AMBIGUOUS")
        self.assertEqual(book.rows[-1]["state"], "AMBIGUOUS")
        calls = []
        with self.assertRaises(probe.Refuse):
            book.retire(slot, calls.append, calls.append)
        self.assertEqual(calls, [])

        def unknown():
            raise OSError(errno.EIO, "synthetic")

        fresh = probe.FdBook()
        with self.assertRaises(OSError):
            fresh.acquire("UNKNOWN", unknown)
        self.assertEqual(fresh.rows[-1]["state"], "ACQUIRE_UNKNOWN")
        with self.assertRaises(probe.Refuse):
            fresh.acquire("NEXT", lambda: calls.append("acquire"))
        self.assertEqual(calls, [])

    def test_owner_unknown_close_and_no_successor(self):
        book = probe.FdBook()
        slot = book.acquire("FIRST", lambda: 5)
        calls = []

        def unknown(fd):
            calls.append(fd)
            raise OSError(errno.EIO, "synthetic")

        with self.assertRaises(OSError):
            book.retire(slot, unknown, calls.append)
        self.assertEqual(slot["state"], "RETIRE_UNKNOWN")
        self.assertTrue(book.sticky)
        with self.assertRaises(probe.Refuse):
            book.retire(slot, unknown, calls.append)
        self.assertEqual(calls, [5])
        actor = probe.GitActor(None)
        actor.blocked = True
        with self.assertRaises(probe.Refuse):
            actor.run("invented")
        self.assertEqual(actor.count, 0)
