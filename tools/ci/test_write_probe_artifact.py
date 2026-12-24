#!/usr/bin/env python3
"""Inert synthetic transport tests; no Git, SDK/driver, executable, or network actor."""

import hashlib
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import write_probe_artifact as wire


COMMIT = "a" * 40
PROBE_DATA = b"synthetic first-party probe\n"
SDK_DATA = b"synthetic separately staged local runtime\n"


class TransportTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="flitzfs-probe-transport-test-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        cwd = Path.cwd()
        os.chdir(self.root)
        self.addCleanup(os.chdir, cwd)
        self.bundle = self.root / "producer"
        self.download = self.root / "consumer"
        self.sdk = self.root / "sdk" / "bin" / wire.WINFSP
        self.sdk.parent.mkdir(parents=True)
        self.sdk.write_bytes(SDK_DATA)
        self.build = self.root / "build-native" / "Release"
        self.build.mkdir(parents=True)
        (self.build / wire.PROBE).write_bytes(PROBE_DATA)
        (self.build / wire.WINFSP).write_bytes(SDK_DATA)
        (self.build.parent / "CMakeCache.txt").write_text(
            "".join(f"{key}:STRING={value}\n" for key, value in wire.BUILD_OPTIONS.items()), encoding="utf-8")
        self.output = self.root / "github-output"
        self.environment = {
            "GITHUB_REPOSITORY": "fixture/FlitzFS", "GITHUB_SHA": COMMIT, "GITHUB_JOB": "windows-native",
            "GITHUB_RUN_ID": "42", "GITHUB_RUN_ATTEMPT": "1", "GITHUB_OUTPUT": str(self.output),
            "FLITZFS_WINFSP_SDK": str(self.sdk.parent.parent),
        }
        actor = patch.dict(os.environ, self.environment, clear=True)
        actor.start()
        self.addCleanup(actor.stop)
        source = patch.object(wire, "source_commit", return_value=COMMIT)
        self.source = source.start()
        self.addCleanup(source.stop)
        self.notices = {name: ("synthetic " + name + "\n").encode() for name in wire.NOTICE_NAMES}
        capture = patch.object(wire, "capture_notices", side_effect=lambda *a, **k: (dict(self.notices), []))
        self.capture = capture.start()
        self.addCleanup(capture.stop)

    def stage(self):
        with patch("builtins.print"):
            wire.stage(self.bundle)
        return (self.bundle / wire.RECEIPT).read_bytes()

    def transfer(self):
        receipt = self.stage()
        self.download.mkdir()
        # Copy only the exact producer role bytes, not an actual downloaded SDK.
        for path in self.bundle.iterdir():
            (self.download / path.name).write_bytes(path.read_bytes())
        os.environ.update(GITHUB_JOB="windows-write-mount", FLITZFS_WRITE_PROBE_ARTIFACT_ID="7",
                          FLITZFS_WRITE_PROBE_BUILD_ATTEMPT="1",
                          FLITZFS_WRITE_PROBE_RECEIPT_SHA256=hashlib.sha256(receipt).hexdigest())
        return receipt

    def verify(self):
        with patch("builtins.print"):
            wire.verify(self.download)

    def test_exact_transport_and_local_reconstruction(self):
        receipt = self.transfer()
        self.capture.assert_called_once_with(Path("."), COMMIT, explorer=True)
        expected = {wire.PROBE, *wire.NOTICE_NAMES, wire.RECEIPT}
        self.assertEqual({entry.name for entry in self.bundle.iterdir()}, expected)
        self.assertNotIn(wire.WINFSP, expected)
        value = json.loads(receipt)
        self.assertEqual(value["schema"], 2)
        self.assertEqual(set(value["files"]), expected - {wire.RECEIPT})
        self.assertEqual(value["sdk_runtime"], dict(file=wire.WINFSP, bytes=len(SDK_DATA),
                                                    sha256=hashlib.sha256(SDK_DATA).hexdigest()))
        self.assertEqual((self.bundle / "SOURCE.txt").read_bytes(), wire.source_notice(COMMIT))
        self.assertIn(b"-BuildWriteProbe", wire.source_notice(COMMIT))
        self.assertIn(COMMIT.encode(), wire.source_notice(COMMIT))
        self.assertNotIn(b"ExplorerApp", wire.source_notice(COMMIT))
        for name in wire.NOTICE_NAMES:
            if name != "SOURCE.txt":
                self.assertEqual((self.bundle / name).read_bytes(), self.notices[name])
        self.assertIn("receipt_sha256=" + hashlib.sha256(receipt).hexdigest(), self.output.read_text(encoding="utf-8"))
        self.verify()
        self.assertEqual({entry.name for entry in self.download.iterdir()}, expected | {wire.WINFSP})
        self.assertEqual((self.download / wire.WINFSP).read_bytes(), SDK_DATA)
        self.assertEqual((self.download / wire.PROBE).read_bytes(), PROBE_DATA)
        self.assertEqual((self.download / wire.RECEIPT).read_bytes(), receipt)
        with self.assertRaisesRegex(ValueError, "missing or extra"):
            self.verify()  # a completed local reconstruction is not a new input artifact

    def test_producer_runtime_mismatch_before_output(self):
        (self.build / wire.WINFSP).write_bytes(b"other")
        with self.assertRaisesRegex(ValueError, "runtime differs"):
            self.stage()
        self.assertFalse(self.bundle.exists())
        self.assertFalse(self.output.exists())

    def test_producer_notice_roster_before_output(self):
        self.notices.pop("WinFsp-LICENSE.txt")
        with self.assertRaisesRegex(ValueError, "notice roster"):
            self.stage()
        self.assertFalse(self.bundle.exists())
        self.assertFalse(self.output.exists())

    def test_producer_notice_bound_before_output(self):
        self.notices["WinFsp-LICENSE.txt"] = b"x" * (wire.MAX_NOTICE_BYTES + 1)
        with self.assertRaisesRegex(ValueError, "notice extent"):
            self.stage()
        self.assertFalse(self.bundle.exists())

    def test_consumer_sdk_mismatch_before_local_copy(self):
        self.transfer()
        self.sdk.write_bytes(b"other")
        with self.assertRaisesRegex(ValueError, "build identity or payload digests"):
            self.verify()
        self.assertFalse((self.download / wire.WINFSP).exists())

    def test_consumer_extra_dll_is_refused_not_used(self):
        self.transfer()
        (self.download / wire.WINFSP).write_bytes(b"transported forbidden DLL")
        with self.assertRaisesRegex(ValueError, "missing or extra"):
            self.verify()
        self.assertEqual((self.download / wire.WINFSP).read_bytes(), b"transported forbidden DLL")

    def test_consumer_tampered_probe_before_local_copy(self):
        self.transfer()
        (self.download / wire.PROBE).write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "build identity or payload digests"):
            self.verify()
        self.assertFalse((self.download / wire.WINFSP).exists())

    def test_consumer_tampered_notice_before_local_copy(self):
        self.transfer()
        (self.download / "WinFsp-LICENSE.txt").write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "build identity or payload digests"):
            self.verify()
        self.assertFalse((self.download / wire.WINFSP).exists())

    def test_consumer_wrong_source_notice_before_local_copy(self):
        self.transfer()
        (self.download / "SOURCE.txt").write_bytes(b"other")
        with self.assertRaisesRegex(ValueError, "source notice differs"):
            self.verify()
        self.assertFalse((self.download / wire.WINFSP).exists())

    def test_consumer_missing_notice_before_local_copy(self):
        self.transfer()
        (self.download / "FlitzFS-LICENSE.txt").unlink()
        with self.assertRaisesRegex(ValueError, "missing or extra"):
            self.verify()
        self.assertFalse((self.download / wire.WINFSP).exists())

    def test_consumer_tampered_receipt_before_local_copy(self):
        self.transfer()
        with (self.download / wire.RECEIPT).open("ab") as stream:
            stream.write(b" ")
        with self.assertRaisesRegex(ValueError, "receipt digest"):
            self.verify()
        self.assertFalse((self.download / wire.WINFSP).exists())

    def test_consumer_old_schema_with_consistent_digest_refuses(self):
        prior = json.loads(self.transfer())
        prior["schema"] = 1
        data = (json.dumps(prior, indent=2, sort_keys=True) + "\n").encode()
        (self.download / wire.RECEIPT).write_bytes(data)
        os.environ["FLITZFS_WRITE_PROBE_RECEIPT_SHA256"] = hashlib.sha256(data).hexdigest()
        with self.assertRaisesRegex(ValueError, "build identity or payload digests"):
            self.verify()
        self.assertFalse((self.download / wire.WINFSP).exists())

    def test_consumer_foreign_source_before_local_copy(self):
        self.transfer()
        self.source.return_value = "b" * 40
        with self.assertRaisesRegex(ValueError, "source notice differs"):
            self.verify()
        self.assertFalse((self.download / wire.WINFSP).exists())

    def test_destination_no_overwrite(self):
        destination = self.root / "existing"
        destination.write_bytes(b"existing")
        with self.assertRaises(FileExistsError):
            wire.copy_exact(self.sdk, destination, wire.fingerprint(self.sdk))
        self.assertEqual(destination.read_bytes(), b"existing")

    def test_bounded_file_hash_and_stale_copy(self):
        with self.assertRaisesRegex(ValueError, "byte length"):
            wire.fingerprint(self.sdk, len(SDK_DATA) - 1)
        expected = wire.fingerprint(self.sdk)
        self.sdk.write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "Source differs"):
            wire.copy_exact(self.sdk, self.root / "untouched", expected)
        self.assertFalse((self.root / "untouched").exists())


if __name__ == "__main__":
    unittest.main()
