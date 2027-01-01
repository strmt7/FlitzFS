import hashlib
import os
from pathlib import Path
import re
import stat
import sys
import types

phase = "HOST"
def need(ok):
    if not ok:
        raise ValueError("fixed complete V29 upload admission")
def stamp(value):
    return (value.st_dev, value.st_ino, value.st_mode, value.st_uid, value.st_gid,
            value.st_nlink, value.st_size, value.st_mtime_ns, value.st_ctime_ns)
def held(path, maximum, expected=None):
    need(path.is_absolute() and path.resolve(strict=True) == path)
    before = path.lstat()
    need(stat.S_ISREG(before.st_mode) and before.st_nlink == 1
         and before.st_uid == os.geteuid() and not before.st_mode & 0o022
         and 0 < before.st_size <= maximum)
    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb") as stream:
        need(stamp(os.fstat(stream.fileno())) == stamp(before))
        a = stream.read(before.st_size + 1)
        need(len(a) == before.st_size and stream.read(1) == b"")
        need(stream.seek(0) == 0)
        b = stream.read(before.st_size + 1)
        need(a == b and stream.read(1) == b"" and stamp(os.fstat(stream.fileno())) == stamp(before))
    need(stamp(path.lstat()) == stamp(before))
    if expected is not None:
        native = hashlib.sha1(b"blob " + str(len(a)).encode("ascii") + b"\0" + a,
                              usedforsecurity=False).hexdigest()
        need((len(a), hashlib.sha256(a).hexdigest(), native) == expected)
    return a, stamp(before)
try:
    env = os.environ
    need(sys.flags.isolated and sys.flags.no_site and sys.flags.dont_write_bytecode
         and not sys.flags.optimize and sys.version_info[:3] == (3, 15, 3))
    need(env["RUNNER_ENVIRONMENT"] == "github-hosted" and env["RUNNER_OS"] == "Linux"
         and env["RUNNER_ARCH"] == "X64" and env["GITHUB_REPOSITORY"] == "strmt7/FlitzFS")
    need(env["GITHUB_JOB"] == "automatic-v29-dashboard-merge" and env["GITHUB_EVENT_NAME"] == "push"
         and env["GITHUB_ACTOR"] == env["GITHUB_TRIGGERING_ACTOR"] == "strmt7"
         and env["GITHUB_REF"] == "refs/heads/main" and env["GITHUB_RUN_ATTEMPT"] == "1"
         and env["GITHUB_WORKFLOW_REF"] == "strmt7/FlitzFS/.github/workflows/clang-fs-l0-configuration.yml@refs/heads/main"
         and env["FLITZ_L0_PUBLIC"] == "public:false"
         and env["FLITZ_V29_SCOPE"] == "current-v29"
         and env["FLITZ_V29_EXPECTED_PARENT"] == "2a880b340bc11c4f746505eea4fba685ddd957f5"
         and "GH_TOKEN" not in env and "GITHUB_TOKEN" not in env)
    head, run = env["GITHUB_SHA"], env["GITHUB_RUN_ID"]
    need(re.fullmatch(r"[a-f0-9]{40}", head) is not None
         and head == env["EXPECTED_HEAD"] == env["GITHUB_WORKFLOW_SHA"]
         and re.fullmatch(r"[0-9]{1,32}", run) is not None)
    workspace, temp = Path(env["GITHUB_WORKSPACE"]), Path(env["RUNNER_TEMP"])
    need(workspace.is_absolute() and temp.is_absolute() and workspace.resolve(strict=True) == workspace
         and temp.resolve(strict=True) == temp and not workspace.is_relative_to(temp)
         and not temp.is_relative_to(workspace))
    phase = "SOURCE"
    source = workspace / "tools/ci/flitz_full_configured_sarif.py"
    pin = (33932, "03a6253a21b65d02bc1a25a05a078d74fa4d59fb427265596acd59386f3be688", "f64083aa397b0f38e4941b17968e7bf646fd77bf")
    original = held(source, pin[0], pin)
    actor = types.ModuleType("exact_v29_full_merge_admission")
    actor.__file__ = str(source)
    sys.modules[actor.__name__] = actor
    exec(compile(original[0], str(source), "exec", dont_inherit=True, optimize=0), actor.__dict__)
    phase = "REPORT"
    report = temp / ("flitz-clang-fs-l0-analysis-" + run) / "complete-configured-first-party.sarif"
    observed = held(report, 1024 * 1024)
    receipt = actor.verify_v29_merge(env["FLITZ_V29_MERGE_RECEIPT"], observed[0], head, run)
    need(receipt["category"] == "flitz-clang-fs-linux-cpu-configured-v29-first-party-v1")
    phase = "REPEAT"
    need(held(source, pin[0], pin) == original and held(report, 1024 * 1024) == observed)
    print("FLITZ_FS_V29_FULL_CONFIGURED_UPLOAD_READY contexts=166 distinct_tu=158 unconfigured=126 "
          "headers_unassessed=258 producer=" + str(receipt["producer"]) + " routed=" + str(receipt["routed"])
          + " unique=" + str(receipt["unique"]) + " outside=" + str(receipt["outside"])
          + " vendor_or_external=" + str(receipt["scope_exclusions"]["vendor_or_external"])
          + " other_project=" + str(receipt["scope_exclusions"]["other_project"])
          + " compiler_or_system=" + str(receipt["scope_exclusions"]["compiler_or_system"])
          + " category=" + receipt["category"] + " bytes=" + str(receipt["sarif"]["bytes"])
          + " sha256=" + receipt["sarif"]["sha256"] + " source_repeat=YES report_repeat=YES repository_coverage=UNASSESSED")
except (AssertionError, OSError, ValueError, TypeError, KeyError, UnicodeError, IndexError, RuntimeError) as error:
    print("FLITZ_FS_V29_FULL_CONFIGURED_UPLOAD_HOLD phase=" + phase + " class=" + type(error).__name__
          + " upload=NO repository_coverage=UNASSESSED", flush=True)
    raise SystemExit(78) from None
