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
import check_explorer_app as explorer
from check_explorer_app import BUILD_INPUTS, SDK_BUILD_INPUTS, TOOLS, capture_stage
from volume_app_notices import CPU_NOTICE_NAMES, EXPLORER_NOTICE_NAMES, WINFSP_LICENSE_SHA256, capture_notices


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

    def build_inputs(self):
        directory = self.root / "configured material inputs"
        directory.mkdir()
        for role in sorted(BUILD_INPUTS):
            name = Path(SDK_BUILD_INPUTS.get(role, role)).name
            path = directory / name
            data = f"configured {role}\n".encode()
            path.write_bytes(data)
            yield role, path, bundle.digest(data)

    def test_existing_stage_without_recovery(self):
        self.app.write_bytes(pe_fixture(2))
        output = bundle.stage(self.app, self.root)
        manifest = json.loads((output / "bundle.json").read_bytes())
        self.assertEqual({path.name for path in output.iterdir()}, {bundle.APP, "bundle.json"})
        self.assertNotIn("recovery_entry_point", manifest)
        self.assertNotIn("source", manifest)
        self.assertNotIn("build", manifest)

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

    def test_configured_build_input_changes_and_incomplete_inputs_refuse(self):
        inputs = list(self.build_inputs())
        build = bundle.build_binding("Release", "Visual Studio 18 2026", "19.50.35618", inputs)
        self.assertEqual(set(build["inputs"]), BUILD_INPUTS)
        with self.assertRaisesRegex(RuntimeError, "Missing configured compiler or linker"):
            bundle.build_binding("Release", "Visual Studio 18 2026", "19.50.35618",
                                 [row for row in inputs if row[0] != "linker"])
        with self.assertRaisesRegex(RuntimeError, "Duplicate or invalid build input role"):
            bundle.build_binding("Release", "Visual Studio 18 2026", "19.50.35618", inputs + inputs[:1])
        with self.assertRaisesRegex(RuntimeError, "Incomplete configured build inputs"):
            bundle.build_binding("Release", None, "19.50.35618", inputs)
        _, codec, _ = next(row for row in inputs if row[0] == "zstd_library")
        codec.write_bytes(b"different Zstandard library")
        with self.assertRaisesRegex(RuntimeError, "Configured build input changed: zstd_library"):
            bundle.build_binding("Release", "Visual Studio 18 2026", "19.50.35618", inputs)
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
        inputs = list(self.build_inputs())
        binding = bundle.build_binding("Release", "Visual Studio 18 2026", "19.50.35618", inputs)
        output = bundle.stage(self.app, self.root, sdk, sdk_digest, recovery=self.recovery,
                              source_root=root, source_commit=source["commit"], build=binding)
        lock = json.loads((TOOLS / "winfsp-sdk-lock.json").read_bytes())
        sdk_payloads = [dict(path=f"bin/{sdk.name}", bytes=len(runtime), sha256=sdk_digest)]
        for role, path, sha256 in inputs:
            if role in SDK_BUILD_INPUTS:
                sdk_payloads.append(dict(path=SDK_BUILD_INPUTS[role], bytes=path.stat().st_size, sha256=sha256))
        provenance = dict(commit=source["commit"], profile="Stable", dependency=lock, msi_bytes=lock["bytes"],
                          driver_evidence=False, driver_installed=False, driver_loaded=False,
                          payloads=sdk_payloads)
        provenance_bytes = json.dumps(provenance).encode()
        manifest, payloads = capture_stage(self.root, provenance_bytes, source)
        with self.assertRaisesRegex(RuntimeError, "requires notices"):
            capture_stage(self.root, provenance_bytes, source, require_notices=True)
        self.assertEqual(payloads[bundle.RECOVERY], self.recovery.read_bytes())
        manifest_path = output / "bundle.json"
        parsed = json.loads(manifest)
        self.assertEqual(parsed["source"], source)
        self.assertEqual(parsed["build"], binding)
        self.assertEqual(parsed["recovery_os_imports"], ["kernel32.dll"])
        with self.assertRaisesRegex(RuntimeError, "checkout revision"):
            capture_stage(self.root, provenance_bytes, dict(source, tree="0" * 40))

        for field in ("application_os_imports", "winfsp_os_imports"):
            with self.subTest(field=field):
                manifest_path.write_text(json.dumps(dict(parsed, **{field: []})), encoding="utf-8")
                with self.assertRaisesRegex(RuntimeError, "imports differ"):
                    capture_stage(self.root, provenance_bytes, source)
        sdk_inputs = dict(binding["inputs"], winfsp_library=dict(binding["inputs"]["winfsp_library"], sha256="0" * 64))
        manifest_path.write_text(json.dumps(dict(parsed, build=dict(binding, inputs=sdk_inputs))), encoding="utf-8")
        with self.assertRaisesRegex(RuntimeError, "Configured WinFsp input differs.*winfsp_library"):
            capture_stage(self.root, provenance_bytes, source)
        manifest_path.write_bytes(manifest)

        self.recovery.write_bytes(self.recovery.read_bytes() + b"other build")
        with self.assertRaisesRegex(RuntimeError, "differs from the selected build"):
            capture_stage(self.root, provenance_bytes, source)
        self.assertEqual((output / bundle.RECOVERY).read_bytes(), payloads[bundle.RECOVERY])

    def test_side_by_side_package_lifecycle(self):
        root, source = self.checkout()
        self.app.write_bytes(pe_fixture(2, winfsp=True))
        sdk = self.build / bundle.WINFSP
        sdk.write_bytes(pe_fixture(2))
        staged = bundle.stage(self.app, self.root, sdk, bundle.digest(sdk.read_bytes()), recovery=self.recovery,
                              source_root=root, source_commit=source["commit"])
        manifest, _, payloads = explorer.capture_explorer_bundle(staged, source)
        owned = self.root / "Owned package trials"
        owned.mkdir()
        prior = explorer.materialize_explorer_bundle(owned, "Prior", manifest, payloads, source)
        replacement = explorer.materialize_explorer_bundle(owned, "Replacement", manifest, payloads, source)
        with self.assertRaises(FileExistsError):
            explorer.materialize_explorer_bundle(owned, prior.name, manifest, payloads, source)

        write = explorer.write_new
        def interrupted(path, data):
            if path.name == bundle.WINFSP:
                raise OSError("fixture copy interrupted")
            write(path, data)
        with patch.object(explorer, "write_new", side_effect=interrupted):
            with self.assertRaisesRegex(OSError, "copy interrupted"):
                explorer.materialize_explorer_bundle(owned, "Partial", manifest, payloads, source)
        partial = owned / "Partial"
        self.assertEqual({path.name for path in partial.iterdir()}, {bundle.APP})
        with self.assertRaises(FileNotFoundError):
            explorer.capture_explorer_bundle(partial, source)

        extra = replacement / "unrelated-volume.flfs"
        write(extra, b"retained owner data")
        with self.assertRaisesRegex(RuntimeError, "Unexpected files"):
            explorer.retire_explorer_bundle(owned, replacement.name, manifest, payloads, source)
        self.assertEqual(extra.read_bytes(), b"retained owner data")
        self.assertEqual((replacement / "bundle.json").read_bytes(), manifest)
        extra.unlink()
        explorer.retire_explorer_bundle(owned, replacement.name, manifest, payloads, source)
        self.assertFalse(replacement.exists())
        self.assertEqual(explorer.capture_explorer_bundle(prior, source)[0::2], (manifest, payloads))
        self.assertEqual(explorer.capture_explorer_bundle(staged, source)[0::2], (manifest, payloads))
        self.assertEqual((partial / bundle.APP).read_bytes(), payloads[bundle.APP])
        evidence = owned / "evidence"
        evidence.mkdir()
        with patch.object(explorer, "run_case", side_effect=lambda _, label, *args: {"case": label}) as launch:
            lifecycle = explorer.check_package_lifecycle(owned, evidence, prior, manifest, payloads, source)
        self.assertEqual(launch.call_count, 2)
        self.assertEqual([case["case"] for case in lifecycle["cases"]],
                         ["side-by-side replacement", "previous package reselection"])
        self.assertTrue(lifecycle["partial_refused"] and lifecycle["replacement_retired"] and lifecycle["prior_preserved"])

    def test_notice_bearing_bundle_preserves_exact_inventory(self):
        root, _ = self.checkout()
        for name in ("LICENSE", "third_party/blake3/provenance.json", "third_party/blake3/LICENSE_A2",
                     "third_party/blake3/LICENSE_A2LLVM", "third_party/blake3/LICENSE_CC0",
                     "third_party/unicode-license.txt", "third_party/winfsp-license.txt", "tools/winfsp-sdk-lock.json"):
            target = root / name
            target.parent.mkdir(parents=True, exist_ok=True)
            explorer.write_new(target, (TOOLS.parent / name).read_bytes())
        for name in (".ci-deps/zstd/LICENSE", ".ci-deps/lz4/LICENSE"):
            target = root / name
            target.parent.mkdir(parents=True, exist_ok=True)
            explorer.write_new(target, b"fixture dependency notice\n")
        git = ["git", "-C", str(root)]
        subprocess.run([*git, "add", "."], check=True)
        subprocess.run([*git, "-c", "user.name=FlitzFS fixture", "-c", "user.email=fixture@example.invalid",
                        "-c", "commit.gpgsign=false", "-c", f"core.hooksPath={root / 'absent hooks'}",
                        "commit", "--quiet", "-m", "Bind notice fixtures"], check=True)
        commit, tree = subprocess.check_output([*git, "rev-parse", "HEAD", "HEAD^{tree}"], text=True).splitlines()
        source = dict(commit=commit, tree=tree)
        cpu, _ = capture_notices(root, commit)
        self.assertEqual(tuple(cpu), CPU_NOTICE_NAMES)
        self.assertEqual(len(cpu["SOURCE.txt"].splitlines()), 6)
        notices, records = capture_notices(root, commit, explorer=True)
        self.assertEqual(tuple(notices), EXPLORER_NOTICE_NAMES)
        self.assertEqual(bundle.digest(notices["WinFsp-LICENSE.txt"]), WINFSP_LICENSE_SHA256)
        self.assertIn(b"standalone DLL redistribution and installer approval remain open", notices["SOURCE.txt"])
        self.app.write_bytes(pe_fixture(2, winfsp=True))
        sdk = self.build / bundle.WINFSP
        sdk.write_bytes(pe_fixture(2))
        staged = bundle.stage(self.app, self.root, sdk, bundle.digest(sdk.read_bytes()), recovery=self.recovery,
                              source_root=root, source_commit=commit, include_notices=True)
        manifest, parsed, payloads = explorer.capture_explorer_bundle(staged, source)
        self.assertEqual(parsed["notices"], records)
        self.assertEqual({name: payloads["notices/" + name] for name in notices}, notices)
        destination = explorer.materialize_explorer_bundle(self.root, "Notice copy", manifest, payloads, source)
        extra = destination / "notices" / "unrelated.txt"
        explorer.write_new(extra, b"retain this file")
        with self.assertRaisesRegex(RuntimeError, "Unexpected files in the Explorer notices"):
            explorer.retire_explorer_bundle(self.root, destination.name, manifest, payloads, source)
        self.assertEqual(extra.read_bytes(), b"retain this file")
        extra.unlink()
        explorer.retire_explorer_bundle(self.root, destination.name, manifest, payloads, source)
        self.assertFalse(destination.exists())
        self.assertEqual(explorer.capture_explorer_bundle(staged, source)[0::2], (manifest, payloads))
        (root / "third_party/winfsp-license.txt").write_bytes(b"changed license bytes")
        with self.assertRaisesRegex(RuntimeError, "pinned publisher bytes"):
            capture_notices(root, commit, explorer=True)


if __name__ == "__main__":
    unittest.main()
