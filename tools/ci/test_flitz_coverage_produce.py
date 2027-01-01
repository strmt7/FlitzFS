"""Pure invented controls for the shared coverage producer (no tools or compiler launched)."""

import copy
import errno
import hashlib
import os
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from flitz_coverage_produce import (
    Hold,
    binary_profile_partition,
    child_diagnostic,
    classify,
    cmake_version,
    config_read,
    coverage_source_lists,
    ctest_catalog,
    decode,
    dependency_closure,
    diagnostic_reason,
    direct_closure,
    elf_gnu_build_id,
    exclusive,
    export_diagnostic,
    graph,
    group_executable_roles,
    group_export_diagnostic,
    group_lcov_projection,
    group_native_partition,
    group_native_summary,
    group_project_lcov,
    group_source_authority,
    grouped_documents,
    held_artifact_pin4,
    held_elf_build_id,
    junit_results,
    ninja_default_inputs,
    observed_version,
    os_diagnostic,
    parse_attributes,
    parse_git_committed_roster,
    profdata_single_binary_id,
    safe_name,
    source_inventory,
    tracked_body,
    tracked_compiler_diagnostic,
    tracked_config,
    wire,
)


def config():
    tools = {k: k for k in ("cc", "cxx", "cov", "profdata", "cmake", "ctest", "ninja", "clang")}
    lane = {
        "platform": "linux",
        "enabled": True,
        "kind": "direct",
        "compiler": "clang",
        "llvm_version": "22.1.2",
        "cmake_version": "4.5.1",
        "ninja_version": "1.13.2",
        "tools": tools,
        "definitions": [],
        "source_dir": ".",
        "expected_skip_patterns": [],
        "min_free_gib": 8,
        "timeout_seconds": 300,
        "direct_targets": [
            {
                "name": "fixture",
                "sources": [
                    {"path": "src/codec.cpp", "includes": ["src", "."], "defines": ["FEATURE=1"], "flags": ["-Werror"]},
                    {"path": "tests/test.cpp", "includes": ["src"], "defines": [], "flags": []},
                ],
                "link_flags": ["-fno-lto"],
                "arguments": [[]],
            }
        ],
    }
    return {
        "schema": "flitz-coverage-config-v1",
        "repo": "FlitzFS",
        "classes": [
            {"prefix": "src/", "class": "maintained"},
            {"prefix": "src/vendor/", "class": "vendor"},
            {"prefix": "src/model_test.cpp", "class": "test"},
            {"prefix": "tests/", "class": "test"},
            {"prefix": "tools/", "class": "maintained"},
        ],
        "native_lanes": {"linux-direct": lane},
        "python_lane": {"enabled": False, "version": "7.18.1", "tested_scripts": ["tools/test_fixture.py"]},
    }


class ProducerControls(unittest.TestCase):
    def write(self, root, name, data):
        p = root / name
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)
        return p

    def test_group_profile_mode_explicit_linux_cmake_only(self):
        value = config()
        opt = value["native_lanes"]["linux-direct"]
        opt.update({"kind": "cmake", "direct_targets": [], "profile_mode": "binary-id-groups"})
        with tempfile.TemporaryDirectory() as td:
            path = Path(td) / "config.json"
            path.write_bytes(wire(value))
            self.assertEqual(config_read(path)[0], value)
            for updates in ({"platform": "win32"}, {"compiler": "clang-cl"}, {"profile_mode": "legacy"}):
                bad = copy.deepcopy(value)
                bad["native_lanes"]["linux-direct"].update(updates)
                path.write_bytes(wire(bad))
                with self.assertRaisesRegex(Hold, "group-profile-mode"):
                    config_read(path)

    def test_full_committed_index_universe_refuses_silent_omission(self):
        oid = "a" * 40
        second = "b" * 40
        tree = ("100644 blob " + oid + "\tsrc/a.cpp\x00100755 blob " + second + "\tREADME.md\x00").encode()
        index = ("100755 " + second + " 0\tREADME.md\x00100644 " + oid + " 0\tsrc/a.cpp\x00").encode()
        self.assertEqual(
            parse_git_committed_roster(tree, index), {"README.md": ("100755", second), "src/a.cpp": ("100644", oid)}
        )
        for bad in (
            index.split(b"\x00", 1)[0] + b"\x00",
            index.replace(b" 0\t", b" 1\t", 1),
            index.replace(oid.encode(), second.encode()),
            index + index,
            index.replace(b"100755", b"120000", 1),
        ):
            with self.assertRaisesRegex(Hold, "git-committed-universe"):
                parse_git_committed_roster(tree, bad)

    def test_group_documents_exact_static_complement_and_lane_only(self):
        item = {"path": "src/a.cpp", "sha256": "a" * 64, "bytes": 7, "lines": 2, "class": "maintained"}
        inventory = {"src/a.cpp": item}
        a = [10, "b" * 64, "c" * 40, "d" * 64]
        z = [5, "a" * 64, "b" * 40, "c" * 64]
        objects = {
            "app": {"path": "app", "bytes": 10, "sha256": "b" * 64},
            "static.a": {"path": "static.a", "bytes": 3, "sha256": "d" * 64},
        }
        pre = [{"path": "app", "pin4": a, "mark": [], "binary_id": "e" * 40}]
        group = {
            "binary_path": "app",
            "binary_pin4": a,
            "build_id": "e" * 40,
            "raw_profiles": [{"path": "profiles/raw.profraw", "pin4": z, "build_id": "e" * 40}],
            "merged_profile": {"path": "profile-groups/group-000/merged.profdata", "pin4": z},
            "empty_lcov": {"path": "profile-groups/group-000/empty.lcov", "pin4": z},
            "measured_lcov": {"path": "profile-groups/group-000/measured.lcov", "pin4": z},
            "source_whitelist": [{"path": "src/a.cpp", "sha256": "a" * 64}],
            "native_summary_empty": {"path": "profile-groups/group-000/empty.native.json", "pin4": z},
            "native_summary_measured": {"path": "profile-groups/group-000/measured.native.json", "pin4": z},
            "native_source_partition": [{"path": "src/a.cpp", "class": "maintained"}],
            "mapped_maintained_sources": ["src/a.cpp"],
            "no_maintained_mapping": False,
        }
        capture = {"groups": [group], "profile_count": 1, "profile_bytes": 5, "capture_bytes": 50}
        args = (
            config(),
            "lane",
            "a" * 40,
            {"id": "1", "attempt": 1, "job": "build"},
            {"id": "clang"},
            "a" * 64,
            {},
            inventory,
            {},
            ["src/a.cpp"],
            ["src/a.cpp"],
            objects,
            pre,
            {"one": False},
            ["one"],
            [],
            None,
        )
        scope, inv, prod = grouped_documents(*args, capture)
        self.assertEqual(scope["static_objects"], ["static.a"])
        self.assertEqual(scope["test_attribution"], "LANE_ONLY_NOT_PER_TEST")
        self.assertEqual(prod["test_attribution"], scope["test_attribution"])
        self.assertEqual(prod["inventory_sha256"], hashlib.sha256(wire(inv)).hexdigest())
        self.assertEqual(prod["scope_sha256"], hashlib.sha256(wire(scope)).hexdigest())
        self.assertNotIn("profile_inputs", scope)
        for bad in ({**capture, "groups": []}, {**capture, "profile_count": 2}, {**capture, "capture_bytes": 10}):
            with self.assertRaises(Hold):
                grouped_documents(*args, bad)

    def test_exact_schema_and_per_tu_config(self):
        with tempfile.TemporaryDirectory() as td:
            p = self.write(Path(td), "config.json", wire(config()))
            self.assertEqual(config_read(p)[0], config())

    def test_native_lane_cap_and_one_enabled_direct_binary(self):
        c = config()
        opt = c["native_lanes"]["linux-direct"]
        c["native_lanes"] = {f"lane-{i:02}": copy.deepcopy(opt) for i in range(64)}
        self.assertEqual(config_read(Path("invented"), wire(c))[0], c)
        c["native_lanes"]["lane-64"] = copy.deepcopy(opt)
        with self.assertRaisesRegex(Hold, "native-lanes"):
            config_read(Path("invented"), wire(c))
        c = config()
        opt = c["native_lanes"]["linux-direct"]
        opt["direct_targets"].append(dict(opt["direct_targets"][0], name="second"))
        with self.assertRaisesRegex(Hold, "direct-enabled-single-target"):
            config_read(Path("invented"), wire(c))
        self.assertEqual(diagnostic_reason(Hold("direct-enabled-single-target")), "direct-enabled-single-target")
        opt["enabled"] = False
        self.assertEqual(config_read(Path("invented"), wire(c))[0], c)
        # Existing CMake compatibility lane remains a separate explicit scope.
        opt["kind"] = "cmake"
        opt["direct_targets"] = []
        opt["enabled"] = True
        self.assertEqual(config_read(Path("invented"), wire(c))[0], c)

    def test_enabled_flag_width_and_alias_roster(self):
        c = config()
        opt = c["native_lanes"]["linux-direct"]
        c["native_lanes"] = {"a" * 35: copy.deepcopy(opt), "scope-line-only": copy.deepcopy(opt)}
        self.assertEqual(config_read(Path("invented"), wire(c))[0], c)
        c["native_lanes"]["scope"] = copy.deepcopy(opt)
        with self.assertRaisesRegex(Hold, "coverage-flag-roster"):
            config_read(Path("invented"), wire(c))
        c["native_lanes"]["scope"]["enabled"] = False
        self.assertEqual(config_read(Path("invented"), wire(c))[0], c)
        c["native_lanes"]["b" * 36] = copy.deepcopy(opt)
        with self.assertRaisesRegex(Hold, "coverage-flag-roster"):
            config_read(Path("invented"), wire(c))
        self.assertEqual(diagnostic_reason(Hold("coverage-flag-roster")), "coverage-flag-roster")

    def test_compiled_export_keeps_uncompiled_denominator(self):
        inv = {
            "src/used.cpp": {"class": "maintained", "language": "native"},
            "src/unused.hpp": {"class": "maintained", "language": "native"},
            "src/vendor.hpp": {"class": "vendor", "language": "native"},
            "tests/test.cpp": {"class": "test", "language": "native"},
            "tools/code.py": {"class": "maintained", "language": "python"},
        }
        self.assertEqual(
            coverage_source_lists(inv, list(inv)[:1] + list(inv)[2:]),
            (["src/unused.hpp", "src/used.cpp"], ["src/used.cpp"]),
        )
        with self.assertRaisesRegex(Hold, "maintained-compiled-empty"):
            coverage_source_lists(inv, ["tests/test.cpp"])

    def test_exact_finite_cmake_runner_images(self):
        with tempfile.TemporaryDirectory() as td:
            c = config()
            options = c["native_lanes"]["linux-direct"]
            options["kind"] = "cmake"
            options["direct_targets"] = []
            options["cmake_version"] = {"20261214.36.1": "4.5.1", "20261220.41.1": "4.5.2"}
            p = self.write(Path(td), "images.json", wire(c))
            lane = config_read(p)[0]["native_lanes"]["linux-direct"]
            self.assertEqual(cmake_version(lane, {"ImageVersion": "20261214.36.1"}), "4.5.1")
            self.assertEqual(cmake_version(lane, {"ImageVersion": "20261220.41.1"}), "4.5.2")
            for env in ({}, {"ImageVersion": "20261221.1.1"}):
                with self.assertRaisesRegex(Hold, "cmake-image"):
                    cmake_version(lane, env)
            options["cmake_version"]["20261221.1.1"] = "4.5.3"
            with self.assertRaisesRegex(Hold, "cmake-version"):
                config_read(self.write(Path(td), "unsupported.json", wire(c)))

    def test_bad_flag_unknown_tool_and_noncanonical(self):
        for fault in ("flag", "tool", "canonical"):
            with self.subTest(fault=fault), tempfile.TemporaryDirectory() as td:
                c = config()
                v = c["native_lanes"]["linux-direct"]
                if fault == "flag":
                    v["direct_targets"][0]["sources"][0]["flags"] = ["-Xclang"]
                if fault == "tool":
                    v["tools"]["cc"] = "../clang"
                raw = wire(c) + (b"\n" if fault == "canonical" else b"")
                with self.assertRaises(Hold):
                    config_read(self.write(Path(td), "config.json", raw))

    def test_duplicate_keys(self):
        with self.assertRaisesRegex(Hold, "duplicate-key"):
            decode(b'{"a":1,"a":2}')

    def test_bad_path_forms(self):
        for p in (
            "../src/x.cpp",
            "src//x.cpp",
            "src/./x.cpp",
            "src/x.cpp/",
            "src/x:stream",
            "/src/x.cpp",
            "src\\x.cpp",
        ):
            with self.subTest(p=p), self.assertRaises(Hold):
                safe_name(p)

    def test_explicit_classification(self):
        c = config()
        self.assertEqual(classify("src/codec.cpp", c), ("native", "maintained"))
        self.assertEqual(classify("src/vendor/a.h", c), ("native", "vendor"))
        self.assertEqual(classify("src/model_test.cpp", c), ("native", "test"))
        self.assertEqual(classify("tools/test_fixture.py", c), ("python", "test"))
        self.assertEqual(classify("tools/tool.py", c), ("python", "maintained"))
        self.assertIsNone(classify("docs/file.md", c))
        with self.assertRaisesRegex(Hold, "unclassified-code"):
            classify("missing/lib.cpp", c)

    def test_direct_dep_closure_and_unknown(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td).resolve()
            self.write(root, "src/codec.cpp", b"// fixture\n")
            self.write(root, "src/a.hpp", b"// fixture\n")
            dep = self.write(root, "x.d", b"test.o: src/codec.cpp \\\n src/a.hpp\n")
            inv = {"src/codec.cpp": {}, "src/a.hpp": {}}
            self.assertEqual(direct_closure(dep, root, inv), ["src/codec.cpp", "src/a.hpp"])
            with self.assertRaisesRegex(Hold, "direct-dep-role"):
                direct_closure(dep, root, {"src/codec.cpp": {}})

    def test_ninja_dep_roster(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td).resolve()
            self.write(root, "a.cpp", b"// source\n")
            self.write(root, "a.hpp", b"// header\n")
            build = root / "build"
            build.mkdir()
            raw = (
                "thing.o: #deps 2, deps mtime 123 (VALID)\n    "
                + str(root / "a.cpp")
                + "\n    "
                + str(root / "a.hpp")
                + "\n"
            ).encode()
            inv = {"a.cpp": {"class": "maintained"}, "a.hpp": {"class": "maintained"}}
            self.assertEqual(dependency_closure(raw, build, root, inv, ["a.cpp"]), ["a.cpp", "a.hpp"])
            with self.assertRaisesRegex(Hold, "ninja-deps-header"):
                dependency_closure(raw.replace(b"VALID", b"STALE"), build, root, inv, ["a.cpp"])

    def test_ninja_default_transitive_input_wire(self):
        with tempfile.TemporaryDirectory() as td:
            build = Path(td).resolve() / "b"
            raw = b"../src/a.cpp\x00CMakeFiles/one.dir/a.cpp.o\x00one\x00"
            paths, evidence = ninja_default_inputs(raw, build)
            self.assertEqual(paths, {"CMakeFiles/one.dir/a.cpp.o", "one"})
            self.assertEqual(evidence, {"input_count": 3, "input_sha256": hashlib.sha256(raw).hexdigest()})
            for bad in (raw[:-1], b"one\x00one\x00", b"one\x00a\x00", b"x\ny\x00"):
                with self.assertRaisesRegex(Hold, "default-input-wire"):
                    ninja_default_inputs(bad, build)
            alias = str(build / "one").encode() + b"\x00one\x00"
            with self.assertRaisesRegex(Hold, "default-input-alias"):
                ninja_default_inputs(alias, build)

    def test_ctest_exact_build_references(self):
        with tempfile.TemporaryDirectory() as td:
            build = Path(td).resolve() / "b"
            entry = {
                "kind": "ctestInfo",
                "version": {"major": 1},
                "tests": [
                    {"name": "a", "command": ["one", str(build / "two"), "../outside"], "properties": []},
                    {
                        "name": "b",
                        "command": ["./third"],
                        "properties": [{"name": "WORKING_DIRECTORY", "value": "sub"}],
                    },
                ],
            }
            roster, refs = ctest_catalog(entry, build, [])
            self.assertEqual(roster, {"a": False, "b": False})
            self.assertEqual(refs, {"one", "two", "sub/third"})
            entry["tests"][1]["properties"][0]["value"] = "bad\npath"
            with self.assertRaisesRegex(Hold, "ctest-command-directory"):
                ctest_catalog(entry, build, [])

    def test_cmake_default_artifact_and_configured_exclusion(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td).resolve()
            build = root / "build"
            reply = build / ".cmake/api/v1/reply"
            inv = {}
            rows = []
            for target, source in (("one", "one.cpp"), ("excluded", "excluded.cpp"), ("object", "object.cpp")):
                self.write(root, source, b"// invented\n")
                inv[source] = {"class": "maintained"}
                record = {
                    "name": target,
                    "type": "OBJECT_LIBRARY" if target == "object" else "EXECUTABLE",
                    "sources": [
                        {"path": source, "compileGroupIndex": 0},
                        {"path": str(build / ("unbuilt-" + target + ".cpp")), "compileGroupIndex": 0},
                    ],
                    "compileGroups": [
                        {
                            "language": "CXX",
                            "compileCommandFragments": [{"fragment": "-fprofile-instr-generate -fcoverage-mapping"}],
                        }
                    ],
                }
                if target != "object":
                    record["artifacts"] = [{"path": target}]
                name = target + ".json"
                self.write(reply, name, wire(record))
                rows.append({"jsonFile": name})
            self.write(reply, "index-one.json", wire({"reply": {"codemodel-v2": {"jsonFile": "model.json"}}}))
            self.write(
                reply,
                "model.json",
                wire(
                    {
                        "paths": {"source": str(root), "build": str(build)},
                        "configurations": [{"name": "Release", "targets": rows}],
                    }
                ),
            )
            self.write(build, "one", b"owned-invented-binary")
            compiled, objects, targets = graph(build, inv, root, {"one"}, {"one"})
            self.assertEqual(compiled, ["one.cpp"])
            self.assertEqual(set(objects), {"one"})
            self.assertEqual(
                {tuple(row["source_roles"]): row["status"] for row in targets},
                {
                    ("one.cpp",): "default-built",
                    ("excluded.cpp",): "configured-not-default",
                    ("object.cpp",): "object-library-deps-only",
                },
            )
            with self.assertRaisesRegex(Hold, "nondefault-registered-target"):
                graph(build, inv, root, {"one"}, {"one", "excluded"})
            with self.assertRaisesRegex(Hold, "default-artifact-missing"):
                graph(build, inv, root, {"one", "excluded"}, {"one"})
            self.write(build, "excluded", b"unexpected artifact")
            with self.assertRaisesRegex(Hold, "nondefault-artifact-present"):
                graph(build, inv, root, {"one"}, {"one"})

    def test_ninja_dependency_must_be_default_built(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td).resolve()
            self.write(root, "a.cpp", b"// source\n")
            build = root / "build"
            self.write(build, "thing.o", b"owned-invented-object")
            raw = b"thing.o: #deps 1, deps mtime 123 (VALID)\n    ../a.cpp\n"
            inv = {"a.cpp": {"class": "maintained"}}
            self.assertEqual(dependency_closure(raw, build, root, inv, [], {"thing.o"}), ["a.cpp"])
            with self.assertRaisesRegex(Hold, "ninja-deps-nondefault"):
                dependency_closure(raw, build, root, inv, [], {"unknown.o"})

    def test_os_phase_typed_diagnostic_never_contains_path(self):
        error = FileNotFoundError(errno.ENOENT, "private text", "/private/path")
        self.assertEqual(os_diagnostic(error, "cmake-graph"), {"phase": "cmake-graph", "errno": "ENOENT"})
        self.assertEqual(os_diagnostic(OSError(8675309, "secret"), "junit"), {"phase": "junit", "errno": "OTHER"})
        with self.assertRaisesRegex(Hold, "response-argument"):
            os_diagnostic(error, "private-unknown")

    def test_junit_exact_and_scoped_skip(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            p = self.write(
                root,
                "result.xml",
                b'<testsuite><testcase name="one" status="run"/>'
                b'<testcase name="two" status="notrun"><skipped/></testcase></testsuite>',
            )
            self.assertEqual(junit_results(p, {"one": False, "two": True}), (["one"], ["two"]))
            with self.assertRaisesRegex(Hold, "junit-unexpected-skip"):
                junit_results(p, {"one": False, "two": False})
            with self.assertRaisesRegex(Hold, "junit-incomplete"):
                junit_results(p, {"one": False, "two": True, "three": False})

    def test_exclusive_no_overwrite(self):
        with tempfile.TemporaryDirectory() as td:
            p = Path(td) / "test"
            exclusive(p, b"only\n")
            with self.assertRaises(FileExistsError):
                exclusive(p, b"second\n")
            self.assertEqual(p.read_bytes(), b"only\n")

    def test_disabled_empty_direct_is_not_enabled(self):
        with tempfile.TemporaryDirectory() as td:
            c = copy.deepcopy(config())
            v = c["native_lanes"]["linux-direct"]
            v["enabled"] = False
            v["direct_targets"] = []
            p = self.write(Path(td), "config.json", wire(c))
            self.assertFalse(config_read(p)[0]["native_lanes"]["linux-direct"]["enabled"])
            v["enabled"] = True
            with self.assertRaises(Hold):
                config_read(self.write(Path(td), "bad.json", wire(c)))

    def test_exact_finite_diagnostics(self):
        for error, expected in (
            (Hold("stock-tool-missing"), "stock-tool-missing"),
            (Hold("git-crlf-shape"), "git-crlf-shape"),
            (Hold("DO_NOT_DISCLOSE invented path"), "hold-unclassified"),
            (Hold("secret-safe-looking"), "hold-unclassified"),
            (OSError("invented secret"), "stdlib-os"),
            (ValueError("invented secret"), "stdlib-value"),
            (subprocess.TimeoutExpired("invented command", 1), "stdlib-timeout"),
        ):
            self.assertEqual(diagnostic_reason(error), expected)

    def test_stock_semver_no_banner_output(self):
        self.assertEqual(observed_version(b"Ubuntu clang version 22.1.2\nOther text"), "22.1.2")
        self.assertEqual(observed_version(b"LLVM version 22.1.2\nLLVM version 22.1.2"), "22.1.2")
        self.assertIsNone(observed_version(b"clang version 22.1.2\nother version 22.1.1"))
        self.assertIsNone(observed_version(b"clang version 9999.1.2"))
        self.assertEqual(observed_version(b"1.13.2\n", ninja=True), "1.13.2")
        self.assertIsNone(observed_version(b"1.13.2 secret", ninja=True))

    def test_cached_git_attribute_exact_roster(self):
        names = ["src/one.cpp", "src/two.hpp"]
        raw = (
            b"src/one.cpp\x00text\x00auto\x00src/one.cpp\x00eol\x00crlf\x00"
            b"src/two.hpp\x00text\x00set\x00src/two.hpp\x00eol\x00lf\x00"
        )
        self.assertEqual(
            parse_attributes(raw, names),
            {"src/one.cpp": {"text": "auto", "eol": "crlf"}, "src/two.hpp": {"text": "set", "eol": "lf"}},
        )
        for bad in (
            raw[:-1],
            raw + raw,
            raw.replace(b"src/one.cpp", b"src/bad.cpp", 1),
            raw.replace(b"text", b"filter", 1),
            raw.replace(b"auto", b"foreign", 1),
            raw.replace(b"crlf", b"foreign", 1),
        ):
            with self.assertRaises(Hold):
                parse_attributes(bad, names)

    def test_current_native_sha1_inventory_and_refusals(self):
        root = Path("invented")
        name = "src/codec.cpp"
        body = b"int x;\n"
        head = "1" * 40
        self.assertEqual(len(body), 7)
        self.assertEqual(
            hashlib.sha256(body).hexdigest(), "7c725f30854a46033dd94f728ac6b08caf10845993cd3ed48e40079cdb0a76a6"
        )
        native = "6d1a0d47b7f73eacb962f3711df06b21ed11f7ca"
        attrs = {name: {"text": "auto", "eol": "lf"}}
        role = f"100644 {native} 0\t{name}\x00".encode("ascii")
        module = "flitz_coverage_produce."
        for repo in ("FlitzZip", "FlitzFS", "FlitzRAM"):
            cfg = config()
            cfg["repo"] = repo
            with (
                self.subTest(repo=repo),
                mock.patch(module + "tool", return_value="git"),
                mock.patch(module + "command_capture", side_effect=[b"sha1\n", head.encode() + b"\n", role]) as capture,
                mock.patch(module + "git_attributes", return_value=attrs) as git_attrs,
                mock.patch(module + "inside", return_value=root / name),
                mock.patch(module + "immutable_file", return_value=body) as opened,
            ):
                exact, inventory = source_inventory(root, cfg, {"GITHUB_SHA": head})
                self.assertEqual(exact, head)
                self.assertEqual(set(inventory), {name})
                self.assertEqual(inventory[name]["git"], native)
                self.assertEqual(inventory[name]["sha256"], hashlib.sha256(body).hexdigest())
                self.assertEqual(inventory[name]["native_sha256"], hashlib.sha256(body).hexdigest())
                self.assertEqual(inventory[name]["normalization"], "raw")
                self.assertEqual(capture.call_count, 3)
                git_attrs.assert_called_once()
                opened.assert_called_once()
            for responses, requested, reason, calls in (
                ([b"sha256\n"], "1" * 64, "git-format", 1),
                ([b"unknown\n"], head, "git-format", 1),
                ([b"sha1\n", b"1" * 64 + b"\n"], "1" * 64, "commit-bind", 2),
                ([b"sha1\n", head.encode() + b"\n"], "2" * 40, "commit-bind", 2),
                (
                    [b"sha1\n", head.encode() + b"\n", role.replace(native.encode(), b"2" * 64)],
                    head,
                    "git-index-stage",
                    3,
                ),
            ):
                with (
                    self.subTest(repo=repo, reason=reason, calls=calls),
                    mock.patch(module + "tool", return_value="git"),
                    mock.patch(module + "command_capture", side_effect=responses) as capture,
                    mock.patch(module + "git_attributes") as git_attrs,
                    mock.patch(module + "immutable_file") as opened,
                ):
                    with self.assertRaisesRegex(Hold, reason):
                        source_inventory(root, cfg, {"GITHUB_SHA": requested})
                    self.assertEqual(capture.call_count, calls)
                    git_attrs.assert_not_called()
                    opened.assert_not_called()

    def test_current_native_sha1_config_before_body(self):
        root = Path("invented")
        name = "tools/ci/flitz_coverage_config.json"
        body = wire(config())
        self.assertEqual(len(body), 1026)
        self.assertEqual(
            hashlib.sha256(body).hexdigest(), "a74d3fa138bcb8064afbe98addfb5a7a8d7555207adf90c1be57d8d40798c04c"
        )
        native = "c36622e1729a49555ff649c771e76f79d7d51955"
        role = f"100644 {native} 0\t{name}\x00".encode("ascii")
        attrs = {name: {"text": "auto", "eol": "lf"}}
        module = "flitz_coverage_produce."
        with (
            mock.patch(module + "tool", return_value="git"),
            mock.patch(module + "command_capture", side_effect=[b"sha1\n", role]),
            mock.patch(module + "git_attributes", return_value=attrs),
            mock.patch(module + "inside", return_value=root / name),
            mock.patch(module + "immutable_file", return_value=body),
        ):
            self.assertEqual(tracked_config(root, name, {}), body)
        for responses, reason, calls in (
            ([b"sha256\n"], "git-format", 1),
            ([b"sha1\n", role.replace(native.encode(), b"2" * 64)], "config-git-role", 2),
        ):
            with (
                self.subTest(reason=reason),
                mock.patch(module + "tool", return_value="git"),
                mock.patch(module + "command_capture", side_effect=responses) as capture,
                mock.patch(module + "git_attributes") as git_attrs,
                mock.patch(module + "immutable_file") as opened,
            ):
                with self.assertRaisesRegex(Hold, reason):
                    tracked_config(root, name, {})
                self.assertEqual(capture.call_count, calls)
                git_attrs.assert_not_called()
                opened.assert_not_called()

    def test_explicit_crlf_native_and_physical_evidence(self):
        canonical = b"line 1\nline 2\n"
        physical = canonical.replace(b"\n", b"\r\n")
        attrs = {"text": "auto", "eol": "crlf"}
        for fmt in ("sha1", "sha256"):
            native = hashlib.new(fmt, b"blob 14\x00" + canonical, usedforsecurity=False).hexdigest()
            value, evidence = tracked_body(physical, native, fmt, attrs)
            self.assertEqual(value, canonical)
            self.assertEqual(
                evidence,
                {
                    "git_attributes": attrs,
                    "normalization": "explicit-crlf",
                    "native_bytes": len(canonical),
                    "native_sha256": hashlib.sha256(canonical).hexdigest(),
                },
            )
            self.assertEqual(tracked_body(canonical, native, fmt, attrs)[1]["normalization"], "raw")
            for body, attributes in (
                (physical, {"text": "unspecified", "eol": "crlf"}),
                (physical, {"text": "unset", "eol": "crlf"}),
                (physical, {"text": "auto", "eol": "lf"}),
                (b"line 1\r\nline 2\n", attrs),
                (b"line 1\r\nline 2\r", attrs),
                (b"line 1\r\nline 2\x00\r\n", attrs),
                (physical + b"changed", attrs),
            ):
                with self.assertRaises(Hold):
                    tracked_body(body, native, fmt, attributes)

    def test_export_diagnostic_closed_scalar_categories(self):
        raw = (
            b"warning: 7 functions have mismatched data\n"
            b"warning: /private/object: profile data may be out of date - object is newer\n"
            b"warning: /private/source: Source file doesn't exist, proceeded by ignoring it.\n"
            b"warning: /private Other warning\n"
            b"error: /private Other error\n"
            b"arbitrary /private body\n"
            b"warning: 4294967296 functions have mismatched data\n"
            b"warning: 2 functions have mismatched data"
        )
        result = export_diagnostic(raw, "coverage.raw")
        self.assertEqual(result["phase"], "measured")
        self.assertEqual(result["bytes"], len(raw))
        self.assertEqual(result["sha256"], hashlib.sha256(raw).hexdigest())
        self.assertEqual((result["lines"], result["classified_lines"], result["unclassified_tail_lines"]), (8, 8, 0))
        self.assertEqual(result["first_category"], "mismatched-functions")
        self.assertEqual(result["mismatched_functions_in_classified_rows"], 9)
        self.assertEqual(
            result["categories"],
            {
                "mismatched-functions": 2,
                "profile-stale": 1,
                "source-missing": 1,
                "other-warning": 2,
                "other-error": 1,
                "unclassified": 1,
            },
        )
        self.assertNotIn(b"/private", wire(result))
        empty = export_diagnostic(b"", "empty")
        self.assertEqual((empty["phase"], empty["lines"], empty["first_category"]), ("empty", 0, None))
        overflow = export_diagnostic(b"warning: unknown\n" * 300, "empty")
        self.assertEqual(
            (overflow["lines"], overflow["classified_lines"], overflow["unclassified_tail_lines"]), (300, 256, 44)
        )
        self.assertEqual(overflow["categories"]["other-warning"], 256)

    def test_tracked_compiler_diagnostic_public_locations_only(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp).resolve()
            source = b"int public_name;\nint next_name;\n"
            role = "src/owned.cpp"
            (root / "src").mkdir()
            (root / role).write_bytes(source)
            inventory = {
                role: {
                    "class": "maintained",
                    "language": "native",
                    "lines": 2,
                    "bytes": len(source),
                    "sha256": hashlib.sha256(source).hexdigest(),
                }
            }
            prefix = root.as_posix().encode("ascii") + b"/"
            raw = (
                prefix + b"src/owned.cpp:1:5: error: use of undeclared identifier 'public_name'\n"
                b"src/owned.cpp:2:1: error: no matching function for call to 'external_secret'\n"
                b"./src/owned.cpp:1:1: error: implicit conversion changes signedness [-Werror,-Wsign-conversion]\n"
                b"/private/not-tracked.cpp:1:1: error: external_secret\n"
                b"src/../src/owned.cpp:1:1: error: external_secret\n"
                b"src/owned.cpp:3:1: error: external_secret\n"
                b"src/owned.cpp:1:9000: error: external_secret\n"
                b"src/owned.cpp:1:2: error: arbitrary private /tmp/external_secret\n"
                b"src/owned.cpp:1:2: note: external_secret\n"
            )
            result = tracked_compiler_diagnostic(raw, root, inventory)
            self.assertEqual(
                (result["potential_error_rows"], result["unbound_rows"], result["omitted_rows"]), (8, 4, 0)
            )
            rows = result["locations"]
            self.assertEqual([row["path"] for row in rows], [role] * 4)
            self.assertEqual(
                [row["category"] for row in rows],
                ["undeclared-identifier", "no-matching-call", "implicit-conversion", "other-compiler-error"],
            )
            self.assertEqual(rows[0]["public_source_symbol"], "public_name")
            self.assertIsNone(rows[1]["public_source_symbol"])
            self.assertEqual(rows[2]["warning_option"], "-Werror,-Wsign-conversion")
            self.assertNotIn(b"external_secret", wire(result))
            self.assertNotIn(prefix, wire(result))
            self.assertNotIn(b"/private", wire(result))
            self.assertNotIn(b"/tmp", wire(result))
            bounded = tracked_compiler_diagnostic(
                b"src/owned.cpp:1:1: error: expected expression\n" * 20, root, inventory
            )
            self.assertEqual((len(bounded["locations"]), bounded["omitted_rows"]), (16, 4))
            (root / role).write_bytes(source + b"x")
            changed = tracked_compiler_diagnostic(raw, root, inventory)
            self.assertEqual(changed["locations"], [])
            self.assertEqual(changed["unbound_rows"], 8)

    def test_tracked_compiler_warning_options_and_unread_roles_stay_closed(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp).resolve()
            source = b"int public_name;\n"
            role = "owned.cpp"
            (root / role).write_bytes(source)
            inventory = {
                role: {
                    "class": "maintained",
                    "language": "native",
                    "lines": 1,
                    "bytes": len(source),
                    "sha256": hashlib.sha256(source).hexdigest(),
                },
                "vendor.cpp": {"class": "vendor", "language": "native", "lines": None},
                "generated.cpp": {"class": "generated", "language": "native", "lines": None},
                "invalid.cpp": {"class": "test", "language": "native", "lines": None},
            }
            unknown = b"implicit conversion [-Wprivate-secret]"
            raw = (
                b"owned.cpp:1:1: error: " + unknown + b"\n"
                b"owned.cpp:1:1: error: implicit conversion [-Werror,-Wsign-conversion]\n"
                b"vendor.cpp:1:1: error: external body\n"
                b"generated.cpp:1:1: error: external body\n"
                b"invalid.cpp:1:1: error: external body\n"
            )
            result = tracked_compiler_diagnostic(raw, root, inventory)
            self.assertEqual((result["potential_error_rows"], result["unbound_rows"]), (5, 3))
            self.assertEqual(len(result["locations"]), 2)
            self.assertIsNone(result["locations"][0]["warning_option"])
            self.assertEqual(result["locations"][0]["message_sha256"], hashlib.sha256(unknown).hexdigest())
            self.assertEqual(result["locations"][1]["warning_option"], "-Werror,-Wsign-conversion")
            self.assertNotIn(b"private-secret", wire(result))
            self.assertNotIn(b"external body", wire(result))

    def test_child_diagnostic_finite_categories_no_body(self):
        raw = (
            b"CMake Error at /private/file:1\n"
            b"ninja: build stopped: subcommand failed.\n"
            b"/private/header: fatal error: missing file not found\n"
            b"/private/file: fatal error: generic\n"
            b"/private/link: undefined reference\n"
            b"/private/file: error: generic\n"
            b"Some tests failed\n"
            b"arbitrary /private body\n"
        )
        result = child_diagnostic(raw)
        self.assertEqual(result["lines"], 8)
        self.assertEqual(result["sha256"], hashlib.sha256(raw).hexdigest())
        self.assertEqual(result["first_category"], "cmake-error")
        self.assertEqual(set(result["categories"].values()), {1})
        self.assertNotIn(b"/private", wire(result))
        overflow = child_diagnostic(b"unknown\n" * 300)
        self.assertEqual(
            (overflow["lines"], overflow["classified_lines"], overflow["unclassified_tail_lines"]), (300, 256, 44)
        )

    def test_exact_elf_gnu_build_id_and_held_file(self):
        value = bytes(range(1, 21))
        note = struct.pack("<III", 4, len(value), 3) + b"GNU\0" + value
        ident = b"\x7fELF\x02\x01\x01" + bytes(9)
        header = struct.pack("<16sHHIQQQIHHHHHH", ident, 3, 62, 1, 0, 64, 0, 0, 64, 56, 1, 0, 0, 0)

        def fixture(notes, align=4, offset=120):
            phdr = struct.pack("<IIQQQQQQ", 4, 4, offset, 0, 0, len(notes), len(notes), align)
            return header + phdr + notes

        def parse(raw):
            return elf_gnu_build_id(lambda at, n: raw[at : at + n], len(raw))

        data = fixture(note)
        self.assertEqual(parse(data), value.hex())
        other = struct.pack("<III", 4, 4, 1) + b"GNU\0" + b"abcd"
        self.assertEqual(parse(fixture(other + note)), value.hex())
        aligned_other = struct.pack("<III", 6, 3, 1) + b"OTHER\0" + bytes(6) + b"abc" + bytes(5)
        self.assertEqual(parse(fixture(aligned_other + note + bytes(4), align=8)), value.hex())
        for raw, reason in (
            (data[:5], "elf-build-id-shape"),
            (data[:-1], "elf-build-id-shape"),
            (data[:4] + b"\x01" + data[5:], "elf-build-id-shape"),
            (data[:18] + b"\x03\x00" + data[20:], "elf-build-id-shape"),
            (fixture(note + note), "elf-build-id-count"),
            (fixture(other), "elf-build-id-count"),
            (fixture(note[:-20] + bytes(20)), "elf-build-id-value"),
            (fixture(note[:-1]), "elf-build-id-shape"),
            (fixture(note, align=8), "elf-build-id-shape"),
            (fixture(note, offset=112), "elf-build-id-shape"),
            (fixture(note, offset=119), "elf-build-id-shape"),
        ):
            with self.subTest(reason=reason, size=len(raw)), self.assertRaisesRegex(Hold, reason):
                parse(raw)
        with tempfile.TemporaryDirectory() as td:
            path = self.write(Path(td), "synthetic.elf", data)
            pin = {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()}
            self.assertEqual(held_elf_build_id(path, pin), value.hex())
            with self.assertRaisesRegex(Hold, "elf-build-id-changed"):
                held_elf_build_id(path, {**pin, "sha256": "0" * 64})
            alias = path.with_name("alias")
            alias.symlink_to(path)
            with self.assertRaisesRegex(Hold, "elf-build-id-shape"):
                held_elf_build_id(alias, pin)

    def test_profdata_exact_single_binary_id_wire(self):
        identity = "12" * 20
        raw = (
            b"Instrumentation level: Front-end\n"
            b"Total functions: 2\n"
            b"Maximum function count: 3\n"
            b"Maximum internal block count: 1\n"
            b"Total number of blocks: 12\n"
            b"Total count: 8\n"
            b"Binary IDs: \n" + identity.encode() + b"\n"
        )
        self.assertEqual(profdata_single_binary_id(raw), identity)
        for changed in (
            raw[:-41],
            raw + identity.encode() + b"\n",
            raw.replace(identity.encode(), b"A" * 40),
            raw.replace(identity.encode(), b"0" * 40),
            raw.replace(b" functions: 2", b" functions: 02"),
            raw.replace(b" functions: 2", b" functions: 18446744073709551616"),
            raw.replace(b"Front-end", b"IR"),
            raw.replace(b"\n", b"\r\n"),
            raw[:-1],
        ):
            with self.subTest(size=len(changed)), self.assertRaisesRegex(Hold, "profile-id-wire"):
                profdata_single_binary_id(changed)

    def test_exact_binary_profile_partition_no_silent_missing_or_merge(self):
        a_id, b_id = "12" * 20, "34" * 20
        a = {"path": "bin/a", "bytes": 100, "sha256": "a" * 64, "binary_id": a_id}
        b = {"path": "bin/b", "bytes": 200, "sha256": "b" * 64, "binary_id": b_id}

        def profile(binary_id, pid):
            return {"path": f"{binary_id}-9_0-{pid}.profraw", "bytes": 60, "sha256": "c" * 64, "binary_id": binary_id}

        one, two, three = profile(a_id, 1), profile(a_id, 2), profile(b_id, 3)
        rows = binary_profile_partition([b, a], [three, two, one], ["bin/a", "bin/b"])
        self.assertEqual(
            rows, [{"executable": a, "raw_profiles": [one, two]}, {"executable": b, "raw_profiles": [three]}]
        )
        self.assertEqual(binary_profile_partition([a, b], [one], ["bin/a"])[1]["raw_profiles"], [])
        for executables, profiles, expected, reason in (
            ([a, b], [one], ["bin/a", "bin/b"], "profile-id-missing"),
            ([a] * 129, [one], ["bin/a"], "profile-id-roster"),
            ([a, b], [one, one], ["bin/a"], "profile-id-roster"),
            ([a, {**b, "binary_id": a_id}], [one], ["bin/a"], "profile-id-roster"),
            ([a, b], [{**one, "binary_id": b_id}], ["bin/a"], "profile-id-roster"),
            ([a, b], [profile("56" * 20, 1)], ["bin/a"], "profile-id-roster"),
            ([a, b], [profile(a_id, 0)], ["bin/a"], "profile-id-name"),
            ([a, b], [one], ["bin/z"], "profile-id-roster"),
        ):
            with self.subTest(reason=reason), self.assertRaisesRegex(Hold, reason):
                binary_profile_partition(executables, profiles, expected)

    def test_exact_group_artifact_pin_and_preserved_identity(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            path = self.write(root, "invented.profraw", b"owned-group-profile\n")
            expected = [
                20,
                "39ae21289ff2f9fb84e639a4d5f021c842dc4a533a8874049ba68372ca7cbbca",
                "fb5538446c0aa839b9d75b8433c369ec61c5fcd8",
                "c4e62ddffb96f8e391962548b3c4237fcebb256f786083c108b0e4d97c8a4621",
            ]
            self.assertEqual(held_artifact_pin4(path, 64), expected)
            with self.assertRaisesRegex(Hold, "group-artifact-shape"):
                held_artifact_pin4(path, 64, expected_identity=(0,) * 7)
            empty = self.write(root, "empty.lcov", b"")
            self.assertEqual(
                held_artifact_pin4(empty, 0, minimum=0),
                [
                    0,
                    "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
                    "e69de29bb2d1d6434b8b29ae775ad8c2e48c5391",
                    "473a0f4c3be8a93681a267e3b1e9a7dcda1185436fe141f7749120a303721813",
                ],
            )
            with self.assertRaisesRegex(Hold, "group-artifact-shape"):
                held_artifact_pin4(empty, 64)
            alias = root / "alias"
            alias.symlink_to(path)
            with self.assertRaisesRegex(Hold, "group-artifact-shape"):
                held_artifact_pin4(alias, 64)

    def test_exact_default_executable_group_roster_and_unadmitted_shared(self):
        a = {"type": "EXECUTABLE", "artifacts": ["bin/a"]}
        b = {"type": "EXECUTABLE", "artifacts": ["bin/b"]}
        c = {"type": "STATIC_LIBRARY", "artifacts": ["lib/core.a"]}
        d = {"type": "EXECUTABLE", "artifacts": ["bin/nondefault"]}
        objects = {"bin/a": {}, "bin/b": {}, "lib/core.a": {}}
        self.assertEqual(group_executable_roles([d, b, c, a], objects), ["bin/a", "bin/b"])
        for rows, reason in (
            ([a, b, {**c, "type": "SHARED_LIBRARY"}], "group-object-kind"),
            ([a, b, {**c, "type": "MODULE_LIBRARY"}], "group-object-kind"),
            ([a, b], "group-object-roster"),
            ([a, b, c, a], "group-object-roster"),
            ([a, b, {**c, "artifacts": ["lib/core.a", "lib/extra.a"]}], "group-object-kind"),
        ):
            with self.subTest(reason=reason), self.assertRaisesRegex(Hold, reason):
                group_executable_roles(rows, objects)

    def test_group_export_diagnostic_uses_closed_existing_labels(self):
        raw = b"warning: 7 functions have mismatched data\n"
        for phase, label in (("export-empty", "empty"), ("export-measured", "coverage.raw")):
            with self.subTest(phase=phase):
                expected = export_diagnostic(raw, label)
                actual = group_export_diagnostic(raw, phase)
                self.assertEqual(actual, expected)
                self.assertEqual(actual["mismatched_functions_in_classified_rows"], 7)
                self.assertEqual(actual["categories"]["mismatched-functions"], 1)
        for phase in ("measured", "coverage.raw", "export", ""):
            with self.subTest(phase=phase), self.assertRaisesRegex(Hold, "response-argument"):
                group_export_diagnostic(raw, phase)

    def test_exact_group_lcov_projection_and_explicit_empty_mapping(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td).resolve()
            source = self.write(root, "src/owned.cpp", b"int x;\n")
            absolute = b"SF:" + os.fsencode(source) + b"\nDA:1,0\nLF:1\nLH:0\nend_of_record\n"
            normalized = b"SF:src/owned.cpp\nDA:1,0\nLF:1\nLH:0\nend_of_record\n"
            self.assertEqual(group_project_lcov(absolute, root, ["src/owned.cpp"]), normalized)
            self.assertEqual(group_project_lcov(normalized, root, ["src/owned.cpp"]), normalized)
            self.assertEqual(group_project_lcov(b"", root, ["src/owned.cpp"]), b"")
            with self.assertRaisesRegex(Hold, "lcov-unbound-source"):
                group_project_lcov(normalized.replace(b"owned.cpp", b"foreign.cpp"), root, ["src/owned.cpp"])
            for changed in (normalized[:-1], normalized.replace(b"\n", b"\r\n"), normalized + b"\0\n"):
                with self.assertRaisesRegex(Hold, "lcov-lines"):
                    group_project_lcov(changed, root, ["src/owned.cpp"])

    def native_fixture(self, root):
        kinds = {
            "src/owned.cpp": "maintained",
            "src/not-compiled.cpp": "maintained",
            "tests/only.cpp": "test",
            "src/vendor/dep.hpp": "vendor",
            "src/generated/table.hpp": "generated",
            "README.md": "suffix-exempt",
        }
        inventory = {}
        rows = []
        for i, (path, role) in enumerate(sorted(kinds.items())):
            language = None if role == "suffix-exempt" else "native"
            git = str(i + 1) * 40
            body = b"int x;\n"
            self.write(root, path, body)
            rows.append({"path": path, "mode": "100644", "git": git, "language": language, "class": role})
            if language:
                inventory[path] = {
                    "path": path,
                    "git": git,
                    "language": language,
                    "class": role,
                    "sha256": hashlib.sha256(body).hexdigest() if role in ("maintained", "test") else None,
                }
        universe = {"rows": rows, "all_tracked_head_index_exact": True}
        authority = group_source_authority(root, universe, inventory, ["src/owned.cpp"])
        return universe, inventory, authority

    def native_summary_fixture(self, filenames, hit=0, count=2):
        metrics = {}
        for kind in ("lines", "branches", "functions", "instantiations", "regions", "mcdc"):
            metrics[kind] = {"count": count, "covered": hit, "percent": 100 * hit / count}
            if kind in ("regions", "branches", "mcdc"):
                metrics[kind]["notcovered"] = count - hit
        total = copy.deepcopy(metrics)
        for row in total.values():
            for key in ("count", "covered", "notcovered"):
                if key in row:
                    row[key] *= len(filenames)
        return {
            "version": "3.1.0",
            "type": "llvm.coverage.json.export",
            "data": [
                {
                    "files": [{"filename": name, "summary": copy.deepcopy(metrics)} for name in sorted(filenames)],
                    "totals": total,
                }
            ],
        }

    def test_group_native_summary_strict_wire_and_all_six_native_metrics(self):
        fixture = self.native_summary_fixture(["src/owned.cpp"])
        records, totals = group_native_summary(wire(fixture))
        self.assertEqual(len(totals), 6)
        self.assertEqual(records["src/owned.cpp"], totals)
        self.assertEqual(totals["lines"], [2, 0])
        for bad in (
            {**fixture, "version": "4.0.0"},
            {**fixture, "type": "other"},
            {**fixture, "data": []},
        ):
            with self.assertRaises(Hold):
                group_native_summary(wire(bad))
        for key, value in (("count", True), ("count", -1), ("covered", 3), ("notcovered", 0), ("percent", 101)):
            bad = copy.deepcopy(fixture)
            bad["data"][0]["files"][0]["summary"]["branches"][key] = value
            with self.assertRaises(Hold):
                group_native_summary(wire(bad))
        bad = copy.deepcopy(fixture)
        bad["data"][0]["files"] *= 2
        with self.assertRaisesRegex(Hold, "group-native-summary-wire"):
            group_native_summary(wire(bad))

    def test_group_native_partition_explicit_classes_and_test_only_group(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td).resolve()
            _, _, authority = self.native_fixture(root)
            filenames = [
                str(root / p)
                for p in ("src/owned.cpp", "tests/only.cpp", "src/vendor/dep.hpp", "src/generated/table.hpp")
            ]
            with mock.patch("builtins.print") as output:
                part, mapped = group_native_partition(
                    wire(self.native_summary_fixture(filenames)),
                    wire(self.native_summary_fixture(filenames, 1)),
                    root,
                    authority,
                    0,
                )
                self.assertEqual(mapped, ["src/owned.cpp"])
                self.assertEqual({row["class"] for row in part}, {"maintained", "test", "vendor", "generated"})
                self.assertEqual(part[0]["empty"]["branches"], [2, 0])
                self.assertEqual(len(output.call_args_list), 1)
            only = ["tests/only.cpp"]
            with mock.patch("builtins.print"):
                part, mapped = group_native_partition(
                    wire(self.native_summary_fixture(only)),
                    wire(self.native_summary_fixture(only, 2)),
                    root,
                    authority,
                    1,
                )
            self.assertEqual(mapped, [])
            self.assertEqual(part[0]["class"], "test")
            self.assertEqual(group_lcov_projection(b"", root, mapped), b"")
            with self.assertRaisesRegex(Hold, "group-native-lcov-roster"):
                group_lcov_projection(b"SF:tests/only.cpp\nend_of_record\n", root, mapped)

    def test_group_native_partition_pairs_and_refuses_unbound_without_secret(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td).resolve()
            _, _, authority = self.native_fixture(root)
            owned = ["src/owned.cpp"]
            good = wire(self.native_summary_fixture(owned))
            with mock.patch("builtins.print"):
                for bad in (
                    wire(self.native_summary_fixture(["tests/only.cpp"], 1)),
                    wire(self.native_summary_fixture(owned, 1, 3)),
                ):
                    with self.assertRaisesRegex(Hold, "group-native-summary-pair"):
                        group_native_partition(good, bad, root, authority, 0)
                with self.assertRaisesRegex(Hold, "group-native-summary-pair"):
                    group_native_partition(wire(self.native_summary_fixture(owned, 1)), good, root, authority, 0)
            for spelling, reason in (
                ("/unknown/private-secret.cpp", "outside-checkout"),
                ("untracked-secret.cpp", "unknown-relative"),
                (str(root / "unknown-private-secret.cpp"), "unknown-checkout"),
                ("src/./owned.cpp", "unadmitted-spelling"),
                ("src/not-compiled.cpp", "maintained-uncompiled"),
                ("README.md", "tracked-unadmitted-class"),
                (str(root / "src/owned.cpp"), "duplicate-tracked-alias"),
            ):
                fixture = wire(self.native_summary_fixture(owned + [spelling]))
                with mock.patch("builtins.print") as output:
                    with self.assertRaisesRegex(Hold, "group-native-source-unbound"):
                        group_native_partition(fixture, fixture, root, authority, 0)
                    message = output.call_args.args[0]
                    self.assertIn(reason, message)
                    self.assertNotIn("private-secret", message)
                    self.assertNotIn("untracked-secret", message)
                    self.assertNotIn(str(root), message)

    def test_group_native_authority_and_exact_lcov_roster(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td).resolve()
            universe, inventory, authority = self.native_fixture(root)
            for changed in (
                {**universe, "all_tracked_head_index_exact": False},
                {**universe, "rows": universe["rows"][:-1]},
                {**universe, "rows": universe["rows"] + [universe["rows"][0]]},
            ):
                with self.assertRaises(Hold):
                    group_source_authority(root, changed, inventory, ["src/owned.cpp"])
            self.assertTrue(authority[0]["src/owned.cpp"]["git"])
            mapped = ["src/owned.cpp"]
            raw = b"SF:" + os.fsencode(root / mapped[0]) + b"\nDA:1,0\nLF:1\nLH:0\nend_of_record\n"
            self.assertEqual(group_lcov_projection(raw, root, mapped), group_project_lcov(raw, root, mapped))
            with self.assertRaisesRegex(Hold, "group-native-lcov-roster"):
                group_lcov_projection(b"", root, mapped)
            with self.assertRaisesRegex(Hold, "lcov-unbound-source"):
                group_lcov_projection(raw.replace(b"owned.cpp", b"not-compiled.cpp"), root, mapped)


if __name__ == "__main__":
    unittest.main()
