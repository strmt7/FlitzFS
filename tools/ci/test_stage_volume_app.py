#!/usr/bin/env python3
"""Exercise the Windows stage and build binding with bounded PE fixtures."""

import json
from pathlib import Path
import struct
import subprocess
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import stage_volume_app as bundle
from check_explorer_app import TOOLS, capture_stage


def pe_fixture(subsystem, *, machine=0x8664, dependency=b"KERNEL32.dll", winfsp=False):
    pe, optional, header_size = 0x80, 0x98, 240
    section, rva = 0x200, 0x1000
    data = bytearray(section * 2)
    data[:2] = b"MZ"
    data[pe:pe + 4] = b"PE\0\0"
    struct.pack_into("<I", data, 0x3c, pe)
    struct.pack_into("<HH", data, pe + 4, machine, 1)
    struct.pack_into("<H", data, pe + 20, header_size)
    struct.pack_into("<H", data, optional, 0x20b)
    struct.pack_into("<H", data, optional + 68, subsystem)
    struct.pack_into("<I", data, optional + 108, 16)
    struct.pack_into("<III", data, optional + header_size + 12, rva, section, section)
    directories = optional + 112
    struct.pack_into("<II", data, directories + 8, rva, 40)
    struct.pack_into("<I", data, section + 12, rva + 0x100)
    data[section + 0x100:section + 0x100 + len(dependency)] = dependency
    if winfsp:
        struct.pack_into("<II", data, directories + 13 * 8, rva + 64, 64)
        struct.pack_into("<II", data, section + 64, 1, rva + 0x120)
        name = bundle.WINFSP.encode("ascii")
        data[section + 0x120:section + 0x120 + len(name)] = name
    return bytes(data)


class RecoveryStageTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="flitzfs-stage-test-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.build = self.root / "Release"
        self.build.mkdir()
        self.app = self.build / bundle.APP
        self.recovery = self.build / bundle.RECOVERY
        self.recovery.write_bytes(pe_fixture(3))
        windows = patch.object(bundle, "os", SimpleNamespace(name="nt"))
        windows.start()
        self.addCleanup(windows.stop)

    def checkout(self):
        root = self.root / "source checkout"
        root.mkdir()

        def git(*arguments):
            return subprocess.check_output(["git", "-C", str(root), *arguments],
                                           text=True, timeout=5).strip()

        git("init", "--quiet")
        (root / "tracked.txt").write_text("candidate input\n", encoding="utf-8")
        git("add", "--", "tracked.txt")
        git("-c", "user.name=FlitzFS fixture", "-c", "user.email=fixture@example.invalid",
            "-c", "commit.gpgsign=false", "-c", f"core.hooksPath={root / 'absent hooks'}",
            "commit", "--quiet", "-m", "Create owned source fixture")
        return root, dict(commit=git("rev-parse", "HEAD"), tree=git("rev-parse", "HEAD^{tree}"))

    def test_existing_stage_without_recovery(self):
        self.app.write_bytes(pe_fixture(2))
        output = bundle.stage(self.app, self.root)
        manifest = json.loads((output / "bundle.json").read_bytes())
        self.assertEqual({path.name for path in output.iterdir()}, {bundle.APP, "bundle.json"})
        self.assertNotIn("recovery_entry_point", manifest)
        self.assertNotIn("source", manifest)

    def test_source_binding_rejects_stale_or_modified_checkout_before_staging(self):
        root, source = self.checkout()
        nested = root / "nested"
        nested.mkdir()
        self.app.write_bytes(pe_fixture(2))
        for directory, commit, message in (
            (root, None, "Source root and commit"),
            (None, source["commit"], "Source root and commit"),
            (root, source["commit"][:12], "full source commit"),
            (nested, source["commit"], "root of the source checkout"),
            (root, "0" * 40, "selected source revision"),
        ):
            with self.subTest(directory=directory, commit=commit):
                with self.assertRaisesRegex(RuntimeError, message):
                    bundle.stage(self.app, self.root, source_root=directory, source_commit=commit)
        (root / "tracked.txt").write_text("changed candidate input\n", encoding="utf-8")
        with self.assertRaisesRegex(RuntimeError, "unmodified tracked source"):
            bundle.stage(self.app, self.root, source_root=root, source_commit=source["commit"])
        self.assertEqual(list(self.root.glob("flitzfs-volume-*")), [])

    def test_recovery_refusals_leave_no_stage(self):
        self.app.write_bytes(pe_fixture(2))
        for data, diagnostic in (
            (pe_fixture(2), "console recovery executable"),
            (pe_fixture(3, machine=0xaa64), "expected AMD64 PE"),
            (pe_fixture(3, dependency=b"extra-runtime.dll"), "non-admitted dependency"),
            (pe_fixture(3, winfsp=True), "delay-load dependencies"),
        ):
            with self.subTest(diagnostic=diagnostic):
                self.recovery.write_bytes(data)
                with self.assertRaisesRegex(RuntimeError, diagnostic):
                    bundle.stage(self.app, self.root, recovery=self.recovery)
                self.assertEqual(list(self.root.glob("flitzfs-volume-*")), [])

    def test_explorer_capture_checks_the_companion_against_the_build(self):
        root, source = self.checkout()
        self.app.write_bytes(pe_fixture(2, winfsp=True))
        sdk = self.build / bundle.WINFSP
        sdk.write_bytes(pe_fixture(2))
        runtime = sdk.read_bytes()
        sdk_digest = bundle.digest(runtime)
        output = bundle.stage(self.app, self.root, sdk, sdk_digest, recovery=self.recovery,
                              source_root=root, source_commit=source["commit"])
        lock = json.loads((TOOLS / "winfsp-sdk-lock.json").read_bytes())
        provenance = dict(commit=source["commit"], profile="Stable", dependency=lock, msi_bytes=lock["bytes"],
                          driver_evidence=False, driver_installed=False, driver_loaded=False,
                          payloads=[dict(path=f"bin/{sdk.name}", bytes=len(runtime), sha256=sdk_digest)])
        provenance_bytes = json.dumps(provenance).encode()
        manifest, payloads = capture_stage(self.root, provenance_bytes, source)
        self.assertEqual(payloads[bundle.RECOVERY], self.recovery.read_bytes())
        manifest_path = output / "bundle.json"
        parsed = json.loads(manifest)
        self.assertEqual(parsed["source"], source)
        self.assertEqual(parsed["recovery_os_imports"], ["kernel32.dll"])
        with self.assertRaisesRegex(RuntimeError, "checkout revision"):
            capture_stage(self.root, provenance_bytes, dict(source, tree="0" * 40))

        for field in ("application_os_imports", "winfsp_os_imports"):
            with self.subTest(field=field):
                manifest_path.write_text(json.dumps(dict(parsed, **{field: []})), encoding="utf-8")
                with self.assertRaisesRegex(RuntimeError, "imports differ"):
                    capture_stage(self.root, provenance_bytes, source)
        manifest_path.write_bytes(manifest)

        self.recovery.write_bytes(self.recovery.read_bytes() + b"other build")
        with self.assertRaisesRegex(RuntimeError, "differs from the selected build"):
            capture_stage(self.root, provenance_bytes, source)
        self.assertEqual((output / bundle.RECOVERY).read_bytes(), payloads[bundle.RECOVERY])


if __name__ == "__main__":
    unittest.main()
