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
    "tools/ci/flitz_selected_sarif.py": (39939, "5a4f667aaf81403871757f2850e13c4e95107829b32e9d9fe9143f8c4ce5fdb7", "40a7adc72f7dd15bc6dddbd985683f9847ef886b"),
    "tools/ci/test_flitz_selected_sarif.py": (12019, "7a0cbfb02ec569f547ce1710c776a88db3c0b4d2fff328b94042cce4e5d3de19", "3e2db1826454304009659a22342d5416aa045197"),
    "tools/ci/clang_fs_l0_policy.json": (166483, "d9230cab8b266e14527cdfff834a12f35111d67600b41ac394e8748ee86455d2", "711d4e009cdea099344804d8d41197379fa8086d"),
    "tools/ci/clang_fs_l0_analyzer.py": (78110, "6c65817699e97f17c8efb91ff29358b4176f4bb41cca51eacab936c1ccb27e2e", "46ad5ba047950de2967caddc6c8019881a95a2f9"),
    "tools/ci/clang_fs_l0_profile.py": (166699, "8dda5d17f47c38615200da2411742ae0fdf41339bb511204c6b1e96f75500765", "e6ac3903aedd03f2663e89851d0735f793f41ba3"),
    "tools/ci/clang_fs_l0_material.py": (127009, "4c2c16db9c2ab9e6e9f73eb4be992280875ea3cc6b1e07d38bcdf861da21f4f2", "b72fae69712602c15317e9976584e3b4a13120af"),
    "tools/ci/clang_fs_l0_material_current.py": (32379, "c4f03ed05492693f6cb95de75dcb06adfdd8bcb9afb0f7874c5318687ea31b5a", "c49bb73e2cf0e817519be5cee64fa50c8f1d8cbe"),
    "tools/ci/clang_fs_l0_material_enrollment.json": (122960, "3863acdd43a921caf09f9fe3a96560e684b44a1f83dec1cf6e20b10a57c72636", "2211cdd3436ae8bbf29b1215489e7493d0876507"),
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
