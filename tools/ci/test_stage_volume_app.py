#!/usr/bin/env python3
"""Exercise the Windows stage and build binding with bounded PE fixtures."""

from dataclasses import replace
import json
from pathlib import Path
import struct
import subprocess
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import call, patch

import stage_volume_app as bundle
import check_explorer_app as explorer
import check_explorer_package_lineage as lineage
from check_explorer_app import BUILD_INPUTS, SDK_BUILD_INPUTS, TOOLS, capture_stage
from volume_app_notices import (
    CPU_NOTICE_NAMES,
    EXPLORER_NOTICE_NAMES,
    WINFSP_COMMIT,
    WINFSP_LICENSE_SHA256,
    ZSTD_COMMIT,
    ZSTD_LICENSE_SHA256,
    capture_notices,
)


# Fixture is the publisher's LICENSE (1.6.0, Git blob 75800288cc243f164b9d130f125e2ffae28f8e39).
ZSTD_LIBRARY_NOTICE_FIXTURE = (Path(__file__).parent / "testdata/zstd-1.6.0-LICENSE.txt").read_bytes().replace(b"\r\n", b"\n")
LZ4_LIBRARY_NOTICE_FIXTURE = b"fixture LZ4 library notice\n"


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


class ExplorerSupervisorTests(unittest.TestCase):
    def test_refusals_do_not_echo_or_invent_a_receipt(self):
        missing = "Windows supervisor returned no receipt"
        good = dict(run="logs/local-run-" + "a" * 32, success=True, exit_code=0, error=None, stop_reason=None,
                    creation_time_job=True, exit_confirmed=True, tree_retired=True, residual_children=0, timed_out=False)
        for code, output, tail, error, message in (
            (1, "", "RuntimeError: insufficient physical/commit headroom", RuntimeError,
             missing + " (exit 1): insufficient physical/commit headroom"),
            (1, "", "RuntimeError: private-path", RuntimeError, missing + " (exit 1)"),
            (2, "  \n", "RuntimeError: insufficient development-output free space", RuntimeError,
             missing + " (exit 2)"),
            (1, "private-path", "private-path", json.JSONDecodeError, None),
            (0, "{}", "private-path", RuntimeError, "Malformed Windows supervisor receipt"),
            (0, json.dumps(dict(good, tree_retired=1)), "private-path", RuntimeError,
             "Malformed Windows supervisor receipt"),
            (0, json.dumps(dict(good, run="logs/local-run-foreign")), "private-path", RuntimeError,
             "Unexpected Windows supervisor receipt path"),
        ):
            result = subprocess.CompletedProcess([], code, output, "private-path\n" + tail + "\n")
            with self.subTest(code=code, output=output, tail=tail), patch("builtins.print") as echo, \
                    patch.object(explorer.subprocess, "run", return_value=result) as launch:
                with self.assertRaises(error) as caught:
                    explorer.run_case(Path("logs"), "test", Path("fixture"), Path("app"), [], 0)
                if message is not None:
                    self.assertEqual(str(caught.exception), message)
                launch.assert_called_once()
                echo.assert_not_called()

    def test_expected_nonzero_exit_still_checks_the_receipt(self):
        leaf = "local-run-" + "a" * 32
        body = json.dumps(dict(run=str(Path("logs") / leaf), success=False, exit_code=5,
                               error=None, stop_reason=None, creation_time_job=True, exit_confirmed=True,
                               tree_retired=True, residual_children=0, timed_out=False))
        result = subprocess.CompletedProcess([], 1, body + "\n", "notice\n")
        with patch.object(explorer.subprocess, "run", return_value=result), patch("builtins.print") as echo:
            case = explorer.run_case(Path("logs"), "negative", Path("fixture"), Path("app"), [], 5)
        self.assertEqual(case, dict(case="negative", exit_code=5, tree_retired=True, receipt=leaf + "/result.json"))
        self.assertEqual(echo.call_args_list, [call(body, flush=True),
                                              call("notice", file=explorer.sys.stderr, flush=True)])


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

    def checkout(self, name="source checkout"):
        root = self.root / name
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

    def notice_checkout(self):
        root, _ = self.checkout()
        for name in ("LICENSE", "LICENSES/AGPL-3.0.txt", "third_party/blake3/provenance.json", "third_party/blake3/LICENSE_A2",
                     "third_party/blake3/LICENSE_A2LLVM", "third_party/blake3/LICENSE_CC0",
                     "third_party/unicode-license.txt", "third_party/winfsp-license.txt", "tools/winfsp-sdk-lock.json") + tuple("third_party/codec-component-notices/" + name for name in (
                     "Zstandard-Component-Notices-1.txt", "Zstandard-Component-Notices-2.txt",
                     "LZ4-Component-Notices.txt")):
            target = root / name
            target.parent.mkdir(parents=True, exist_ok=True)
            explorer.write_new(target, (TOOLS.parent / name).read_bytes())
        for name, data in (
            (".ci-deps/zstd/LICENSE", ZSTD_LIBRARY_NOTICE_FIXTURE),
            (".ci-deps/lz4/LICENSE", b"fixture LZ4 repository overview\n"),
            (".ci-deps/lz4/lib/LICENSE", LZ4_LIBRARY_NOTICE_FIXTURE),
        ):
            target = root / name
            target.parent.mkdir(parents=True, exist_ok=True)
            explorer.write_new(target, data)
        self.enterContext(patch("volume_app_notices.LZ4_LICENSE_SHA256", bundle.digest(LZ4_LIBRARY_NOTICE_FIXTURE)))
        git = ["git", "-C", str(root)]
        subprocess.run([*git, "add", "."], check=True)
        subprocess.run([*git, "-c", "user.name=FlitzFS fixture", "-c", "user.email=fixture@example.invalid",
                        "-c", "commit.gpgsign=false", "-c", f"core.hooksPath={root / 'absent hooks'}",
                        "commit", "--quiet", "-m", "Bind notice fixtures"], check=True)
        commit, tree = subprocess.check_output([*git, "rev-parse", "HEAD", "HEAD^{tree}"], text=True).splitlines()
        return root, dict(commit=commit, tree=tree)

    def test_notice_bearing_bundle_preserves_exact_inventory(self):
        root, source = self.notice_checkout()
        commit = source["commit"]
        cpu, _ = capture_notices(root, commit)
        self.assertEqual(tuple(cpu), CPU_NOTICE_NAMES)
        self.assertEqual(cpu["LZ4-LICENSE.txt"], LZ4_LIBRARY_NOTICE_FIXTURE)
        cpu_source = cpu["SOURCE.txt"]
        self.assertEqual(len(cpu_source.splitlines()), 6)
        flitzfs_revision = (
            b"FlitzFS development source revision: https://github.com/strmt7/FlitzFS/tree/"
            + commit.encode("ascii")
        )
        self.assertIn(flitzfs_revision, cpu_source.splitlines())
        self.assertNotIn(b"WinFsp development source revision:", cpu_source)
        self.assertNotIn(b"corresponding source", cpu_source)
        notices, records = capture_notices(root, commit, explorer=True)
        self.assertEqual(tuple(notices), EXPLORER_NOTICE_NAMES)
        self.assertEqual(notices["LZ4-LICENSE.txt"], LZ4_LIBRARY_NOTICE_FIXTURE)
        lz4 = next(item for item in records if item["file"] == "LZ4-LICENSE.txt")
        self.assertEqual(lz4, dict(file="LZ4-LICENSE.txt", bytes=len(LZ4_LIBRARY_NOTICE_FIXTURE),
                                   sha256=bundle.digest(LZ4_LIBRARY_NOTICE_FIXTURE),
                                   source_repository="lz4/lz4", source_revision="36f36d0f3e59668936da3d2b3a48e85cd1613062"))
        explorer_source = notices["SOURCE.txt"]
        self.assertIn(flitzfs_revision, explorer_source.splitlines())
        self.assertIn(
            b"WinFsp development source revision: https://github.com/winfsp/winfsp/tree/"
            + WINFSP_COMMIT.encode("ascii"),
            explorer_source.splitlines(),
        )
        self.assertNotIn(b"corresponding source", explorer_source)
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

    def test_retained_agpl_grant_is_bound_in_both_profiles(self):
        root, source = self.notice_checkout()
        notice = root / "LICENSES/AGPL-3.0.txt"
        original = notice.read_bytes().replace(b"\r\n", b"\n")
        sha = "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef"
        index = (root / "LICENSE").read_bytes()
        self.assertEqual(len(original), 34523)
        self.assertEqual(bundle.digest(original), sha)
        self.assertNotEqual(index.replace(b"\r\n", b"\n"), original)
        for data in (original, original.replace(b"\n", b"\r\n")):
            notice.write_bytes(data)
            for explorer_profile in (False, True):
                with self.subTest(crlf=data != original, explorer=explorer_profile):
                    notices, records = capture_notices(root, source["commit"], explorer=explorer_profile)
                    self.assertEqual(notices["FlitzFS-LICENSE.txt"], original)
                    row = next(item for item in records if item["file"] == "FlitzFS-LICENSE.txt")
                    self.assertEqual(row, dict(file="FlitzFS-LICENSE.txt", bytes=len(original),
                                               sha256=sha, source_repository="strmt7/FlitzFS",
                                               source_revision=source["commit"]))
        for bad in (index, original + b"\n", original[:-1], original.replace(b"\n", b"\r\n", 1)):
            notice.write_bytes(bad)
            for explorer_profile in (False, True):
                with self.subTest(bad=bundle.digest(bad), explorer=explorer_profile):
                    with self.assertRaisesRegex(RuntimeError, "^FlitzFS license differs from the retained AGPL grant bytes$"):
                        capture_notices(root, source["commit"], explorer=explorer_profile)
        notice.unlink()
        for explorer_profile in (False, True):
            with self.assertRaisesRegex(RuntimeError, "^Missing/linked dependency notice$"):
                capture_notices(root, source["commit"], explorer=explorer_profile)

    def test_zstd_publisher_license_is_bound_in_both_profiles(self):
        root, source = self.notice_checkout()
        notice = root / ".ci-deps/zstd/LICENSE"
        original = ZSTD_LIBRARY_NOTICE_FIXTURE
        self.assertEqual(bundle.digest(original), ZSTD_LICENSE_SHA256)
        self.assertEqual(len(original), 1549)
        for data in (original, original.replace(b"\n", b"\r\n")):
            notice.write_bytes(data)
            for explorer_profile in (False, True):
                with self.subTest(crlf=data != original, explorer=explorer_profile):
                    notices, records = capture_notices(root, source["commit"], explorer=explorer_profile)
                    self.assertEqual(notices["Zstandard-LICENSE.txt"], original)
                    row = next(item for item in records if item["file"] == "Zstandard-LICENSE.txt")
                    self.assertEqual(row, dict(file="Zstandard-LICENSE.txt", bytes=len(original),
                                               sha256=ZSTD_LICENSE_SHA256, source_repository="meta/zstd",
                                               source_revision=ZSTD_COMMIT))
        for bad in (original + b"\n", original[:-1], original.replace(b"\n", b"\r\n", 1),
                    original.replace(b"Meta", b"Zeta", 1), LZ4_LIBRARY_NOTICE_FIXTURE):
            notice.write_bytes(bad)
            for explorer_profile in (False, True):
                with self.subTest(bad=bundle.digest(bad), explorer=explorer_profile):
                    with self.assertRaisesRegex(RuntimeError, "^Zstandard license differs from pinned publisher bytes$"):
                        capture_notices(root, source["commit"], explorer=explorer_profile)
        notice.unlink()
        with self.assertRaisesRegex(RuntimeError, "^Missing/linked dependency notice$"):
            capture_notices(root, source["commit"])

    def test_pinned_component_notices_and_mutations(self):
        root, source = self.notice_checkout()
        # Independent expected receipt, not taken from production constants.
        pinned = {
            "Zstandard-Component-Notices-1.txt": "1956bb3d347259f96bf95415e228a00c60e83c3310b6eabb54b0f17fe33310ff",
            "Zstandard-Component-Notices-2.txt": "c894d3cb6ed7d07161871a79d08b8d84ef6cf0418ba2b009ba2b756fc9485e64",
            "LZ4-Component-Notices.txt": "9191a9b1e408260bbac249c6e9285419930ae53f8c7f8d2f7e6ea1cc420a4f4e",
        }
        for explorer_profile in (False, True):
            payloads, records = capture_notices(root, source["commit"], explorer=explorer_profile)
            self.assertEqual(len(payloads), 12 if explorer_profile else 11)
            for name, sha in pinned.items():
                with self.subTest(name=name, explorer=explorer_profile):
                    self.assertEqual(bundle.digest(payloads[name]), sha)
                    row = next(item for item in records if item["file"] == name)
                    self.assertEqual(row, dict(file=name, sha256=sha, bytes=len(payloads[name]),
                                               source_repository="strmt7/FlitzFS", source_revision=source["commit"]))
        base = root / "third_party/codec-component-notices"
        for name in pinned:
            path = base / name
            original = path.read_bytes()
            alternative = next(other for other in pinned if other != name)
            for bad in (original + b"\n", original[:-1], (base / alternative).read_bytes()):
                path.write_bytes(bad)
                with self.assertRaisesRegex(RuntimeError, "^Component notice differs from pinned source inventory$"):
                    capture_notices(root, source["commit"])
            path.unlink()
            with self.assertRaisesRegex(RuntimeError, "^Missing/linked dependency notice$"):
                capture_notices(root, source["commit"], explorer=True)
            path.write_bytes(original)

    def test_lz4_notice_rejects_missing_library_and_repository_overview(self):
        root, source = self.notice_checkout()
        library_notice = root / ".ci-deps/lz4/lib/LICENSE"
        overview = (root / ".ci-deps/lz4/LICENSE").read_bytes()
        library_notice.unlink()
        with self.assertRaisesRegex(RuntimeError, "^Missing/linked dependency notice$"):
            capture_notices(root, source["commit"])
        explorer.write_new(library_notice, overview)
        with self.assertRaisesRegex(RuntimeError, "^LZ4 library license differs from pinned publisher bytes$"):
            capture_notices(root, source["commit"], explorer=True)

    def test_distinct_source_package_lineage(self):
        old_root, old_source = self.checkout("historical checkout")
        new_root, new_source = self.notice_checkout()
        # Use an explicit historical source lock rather than reading the current
        # tools directory. Its SDK material is otherwise identical.
        (old_root / "tools").mkdir()
        (old_root / "tools" / "winfsp-sdk-lock.json").write_bytes((TOOLS / "winfsp-sdk-lock.json").read_bytes())
        runtime = pe_fixture(2)
        inputs = list(self.build_inputs())
        binding = bundle.build_binding("Release", "Visual Studio 18 2026", "19.50.35618", inputs)
        lock = json.loads((TOOLS / "winfsp-sdk-lock.json").read_bytes())
        sdk_payloads = [dict(path=f"bin/{bundle.WINFSP}", bytes=len(runtime), sha256=bundle.digest(runtime))]
        sdk_payloads.extend(dict(path=SDK_BUILD_INPUTS[role], bytes=path.stat().st_size, sha256=sha256)
                            for role, path, sha256 in inputs if role in SDK_BUILD_INPUTS)
        packages = []
        for root, source, notices in ((old_root, old_source, False), (new_root, new_source, True)):
            build = root / "build-explorer"
            release = build / "Release"
            release.mkdir(parents=True)
            (release / bundle.APP).write_bytes(pe_fixture(2, winfsp=True) + source["commit"].encode())
            (release / bundle.RECOVERY).write_bytes(pe_fixture(3) + source["tree"].encode())
            sdk = release / bundle.WINFSP
            sdk.write_bytes(runtime)
            generator = release / explorer.RECOVERY_FIXTURES
            generator.write_bytes(b"fixture generator " + source["commit"].encode())
            bundle.stage(release / bundle.APP, build, sdk, bundle.digest(runtime),
                         recovery=release / bundle.RECOVERY, source_root=root, source_commit=source["commit"],
                         build=binding, include_notices=notices)
            provenance = root / "sdk-provenance.json"
            provenance.write_text(json.dumps(dict(commit=source["commit"], profile="Stable", dependency=lock,
                                                  msi_bytes=lock["bytes"], driver_evidence=False,
                                                  driver_installed=False, driver_loaded=False,
                                                  payloads=sdk_payloads)), encoding="utf-8")
            packages.append(lineage.capture_package(root, source["commit"], provenance, require_notices=notices))

        prior, current = packages
        self.assertEqual(prior.source, old_source)
        self.assertEqual(current.source, new_source)
        lineage.check_lineage_inputs(prior, current)
        for invalid, diagnostic in (
            (prior, "distinct source commits and trees"),
            (replace(current, payloads=dict(current.payloads, **{bundle.APP: prior.payloads[bundle.APP]})),
             "distinct helper bytes"),
            (replace(current, payloads=dict(current.payloads, **{bundle.WINFSP: b"other SDK runtime"})),
             "same WinFsp runtime"),
            (replace(current, provenance=json.dumps(dict(json.loads(current.provenance), payloads=[])).encode()),
             "identical SDK material inputs"),
            (replace(current, manifest=json.dumps({}).encode()), "historical and current notice profiles"),
        ):
            with self.subTest(diagnostic=diagnostic):
                with self.assertRaisesRegex(RuntimeError, diagnostic):
                    lineage.check_lineage_inputs(prior, invalid)

        owned = self.root / "Owned version trial"
        owned.mkdir()
        evidence = owned / "evidence"
        evidence.mkdir()
        selected = []
        def launch(directory, label, working, executable, arguments, expected):
            self.assertEqual((directory, working, arguments, expected),
                             (evidence, owned, ["--check-installation"], 0))
            selected.append(executable.read_bytes())
            return dict(case=label, exit_code=expected, tree_retired=True, receipt="fixture/result.json")

        with patch.object(lineage, "run_case", side_effect=launch):
            lifecycle = lineage.check_selection(owned, evidence, prior, current)
        self.assertEqual(selected, [prior.payloads[bundle.APP], current.payloads[bundle.APP],
                                    prior.payloads[bundle.APP], current.payloads[bundle.APP], prior.payloads[bundle.APP]])
        self.assertEqual([case["source_commit"] for case in lifecycle["cases"]],
                         [old_source["commit"], new_source["commit"], old_source["commit"],
                          new_source["commit"], old_source["commit"]])
        self.assertTrue(lifecycle["partial_refused"] and lifecycle["current_retired"] and lifecycle["historical_preserved"])
        self.assertFalse((owned / lifecycle["current"]).exists())
        self.assertEqual(explorer.capture_explorer_bundle(owned / lifecycle["historical"], old_source)[0::2],
                         (prior.manifest, prior.payloads))

        for writer, reader, label in ((prior, current, "Forward"), (current, prior, "Backward")):
            def recovery(work, actual_evidence, recovery_bytes, generator):
                self.assertEqual((actual_evidence, generator), (evidence, writer.generator))
                self.assertEqual(recovery_bytes, reader.payloads[bundle.RECOVERY])
                return dict(binary_sha256=bundle.digest(recovery_bytes), fixture_generator_sha256=writer.generator_sha256)
            with patch.object(lineage, "check_bundled_recovery", side_effect=recovery):
                report = lineage.check_cross_recovery(owned, evidence, label, writer, reader)
            self.assertEqual((report["writer"], report["reader"]), (writer.source, reader.source))


if __name__ == "__main__":
    unittest.main()
