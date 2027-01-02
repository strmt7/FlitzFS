import hashlib
import json
import os
from pathlib import Path
import re
import resource
import stat
import subprocess
import sys

assert sys.version_info[:3] == (3, 15, 3)
assert "GH_TOKEN" not in os.environ and "GITHUB_TOKEN" not in os.environ
assert os.environ["GITHUB_ACTOR"] == os.environ["GITHUB_TRIGGERING_ACTOR"] == "strmt7"
assert os.environ["GITHUB_EVENT_NAME"] == "workflow_dispatch"
assert os.environ["FLITZ_ANALYSIS_SELECTION"] == "pilot"
head = os.environ["GITHUB_SHA"]
run = os.environ["GITHUB_RUN_ID"]
assert re.fullmatch(r"[0-9a-f]{40}", head) and head == os.environ["EXPECTED_HEAD"]
assert re.fullmatch(r"[0-9]{1,32}", run)
workspace = Path(os.environ["GITHUB_WORKSPACE"])
temp = Path(os.environ["RUNNER_TEMP"])
assert workspace.resolve(strict=True) == workspace and temp.resolve(strict=True) == temp
assert not workspace.is_relative_to(temp) and not temp.is_relative_to(workspace)
roles = {
    "tools/ci/flitz_selected_sarif.py": (39939, "af2859e30b177e075ad02b5168bfbdc2fb28cac55f7b0cf82a00a49f4f105e69", "0211ec9779d6984f4e64872d9300ee92195ba375"),
    "tools/ci/test_flitz_selected_sarif.py": (12019, "7a0cbfb02ec569f547ce1710c776a88db3c0b4d2fff328b94042cce4e5d3de19", "3e2db1826454304009659a22342d5416aa045197"),
    "tools/ci/clang_fs_l0_policy.json": (166483, "d9230cab8b266e14527cdfff834a12f35111d67600b41ac394e8748ee86455d2", "711d4e009cdea099344804d8d41197379fa8086d"),
    "tools/ci/clang_fs_l0_analyzer.py": (78110, "49a64c2206da199e84ff7fd40c3c7d4d46c25dd97dc4e4dd9af19c2935ffb04b", "f6afc50c0c5a8b123640b26e829017122301b4a4"),
    "tools/ci/clang_fs_l0_profile.py": (168828, "1253f1b9d84992870d4eab2521d169eb438b25c072f3f1b88627b32de0128e55", "9f046e849f5882fdff628687106f6a538c513b34"),
    "tools/ci/clang_fs_l0_material.py": (128701, "5dc35adaf73635bf4aa9d274a3cb2c98d8b7ccfb6037c7f8c8d868dc062aa990", "01761c3ee17242d37461888706334731a5851160"),
    "tools/ci/clang_fs_l0_material_current.py": (32744, "f98e2c1ab2d1ebd65ca1b88d4a4336567721e70001968e0b85b0b0a4dd32f1e8", "355d95d483084d13024d61236138e96524c29eb6"),
    "tools/ci/clang_fs_l0_material_enrollment.json": (123419, "ccfa62eca2aa9dd9e69609c060091552229935521d30d45036bb79c7dedcd716", "0ece9b5387c9561722d6ee9306eb04baa276c0c5"),
}
actor, test = tuple(roles)[:2]
tests = (
    "test_closed_extent_and_json_refusals",
    "test_complete_zero_is_real_selected_empty",
    "test_exact_multiplicity_and_outside_scope",
    "test_exact_source_and_geometry_before_result",
    "test_exact_utf8_crlf_geometry_not_splitlines",
    "test_fs_dynamic_current_manifest_receipt_binding",
    "test_fs_exact_completed_actual_route_shape",
    "test_never_upload_partial_or_held_route",
)

def stamp(info):
    return (info.st_dev, info.st_ino, info.st_mode, info.st_uid, info.st_nlink,
            info.st_size, info.st_mtime_ns, info.st_ctime_ns)

def read_role(path, maximum, expected=None):
    assert path.is_absolute() and path.resolve(strict=True) == path
    before = path.lstat()
    assert stat.S_ISREG(before.st_mode) and before.st_nlink == 1
    assert 0 <= before.st_size <= maximum
    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW), "rb") as stream:
        assert stamp(os.fstat(stream.fileno())) == stamp(before)
        raw = stream.read(before.st_size + 1)
        assert stamp(os.fstat(stream.fileno())) == stamp(before)
    assert len(raw) == before.st_size and stamp(path.lstat()) == stamp(before)
    if expected is not None:
        native = hashlib.sha1(b"blob " + str(len(raw)).encode() + b"\0" + raw,
                              usedforsecurity=False).hexdigest()
        assert (len(raw), hashlib.sha256(raw).hexdigest(), native) == expected
    return raw, stamp(before)

original = {name: read_role(workspace / name, pin[0], pin) for name, pin in roles.items()}
stage = temp / ("flitz-selected-first-party-sarif-" + run)
os.umask(0o077)
stage.mkdir(mode=0o700)
(stage / "tools/ci").mkdir(parents=True, mode=0o700)
for name in ("tools/__init__.py", "tools/ci/__init__.py", actor, test):
    raw = original[name][0] if name in original else b""
    with (stage / name).open("xb") as stream:
        assert stream.write(raw) == len(raw)
for name in ("home", "tmp"):
    (stage / name).mkdir(mode=0o700)
private = {name: read_role(stage / name, len(raw), roles.get(name))
           for name, raw in (("tools/__init__.py", b""), ("tools/ci/__init__.py", b""),
                             (actor, original[actor][0]), (test, original[test][0]))}
assert all(private[name][0] == b"" for name in ("tools/__init__.py", "tools/ci/__init__.py"))
assert all(private[name][0] == original[name][0] for name in (actor, test))

def check_sources():
    assert all(read_role(workspace / name, pin[0], pin) == original[name] for name, pin in roles.items())
    assert all(read_role(stage / name, len(value[0]), roles.get(name)) == value
               for name, value in private.items())
    assert not list((stage / "home").iterdir()) and not list((stage / "tmp").iterdir())
    assert {p.relative_to(stage).as_posix() for p in (stage / "tools").rglob("*")} == {
        "tools/__init__.py", "tools/ci", "tools/ci/__init__.py", actor, test
    }

required = ("PATH", "GITHUB_REPOSITORY", "GITHUB_ACTOR", "GITHUB_TRIGGERING_ACTOR",
            "GITHUB_REF", "GITHUB_SHA", "GITHUB_RUN_ID", "GITHUB_RUN_ATTEMPT",
            "GITHUB_EVENT_NAME", "GITHUB_WORKFLOW_REF", "GITHUB_WORKFLOW_SHA",
            "GITHUB_WORKSPACE", "RUNNER_ENVIRONMENT", "RUNNER_OS", "RUNNER_ARCH",
            "RUNNER_TEMP", "EXPECTED_HEAD", "FLITZ_L0_PUBLIC", "FLITZ_ANALYSIS_SELECTION")
env = {name: os.environ[name] for name in required}
if "LD_LIBRARY_PATH" in os.environ:
    env["LD_LIBRARY_PATH"] = os.environ["LD_LIBRARY_PATH"]
env.update(HOME=str(stage / "home"), TMPDIR=str(stage / "tmp"), LC_ALL="C.UTF-8", LANG="C.UTF-8")
_, hard = resource.getrlimit(resource.RLIMIT_FSIZE)
assert hard == resource.RLIM_INFINITY or hard >= 1024 * 1024
resource.setrlimit(resource.RLIMIT_FSIZE, (1024 * 1024, hard))
python = str(Path(sys.executable).resolve(strict=True))

def run_direct(label, suffix):
    check_sources()
    stdout, stderr = stage / (label + ".stdout"), stage / (label + ".stderr")
    with stdout.open("xb") as out, stderr.open("xb") as err:
        result = subprocess.run([python, "-I", "-B", "-S", *suffix], stdin=subprocess.DEVNULL,
                                stdout=out, stderr=err, cwd=stage, env=env, check=False)
    assert result.returncode == 0
    check_sources()
    return read_role(stdout, 65536)[0], read_role(stderr, 65536)[0]

out, err = run_direct("pure", ["-m", "unittest", "discover", "-v", "-s", str(stage / "tools/ci"),
                              "-p", Path(test).name, "-t", str(stage)])
assert not out
assert tuple(line.split(b" ", 1)[0].decode("ascii") for line in err.splitlines()
             if line.startswith(b"test_") and line.endswith(b" ... ok")) == tests
assert re.search(rb"(?m)^Ran 8 tests in [0-9.]+s$", err) and err.rstrip().endswith(b"OK")
out, err = run_direct("project", [str(stage / actor)])
assert not err
match = re.fullmatch(rb"FLITZ_SELECTED_FIRST_PARTY_SARIF_READY category=flitz-clang-fs-l0-pilot-first-party-v1 "
                     rb"selected=3 results=([0-9]+) outside_scope=([0-9]+) bytes=([0-9]+) "
                     rb"sha256=([0-9a-f]{64}) material_manifest_sha256=([0-9a-f]{64}) repository_coverage=UNASSESSED\n", out)
assert match
sarif = temp / ("flitz-clang-fs-l0-analysis-" + run) / "selected-first-party.sarif"
raw = read_role(sarif, 1024 * 1024)[0]
assert len(raw) == int(match[3]) and hashlib.sha256(raw).hexdigest().encode() == match[4]
doc = json.loads(raw)
assert len(doc["runs"]) == 1 and len(doc["runs"][0]["results"]) == int(match[1])
assert doc["runs"][0]["properties"]["materialManifestSHA256"] == match[5].decode("ascii")
assert doc["runs"][0]["properties"]["sourceCommit"] == head
check_sources()
print("FLITZ_SELECTED_FIRST_PARTY_SARIF_PURE tests=8 source_closure=EXACT")
print(out.decode("ascii").rstrip())
