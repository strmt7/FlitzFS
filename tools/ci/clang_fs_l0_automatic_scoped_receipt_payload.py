# Fixed read-only source gate plus local producer receipt only. This step does not upload.
import contextlib
import hashlib
import io
import json
import os
from pathlib import Path
import re
import stat
import sys
import types
import unittest

try:
    assert sys.version_info[:3] == (3, 15, 3)
    assert sys.flags.isolated and sys.flags.no_site and sys.flags.dont_write_bytecode
    assert not sys.flags.optimize and sys.platform == "linux" and os.geteuid() != 0
    env = os.environ
    assert env["GITHUB_REPOSITORY"] == "strmt7/FlitzFS" and env["GITHUB_REF"] == "refs/heads/main"
    assert env["GITHUB_EVENT_NAME"] == "push" and env["GITHUB_JOB"] == "calibration"
    assert env["GITHUB_ACTOR"] == env["GITHUB_TRIGGERING_ACTOR"] == "strmt7"
    assert env["GITHUB_RUN_ATTEMPT"] == "1" and env["RUNNER_ENVIRONMENT"] == "github-hosted"
    assert env["RUNNER_OS"] == "Linux" and env["RUNNER_ARCH"] == "X64"
    assert env["FLITZ_L0_PUBLIC"] == "public:false" and env["FLITZ_ANALYSIS_SELECTION"] == "pilot"
    assert env["FLITZ_AUTOMATIC_SCOPED_SARIF"] == "FS_CONFIGURED_PILOT_R1"
    assert env["GITHUB_WORKFLOW_REF"] == "strmt7/FlitzFS/.github/workflows/clang-fs-l0-configuration.yml@refs/heads/main"
    head, before, run = env["GITHUB_SHA"], env["FLITZ_AUTO_EXPECTED_BEFORE"], env["GITHUB_RUN_ID"]
    assert head == env["EXPECTED_HEAD"] == env["GITHUB_WORKFLOW_SHA"]
    assert re.fullmatch(r"[a-f0-9]{40}", head) and head != "0" * 40
    assert re.fullmatch(r"[a-f0-9]{40}", before) and before not in (head, "0" * 40)
    assert re.fullmatch(r"[0-9]{1,32}", run)
    assert not {"GH_TOKEN", "GITHUB_TOKEN"}.intersection(env) and not any(k.startswith("CODEQL_") for k in env)
    workspace, temp = Path(env["GITHUB_WORKSPACE"]), Path(env["RUNNER_TEMP"])
    assert workspace.is_absolute() and workspace.resolve(strict=True) == workspace == Path.cwd()
    assert temp.is_absolute() and temp.resolve(strict=True) == temp
    assert not workspace.is_relative_to(temp) and not temp.is_relative_to(workspace)
    assert not os.path.lexists(temp / "pr-diff-range.json")
except (AssertionError, KeyError, OSError, ValueError, TypeError) as error:
    print("FLITZ_FS_AUTOMATIC_SCOPED_SARIF_HOLD phase=START class=" + type(error).__name__ +
          " upload=NO repository_coverage=UNASSESSED", flush=True)
    raise SystemExit(78) from None
roles = {
    "tools/ci/clang_compile_admission.py": (11788, "dccbdfd5c37eb2b3ca9ae062a798a017219dbe01067303c1e2656a297a17e2cb", "10e082bd755db89074fbd677b1b3474d1a236fe7"),
    "tools/ci/clang_fs_l0_analyzer.py": (78110, "6c65817699e97f17c8efb91ff29358b4176f4bb41cca51eacab936c1ccb27e2e", "46ad5ba047950de2967caddc6c8019881a95a2f9"),
    "tools/ci/clang_fs_l0_configure.py": (37901, "54a6992406f874c110a417899d12d957549ad5be672d051bae63c578ceeb7701", "bd9b51057793885fd8aef0481ac2db5fd176f3e1"),
    "tools/ci/clang_fs_l0_material.py": (127009, "4c2c16db9c2ab9e6e9f73eb4be992280875ea3cc6b1e07d38bcdf861da21f4f2", "b72fae69712602c15317e9976584e3b4a13120af"),
    "tools/ci/clang_fs_l0_material_current.py": (32379, "c4f03ed05492693f6cb95de75dcb06adfdd8bcb9afb0f7874c5318687ea31b5a", "c49bb73e2cf0e817519be5cee64fa50c8f1d8cbe"),
    "tools/ci/clang_fs_l0_material_enrollment.json": (122960, "3863acdd43a921caf09f9fe3a96560e684b44a1f83dec1cf6e20b10a57c72636", "2211cdd3436ae8bbf29b1215489e7493d0876507"),
    "tools/ci/clang_fs_l0_policy.json": (166483, "d9230cab8b266e14527cdfff834a12f35111d67600b41ac394e8748ee86455d2", "711d4e009cdea099344804d8d41197379fa8086d"),
    "tools/ci/clang_fs_l0_profile.py": (166699, "8dda5d17f47c38615200da2411742ae0fdf41339bb511204c6b1e96f75500765", "e6ac3903aedd03f2663e89851d0735f793f41ba3"),
    "tools/ci/clang_known_calibration.py": (47348, "90d8217fe7eb42045b160b93820f4f8fc3dc60cbb495fa48a166a2f69ee02dc8", "b298e65d65520118a0f53b8cae1d6c8e9b856996"),
    "tools/ci/clang_l0_dependency_report.py": (15434, "9f24b16653b256d1b4f3b42c7bb5bdddd8dc40d433226f44a798b0c8789e6063", "3e8b4be2bd72e431fefbd2da51e3cf7e38050118"),
    "tools/ci/clang_public_push_gate.py": (57966, "ccdfbe0d2357b4528c43a341223b43043c84ff048ea2e8498061d5b057dd9274", "a055d9ff1ab5cdee1661c1f0b84aa42182a60c45"),
    "tools/ci/clang_public_push_route.py": (18676, "9adc5f39da8d8b7e91dcdfdf915810bb220eff6dc4bb61ca45f40515f51ded96", "38a995579fee50d4bc1ef2ccb1c4d855f8c49ae3"),
    "tools/ci/clang_public_push_route_policy.json": (247768, "962302036bd514f7485bd45b9cd41e37ac5be4f4224403da8393039d052eba30", "0b26f4ed3fec55e9913a0ded4f69e34c52551fd9"),
    "tools/ci/clang_sarif_observation.py": (9569, "b1be943f135e60fee3916b4050ed476176148a6221a0500ea8c46f5b8b043c09", "d412c049e20985a0a86aba4f030583d9f720151e"),
    "tools/ci/flitz_automatic_scoped_sarif.py": (16973, "73f69e2abc9deb01da184114fecf86ae874de2404ef0215e9ad56211e6df0241", "ae6d345d812e76073dd9b14b553134175a402d47"),
    "tools/ci/flitz_selected_sarif.py": (39939, "5a4f667aaf81403871757f2850e13c4e95107829b32e9d9fe9143f8c4ce5fdb7", "40a7adc72f7dd15bc6dddbd985683f9847ef886b"),
    "tools/ci/flitz_unreaped_direct_child.py": (4186, "ff987c3019b1f5d5d15e553754bfe34636dbb4273f0629c582ba9acad3c649ff", "e82cef05711a28ea51be0502a1da26a99ae94987"),
    "tools/ci/test_flitz_automatic_scoped_sarif.py": (13087, "cd7620ee829a32973217ba91c8429afab0f5f158074a3f551b532124b51f1ba9", "c58cbede637c2603c037b95cca76ed441a153ae2"),
    "tools/ci/test_flitz_fs_automatic_scoped_sarif.py": (14872, "0076562b2f15a1dcb2eea1ab2e141b0177bac87aea66cb135161c0fccbe2206d", "0bfbd99a8bf93b012362751af90f19bfb75b9670"),
    "tools/ci/test_flitz_unreaped_direct_child.py": (7880, "2002058d850cd98953e62b86d7c66dda4ae9553e6ba16456df1934542da88058", "1643ee76022ea5372370fec2a6687b059f242eb5"),
}
assert len(roles) == 20

def stamp(info):
    return (info.st_dev, info.st_ino, info.st_mode, info.st_uid, info.st_nlink,
            info.st_size, info.st_mtime_ns, info.st_ctime_ns)

def held(path, maximum, expected=None):
    assert path.is_absolute() and path.resolve(strict=True) == path
    old = path.lstat()
    assert stat.S_ISREG(old.st_mode) and old.st_nlink == 1 and old.st_uid == os.geteuid()
    assert not old.st_mode & 0o022 and 0 < old.st_size <= maximum
    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW), "rb") as stream:
        assert stamp(os.fstat(stream.fileno())) == stamp(old)
        first = stream.read(old.st_size + 1)
        assert len(first) == old.st_size and stream.read(1) == b""
        assert stamp(os.fstat(stream.fileno())) == stamp(old)
        assert stream.seek(0) == 0
        second = stream.read(old.st_size + 1)
        assert first == second and stream.read(1) == b""
        assert stamp(os.fstat(stream.fileno())) == stamp(old)
    assert stamp(path.lstat()) == stamp(old)
    if expected is not None:
        native = hashlib.sha1(b"blob " + str(len(first)).encode("ascii") + b"\0" + first,
                              usedforsecurity=False).hexdigest()
        assert (len(first), hashlib.sha256(first).hexdigest(), native) == expected
    return first, stamp(old)

class BoundedText(io.StringIO):
    def write(self, text):
        assert self.tell() + len(text) <= 65536
        return super().write(text)

# No process, network or dynamic native library execution in this projection actor.
def deny(event, _):
    if (event.startswith(("socket.", "subprocess.", "ctypes.")) or
        event in ("os.system", "os.fork", "os.forkpty", "os.posix_spawn", "os.posix_spawnp",
                  "os.exec", "os.spawn", "os.kill", "os.killpg", "pty.spawn")):
        raise RuntimeError("projection actor audit refusal")

phase = "SOURCE"
try:
    anchor = workspace / "__flitz_route_policy_fixture"
    assert anchor.resolve(strict=True) == anchor and anchor.is_dir() and not anchor.is_symlink()
    policy_role = "tools/ci/clang_public_push_route_policy.json"
    def projection_role_path(name):
        return (anchor if name == policy_role else workspace) / name
    original = {name: held(projection_role_path(name), pin[0], pin) for name, pin in roles.items()}
    assert len({(mark[0], mark[1]) for _, mark in original.values()}) == 20
    sys.addaudithook(deny)

    def repeat():
        assert all(held(projection_role_path(name), pin[0], pin) == original[name] for name, pin in roles.items())
        assert not os.path.lexists(temp / "pr-diff-range.json")
        assert not {"GH_TOKEN", "GITHUB_TOKEN"}.intersection(env) and not any(k.startswith("CODEQL_") for k in env)

    # Explicit owned in-memory namespace; no arbitrary checkout package discovery.
    assert "tools" not in sys.modules and "tools.ci" not in sys.modules
    root = types.ModuleType("tools")
    root.__path__ = []
    ci = types.ModuleType("tools.ci")
    ci.__path__ = []
    root.ci = ci
    sys.modules[root.__name__], sys.modules[ci.__name__] = root, ci

    def load(name):
        role = "tools/ci/" + name + ".py"
        assert role in original and "tools.ci." + name not in sys.modules
        module = types.ModuleType("tools.ci." + name)
        module.__package__ = "tools.ci"
        module.__file__ = str(workspace / role)
        sys.modules[module.__name__] = module
        setattr(ci, name, module)
        exec(compile(original[role][0], module.__file__, "exec", dont_inherit=True, optimize=0),
             module.__dict__)
        return module

    phase = "PURE"
    capture, errors = BoundedText(), BoundedText()
    with contextlib.redirect_stdout(capture), contextlib.redirect_stderr(errors):
        for name in ("flitz_automatic_scoped_sarif", "flitz_unreaped_direct_child", "clang_compile_admission", "clang_sarif_observation", "clang_l0_dependency_report", "clang_public_push_gate", "clang_public_push_route", "flitz_selected_sarif"):
            load(name)
        suite = unittest.TestSuite()
        for name, class_name, expected_methods in (
    ("test_flitz_automatic_scoped_sarif", "TestAutomaticScopedSarif", (
        "test_complete_zero_not_repository_clean",
        "test_exact_multiplicity_and_outside_scope",
        "test_ordinary_current_edit_keeps_scope_category",
        "test_basis_or_dependency_change_different_category",
        "test_held_or_incomplete_unit_never_outputs",
        "test_count_truncation_or_bad_routed_part_never_outputs",
        "test_source_geometry_exact_crlf_tab_and_unicode_control",
        "test_non_bmp_and_tab_code_points_not_utf16_or_bytes",
        "test_exact_source_identity_and_roster",
        "test_closed_paths_roles_and_native_context",
        "test_zip_and_ram_native_formats_distinct_actual_profiles",
        "test_exact_zip_research_and_ram_role_boundaries",
    )),
    ("test_flitz_unreaped_direct_child", "TestKnownDirectChild", (
        "test_exact_unreaped_wait_then_one_known_reap",
        "test_wrong_event_no_reap_and_one_pidfd_close",
        "test_wrong_direct_identity_or_signal_no_reap",
        "test_reap_relation_failure_retains_original",
        "test_timeout_prior_to_terminal_no_reap",
        "test_post_reap_deadline_and_post_close_deadline_hold",
        "test_close_failure_no_retry_or_successor",
        "test_invalid_pidfd_is_not_a_known_close_owner",
        "test_scope_and_non_original_already_reaped",
    )),
    ("test_flitz_fs_automatic_scoped_sarif", "AutomaticFsAdapterTests", (
        "test_exact_complete_raw_multiplicity_and_vendor_withholding",
        "test_stable_scope_only_normalizes_reviewed_transient_paths",
        "test_refuse_exact_argv_owner_and_source_gaps",
        "test_raw_report_and_routes_are_not_self_asserted",
        "test_exact_same_job_push_authority_and_known_direct",
    )),
        ):
            module = load(name)
            klass = getattr(module, class_name)
            assert tuple(sorted(unittest.defaultTestLoader.getTestCaseNames(klass))) == tuple(sorted(expected_methods))
            assert len(expected_methods) == len(set(expected_methods))
            suite.addTests(klass(method) for method in expected_methods)
        result = unittest.TextTestRunner(stream=errors, verbosity=0).run(suite)
        assert result.testsRun == 26 and result.wasSuccessful() and not result.skipped
        assert not result.expectedFailures and not result.unexpectedSuccesses
    assert not capture.getvalue()
    repeat()
    phase = "PROJECT"
    output = temp / ("flitz-clang-fs-l0-analysis-" + run) / "automatic-selected-first-party.sarif"
    assert not os.path.lexists(output)
    captured, failure = BoundedText(), BoundedText()
    sys.argv = [str(workspace / "tools/ci/flitz_selected_sarif.py")]
    with contextlib.redirect_stdout(captured), contextlib.redirect_stderr(failure):
        ci.flitz_selected_sarif.main()
    assert not failure.getvalue()
    marker = captured.getvalue()
    match = re.fullmatch(
        r"FLITZ_AUTOMATIC_SCOPED_SARIF_READY category=(flitz-clang-auto-v1-[a-z2-7]{52})"
        r" selected=3 results=([0-9]{1,3}) outside_scope=([0-9]{1,3}) bytes=([0-9]{1,7})"
        r" sha256=([a-f0-9]{64}) material_manifest_sha256=([a-f0-9]{64})"
        r" scope_sha256=([a-f0-9]{64}) repository_coverage=UNASSESSED\n", marker)
    assert match is not None
    category, result_count, outside, extent, digest, manifest, scope = match.groups()
    result_count, outside, extent = map(int, (result_count, outside, extent))
    assert 0 <= result_count <= 128 and 0 <= outside <= 192 and result_count + outside <= 192 and 0 < extent <= 1048576
    phase = "REPORT"
    observed = held(output, 1048576)
    raw = observed[0]
    assert len(raw) == extent and hashlib.sha256(raw).hexdigest() == digest
    doc = ci.flitz_selected_sarif.json_body(raw)
    assert doc["version"] == "2.1.0" and len(doc["runs"]) == 1
    row = doc["runs"][0]
    props = row["properties"]
    assert row["automationDetails"] == {"id": category + "/"}
    assert row["columnKind"] == "unicodeCodePoints" and row["defaultEncoding"] == "UTF-8"
    assert row["newlineSequences"] == list(ci.flitz_automatic_scoped_sarif.NEWLINE_SEQUENCES)
    assert props["selectedUnitCount"] == 3 and props["firstPartyResults"] == len(row["results"]) == result_count
    assert props["outsideSelectedFirstPartyScope"] == outside and props["producerFindings"] == result_count + outside
    assert props["sourceCommit"] == head and props["workflowRun"] == run
    assert props["materialManifestSHA256"] == manifest and props["scopeSHA256"] == scope
    assert props["repositoryCoverage"] == "UNASSESSED"
    repeat()
    assert held(output, 1048576) == observed
    phase = "OUTPUT"
    # Exact current step command file: only the validated literal category is published.
    command_file = Path(env["GITHUB_OUTPUT"])
    assert command_file.is_absolute() and command_file.is_relative_to(temp)
    assert command_file.resolve(strict=True) == command_file
    before_mark = command_file.lstat()
    assert stat.S_ISREG(before_mark.st_mode) and before_mark.st_uid == os.geteuid()
    assert before_mark.st_nlink == 1 and not before_mark.st_mode & 0o022 and before_mark.st_size == 0
    output_raw = ("category=" + category + "\n").encode("ascii")
    assert len(output_raw) <= 128
    with os.fdopen(os.open(command_file, os.O_WRONLY | os.O_APPEND | os.O_NOFOLLOW), "wb") as stream:
        assert stamp(os.fstat(stream.fileno())) == stamp(before_mark)
        assert stream.write(output_raw) == len(output_raw)
        stream.flush()
        after_mark = os.fstat(stream.fileno())
        assert stamp(after_mark)[:5] == stamp(before_mark)[:5]
        assert after_mark.st_size == len(output_raw) and stamp(command_file.lstat()) == stamp(after_mark)
    assert held(command_file, 128) == (output_raw, stamp(after_mark))
    repeat()
    assert held(output, 1048576) == observed
    print("FLITZ_FS_AUTOMATIC_SCOPED_SARIF_PURE tests=26 roles=20 source_repeat=YES scanner=NO upload=NO")
    print(marker, end="")
    print("FLITZ_FS_AUTOMATIC_SCOPED_SARIF_PRODUCER_READY selected=3 known_source_repeat=YES category_output=YES upload=NOT_ATTEMPTED_BY_PRODUCER repository_coverage=UNASSESSED")
except (AssertionError, OSError, ValueError, TypeError, KeyError, UnicodeError, IndexError, RuntimeError) as error:
    print("FLITZ_FS_AUTOMATIC_SCOPED_SARIF_HOLD phase=" + phase + " class=" + type(error).__name__ +
          " upload=NO repository_coverage=UNASSESSED", flush=True)
    raise SystemExit(78) from None
