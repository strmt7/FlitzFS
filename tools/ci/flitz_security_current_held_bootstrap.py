"""Original same-job held current native receipt bootstrap.

Run as an exact reviewed inline source body in a closed workflow step. It
does not run Git, an analyzer, supplier, subprocess, network or upload. The
stock-only mode uses trivial original in-memory source, not a checkout.
The current-only mode observes the existing producer's same-job captures.
The FS-only shadow mode proves V1 source parity and V2 absence separately.
Unknown authority or lifetime is a typed HOLD; no security method is skipped.
"""

import __future__

import _imp
import _strptime
import binascii
import calendar
import collections
import contextlib
import datetime
import encodings.cp437
import errno
import fcntl
import hashlib
import importlib.machinery as machinery
import io
import json
import locale
import os
import pathlib
import re
import resource
import signal
import stat
import struct
import subprocess
import sys
import time
import types
import zipfile
import zipimport
from pathlib import Path

MIB = 1024**2
PYTHON = Path("/usr/bin/python3.12")
GIT = Path("/usr/bin/git")
PYTHON_PIN = (8020928, "e50d468e8b0adfb05733f5b87b3cff34829c4a8c1aea50c865aa8bdfe4bb150f")
GIT_PIN = (4640384, "08ca4d2ee4d8915e86f1faaa52603752507c57af1d16d451dec9992bc9b6d801")
IMAGE = "20261129.29.1"
IMAGE_VERSION_ENV = "ImageVersion"
STOCK_PATH = ["/usr/lib/python312.zip", "/usr/lib/python3.12", "/usr/lib/python3.12/lib-dynload"]
EMPTY_INIT = Path("/usr/lib/python3.12/urllib/__init__.py")
EMPTY_SHA = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"
BASE_ENV = {
    "PATH": "/usr/bin:/bin",
    "LANG": "C.UTF-8",
    "LC_ALL": "C.UTF-8",
    "HOME": "/nonexistent",
    "TMPDIR": "/nonexistent",
}
FIELD_NAMES = (
    "GITHUB_REPOSITORY",
    "GITHUB_REPOSITORY_OWNER",
    "GITHUB_REF",
    "GITHUB_REF_TYPE",
    "GITHUB_SHA",
    "GITHUB_WORKFLOW_SHA",
    "GITHUB_WORKFLOW_REF",
    "GITHUB_EVENT_NAME",
    "GITHUB_RUN_ATTEMPT",
    "GITHUB_RUN_ID",
    "GITHUB_SERVER_URL",
    "RUNNER_ENVIRONMENT",
    "RUNNER_OS",
    "RUNNER_ARCH",
    IMAGE_VERSION_ENV,
    "FLITZ_EXPECTED_HEAD",
)
OUTER_ENV = (
    "GITHUB_WORKSPACE",
    "RUNNER_TEMP",
    "GITHUB_EVENT_PATH",
    "FLITZ_HELD_BOOTSTRAP_BYTES",
    "FLITZ_HELD_BOOTSTRAP_SHA256",
)
WORKFLOW = ".github/workflows/flitz-security-coverage-receipt.yml"
BOOTSTRAP = "tools/ci/flitz_security_current_held_bootstrap.py"
SOURCE_ROLES = (
    WORKFLOW,
    "tools/ci/flitz_native_coverage_hosted.py",
    "tools/ci/flitz_security_coverage.py",
    "tools/ci/test_flitz_security_coverage.py",
    "tools/ci/test_flitz_native_coverage_hosted.py",
    "tools/ci/flitz_security_route.py",
    "tools/ci/flitz_security_event_route.py",
    "tools/ci/flitz_security_current_receipt.py",
    "tools/ci/flitz_security_current_held.py",
    BOOTSTRAP,
)
PINS = {
    "tools/ci/flitz_native_coverage_hosted.py": (
        47187,
        "ddc376e3258ad16d856c261f2466b4cc5f16963de45ed1bb52bf8afac6546843",
    ),
    "tools/ci/flitz_security_coverage.py": (17469, "79deb0c2a3f77213d72b1ee85652ea8a31de5ba7fbb5cb3457f5495ad3a90c95"),
    "tools/ci/test_flitz_security_coverage.py": (
        36999,
        "2f77117a5b05f761d469fe8386f9833bf51da51fdc30538921171a758bb2326c",
    ),
    "tools/ci/test_flitz_native_coverage_hosted.py": (
        23029,
        "d5acc5d33918c972c2be1d0e83912dd3c842f9a81547f8e0ad9f874c17b53b95",
    ),
    "tools/ci/flitz_security_route.py": (20751, "0f14e3a523981586bff9521ff94a4410f9b34041bbf21e7817c963e500617a7a"),
    "tools/ci/flitz_security_event_route.py": (
        24514,
        "666d195e7863798c6688139eeb4ce11578f53dbf555fe6d4d6c098a46b4e1f85",
    ),
    "tools/ci/flitz_security_current_receipt.py": (
        17786,
        "3dab32037e420c403db1b599a1de0c6876459fea88b28b32f1b6dd8ab9136424",
    ),
    "tools/ci/flitz_security_current_held.py": (
        10416,
        "2ecee9b726453d3612c70167c530b9d9119b4cb2013db53c97b84b3bd578f22c",
    ),
}
LABELS = (
    "git-version",
    "before-format",
    "before-head",
    "before-top",
    "commit",
    "listing",
    "batch-check",
    "batch",
    "after-format",
    "after-head",
    "after-top",
)
STDOUT_CAPS = (256, 32, 128, 4096, 2 * MIB, 32 * MIB, 2 * MIB, 128 * MIB, 32, 128, 4096)
PRIVATE_CAPS = {
    "objects.stdin": 2 * MIB,
    "native-private-census.json": 4 * MIB,
    "coverage-private-status.json": 4 * MIB,
    "observer-private-receipt.json": 4 * MIB,
} | {
    key: cap
    for label, stdout_cap in zip(LABELS, STDOUT_CAPS, strict=True)
    for key, cap in (
        ("receipt-" + label + ".json", 65536),
        (label + ".stdout", stdout_cap),
        (label + ".stderr", 65536),
    )
}
DIRECTORY_NAMES = {"receipt": sorted([*PRIVATE_CAPS, "home", "tmp"]), "home": [], "tmp": []}
MODULE_NAMES = (
    "flitz_security_coverage",
    "flitz_native_coverage_hosted",
    "flitz_security_route",
    "flitz_security_event_route",
    "flitz_security_current_receipt",
    "flitz_security_current_held",
)
MODULES = set(MODULE_NAMES)
SYNTHETIC_ROWS = (
    ("flitz_security_coverage.py", b"VALUE = 7\n"),
    ("flitz_native_coverage_hosted.py", b"import flitz_security_coverage as coverage\nVALUE = coverage.VALUE + 11\n"),
    ("flitz_security_route.py", b"VALUE = 13\n"),
    (
        "flitz_security_event_route.py",
        b"import flitz_security_coverage as coverage\n"
        b"import flitz_security_route as route\n"
        b"VALUE = coverage.VALUE + route.VALUE\n",
    ),
    (
        "flitz_security_current_receipt.py",
        b"import flitz_native_coverage_hosted as host\n"
        b"import flitz_security_coverage as coverage\n"
        b"import flitz_security_event_route as event_route\n"
        b"import flitz_security_route as route\n"
        b"VALUE = host.VALUE + coverage.VALUE + event_route.VALUE + route.VALUE\n",
    ),
    (
        "flitz_security_current_held.py",
        b"import flitz_security_current_receipt as current\n"
        b"import flitz_security_route as route\n"
        b"VALUE = current.VALUE + route.VALUE\n",
    ),
)
ACTUAL_ARCHIVE_PIN = (138945, "919054ae79a516b555de5acc4a5e9e6ab77ee826a8e480fa0ba7416764a85857")
SYNTHETIC_ARCHIVE_PIN = (1396, "77975ee57b0af09a75c9651b0bfaa002ff1a49957e0532142fc67e0de5d263c0")
ARCHIVE_CAP = MIB
SOURCE_CAP = 2 * MIB
STOCK_CAP = 64 * MIB
DIR_FLAGS = os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC
READ_FLAGS = os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC | os.O_NONBLOCK
MFD_NOEXEC_SEAL = 0x8
F_SEAL_EXEC = 0x20
SEALS = 0x2F
ANON_NAME = "flitz-current-held-source-r2c"
PHASE = "startup"
STICKY = False
AUDIT_PROBE_COUNT = 0
FORBIDDEN = {
    "os.chdir",
    "os.chmod",
    "os.chown",
    "os.exec",
    "os.fork",
    "os.forkpty",
    "os.kill",
    "os.link",
    "os.mkdir",
    "os.posix_spawn",
    "os.remove",
    "os.rename",
    "os.rmdir",
    "os.symlink",
    "os.system",
    "os.truncate",
    "os.utime",
    "os.setxattr",
    "os.removexattr",
    "shutil.copyfile",
    "shutil.copymode",
    "shutil.copystat",
    "shutil.rmtree",
    "tempfile.mkstemp",
    "tempfile.mkdtemp",
}
# All fixed stock imports are loaded before archive-only path selection.
PRELOADED = (
    ("__future__", __future__),
    ("_imp", _imp),
    ("_strptime", _strptime),
    ("calendar", calendar),
    ("collections", collections),
    ("contextlib", contextlib),
    ("datetime", datetime),
    ("encodings.cp437", encodings.cp437),
    ("hashlib", hashlib),
    ("importlib.machinery", machinery),
    ("io", io),
    ("json", json),
    ("locale", locale),
    ("os", os),
    ("pathlib", pathlib),
    ("re", re),
    ("resource", resource),
    ("signal", signal),
    ("stat", stat),
    ("subprocess", subprocess),
    ("sys", sys),
    ("time", time),
    ("types", types),
    ("zipfile", zipfile),
    ("zipimport", zipimport),
)


class Hold(ValueError):
    """Fixed refusal; no raw path, body or exception is emitted."""


def need(ok):
    if not ok:
        raise Hold()


def live(deadline):
    need(time.monotonic() <= deadline and not STICKY)


def mark(row):
    # Same exact ctime then mtime order as the original hosted producer.
    return [
        row.st_dev,
        row.st_ino,
        row.st_mode,
        row.st_uid,
        row.st_gid,
        row.st_nlink,
        row.st_size,
        row.st_ctime_ns,
        row.st_mtime_ns,
    ]


def pin(raw):
    return len(raw), hashlib.sha256(raw).hexdigest()


def strong(value):
    return type(value) is str and re.fullmatch(r"[a-f0-9]{64}", value) is not None


def canonical_path(value):
    need(type(value) is str and 0 < len(value) <= 4096 and all(32 <= ord(ch) < 127 for ch in value))
    path = Path(value)
    need(
        path.is_absolute()
        and str(path) == value
        and not value.startswith("//")
        and "\\" not in value
        and "." not in path.parts
        and ".." not in path.parts
        and len(path.parts) <= 12
    )
    need(path.resolve(strict=True) == path)
    return path


def bounded_names(path_or_fd, cap):
    names = set()
    with os.scandir(path_or_fd) as entries:
        for entry in entries:
            need(len(names) < cap and entry.name not in names)
            names.add(entry.name)
    return names


def fd_roster(expected):
    need(len(expected) <= 120 and {0, 1, 2} <= expected)
    names = bounded_names("/proc/self/fd", len(expected) + 1)
    need(all(re.fullmatch(r"0|[1-9][0-9]{0,2}", name) for name in names))
    observed = set()
    vanished = 0
    for name in names:
        fd = int(name)
        try:
            flags = fcntl.fcntl(fd, fcntl.F_GETFD)
        except OSError as error:
            need(error.errno == errno.EBADF and fd not in expected)
            vanished += 1
        else:
            need(type(flags) is int and (fd < 3 or flags == fcntl.FD_CLOEXEC))
            observed.add(fd)
    need(observed == expected and vanished <= 1)


def audit(event, args):
    global STICKY, AUDIT_PROBE_COUNT
    if event == "flitz.current_held.audit_probe":
        if (
            type(args) is not tuple
            or len(args) != 2
            or type(args[0]) is not str
            or type(args[1]) is not int
            or args != ("fixed-current-held-registration", 1)
            or AUDIT_PROBE_COUNT != 0
        ):
            STICKY = True
            raise Hold()
        AUDIT_PROBE_COUNT = 1
        return
    forbidden = event in FORBIDDEN or event.startswith(("socket.", "ctypes.", "subprocess."))
    if event == "open":
        mode = args[1] if len(args) > 1 else None
        flags = args[2] if len(args) > 2 else None
        forbidden |= isinstance(mode, str) and any(ch in mode for ch in "wax+")
        forbidden |= type(flags) is int and bool(
            flags & (os.O_WRONLY | os.O_RDWR | os.O_CREAT | os.O_TRUNC | os.O_APPEND)
        )
    if forbidden:
        STICKY = True
        raise Hold()


def boundary(mode):
    need(sys.platform == "linux" and os.uname().machine == "x86_64")
    need(sys.implementation.name == "cpython" and sys.version_info[:3] == (3, 12, 3))
    need(sys.executable == str(PYTHON) and Path("/proc/self/exe").resolve(strict=True) == PYTHON)
    need(
        sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.ignore_environment
        and sys.flags.dont_write_bytecode
        and sys.flags.optimize == 0
    )
    need(sys.path == STOCK_PATH and os.getuid() == os.geteuid() > 0 and os.getgid() == os.getegid() > 0)
    need(sys.argv == ["-", mode] and mode in ("stock-only", "current-only", "shadow-only", "enrollment-only"))
    expected = set(BASE_ENV) if mode == "stock-only" else set(BASE_ENV) | set(FIELD_NAMES) | set(OUTER_ENV)
    need(set(os.environ) == expected and all(os.environ[k] == v for k, v in BASE_ENV.items()))
    if mode != "stock-only":
        need(os.environ[IMAGE_VERSION_ENV] == IMAGE)
    with Path("/proc/self/status").open("rb") as stream:
        raw = stream.read(16385)
    need(len(raw) <= 16384)
    for name in (b"CapInh", b"CapPrm", b"CapEff", b"CapAmb"):
        need(re.findall(rb"^" + name + rb":\s*([0-9a-f]{16})$", raw, re.M) == [b"0" * 16])
    need(re.findall(rb"^Threads:\s*([0-9]+)$", raw, re.M) == [b"1"])
    need(bounded_names("/proc/self/task", 1) == {str(os.getpid())})


def protected_parent(path):
    need(path.is_absolute() and path.resolve(strict=True) == path)
    for parent in (path, *path.parents):
        row = parent.lstat()
        need(
            stat.S_ISDIR(row.st_mode)
            and row.st_uid == row.st_gid == 0
            and not row.st_mode & 0o7022
            and not os.access(parent, os.W_OK)
        )


def read_digest(fd, expected, deadline, *, collect):
    size = expected[6]
    need(mark(os.fstat(fd)) == expected)
    h = hashlib.sha256()
    out = bytearray() if collect else None
    at = 0
    while at < size:
        live(deadline)
        chunk = os.pread(fd, min(65536, size - at), at)
        need(type(chunk) is bytes and 0 < len(chunk) <= size - at)
        at += len(chunk)
        h.update(chunk)
        if out is not None:
            out.extend(chunk)
    need(os.pread(fd, 1, size) == b"" and mark(os.fstat(fd)) == expected)
    return (size, h.hexdigest()), bytes(out) if out is not None else None


def protected_file(path, deadline):
    need(path.is_relative_to(Path("/usr")) and path.resolve(strict=True) == path)
    protected_parent(path.parent)
    row = path.lstat()
    need(
        stat.S_ISREG(row.st_mode)
        and row.st_uid == row.st_gid == 0
        and row.st_nlink == 1
        and not row.st_mode & 0o7022
        and not os.access(path, os.W_OK)
        and ((path == EMPTY_INIT and row.st_size == 0) or (path != EMPTY_INIT and 0 < row.st_size <= STOCK_CAP))
    )
    expected = mark(row)
    fd = os.open(path, READ_FLAGS)
    try:
        p, _ = read_digest(fd, expected, deadline, collect=False)
    finally:
        os.close(fd)
    need(mark(path.lstat()) == expected)
    need(path != EMPTY_INIT or p == (0, EMPTY_SHA))
    return expected, p


def stock_snapshot(mode, deadline):
    boundary(mode)
    need(
        len({name for name, module in PRELOADED}) == len(PRELOADED)
        and all(
            type(module) is types.ModuleType and module.__name__ == name and sys.modules.get(name) is module
            for name, module in PRELOADED
        )
    )
    paths = {PYTHON, GIT}
    for path in map(Path, sys.path):
        protected_parent(path.parent if path.suffix == ".zip" else path)
        if path.suffix == ".zip" and os.path.lexists(path):
            paths.add(path)
    for name, module in tuple(sys.modules.items()):
        if name in MODULES or (mode in ("shadow-only", "enrollment-only") and name == M3_PROFILE_MODULE):
            continue
        spec = getattr(module, "__spec__", None)
        origin = getattr(spec, "origin", None)
        if origin is not None and origin not in ("built-in", "frozen"):
            path = Path(origin)
            need(path.is_absolute())
            paths.add(path.resolve(strict=True))
        locations = getattr(spec, "submodule_search_locations", None)
        if locations is not None:
            need(len(locations) <= 16)
            for location in locations:
                protected_parent(Path(location).resolve(strict=True))
    with Path("/proc/self/maps").open("rb") as stream:
        maps = stream.read(MIB + 1)
    need(len(maps) <= MIB)
    for line in maps.decode("utf-8", "strict").splitlines():
        parts = line.split(maxsplit=5)
        if len(parts) == 6 and not parts[5].startswith("["):
            path = Path(parts[5])
            need(path.is_absolute() and not parts[5].endswith(" (deleted)"))
            paths.add(path.resolve(strict=True))
    need(1 <= len(paths) <= 256)
    result = {}
    total = 0
    for path in sorted(paths):
        row = protected_file(path, deadline)
        total += row[0][6]
        need(total <= 160 * MIB)
        result[str(path)] = row
    need(result[str(PYTHON)][1] == PYTHON_PIN and result[str(GIT)][1] == GIT_PIN)
    return result


class Custody:
    """Fixed no-follow read-only held role owner; never mutates named files."""

    def __init__(self, owner, deadline):
        self.owner = owner
        self.deadline = deadline
        self.owned = {0, 1, 2}
        self.order = []
        self.dirs = {}
        self.files = {}
        self.identities = set()
        self.closed = False
        self.unknown = False

    def remember(self, fd):
        if fd < 3 or fd in self.owned:
            self.unknown = True
            raise Hold()
        self.owned.add(fd)
        self.order.append(fd)
        need(len(self.owned) <= 120)
        need(fcntl.fcntl(fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC)
        return fd

    def identity(self, stamp):
        identity = tuple(stamp[:2])
        need(identity not in self.identities)
        self.identities.add(identity)

    def directory(self, path):
        live(self.deadline)
        path = canonical_path(str(path))
        if path in self.dirs:
            return self.dirs[path][0]
        if path == Path("/"):
            parent = None
            need(len(self.owned) < 120)
            fd = self.remember(os.open("/", DIR_FLAGS))
        else:
            parent = self.directory(path.parent)
            need(path.name not in (".", "..") and "/" not in path.name)
            need(len(self.owned) < 120)
            fd = self.remember(os.open(path.name, DIR_FLAGS, dir_fd=parent))
        row = os.fstat(fd)
        expected = mark(row)
        need(
            stat.S_ISDIR(row.st_mode)
            and (row.st_uid, row.st_gid) in ((0, 0), self.owner)
            and not row.st_mode & 0o7022
            and expected[:6] == mark(path.lstat())[:6]
        )
        if parent is not None:
            need(expected[:6] == mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False))[:6])
        self.identity(expected)
        self.dirs[path] = (fd, expected, parent)
        return fd

    def file(self, path, cap, owner, modes, *, collect):
        live(self.deadline)
        path = canonical_path(str(path))
        need(path not in self.files)
        parent = self.directory(path.parent)
        need(len(self.owned) < 120)
        fd = self.remember(os.open(path.name, READ_FLAGS, dir_fd=parent))
        row = os.fstat(fd)
        expected = mark(row)
        need(
            stat.S_ISREG(row.st_mode)
            and stat.S_IMODE(row.st_mode) in modes
            and (row.st_uid, row.st_gid) == owner
            and row.st_nlink == 1
            and 0 <= row.st_size <= cap
            and mark(path.lstat()) == expected
            and mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False)) == expected
        )
        self.identity(expected)
        actual, raw = read_digest(fd, expected, self.deadline, collect=collect)
        need(
            mark(path.lstat()) == expected
            and mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False)) == expected
        )
        self.files[path] = (fd, expected, parent, actual)
        if collect:
            need(type(raw) is bytes and pin(raw) == actual)
            return {"raw": raw, "mark": expected}
        return {"pin": list(actual), "mark": expected}

    def private_dir(self, path, names):
        fd = self.directory(path)
        row = os.fstat(fd)
        expected = self.dirs[path][1]
        need(
            mark(row) == expected
            and (row.st_uid, row.st_gid) == self.owner
            and stat.S_IMODE(row.st_mode) == 0o700
            and row.st_nlink > 0
            and row.st_size <= MIB
            and bounded_names(fd, len(names)) == set(names)
        )
        return expected

    def absent(self, parent, leaf):
        need(leaf not in (".", "..") and "/" not in leaf)
        fd = self.directory(parent)
        try:
            os.stat(leaf, dir_fd=fd, follow_symlinks=False)
        except FileNotFoundError:
            return
        raise Hold()

    def repeat(self):
        for path, (fd, expected, parent) in self.dirs.items():
            live(self.deadline)
            need(mark(os.fstat(fd))[:6] == expected[:6] == mark(path.lstat())[:6])
            if parent is not None:
                need(mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False))[:6] == expected[:6])
        for path, (fd, expected, parent, actual) in self.files.items():
            live(self.deadline)
            p, _ = read_digest(fd, expected, self.deadline, collect=False)
            need(
                p == actual
                and mark(path.lstat()) == expected
                and mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False)) == expected
            )
        fd_roster(self.owned)

    def close(self):
        if self.closed:
            return False
        self.closed = True
        ok = not self.unknown
        for fd in reversed(self.order):
            # Clear ownership before the single close. Never retry a close
            # whose originating descriptor retirement is uncertain.
            self.owned.discard(fd)
            try:
                os.close(fd)
            except OSError:
                ok = False
            try:
                fcntl.fcntl(fd, fcntl.F_GETFD)
            except OSError as error:
                if error.errno != errno.EBADF:
                    ok = False
            else:
                ok = False
        self.order.clear()
        if self.owned != {0, 1, 2}:
            ok = False
        try:
            fd_roster({0, 1, 2})
        except (Hold, OSError):
            ok = False
        return ok


def current_paths():
    workspace = canonical_path(os.environ["GITHUB_WORKSPACE"])
    temporary = canonical_path(os.environ["RUNNER_TEMP"])
    event = canonical_path(os.environ["GITHUB_EVENT_PATH"])
    need(
        Path.cwd().resolve(strict=True) == workspace
        and not workspace.is_relative_to(temporary)
        and not temporary.is_relative_to(workspace)
        and event.is_relative_to(temporary)
        and event != temporary
    )
    env = {name: os.environ[name] for name in FIELD_NAMES}
    repo = env["GITHUB_REPOSITORY"]
    widths = {"strmt7/FlitzZip": 40, "strmt7/FlitzFS": 40, "strmt7/FlitzRAM": 40}
    need(repo in widths and env["GITHUB_REPOSITORY_OWNER"] == "strmt7")
    head = env["GITHUB_SHA"]
    need(
        re.fullmatch(r"[a-f0-9]{" + str(widths[repo]) + r"}", head) is not None
        and head != "0" * widths[repo]
        and env["GITHUB_WORKFLOW_SHA"] == head
        and env["GITHUB_WORKFLOW_REF"] == repo + "/" + WORKFLOW + "@refs/heads/main"
        and env["GITHUB_REF"] == "refs/heads/main"
        and env["GITHUB_REF_TYPE"] == "branch"
        and env["GITHUB_SERVER_URL"] == "https://github.com"
        and env["GITHUB_RUN_ATTEMPT"] == "1"
        and env["RUNNER_ENVIRONMENT"] == "github-hosted"
        and env["RUNNER_OS"] == "Linux"
        and env["RUNNER_ARCH"] == "X64"
        and env[IMAGE_VERSION_ENV] == IMAGE
        and re.fullmatch(r"[1-9][0-9]{0,31}", env["GITHUB_RUN_ID"]) is not None
        and env["GITHUB_EVENT_NAME"] in ("push", "workflow_dispatch")
        and env["FLITZ_EXPECTED_HEAD"] == ("" if env["GITHUB_EVENT_NAME"] == "push" else head)
    )
    work = temporary / ("flitz-native-source-receipt-" + env["GITHUB_RUN_ID"])
    need(work.parent == temporary and canonical_path(str(work)) == work)
    extent = os.environ["FLITZ_HELD_BOOTSTRAP_BYTES"]
    sha = os.environ["FLITZ_HELD_BOOTSTRAP_SHA256"]
    need(re.fullmatch(r"[1-9][0-9]{0,6}", extent) is not None and 0 < int(extent) <= SOURCE_CAP and strong(sha))
    # These two values are fixed literals in the independently reviewed
    # workflow containing the exact inline body. They are not event inputs.
    expected = PINS | {BOOTSTRAP: (int(extent), sha)}
    need(set(expected) == set(SOURCE_ROLES) - {WORKFLOW})
    return workspace, temporary, event, work, env, expected


def absence_receipt(custody, gitdir):
    custody.absent(gitdir / "objects" / "info", "alternates")
    custody.absent(gitdir / "objects" / "info", "http-alternates")
    custody.absent(gitdir, "commondir")
    custody.absent(gitdir / "info", "grafts")


def held_sources(custody, workspace, expected):
    fd = custody.directory(workspace)
    need((os.fstat(fd).st_uid, os.fstat(fd).st_gid) == custody.owner)
    results = {}
    total = 0
    for role in SOURCE_ROLES:
        entry = custody.file(workspace / role, SOURCE_CAP, custody.owner, (0o644,), collect=True)
        raw = entry["raw"]
        need(raw and (role == WORKFLOW or pin(raw) == expected[role]))
        total += len(raw)
        need(total <= 8 * MIB)
        results[role] = entry
    return results


def held_snapshot(custody, workspace, event, work, source, stock):
    gitdir = workspace / ".git"
    absence_receipt(custody, gitdir)
    # Private source material is already captured by the existing, separately
    # qualified producer. No new Git or supplier read/action is performed.
    dirs = {"receipt": work, "home": work / "home", "tmp": work / "tmp"}
    dir_marks = {role: custody.private_dir(path, DIRECTORY_NAMES[role]) for role, path in dirs.items()}
    names = {
        role: sorted(bounded_names(custody.dirs[path][0], len(DIRECTORY_NAMES[role]))) for role, path in dirs.items()
    }
    private = {}
    total = 0
    need(len(PRIVATE_CAPS) == 37 and sum(PRIVATE_CAPS.values()) == 188097088)
    for name, cap in PRIVATE_CAPS.items():
        entry = custody.file(work / name, cap, custody.owner, (0o600,), collect=True)
        total += len(entry["raw"])
        need(total <= 192 * MIB)
        private[name] = entry
    tools = {}
    for path, want in ((GIT, GIT_PIN), (PYTHON, PYTHON_PIN)):
        entry = custody.file(path, want[0], (0, 0), (0o755,), collect=False)
        need(entry["pin"] == list(want) and (entry["mark"], tuple(entry["pin"])) == stock[str(path)])
        tools[str(path)] = entry
    event_entry = custody.file(event, 2 * MIB, custody.owner, (0o600, 0o644), collect=True)
    config_entry = custody.file(gitdir / "config", 16384, custody.owner, (0o600, 0o644), collect=True)
    return {
        "private": private,
        "source": source,
        "event": event_entry,
        "config": config_entry,
        "tools": tools,
        "directories": dir_marks,
        "directoryNames": names,
    }


def repeat_private(custody, work, gitdir, snapshot):
    for role, path in (("receipt", work), ("home", work / "home"), ("tmp", work / "tmp")):
        need(custody.private_dir(path, DIRECTORY_NAMES[role]) == snapshot["directories"][role])
    absence_receipt(custody, gitdir)


def canonical_zip(rows):
    # Independent byte geometry for the exact closed ASCII source-only ZIP.
    local = bytearray()
    central = bytearray()
    need(
        tuple(name for name, body in rows)
        in (
            tuple(name + ".py" for name in MODULE_NAMES),
            tuple(name + ".py" for name in MODULE_NAMES + (M3_PROFILE_MODULE,)),
        )
    )
    for name, body in rows:
        key = name.encode("ascii")
        need(1 <= len(key) <= 64 and 1 <= len(body) <= SOURCE_CAP)
        crc = binascii.crc32(body)
        offset = len(local)
        local += struct.pack("<4s5H3I2H", b"PK\x03\x04", 20, 0, 0, 0, 33, crc, len(body), len(body), len(key), 0)
        local += key + body
        central += struct.pack(
            "<4s6H3I5H2I",
            b"PK\x01\x02",
            0x0314,
            20,
            0,
            0,
            0,
            33,
            crc,
            len(body),
            len(body),
            len(key),
            0,
            0,
            0,
            0,
            0o100400 << 16,
            offset,
        )
        central += key
    ending = struct.pack("<4s4H2IH", b"PK\x05\x06", 0, 0, len(rows), len(rows), len(central), len(local), 0)
    return bytes(local + central + ending)


def stock_zip(rows):
    need(
        tuple(name for name, body in rows)
        in (
            tuple(name + ".py" for name in MODULE_NAMES),
            tuple(name + ".py" for name in MODULE_NAMES + (M3_PROFILE_MODULE,)),
        )
    )
    bio = io.BytesIO()
    with zipfile.ZipFile(bio, "w", compression=zipfile.ZIP_STORED, allowZip64=False) as archive:
        for name, body in rows:
            info = zipfile.ZipInfo(name, (1980, 1, 1, 0, 0, 0))
            info.create_system = 3
            info.create_version = 20
            info.extract_version = 20
            info.compress_type = zipfile.ZIP_STORED
            info.flag_bits = 0
            info.external_attr = 0o100400 << 16
            info.internal_attr = 0
            info.comment = b""
            info.extra = b""
            archive.writestr(info, body)
    return bio.getvalue()


def validate_zip(raw, rows):
    need(type(raw) is bytes and 0 < len(raw) <= ARCHIVE_CAP)
    need(raw == canonical_zip(rows))
    with zipfile.ZipFile(io.BytesIO(raw), "r") as archive:
        need(archive.comment == b"" and archive.namelist() == [name for name, body in rows])
        for info, (name, body) in zip(archive.infolist(), rows, strict=True):
            need(
                info.filename == name
                and not info.is_dir()
                and info.compress_type == zipfile.ZIP_STORED
                and info.flag_bits == 0
                and not info.extra
                and not info.comment
                and info.file_size == len(body)
                and info.compress_size == len(body)
                and binascii.crc32(body) == info.CRC
                and archive.read(info) == body
            )
    return hashlib.sha256(raw).hexdigest()


def identity_roster():
    expected = (machinery.BuiltinImporter, machinery.FrozenImporter, machinery.PathFinder)
    need(len(sys.meta_path) == 3 and all(a is b for a, b in zip(sys.meta_path, expected, strict=True)))
    need(len(sys.path_hooks) == 2 and sys.path_hooks[0] is zipimport.zipimporter)
    hook = sys.path_hooks[1]
    need(
        type(hook) is types.FunctionType
        and hook.__module__ == "_frozen_importlib_external"
        and hook.__qualname__ == "FileFinder.path_hook.<locals>.path_hook_for_FileFinder"
        and hook.__code__.co_filename == "<frozen importlib._bootstrap_external>"
        and hook.__code__.co_freevars == ("cls", "loader_details")
        and hook.__closure__ is not None
        and len(hook.__closure__) == 2
    )
    cls, details = (cell.cell_contents for cell in hook.__closure__)
    need(cls is machinery.FileFinder and type(details) is tuple and len(details) == 3)
    loader_roles = (
        (machinery.ExtensionFileLoader, machinery.EXTENSION_SUFFIXES),
        (machinery.SourceFileLoader, machinery.SOURCE_SUFFIXES),
        (machinery.SourcelessFileLoader, machinery.BYTECODE_SUFFIXES),
    )
    for (loader, suffixes), (want, want_suffixes) in zip(details, loader_roles, strict=True):
        need(loader is want and suffixes == want_suffixes)
    suffixes = machinery.EXTENSION_SUFFIXES
    need(
        type(suffixes) is list
        and suffixes == _imp.extension_suffixes()
        and 3 <= len(suffixes) <= 4
        and len(set(suffixes)) == len(suffixes)
        and suffixes[0] == ".cpython-312-x86_64-linux-gnu.so"
        and suffixes[-1] == ".so"
        and set(suffixes[1:-1]) <= {".abi3.so", ".abi3-x86_64-linux-gnu.so"}
        and ".abi3.so" in suffixes
        and machinery.SOURCE_SUFFIXES == [".py"]
        and machinery.BYTECODE_SUFFIXES == [".pyc"]
    )
    need(zipimport.__spec__.origin == "frozen")
    need(sys.path == STOCK_PATH)
    return tuple(sys.meta_path), tuple(sys.path_hooks)


def stock_cache():
    cache = dict(sys.path_importer_cache)
    for path, loader in cache.items():
        need(
            type(path) is str
            and (path == STOCK_PATH[0] or path == STOCK_PATH[1] or path.startswith(STOCK_PATH[1] + "/"))
            and (loader is None or (type(loader) is machinery.FileFinder and loader.path == path))
        )
    need(type(zipimport._zip_directory_cache) is dict and not zipimport._zip_directory_cache)
    return cache


def cache_matches(before):
    return set(sys.path_importer_cache) == set(before) and all(
        sys.path_importer_cache[k] is v for k, v in before.items()
    )


def source_entry(spec, name, importer, path):
    return (
        spec is not None
        and spec.name == name
        and spec.loader is importer
        and spec.has_location
        and spec.origin == path + "/" + name + ".py"
        and spec.submodule_search_locations is None
    )


def no_collisions(names, path, modules, importers, zipdirs):
    return not any(name in modules for name in names) and path not in importers and path not in zipdirs


def read_exact(fd, length):
    need(0 < length <= ARCHIVE_CAP)
    out = bytearray()
    while len(out) < length:
        data = os.pread(fd, length - len(out), len(out))
        need(data)
        out.extend(data)
    need(os.pread(fd, 1, length) == b"")
    return bytes(out)


def write_exact(fd, raw):
    at = 0
    while at < len(raw):
        count = os.write(fd, raw[at:])
        need(0 < count <= len(raw) - at)
        at += count


def verify_sealed(fd, raw, expected_mark, path, owned):
    row = os.fstat(fd)
    need(
        stat.S_ISREG(row.st_mode)
        and not row.st_mode & 0o111
        and row.st_nlink == 0
        and row.st_uid == os.getuid()
        and row.st_gid == os.getgid()
        and mark(row) == expected_mark
        and row.st_size == len(raw)
    )
    need(fcntl.fcntl(fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC and fcntl.fcntl(fd, fcntl.F_GET_SEALS) == SEALS)
    need(
        read_exact(fd, len(raw)) == raw
        and os.readlink(path) == "/memfd:" + ANON_NAME + " (deleted)"
        and mark(os.stat(path)) == expected_mark
    )
    duplicate = os.open(path, os.O_RDONLY | os.O_CLOEXEC | os.O_NONBLOCK)
    try:
        fd_roster(owned | {duplicate})
        need(
            duplicate not in owned
            and mark(os.fstat(duplicate)) == expected_mark
            and fcntl.fcntl(duplicate, fcntl.F_GETFD) == fcntl.FD_CLOEXEC
            and fcntl.fcntl(duplicate, fcntl.F_GET_SEALS) == SEALS
            and read_exact(duplicate, len(raw)) == raw
        )
    finally:
        os.close(duplicate)
    need(
        mark(os.fstat(fd)) == expected_mark
        and mark(os.stat(path)) == expected_mark
        and fcntl.fcntl(fd, fcntl.F_GET_SEALS) == SEALS
    )
    fd_roster(owned)


def sealed_archive(custody, raw):
    need(
        fcntl.F_SEAL_SEAL == 1
        and fcntl.F_SEAL_SHRINK == 2
        and fcntl.F_SEAL_GROW == 4
        and fcntl.F_SEAL_WRITE == 8
        and os.MFD_CLOEXEC == 1
        and os.MFD_ALLOW_SEALING == 2
        and len(custody.owned) < 120
    )
    fd = custody.remember(os.memfd_create(ANON_NAME, os.MFD_CLOEXEC | os.MFD_ALLOW_SEALING | MFD_NOEXEC_SEAL))
    initial = os.fstat(fd)
    need(
        stat.S_ISREG(initial.st_mode)
        and not initial.st_mode & 0o111
        and initial.st_nlink == 0
        and (initial.st_uid, initial.st_gid) == custody.owner
        and initial.st_size == 0
        and fcntl.fcntl(fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC
        and fcntl.fcntl(fd, fcntl.F_GET_SEALS) == F_SEAL_EXEC
    )
    custody.identity(mark(initial))
    fd_roster(custody.owned)
    write_exact(fd, raw)
    need(read_exact(fd, len(raw)) == raw)
    need(fcntl.fcntl(fd, fcntl.F_ADD_SEALS, 0x0F) == 0 and fcntl.fcntl(fd, fcntl.F_GET_SEALS) == SEALS)
    archive_mark = mark(os.fstat(fd))
    archive_path = "/proc/self/fd/" + str(fd)
    verify_sealed(fd, raw, archive_mark, archive_path, custody.owned)
    return fd, archive_mark, archive_path


def stock_modules_match(before):
    return set(sys.modules) >= set(before) and all(sys.modules[k] is v for k, v in before.items())


def selected_imports(path, cached, modules_before, hooks, module_names):
    need(module_names in (MODULE_NAMES, MODULE_NAMES + (M3_PROFILE_MODULE,)))
    modules = set(module_names)
    need(
        no_collisions(modules, path, sys.modules, sys.path_importer_cache, zipimport._zip_directory_cache)
        and stock_modules_match(modules_before)
    )
    importer = zipimport.zipimporter(path)
    need(type(importer) is zipimport.zipimporter and importer.archive == path and importer.prefix == "")
    need(set(zipimport._zip_directory_cache) == {path})
    sys.path_importer_cache[path] = importer
    for role in module_names:
        need(machinery.BuiltinImporter.find_spec(role) is None and machinery.FrozenImporter.find_spec(role) is None)
        need(source_entry(importer.find_spec(role), role, importer, path))
        need(source_entry(machinery.PathFinder.find_spec(role, [path]), role, importer, path))
    need(
        importer.find_spec("flitz_current_held_missing") is None
        and machinery.PathFinder.find_spec("flitz_current_held_missing", [path]) is None
        and identity_roster() == hooks
        and set(sys.modules) == set(modules_before)
        and stock_modules_match(modules_before)
        and set(sys.path_importer_cache) == set(cached) | {path}
        and all(sys.path_importer_cache[k] is v for k, v in cached.items())
        and not STICKY
    )
    sys.path[:] = [path]
    try:
        # Ordinary static imports only; the fixed immutable archive is the
        # sole import path and every role's exact stock spec was preflighted.
        import flitz_native_coverage_hosted as producer
        import flitz_security_coverage as coverage
        import flitz_security_current_held as held
        import flitz_security_current_receipt as current
        import flitz_security_event_route as event
        import flitz_security_route as route

        resolved = (coverage, producer, route, event, current, held)
        if module_names != MODULE_NAMES:
            import flitz_source_policy_v2 as shadow

            need(shadow.route is route)
            resolved += (shadow,)
        for role, module in zip(module_names, resolved, strict=True):
            need(
                sys.modules[role] is module
                and module.__file__ == path + "/" + role + ".py"
                and module.__package__ == ""
                and source_entry(module.__spec__, role, importer, path)
            )
        need(
            event.coverage is coverage
            and event.route is route
            and current.host is producer
            and current.coverage is coverage
            and current.event_route is event
            and current.route is route
            and held.current is current
            and held.route is route
            and set(sys.modules) == set(modules_before) | modules
            and stock_modules_match(modules_before)
            and sys.path == [path]
            and not STICKY
        )
    finally:
        sys.path[:] = STOCK_PATH
    need(identity_roster() == hooks and sys.path_importer_cache[path] is importer)
    return resolved, importer


def import_repeat(resolved, importer, path, cached, modules_before, hooks, module_names):
    need(module_names in (MODULE_NAMES, MODULE_NAMES + (M3_PROFILE_MODULE,)))
    modules = set(module_names)
    need(
        identity_roster() == hooks
        and set(sys.modules) == set(modules_before) | modules
        and stock_modules_match(modules_before)
        and not STICKY
        and set(sys.path_importer_cache) == set(cached) | {path}
        and all(sys.path_importer_cache[k] is v for k, v in cached.items())
        and sys.path_importer_cache[path] is importer
        and set(zipimport._zip_directory_cache) == {path}
    )
    for role, module in zip(module_names, resolved, strict=True):
        need(
            sys.modules[role] is module
            and module.__file__ == path + "/" + role + ".py"
            and module.__package__ == ""
            and source_entry(module.__spec__, role, importer, path)
        )
    coverage, producer, route, event, current, held = resolved[:6]
    if module_names != MODULE_NAMES:
        need(len(resolved) == 7 and resolved[6].route is route)
    need(
        event.coverage is coverage
        and event.route is route
        and current.host is producer
        and current.coverage is coverage
        and current.event_route is event
        and current.route is route
        and held.current is current
        and held.route is route
    )


def closed_result(result):
    expected = {
        "schema",
        "state",
        "repository",
        "objectFormat",
        "head",
        "tree",
        "run",
        "attempt",
        "receiptSHA256",
        "censusSHA256",
        "privateLeaves",
        "privateBytes",
        "sourceLeaves",
        "sourceBytes",
        "declaredDistinctObjects",
        "physicalAuthority",
        "sourceAuthority",
        "actualCoverage",
        "scannerExecution",
        "invocationAuthorized",
        "uploadAuthorized",
        "newSkipAuthorized",
    }
    need(type(result) is dict and set(result) == expected)
    need(
        result["schema"] == "flitz-native-current-held-snapshot/1"
        and result["state"] == "HELD_SNAPSHOT_RELATION"
        and type(result["attempt"]) is int
        and result["attempt"] == 1
        and all(type(result[k]) is int for k in ("privateLeaves", "sourceLeaves", "declaredDistinctObjects"))
        and result["privateLeaves"] == 37
        and result["sourceLeaves"] == 10
        and result["declaredDistinctObjects"] == 54
        and type(result["privateBytes"]) is int
        and 0 <= result["privateBytes"] <= 192 * MIB
        and type(result["sourceBytes"]) is int
        and 0 < result["sourceBytes"] <= 8 * MIB
        and strong(result["receiptSHA256"])
        and strong(result["censusSHA256"])
        and result["physicalAuthority"] == result["sourceAuthority"] == "EXTERNAL_PRECONDITION"
        and result["actualCoverage"] == "UNASSESSED"
        and all(
            result[k] is False
            for k in ("scannerExecution", "invocationAuthorized", "uploadAuthorized", "newSkipAuthorized")
        )
    )
    return result


# One exact FS-only current shadow profile (rebind fixed source roles after any V1 change).
M3_PROFILE_REPO = "strmt7/FlitzFS"
M3_PROFILE_PATH = "tools/ci/flitz_source_policy_v2.py"
M3_PROFILE_MODULE = "flitz_source_policy_v2"
M3_PROFILE_ARCHIVE = (177493, "c8a302321cbcd7cfee4ff667bcbbbec3870e24606f1d7458880c54daa6e7545e")
M3_PROFILE_FIXED = (
    (
        "LICENSING.md",
        66146,
        "ed3ad21166595d6075587c7112710ed48f3334ce004dc73c6aa0508ee3f5beb7",
        "a54c00fcd85a0ff61b0f9a83c4d719d6fe3e1e02",
    ),
    (
        "tools/ci/build_windows_h10_local_bridge_stage_b2.ps1",
        58091,
        "97651a764608b6bdc1bda77bf18f2a85f4b6875b207b9915df347e30f0002d8a",
        "4329fed78d4346e281d5d974a76cbf547e577662",
    ),
    (
        "tools/ci/clang_public_push_route_policy.json",
        217155,
        "5642bb7178f694d598fbf43ad3c0622e5062ae9d7a4044217374e77b9a0c3b56",
        "dd3be6561fcfd62d655382ed2b7c6ae6472ba8d1",
    ),
    (
        "tools/ci/flitz_source_policy_v2.py",
        38414,
        "9b9acd940aa92f1d291c3ea1a485e326a6f7e8c3794abe1b3f1a880da53fa395",
        "e7e0d702c6dfdb302402ce615a5b3e3278234c2a",
    ),
)
M3_PROFILE_COUNTS = (193, 31, 3, 530, 1315)
M3_HISTORY = (
    '{"head":"ca6c8bdbcd81b2ae9a549080eede2983a3664194",'
    '"objectFormat":"sha1",'
    '"recordSHA256":"d68a1e933d4669e2d77ec10a0b09cf51d77274c90993b8c817842ff49e8de8e9",'
    '"repository":"strmt7/FlitzFS",'
    '"schema":"flitz-fs-v1-historical-source-anchor/1",'
    '"tree":"153ef8b982e3862d94b867f5f50a820a6de4797a",'
    '"v1PolicySHA256":"26df345b676e0b17c50cd884da3d0af3a475ed414d5e796410ab7a6d4d3b3e23"}\n'
).encode("ascii")
M3_HISTORY_SHA256 = "5f65abffe55f6da7840fa2b627340371ebe4aede398aaf45ce028ad7b97558f6"
M3_HISTORY_PROOF_SHA256 = "d68a1e933d4669e2d77ec10a0b09cf51d77274c90993b8c817842ff49e8de8e9"


def current_shadow_projection(current, coverage, shadow, result, snapshot, verifier_entry):
    # This is called only after this invocation independently validates the
    # original complete held relation. The already-held full native packet
    # is the sole source of additional bytes; no new Git or supplier command.
    need(result["repository"] == M3_PROFILE_REPO and result["objectFormat"] == "sha1")
    need(
        type(verifier_entry) is dict
        and set(verifier_entry) == {"raw", "mark"}
        and type(verifier_entry["raw"]) is bytes
        and pin(verifier_entry["raw"]) == M3_PROFILE_FIXED[-1][1:3]
    )
    need(shadow.FS_REPO == M3_PROFILE_REPO and shadow.FS_VERIFIER == M3_PROFILE_PATH)
    need(tuple(row[0] for row in M3_PROFILE_FIXED) == shadow.FS_FIXED_BODIES)
    private = snapshot["private"]
    census_raw = private["native-private-census.json"]["raw"]
    commit_raw = private["commit.stdout"]["raw"]
    listing = private["listing.stdout"]["raw"]
    sizes = private["batch-check.stdout"]["raw"]
    packet = private["batch.stdout"]["raw"]
    request = private["objects.stdin"]["raw"]
    census = current.json_record(census_raw, current.MAX_META)
    need(
        census["head"] == result["head"]
        and census["tree"] == result["tree"]
        and census["censusSHA256"] == result["censusSHA256"]
        and census["format"] == "sha1"
        and census["repository"] == M3_PROFILE_REPO
    )
    need(coverage.canonical(census) == census_raw)
    rows = {r["path"]: r for r in census["rows"]}
    need(len(rows) == len(census["rows"]) == census["trackedLeaves"])
    want_by_oid = {}
    total = 0
    for path, extent, sha, oid in M3_PROFILE_FIXED:
        known = rows.get(path)
        need(
            known is not None
            and known["mode"] == "100644"
            and known["native"] == oid
            and known["bytes"] == extent
            and known["sha256"] == sha
            and type(extent) is int
            and 0 < extent <= (256 * 1024 if path == "LICENSING.md" else MIB)
            and extent <= 4 * MIB - total
            and oid not in want_by_oid
        )
        total += extent
        want_by_oid[oid] = (path, extent, sha)
    need(sum(row["native"] in want_by_oid for row in census["rows"]) == len(M3_PROFILE_FIXED))
    expected, nodes, payload = current.packet_plan("sha1", 40, result["tree"], listing, request, sizes, packet)
    need(nodes == census["treeObjects"] and payload == census["uniqueBytes"])
    # The first full validation rehashed every blob. This second bounded
    # pass joins the exact framing/order through EOF and copies only four
    # prereviewed body roles, never the entire packet or any arbitrary path.
    reader, finish = current.packet_reader(expected, packet)
    selected = {}
    for oid, extent, _header in expected:
        n, chunks = reader(oid)
        need(n == extent)
        if oid not in want_by_oid:
            continue
        path, wanted, sha = want_by_oid[oid]
        need(n == wanted and path not in selected)
        body = bytearray()
        for chunk in chunks:
            need(type(chunk) is bytes and 0 < len(chunk) <= min(1024**2, n - len(body)))
            body.extend(chunk)
        raw = bytes(body)
        need(len(raw) == wanted and pin(raw) == (wanted, sha) and coverage.native("sha1", "blob", raw) == oid)
        selected[path] = raw
    finish()
    need(
        len(selected) == len(M3_PROFILE_FIXED)
        and sum(len(raw) for raw in selected.values()) == total
        and selected[M3_PROFILE_PATH] == verifier_entry["raw"]
        and hashlib.sha256(M3_HISTORY).hexdigest() == M3_HISTORY_SHA256
    )
    relation_raw = coverage.canonical(result)
    approval = shadow.FsShadowApproval(
        M3_PROFILE_REPO,
        "sha1",
        result["head"],
        result["tree"],
        result["run"],
        result["attempt"],
        hashlib.sha256(relation_raw).hexdigest(),
        result["censusSHA256"],
        hashlib.sha256(census_raw).hexdigest(),
        result["receiptSHA256"],
        M3_HISTORY_SHA256,
        M3_HISTORY_PROOF_SHA256,
        M3_PROFILE_FIXED,
        M3_PROFILE_COUNTS,
    )
    projected = shadow.project_fs_v1_shadow(
        approval,
        relation_raw,
        census_raw,
        commit_raw,
        M3_HISTORY,
        tuple((path, selected[path]) for path, *_ in M3_PROFILE_FIXED),
    )
    need(
        projected["schema"] == "flitz-fs-native-v1-shadow-projection/1"
        and projected["head"] == result["head"]
        and projected["tree"] == result["tree"]
        and projected["run"] == result["run"]
        and projected["attempt"] == 1
        and projected["actualManifest"] == "V2_MANIFEST_ABSENT"
        and projected["actualV2Authority"] == "HOLD"
        and projected["syntheticGeneration"] == 2
        and projected["syntheticLastDiff"] == 3
        and projected["coverage"] == projected["rights"] == "UNASSESSED"
        and all(
            projected[k] is False
            for k in (
                "scannerExecution",
                "invocationAuthorized",
                "uploadAuthorized",
                "newSkipAuthorized",
                "historicalRearm",
            )
        )
    )
    return projected | {
        "selectedBodyRoles": len(selected),
        "selectedBodyBytes": total,
        "packetReused": True,
        "extraVerifierSameHeld": True,
    }


# Exact immutable observed C1 ancestor chain, no runtime authority from constants.
C1_HOST_BEFORE = "f6a0c24316e873dfcd1f5e79eeeecf982f99a2d0"
C1_OLD_HEAD = "e5c0ca6050f2d8f543475e9df2c95fce60f75fe5"
C1_ENROLL_HEAD = "3862558946392e2616d068138a4fe92d5d882648"
C1_OLD_PARENT = "89e10bf04f9f86884423be0abb34a20744e54aef"
C1_PRIOR_PACKET_PIN = (1308675, "d14b03ea8ddc81ee01ccde61428c04f3861703b14c4604bef8135f2769876eba")
C1_PRIOR_REQUEST_PIN = (902, "e6ee44f5499f5c2174111d14a11106bee66c6c14b96a61f990e696f5d3b73ecd")
C1_PRIOR_OBJECTS = (
    (
        "commit:e5c0ca6050f2d8f543475e9df2c95fce60f75fe5",
        "commit",
        "e5c0ca6050f2d8f543475e9df2c95fce60f75fe5",
        330,
        "270d70cdb64839554503e9fdb3345ee22f91e41ed0f7bfdf2c32ab08917f52ed",
        "14273644c7fda998a7b5cf0623498b150fab7999872407d68c2c5a51c6d0ba70",
    ),
    (
        "commit:3862558946392e2616d068138a4fe92d5d882648",
        "commit",
        "3862558946392e2616d068138a4fe92d5d882648",
        336,
        "e0262b9c6cae042794ea5fc931092feabf59fe18432e7edecce06451879567cf",
        "beffe493c783f258a9ab99d9c2a09ceb12535c9ba29f45a8e5d87c2b3b0c4d4c",
    ),
    (
        "commit:42e70ff74694fcc530838b86f575f438b78be4e4",
        "commit",
        "42e70ff74694fcc530838b86f575f438b78be4e4",
        332,
        "28c725bfd7e585da2074c99f44d6ae9e2977410cbca08fbda79334958d30be99",
        "67bcc2b547c6a6c46b7f89c4956c16ad30458e91674519a4a7b361c2b86ee36c",
    ),
    (
        "commit:989301d4aa4feb37f3e0e334ca05abf165f2ce06",
        "commit",
        "989301d4aa4feb37f3e0e334ca05abf165f2ce06",
        327,
        "664cb8591339947a1a907657908e184bff2fd4fdc5ad0627aa89cf1b893f01c3",
        "1bb6d613b2d91ba3577e3677a3ae5dfa401d5da2ea1ca959c4ce32a569573ea7",
    ),
    (
        "commit:224d4e1c557cb68c866013e25782c175d3413292",
        "commit",
        "224d4e1c557cb68c866013e25782c175d3413292",
        320,
        "eb0c8e68ce9dd2de0da2d28ca457e7c492da1e445638298ba622c5822fcc7c73",
        "b6f5cdfc55fca9c502c200dd8e45f2f6b16232c3b699517e4f5f84240aee5077",
    ),
    (
        "commit:f6a0c24316e873dfcd1f5e79eeeecf982f99a2d0",
        "commit",
        "f6a0c24316e873dfcd1f5e79eeeecf982f99a2d0",
        322,
        "dd749c9db30ec13f5cc710619a287ba1693443025ed404d716b90453a4bda824",
        "7c8b9ab555c8f1b3f0d6a97aa88d8cd1465f88f482935574fe6f2edb3d875819",
    ),
    (
        ".github/workflows/clang-fs-l0-configuration.yml",
        "blob",
        "076fdc755869fe0d80084be663d1368819beca0e",
        99673,
        "b3ea9e0cf52d1b1acd273db16a8dfb10d4fcab2887d718b5ae70c3445291feb2",
        "2a4c46fac44863aaf4869e05f5f10369c4ac26501986adf1883614e442da8a35",
    ),
    (
        ".github/workflows/clang-known-calibration.yml",
        "blob",
        "54333966353d7b03d1d78ab2d9fcf704ea8e5e62",
        4771,
        "f5fbf793dafa75886a02184af52dc4338ae5ac5747bcc7867679001350a96844",
        "f0b8acc7be454dd73dab164710f7bbb9c859ffae2ee2a1bc9fa930e11c891584",
    ),
    (
        "LICENSING.md",
        "blob",
        "a54c00fcd85a0ff61b0f9a83c4d719d6fe3e1e02",
        66146,
        "ed3ad21166595d6075587c7112710ed48f3334ce004dc73c6aa0508ee3f5beb7",
        "c8a1152e5214dbf706ee4c4be6657bf5a365937250aaafbb84b0cd33d2a2687a",
    ),
    (
        "tools/ci/clang_fs_l0_analyzer.py",
        "blob",
        "38772dfa7be4332c51847d45a0405bace6087c47",
        69696,
        "2901438a41c2ddf28becef0eb2c1eda4b1dc6721d0de7dd52758b140112b17f0",
        "83eadeec3ce1a1fb64b27c57b51f36c6c612af1cec967bfd5cb6b991cfb0df03",
    ),
    (
        "tools/ci/clang_fs_l0_configure.py",
        "blob",
        "f4fb789b0dd202bdb116c54a0bd6da3ad6763fd5",
        37007,
        "ca5596aa27663a3a0ed257d1b732a24456bbef620cc0c8c819ae96745fa6872c",
        "2ca8ad049e89bba0d33518c46e27ae0ceeb44bf3f04c4dd5eed13fa90647d0a2",
    ),
    (
        "tools/ci/clang_known_calibration.py",
        "blob",
        "f8d928526d1a83d2b7be4efdd713504d048ca1bc",
        41810,
        "ae0c8ab2b4859c5908bc920c0ae50f1a3f31a83d0bd0354d21cfd49ba284e23f",
        "0000f066d96d53a80380032889102e3402278d2461b7860cbd0517ade14b4558",
    ),
    (
        "tools/ci/clang_public_push_route_policy.json",
        "blob",
        "dd3be6561fcfd62d655382ed2b7c6ae6472ba8d1",
        217155,
        "5642bb7178f694d598fbf43ad3c0622e5062ae9d7a4044217374e77b9a0c3b56",
        "5375fe84b77e4d156d5357625db9a823e6cbe596244162fbf938ffd50bfeef6e",
    ),
    (
        "tools/ci/flitz_source_policy_v2.py",
        "blob",
        "e7e0d702c6dfdb302402ce615a5b3e3278234c2a",
        38414,
        "9b9acd940aa92f1d291c3ea1a485e326a6f7e8c3794abe1b3f1a880da53fa395",
        "81edbc1f4e913edb6d70f877328156fe7f69eb403c76dd9e87defcb848ab1738",
    ),
    (
        "tools/ci/test_clang_fs_l0_analyzer.py",
        "blob",
        "d5126e98960ca47f1d6f38788cf537385ec5abf7",
        36719,
        "89dccc87869b91960256e3e5c97ffdf2b315616c753e7618785defb02169b279",
        "ed7dfc6e3079acf1e03697a560297abb57548cfb6f2d6329f256051520e92cfc",
    ),
    (
        "tools/ci/test_clang_fs_l0_profile.py",
        "blob",
        "47a114df2e47196c2babb05df4e7cf2c2104147f",
        129599,
        "9cf5557aecf1eecf71f66d6532831a49c60074cd535bb8c391d861be60d390b8",
        "ffa679707342832236b566e30963575fc9b32eb451a5c036aa2b29480f489c8d",
    ),
    (
        "tools/ci/test_clang_known_calibration.py",
        "blob",
        "497805a1b527bb10d9a383f95a3c297c1a077636",
        16210,
        "8f1cd598abd2c9b5429bd068f6d9e4a95b981bd6895dbf9223734a9593c3d520",
        "06715dbf0746722e76d6a97e072213a0e718e4db72391ed327a95407593c529e",
    ),
    (
        "tools/ci/test_clang_public_push_route.py",
        "blob",
        "6e92b553ccd0a5cc844eaeee20dbb486412a9a6e",
        129103,
        "c50e0c39bb07fea1974a1460e01ebc80a97974f1041dbad914612f32fc95bea5",
        "e6586713e14843c712f2fb4335b503d3e45d751b603ca08ec3f65bf23bf4ec54",
    ),
    (
        "tools/ci/test_flitz_source_policy_v2.py",
        "blob",
        "82caf51aed8e9c73ff89f6ced1f0d737084e2732",
        40597,
        "9d1db33b9d9d622267fb8faa9247603feb97a702a90fb8830e5f9d24e8cd9b63",
        "ce791308f8f916fe62c7b4c5c24bc5694edd17b9a8b9e374a9e1ce746fa94b3f",
    ),
    (
        ".github/workflows/flitz-security-coverage-receipt.yml",
        "blob",
        "0d448bbf427e3ebb10b3795a4d5ce39c2fda4a27",
        95794,
        "9116997b02c0c01ea0956b56691bf39ff8735ce0cef59fb0ac16511c396b67f7",
        "d73ad8db0b3e51d0af66de1acc1aedbc4f06820a7553e4a16b6be9d26be33466",
    ),
    (
        "tools/ci/flitz_security_current_held_bootstrap.py",
        "blob",
        "6f1523392059e8a0c7c3d2bff412d9bd22b9516e",
        57957,
        "a66911254a8d80a3edf3e4f281e140a96e815ff701aad8d7241f0044e7afd4ff",
        "907b646442842bb46406d4a4fe1034c35dc2cb92a5374ae2eb1d0dfd92a5be39",
    ),
    (
        ".github/workflows/p0-cfapi-local-compressed-read.yml",
        "blob",
        "a82b1c0f7efd14d69a1c6307686a6fd21e31d462",
        224888,
        "d4af4783d5a136cafdd495d0973e41ef096803d2c9c1f9c37902586aa9b70dfc",
        "c50de6e69510c339ea7cc893a5120abb6f122d0a0a258ec9cd96dc14732e03c9",
    ),
)
C1_ACTUAL_RELATIONS = (
    '{"actualCoverage":"UNASSESSED","attempt":1,"censusSHA256":"9e6a9c1a7ae5964699d93e4978e3a642d090d74f0b1fd8abc79e09309fdc01b0","declaredDistinctObjects":54,"head":"e5c0ca6050f2d8f543475e9df2c95fce60f75fe5","invocationAuthorized":false,"newSkipAuthorized":false,"objectFormat":"sha1","physicalAuthority":"EXTERNAL_PRECONDITION","privateBytes":47490719,"privateLeaves":37,"receiptSHA256":"cda586ed2977ff5e1c6ccfbcec1f7cfa8d1abbb23838980469391c00711aa73c","repository":"strmt7/FlitzFS","run":"52054844183","scannerExecution":false,"schema":"flitz-native-current-held-snapshot/1","sourceAuthority":"EXTERNAL_PRECONDITION","sourceBytes":348730,"sourceLeaves":10,"state":"HELD_SNAPSHOT_RELATION","tree":"286aca141295f2b81682ab82af721170e555626a","uploadAuthorized":false}\n'.encode(
        "ascii"
    ),
    '{"actualCoverage":"UNASSESSED","attempt":1,"censusSHA256":"67fdef53d182cdeacc3323f24fc0fa6c270e07930456c83d493d9a73532a01d0","declaredDistinctObjects":54,"head":"3862558946392e2616d068138a4fe92d5d882648","invocationAuthorized":false,"newSkipAuthorized":false,"objectFormat":"sha1","physicalAuthority":"EXTERNAL_PRECONDITION","privateBytes":47586659,"privateLeaves":37,"receiptSHA256":"fa8b16b448061cfafddde1dcca94978c31c54073f05b8b7355321685b62c1afc","repository":"strmt7/FlitzFS","run":"52056884777","scannerExecution":false,"schema":"flitz-native-current-held-snapshot/1","sourceAuthority":"EXTERNAL_PRECONDITION","sourceBytes":348730,"sourceLeaves":10,"state":"HELD_SNAPSHOT_RELATION","tree":"abae1620b4926a0579df01cdfa490bbbbc5d85bb","uploadAuthorized":false}\n'.encode(
        "ascii"
    ),
    '{"actualCoverage":"UNASSESSED","attempt":1,"censusSHA256":"6f4eeb9d120f0da086012fa78517749743fd3f3ce8b59f826a88912aabdb1fa5","declaredDistinctObjects":54,"head":"42e70ff74694fcc530838b86f575f438b78be4e4","invocationAuthorized":false,"newSkipAuthorized":false,"objectFormat":"sha1","physicalAuthority":"EXTERNAL_PRECONDITION","privateBytes":47803584,"privateLeaves":37,"receiptSHA256":"3326f79a044b5b4b5b188aad4026622b5db7db2e3ac386160837e7be6c0f28f5","repository":"strmt7/FlitzFS","run":"52057697994","scannerExecution":false,"schema":"flitz-native-current-held-snapshot/1","sourceAuthority":"EXTERNAL_PRECONDITION","sourceBytes":348730,"sourceLeaves":10,"state":"HELD_SNAPSHOT_RELATION","tree":"ddfc65fe8c91f0df77d9aa15f32cca5871aa59df","uploadAuthorized":false}\n'.encode(
        "ascii"
    ),
    '{"actualCoverage":"UNASSESSED","attempt":1,"censusSHA256":"695f06a5d8df31520d6918d503a03a5a0dc6f44a6aa0a65d82d23400ec70cece","declaredDistinctObjects":54,"head":"989301d4aa4feb37f3e0e334ca05abf165f2ce06","invocationAuthorized":false,"newSkipAuthorized":false,"objectFormat":"sha1","physicalAuthority":"EXTERNAL_PRECONDITION","privateBytes":47809062,"privateLeaves":37,"receiptSHA256":"1958cb52b759f6e228c5226a8999a54663b027ff1a4a641dcf0d37cc9fc09d31","repository":"strmt7/FlitzFS","run":"52058806471","scannerExecution":false,"schema":"flitz-native-current-held-snapshot/1","sourceAuthority":"EXTERNAL_PRECONDITION","sourceBytes":348730,"sourceLeaves":10,"state":"HELD_SNAPSHOT_RELATION","tree":"3e4ac3e9adaf7d7efc48e67c143ef15417cea7a8","uploadAuthorized":false}\n'.encode(
        "ascii"
    ),
    '{"actualCoverage":"UNASSESSED","attempt":1,"censusSHA256":"6d7a8227949b541ef45043ba34f777394ef40031c865f3b678d328c74d0ca2c6","declaredDistinctObjects":54,"head":"224d4e1c557cb68c866013e25782c175d3413292","invocationAuthorized":false,"newSkipAuthorized":false,"objectFormat":"sha1","physicalAuthority":"EXTERNAL_PRECONDITION","privateBytes":47811542,"privateLeaves":37,"receiptSHA256":"634428944ed611058ddd9d7c8c375f75afd5b59ced230198c891f6b526474688","repository":"strmt7/FlitzFS","run":"52059283432","scannerExecution":false,"schema":"flitz-native-current-held-snapshot/1","sourceAuthority":"EXTERNAL_PRECONDITION","sourceBytes":348730,"sourceLeaves":10,"state":"HELD_SNAPSHOT_RELATION","tree":"d5697b554e3dab913f90911bd0db2b36ba501741","uploadAuthorized":false}\n'.encode(
        "ascii"
    ),
    '{"actualCoverage":"UNASSESSED","attempt":1,"censusSHA256":"b13a6dfb68799a50d478b7c6532c413509000204773c34085d31f2cacdfba91b","declaredDistinctObjects":54,"head":"f6a0c24316e873dfcd1f5e79eeeecf982f99a2d0","invocationAuthorized":false,"newSkipAuthorized":false,"objectFormat":"sha1","physicalAuthority":"EXTERNAL_PRECONDITION","privateBytes":47814593,"privateLeaves":37,"receiptSHA256":"19d97283c517830ee9dba70e468ae84ec67a8ce1ad4d4141dd35db9e76d4ddcf","repository":"strmt7/FlitzFS","run":"52060430356","scannerExecution":false,"schema":"flitz-native-current-held-snapshot/1","sourceAuthority":"EXTERNAL_PRECONDITION","sourceBytes":348730,"sourceLeaves":10,"state":"HELD_SNAPSHOT_RELATION","tree":"84d2e24ced778e2833191e2be5c04ed284f881a4","uploadAuthorized":false}\n'.encode(
        "ascii"
    ),
)
C1_ACTUAL_RELATION_SHA = (
    "1a9ccb540cc99e57e946e1a528a5edd7c726b3129fb7e22aa680d9a3965a56ae",
    "7d4c242421eac2f019b01d2c4258feb9c14762c886fc0138fb18d42406ffac2d",
    "f84741b0d1f1ead39d8dd5a74fe908e3d350130535e7ca33b2c7c25bdb31ca1b",
    "b901d4c1855ab36f0be49a72170e93259a0900617be327df033da6f57ef90b5e",
    "d11c4339501f1d9c0780fd3606df037390997a74a6393c1cb5f4a3fbe4966c44",
    "b4cd741fff395437172207f5a52fc6184a26d3bbca7ece2c8765425a99ad5275",
)
C1_CHAIN = (
    "e5c0ca6050f2d8f543475e9df2c95fce60f75fe5",
    "3862558946392e2616d068138a4fe92d5d882648",
    "42e70ff74694fcc530838b86f575f438b78be4e4",
    "989301d4aa4feb37f3e0e334ca05abf165f2ce06",
    "224d4e1c557cb68c866013e25782c175d3413292",
    "f6a0c24316e873dfcd1f5e79eeeecf982f99a2d0",
)
C1_HOST_PRIOR = {
    ".github/workflows/flitz-security-coverage-receipt.yml": (
        95794,
        "9116997b02c0c01ea0956b56691bf39ff8735ce0cef59fb0ac16511c396b67f7",
        "0d448bbf427e3ebb10b3795a4d5ce39c2fda4a27",
    ),
    "tools/ci/flitz_security_current_held_bootstrap.py": (
        57957,
        "a66911254a8d80a3edf3e4f281e140a96e815ff701aad8d7241f0044e7afd4ff",
        "6f1523392059e8a0c7c3d2bff412d9bd22b9516e",
    ),
}
C1_INTERIM = (
    ".github/workflows/p0-cfapi-local-compressed-read.yml",
    (
        (
            224888,
            "d4af4783d5a136cafdd495d0973e41ef096803d2c9c1f9c37902586aa9b70dfc",
            "a82b1c0f7efd14d69a1c6307686a6fd21e31d462",
        ),
        (
            441817,
            "0503d27dbb6543ac9523b3f0dbfee2e910dc6fa256fab69e611b530c543ad793",
            "5c53af16d384405804b606b0eac6b752826c5c70",
        ),
        (
            447251,
            "1aa42a7f32dd548262674b81f2830de0e542cf22daf840c9fa5d705a2800805b",
            "74b773edf00826148f6ffa9440b842f16f458eed",
        ),
        (
            449738,
            "fb003323fe2eb03e280a7f64af28000140884598f22f9a2854adf86c72b8e080",
            "5e6991d63ee85ddd4419e2e28d4361d1a9c9fb6f",
        ),
        (
            452836,
            "f1fec5a09f0a55d753947b24ddead14b03d28eb189af4274d174329551743fe7",
            "daaf3f31b7cd8c3a316e537ac6c5abbbbae61200",
        ),
    ),
)
C1_DELTA = (
    (
        ".github/workflows/clang-fs-l0-configuration.yml",
        "100644",
        (
            99673,
            "b3ea9e0cf52d1b1acd273db16a8dfb10d4fcab2887d718b5ae70c3445291feb2",
            "076fdc755869fe0d80084be663d1368819beca0e",
        ),
        (
            99673,
            "ae1882d4a773e1cbd908ea07d1e1e64567e29b086f8003703427dadd8a3b26bd",
            "a82d256f2b3124fcd0d6979eaed2ef267e1fa40b",
        ),
    ),
    (
        ".github/workflows/clang-known-calibration.yml",
        "100644",
        (
            4771,
            "f5fbf793dafa75886a02184af52dc4338ae5ac5747bcc7867679001350a96844",
            "54333966353d7b03d1d78ab2d9fcf704ea8e5e62",
        ),
        (
            4771,
            "10b0db2f557aa1ae8de2db99cb4c154c1d4e1bdee8ec905d539390dbe0c41372",
            "05803cfad5141659be936358a3c49100fa4b2679",
        ),
    ),
    (
        "LICENSING.md",
        "100644",
        (
            66146,
            "ed3ad21166595d6075587c7112710ed48f3334ce004dc73c6aa0508ee3f5beb7",
            "a54c00fcd85a0ff61b0f9a83c4d719d6fe3e1e02",
        ),
        (
            66602,
            "4c5997c99e8f5d5bc665d7d83b61827fb6cd28a6419392c63212bb26901c9773",
            "e283a075c779f550fde64d06f12025a5b0b61c05",
        ),
    ),
    (
        "tools/ci/clang_fs_l0_analyzer.py",
        "100644",
        (
            69696,
            "2901438a41c2ddf28becef0eb2c1eda4b1dc6721d0de7dd52758b140112b17f0",
            "38772dfa7be4332c51847d45a0405bace6087c47",
        ),
        (
            69696,
            "0f9ad6b32868502741626077f2ac2e3aafe4a2af4419dc7b6047f6db9471d4a1",
            "d05b73a1513ef6a37f1e749beeabd6b1fb9c23cb",
        ),
    ),
    (
        "tools/ci/clang_fs_l0_configure.py",
        "100644",
        (
            37007,
            "ca5596aa27663a3a0ed257d1b732a24456bbef620cc0c8c819ae96745fa6872c",
            "f4fb789b0dd202bdb116c54a0bd6da3ad6763fd5",
        ),
        (
            37007,
            "aa25c05bf77da28adc7d589fe2cbbbfa6f913182f4f3d3184969f6cf3d96a658",
            "59adb159e0c3349ac4fc41fd0eb2570d9941a033",
        ),
    ),
    (
        "tools/ci/clang_known_calibration.py",
        "100644",
        (
            41810,
            "ae0c8ab2b4859c5908bc920c0ae50f1a3f31a83d0bd0354d21cfd49ba284e23f",
            "f8d928526d1a83d2b7be4efdd713504d048ca1bc",
        ),
        (
            41810,
            "0d5a8e79d1598e6d5a6e34abedf30fd7a9488c5b2aa9d5f7f983bf4619029257",
            "0ac3c497d5c95694cf4d5d09e2c120115fbf6d1b",
        ),
    ),
    (
        "tools/ci/clang_public_push_route_policy.json",
        "100644",
        (
            217155,
            "5642bb7178f694d598fbf43ad3c0622e5062ae9d7a4044217374e77b9a0c3b56",
            "dd3be6561fcfd62d655382ed2b7c6ae6472ba8d1",
        ),
        (
            217169,
            "6890e0c1929f7b44749e4fea77717d66bffc7e21fa8cb1e94a45e3748edb308f",
            "9d4788e14b70f1036ede26be222cbc7e1288d9b9",
        ),
    ),
    (
        "tools/ci/flitz_source_policy_v2.json",
        "100644",
        None,
        (
            44776,
            "09299f60d1fb5a60427094ab42f4d15f20f4addbf7b82e9d9c4235ac9941e8d6",
            "88566f1d2720917fdbc4c09acb5725fbb98aebbf",
        ),
    ),
    (
        "tools/ci/flitz_source_policy_v2.py",
        "100644",
        (
            38414,
            "9b9acd940aa92f1d291c3ea1a485e326a6f7e8c3794abe1b3f1a880da53fa395",
            "e7e0d702c6dfdb302402ce615a5b3e3278234c2a",
        ),
        (
            61286,
            "c2732ffcf8a101bb2d54f71988b742e68119dcbc3032188ddc2b78a503eea332",
            "792322f1803fe033ef9e323392c54e073443bb97",
        ),
    ),
    (
        "tools/ci/test_clang_fs_l0_analyzer.py",
        "100644",
        (
            36719,
            "89dccc87869b91960256e3e5c97ffdf2b315616c753e7618785defb02169b279",
            "d5126e98960ca47f1d6f38788cf537385ec5abf7",
        ),
        (
            36719,
            "241dab6af865d2cfdc92b4590fa39ee19ce446fa708a486224e5bf6d353fb2d1",
            "ea5488959e58f2462e1f19dac129ef9b9e9ac5d8",
        ),
    ),
    (
        "tools/ci/test_clang_fs_l0_profile.py",
        "100644",
        (
            129599,
            "9cf5557aecf1eecf71f66d6532831a49c60074cd535bb8c391d861be60d390b8",
            "47a114df2e47196c2babb05df4e7cf2c2104147f",
        ),
        (
            129599,
            "df5d2c25ff829f495d3a3f11402ad0e33e5c5fb5940e50dc980e27870bfc249a",
            "d32559d0c6e08c4912f5bd8194472f54a3449a77",
        ),
    ),
    (
        "tools/ci/test_clang_known_calibration.py",
        "100644",
        (
            16210,
            "8f1cd598abd2c9b5429bd068f6d9e4a95b981bd6895dbf9223734a9593c3d520",
            "497805a1b527bb10d9a383f95a3c297c1a077636",
        ),
        (
            16210,
            "dc2bd5a0786b108c413ecef90aa87430caaa688d6b4577e7e581e5d5fe48f2a0",
            "20383604708fef9d32eda074b4b20112bc0c93bd",
        ),
    ),
    (
        "tools/ci/test_clang_public_push_route.py",
        "100644",
        (
            129103,
            "c50e0c39bb07fea1974a1460e01ebc80a97974f1041dbad914612f32fc95bea5",
            "6e92b553ccd0a5cc844eaeee20dbb486412a9a6e",
        ),
        (
            131528,
            "f8fc3c67b2099793fabac9ab5223f9607b1ea2c9bf0d11a7fad83841728bf0f9",
            "bf016f90073fbc18454724e0a048b061eae8720d",
        ),
    ),
    (
        "tools/ci/test_flitz_source_policy_v2.py",
        "100644",
        (
            40597,
            "9d1db33b9d9d622267fb8faa9247603feb97a702a90fb8830e5f9d24e8cd9b63",
            "82caf51aed8e9c73ff89f6ced1f0d737084e2732",
        ),
        (
            65524,
            "5964a004b461dc3b341835cf1ee4a2084df3310f0c0c0d4c946ea4a886080c48",
            "76304216af283bbe7a891f7fd91d3b3823b8bbc1",
        ),
    ),
)
C1_SELECTED = (
    (
        ".github/workflows/clang-fs-l0-configuration.yml",
        99673,
        "ae1882d4a773e1cbd908ea07d1e1e64567e29b086f8003703427dadd8a3b26bd",
        "a82d256f2b3124fcd0d6979eaed2ef267e1fa40b",
    ),
    (
        ".github/workflows/clang-known-calibration.yml",
        4771,
        "10b0db2f557aa1ae8de2db99cb4c154c1d4e1bdee8ec905d539390dbe0c41372",
        "05803cfad5141659be936358a3c49100fa4b2679",
    ),
    (
        ".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4b.yml",
        12561,
        "9cded945a2a75ae398d5637298e0816cc5eae77b278a00743262519ebefedcaa",
        "6fea8146455f9f7df8a7d0ee6418f54f5da344d9",
    ),
    (
        ".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4d.yml",
        13359,
        "fda61b87b93ed4a4cddfd4680dabe60ab1cb1e2ee8a782e712d27baafe44a558",
        "21b9f3c2832bffe454f21b2b2e916d5aa7ddfea8",
    ),
    (
        ".github/workflows/p0-fixed-carrier-independent-anchor-stage-c4e.yml",
        13958,
        "b00ca7bb1a3483c92e41381c2df0958b988e1035b828cb7ea05b37acdb809f3a",
        "7ff010cefe4f5700c4415ae99a85a0a3468f445b",
    ),
    (
        ".github/workflows/p0-fixed-carrier-output-transfer-stage-b1.yml",
        11729,
        "8d0feb3fb16239f6d6be212ccbe08e66bc260cb2535f2c5d91b6a7e738a9ac3a",
        "ff01c86096c439ef426682e9427a4279c8e078cf",
    ),
    (
        ".github/workflows/p0-fixed-carrier-transfer-stage-a.yml",
        8965,
        "2aabd4fe6418fea04bf01482a6275f74d9c9ab744d1f61e2987e234b569b749d",
        "b061f528e29feb446b87a7b5560f66ef3794f2bc",
    ),
    (
        ".github/workflows/p0-h10-local-bridge-stage-b2-arm64.yml",
        11582,
        "ba878011f51b31e3320849157eff2d2a716485c5393c7998492253e7fba0be71",
        "5c38e70b03f4273574c5184918e8c68c735db335",
    ),
    (
        ".github/workflows/p0-h10-local-bridge-stage-b2-x64.yml",
        11121,
        "cf692d263d518c7bc38fdc810d441b856c6ad17cdeb1db10c162e9e79f8ead03",
        "88c79f0af910bf86ed5f9ac74c9362d50776731a",
    ),
    (
        ".github/workflows/p0-h10-local-bridge-stage-c1-arm64.yml",
        12803,
        "6727da1238913aedc6f065ea43d9e9e41737c3a707a399f1d45a8ee0ddd49712",
        "f0f1eb0f9486a0569f004d7c3da404760a5215eb",
    ),
    (
        ".github/workflows/p0-h10-local-bridge-stage-c1-x64.yml",
        12342,
        "64787b1026e3628bfc36953b2aea4f357fd15ef44fd70de2d0898d6ac3ff73ab",
        "9fcdbe1a5c2929ffc36178b9078815e4c5a17b76",
    ),
    (
        ".github/workflows/p0-h10-local-bridge-stage-c2-arm64.yml",
        12988,
        "03751c8d4eff6ca76613b24dff99e84aeae5a02815b6e1535544808f30c616df",
        "a3063b363d92c2838b45bda95ab9a19fd83affa0",
    ),
    (
        ".github/workflows/p0-h10-local-bridge-stage-c2-x64.yml",
        12527,
        "c9a665a0284504b91c6cb0037e05d79f487faefae3fb6b4abc85cc6a71a09d79",
        "9fae33dcb6e2aa3e1c19292e8c72cec36a1cdb40",
    ),
    (
        ".github/workflows/p0-h10-local-bridge-stage-c3-arm64.yml",
        11602,
        "6515d3f5ec4eef6096d35c2b288a3fd50d29de529b150da2cf9374ffc150a3f5",
        "6283481284ee1c62f043f546397e1985d9170c8a",
    ),
    (
        ".github/workflows/p0-h10-local-bridge-stage-c3-x64.yml",
        11141,
        "bfa6484252f3069fea872c4ad3a01bdc67150f3248aae4d59e5482b113255c85",
        "c949f3ea38377923c209a40b2a87e2c11639a670",
    ),
    (
        ".github/workflows/p0-h10-local-bridge-stage-c4c-arm64.yml",
        15182,
        "afc4b8c7bfa28c94cefe0b473608086e8645b42d1d3785b47702a47150c17e6f",
        "c31bc55c038d6e0c7263b732211a06ce3d02adb0",
    ),
    (
        ".github/workflows/p0-h10-local-bridge-stage-c4c-x64.yml",
        14718,
        "50bad61238cefed812f01b1a801c946159d562bb9e9f67baee8b1bcd11b08fe1",
        "7269f473fa5fff506c583dd5d16a45614e22a9e0",
    ),
    (
        "LICENSING.md",
        66602,
        "4c5997c99e8f5d5bc665d7d83b61827fb6cd28a6419392c63212bb26901c9773",
        "e283a075c779f550fde64d06f12025a5b0b61c05",
    ),
    (
        "tools/ci/build_windows_h10_local_bridge_stage_b2.ps1",
        58091,
        "97651a764608b6bdc1bda77bf18f2a85f4b6875b207b9915df347e30f0002d8a",
        "4329fed78d4346e281d5d974a76cbf547e577662",
    ),
    (
        "tools/ci/build_windows_h10_local_bridge_stage_c1.ps1",
        64474,
        "b802a0ef748ad020f96016fc6b7c5816cf6be601c680bbfebef505cd94177ccd",
        "c77c4bac7459316f7500ca51048ae0dc5c135817",
    ),
    (
        "tools/ci/build_windows_h10_local_bridge_stage_c2.ps1",
        66739,
        "7bfeff62f7b043a1529f3463aea0186c5aeec524229e772006ef3d3131c347fa",
        "1aee585dc263f6df7f005d81558be85b3bf7509f",
    ),
    (
        "tools/ci/build_windows_h10_local_bridge_stage_c3.ps1",
        59304,
        "e9ecd4e0681fd1330a7dda8756e3dc41e0f3f32b9925910d67f4819330e762c7",
        "431db5e15e64a93b161b3e67a6df64f848360cb0",
    ),
    (
        "tools/ci/build_windows_h10_local_bridge_stage_c4c.ps1",
        69027,
        "0b4fb9af08f438c946bfd33551bd148e6afc7a1521925483011fc7f78b155dc2",
        "52f3765993a3724873c0b95daed8d15209542d19",
    ),
    (
        "tools/ci/clang_fs_l0_analyzer.py",
        69696,
        "0f9ad6b32868502741626077f2ac2e3aafe4a2af4419dc7b6047f6db9471d4a1",
        "d05b73a1513ef6a37f1e749beeabd6b1fb9c23cb",
    ),
    (
        "tools/ci/clang_fs_l0_configure.py",
        37007,
        "aa25c05bf77da28adc7d589fe2cbbbfa6f913182f4f3d3184969f6cf3d96a658",
        "59adb159e0c3349ac4fc41fd0eb2570d9941a033",
    ),
    (
        "tools/ci/clang_known_calibration.py",
        41810,
        "0d5a8e79d1598e6d5a6e34abedf30fd7a9488c5b2aa9d5f7f983bf4619029257",
        "0ac3c497d5c95694cf4d5d09e2c120115fbf6d1b",
    ),
    (
        "tools/ci/clang_public_push_route_policy.json",
        217169,
        "6890e0c1929f7b44749e4fea77717d66bffc7e21fa8cb1e94a45e3748edb308f",
        "9d4788e14b70f1036ede26be222cbc7e1288d9b9",
    ),
    (
        "tools/ci/flitz_source_historical_authority.json",
        12447,
        "63b1da839d2aba360a35f8f78932ed1c935ca96b55d41cb4ad0ff410f782aa4b",
        "5a921c22642b930cf184931cd5b3d4793689313d",
    ),
    (
        "tools/ci/flitz_source_policy_v2.json",
        44776,
        "09299f60d1fb5a60427094ab42f4d15f20f4addbf7b82e9d9c4235ac9941e8d6",
        "88566f1d2720917fdbc4c09acb5725fbb98aebbf",
    ),
    (
        "tools/ci/flitz_source_policy_v2.py",
        61286,
        "c2732ffcf8a101bb2d54f71988b742e68119dcbc3032188ddc2b78a503eea332",
        "792322f1803fe033ef9e323392c54e073443bb97",
    ),
    (
        "tools/ci/qualify_hosted_durable_receipt_stage_c4b.py",
        61287,
        "68afe6ebb18c318e23b24737677ab76864bf94aa43bc816530a5d424de22f4ee",
        "719aeed279ede9e4d6f232308caa8d7372396ccd",
    ),
    (
        "tools/ci/qualify_hosted_independent_anchor_stage_c4e.py",
        63491,
        "1098ae7dfc35ac575fb4c17b3a9fe96beb2d71bc186f1a4cb9053fb6b36db491",
        "2ec9634ac2c4b0a802415742a1d936dfe0208f9f",
    ),
    (
        "tools/ci/qualify_hosted_output_transfer_stage_b1.py",
        62754,
        "0a4225970c63dffb2a73365db7754f8867ec06a0a7c60b34c618aaf1a3dbeac8",
        "b1452b90eceb0512050010252c7e5164c89592b0",
    ),
    (
        "tools/ci/qualify_hosted_protected_witness_stage_c4d.py",
        62949,
        "dd09821b4a19f8f2a1146ce1cd07c888e65aed68583a40c05b5d8bb679eabeb8",
        "35648b06897630763f21ea0cf79010b9c9a2eb34",
    ),
    (
        "tools/ci/qualify_hosted_transfer_stage_a.py",
        28975,
        "07a48304f4696224f6798d5de009cad6eefa1ac9d52987ff888235c043c138f4",
        "b4cc6c670646a41d640bfebf22422af2a746f1f9",
    ),
    (
        "tools/ci/test_clang_fs_l0_analyzer.py",
        36719,
        "241dab6af865d2cfdc92b4590fa39ee19ce446fa708a486224e5bf6d353fb2d1",
        "ea5488959e58f2462e1f19dac129ef9b9e9ac5d8",
    ),
    (
        "tools/ci/test_clang_fs_l0_profile.py",
        129599,
        "df5d2c25ff829f495d3a3f11402ad0e33e5c5fb5940e50dc980e27870bfc249a",
        "d32559d0c6e08c4912f5bd8194472f54a3449a77",
    ),
    (
        "tools/ci/test_clang_known_calibration.py",
        16210,
        "dc2bd5a0786b108c413ecef90aa87430caaa688d6b4577e7e581e5d5fe48f2a0",
        "20383604708fef9d32eda074b4b20112bc0c93bd",
    ),
    (
        "tools/ci/test_clang_public_push_route.py",
        131528,
        "f8fc3c67b2099793fabac9ab5223f9607b1ea2c9bf0d11a7fad83841728bf0f9",
        "bf016f90073fbc18454724e0a048b061eae8720d",
    ),
    (
        "tools/ci/test_flitz_source_policy_v2.py",
        65524,
        "5964a004b461dc3b341835cf1ee4a2084df3310f0c0c0d4c946ea4a886080c48",
        "76304216af283bbe7a891f7fd91d3b3823b8bbc1",
    ),
)
C1_COMMON = (
    ".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4b.yml",
    ".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4d.yml",
    ".github/workflows/p0-fixed-carrier-independent-anchor-stage-c4e.yml",
    ".github/workflows/p0-fixed-carrier-output-transfer-stage-b1.yml",
    ".github/workflows/p0-fixed-carrier-transfer-stage-a.yml",
    ".github/workflows/p0-h10-local-bridge-stage-b2-arm64.yml",
    ".github/workflows/p0-h10-local-bridge-stage-b2-x64.yml",
    ".github/workflows/p0-h10-local-bridge-stage-c1-arm64.yml",
    ".github/workflows/p0-h10-local-bridge-stage-c1-x64.yml",
    ".github/workflows/p0-h10-local-bridge-stage-c2-arm64.yml",
    ".github/workflows/p0-h10-local-bridge-stage-c2-x64.yml",
    ".github/workflows/p0-h10-local-bridge-stage-c3-arm64.yml",
    ".github/workflows/p0-h10-local-bridge-stage-c3-x64.yml",
    ".github/workflows/p0-h10-local-bridge-stage-c4c-arm64.yml",
    ".github/workflows/p0-h10-local-bridge-stage-c4c-x64.yml",
    "LICENSING.md",
    "tools/ci/build_windows_h10_local_bridge_stage_b2.ps1",
    "tools/ci/build_windows_h10_local_bridge_stage_c1.ps1",
    "tools/ci/build_windows_h10_local_bridge_stage_c2.ps1",
    "tools/ci/build_windows_h10_local_bridge_stage_c3.ps1",
    "tools/ci/build_windows_h10_local_bridge_stage_c4c.ps1",
    "tools/ci/clang_public_push_route_policy.json",
    "tools/ci/flitz_source_historical_authority.json",
    "tools/ci/flitz_source_policy_v2.py",
    "tools/ci/qualify_hosted_durable_receipt_stage_c4b.py",
    "tools/ci/qualify_hosted_independent_anchor_stage_c4e.py",
    "tools/ci/qualify_hosted_output_transfer_stage_b1.py",
    "tools/ci/qualify_hosted_protected_witness_stage_c4d.py",
    "tools/ci/qualify_hosted_transfer_stage_a.py",
)
C1_OLD_COUNTS = (193, 31, 3, 530, 1315)
C1_NEW_COUNTS = (193, 31, 3, 530, 1316)


def c1_digest(raw):
    return hashlib.sha256(raw).hexdigest()


def c1_native(raw, kind):
    header = kind.encode("ascii") + b" " + str(len(raw)).encode("ascii") + b"\0"
    legacy = hashlib.sha1(header + raw, usedforsecurity=False).hexdigest()
    strong = hashlib.sha256(header + raw).hexdigest()
    return legacy, strong


def c1_pin(raw):
    return (len(raw), c1_digest(raw), c1_native(raw, "blob")[0])


def c1_packet(raw):
    need(type(raw) is bytes and (len(raw), c1_digest(raw)) == C1_PRIOR_PACKET_PIN)
    at = 0
    bodies = {}
    seen = set()
    for role, kind, oid, extent, strong, native256 in C1_PRIOR_OBJECTS:
        need(role not in bodies and oid not in seen and 0 < extent <= 512 * 1024)
        head = (oid + " " + kind + " " + str(extent) + "\n").encode("ascii")
        need(raw[at : at + len(head)] == head)
        at += len(head)
        need(extent < len(raw) - at and raw[at + extent : at + extent + 1] == b"\n")
        body = raw[at : at + extent]
        at += extent + 1
        need(c1_digest(body) == strong and c1_native(body, kind) == (oid, native256))
        bodies[role] = body
        seen.add(oid)
    need(at == len(raw) and len(bodies) == len(C1_PRIOR_OBJECTS))
    return bodies


def c1_row_pin(row):
    need(type(row) is dict and row["mode"] == "100644")
    return (row["bytes"], row["sha256"], row["native"])


def c1_restore(rows, changes):
    # The complete native source observer already rehashed every current leaf.
    # This relation changes only exact individually approved path tuples;
    # all other strong pins and every classification are preserved.
    out = {path: dict(row) for path, row in rows.items()}
    for path, old, new in changes:
        need(path in out and c1_row_pin(out[path]) == new)
        if old is None:
            del out[path]
        else:
            need(type(old) is tuple and len(old) == 3 and old != new)
            out[path]["bytes"], out[path]["sha256"], out[path]["native"] = old
    return out


def c1_census(coverage, rows, actual):
    need(type(rows) is dict and len(rows) in (2072, 2073))
    listed = [rows[p] for p in sorted(rows)]
    unique = {}
    counts = {}
    dirs = {""}
    role_bytes = 0
    for row in listed:
        path = row["path"]
        need(row is rows[path] and row["mode"] in ("100644", "100755"))
        size = row["bytes"]
        oid = row["native"]
        strong = row["sha256"]
        need(type(size) is int and 0 <= size <= 256 * MIB and len(oid) == 40 and len(strong) == 64)
        item = (size, strong)
        if oid in unique:
            need(unique[oid] == item)
        else:
            unique[oid] = item
        role_bytes += size
        need(role_bytes <= 512 * MIB)
        parts = path.split("/")
        dirs.update("/".join(parts[:i]) for i in range(1, len(parts)))
        for tag in row["classes"]:
            counts[tag] = counts.get(tag, 0) + 1
    document = {
        "schema": "flitz-native-source-census/1",
        "repository": "strmt7/FlitzFS",
        "format": "sha1",
        "head": actual["head"],
        "ref": "refs/heads/main",
        "tree": actual["tree"],
        "treeObjects": len(dirs),
        "trackedLeaves": len(listed),
        "uniqueBlobs": len(unique),
        "uniqueBytes": sum(n for n, _ in unique.values()),
        "roleBytes": role_bytes,
        "classCounts": counts,
        "rows": listed,
        "analyzerCoverage": "UNASSESSED",
        "rawTransport": "NO",
    }
    need(len(dirs) == 52)
    doc_hash = c1_digest(coverage.canonical(document))
    need(doc_hash == actual["censusSHA256"])
    return coverage.canonical(document | {"censusSHA256": doc_hash})


def c1_approval(shadow, actual, actual_raw, census_raw, bodies, counts):
    fixed = tuple((path, *c1_pin(bodies[path])) for path in shadow.FS_FIXED_BODIES)
    return shadow.FsShadowApproval(
        "strmt7/FlitzFS",
        "sha1",
        actual["head"],
        actual["tree"],
        actual["run"],
        actual["attempt"],
        c1_digest(actual_raw),
        actual["censusSHA256"],
        c1_digest(census_raw),
        actual["receiptSHA256"],
        M3_HISTORY_SHA256,
        M3_HISTORY_PROOF_SHA256,
        fixed,
        counts,
    )


def c1_snapshot(shadow, actual, rows, commit, bodies):
    ordered = tuple((p, row["mode"], row["native"], row["bytes"]) for p, row in sorted(rows.items()))
    return shadow.Snapshot(actual["head"], actual["tree"], commit, ordered, tuple(sorted(bodies.items())))


def current_enrollment_projection(current, coverage, shadow, result, snapshot, verifier_entry, prior_raw):
    # Called only after same-job current native/source relation is independently
    # established. Prior query is literal object IDs and independently pinned
    # bytes; no authority follows from the C1 manifest or a caller-supplied digest.
    need(result["repository"] == "strmt7/FlitzFS" and result["objectFormat"] == "sha1")
    need(c1_pin(verifier_entry["raw"]) == dict((p, (n, s, g)) for p, n, s, g in C1_SELECTED)[M3_PROFILE_PATH])
    prior = c1_packet(prior_raw)
    actuals = tuple(current.json_record(raw, 16384) for raw in C1_ACTUAL_RELATIONS)
    need(tuple(c1_digest(raw) for raw in C1_ACTUAL_RELATIONS) == C1_ACTUAL_RELATION_SHA)
    need(
        len(actuals) == 6
        and tuple(a["head"] for a in actuals) == C1_CHAIN
        and C1_CHAIN[:2] == (C1_OLD_HEAD, C1_ENROLL_HEAD)
        and C1_CHAIN[-1] == C1_HOST_BEFORE
    )
    old_actual, enrollment_actual = actuals[:2]
    prehost_actual = actuals[-1]
    private = snapshot["private"]
    census_raw = private["native-private-census.json"]["raw"]
    commit_raw = private["commit.stdout"]["raw"]
    listing = private["listing.stdout"]["raw"]
    sizes = private["batch-check.stdout"]["raw"]
    packet = private["batch.stdout"]["raw"]
    request = private["objects.stdin"]["raw"]
    census = current.json_record(census_raw, current.MAX_META)
    need(
        coverage.canonical(census) == census_raw
        and census["head"] == result["head"]
        and census["tree"] == result["tree"]
        and census["censusSHA256"] == result["censusSHA256"]
        and census["trackedLeaves"] == 2073
        and census["treeObjects"] == 52
    )
    rows = {r["path"]: r for r in census["rows"]}
    need(len(rows) == 2073)
    # Exact current host commit parent and actual C1 ancestry; no relabeling.
    need(shadow._commit_parent(commit_raw, "sha1", result["head"], result["tree"], False) == C1_HOST_BEFORE)
    for actual, expected_parent in zip(actuals, (C1_OLD_PARENT, *C1_CHAIN[:-1]), strict=True):
        raw = prior["commit:" + actual["head"]]
        need(shadow._commit_parent(raw, "sha1", actual["head"], actual["tree"], False) == expected_parent)
    host_changes = []
    for path, old_pin in C1_HOST_PRIOR.items():
        need(c1_pin(prior[path]) == old_pin)
        body = snapshot["source"][path]["raw"]
        host_changes.append((path, old_pin, c1_pin(body)))
    prehost_rows = c1_restore(rows, tuple(host_changes))
    c1_census(coverage, prehost_rows, prehost_actual)
    path, pins = C1_INTERIM
    need(len(pins) == len(actuals) - 1 and c1_pin(prior[path]) == pins[0])
    enrolled_rows = prehost_rows
    for i in range(len(pins) - 1, 0, -1):
        enrolled_rows = c1_restore(enrolled_rows, ((path, pins[i - 1], pins[i]),))
        c1_census(coverage, enrolled_rows, actuals[i])
    enrolled_census = c1_census(coverage, enrolled_rows, enrollment_actual)
    old_rows = c1_restore(enrolled_rows, tuple((p, before, after) for p, mode, before, after in C1_DELTA))
    old_census = c1_census(coverage, old_rows, old_actual)
    want = {}
    for path, size, strong, oid in C1_SELECTED:
        need(path in rows and c1_row_pin(rows[path]) == (size, strong, oid) and oid not in want)
        want[oid] = (path, size, strong)
    need(len(want) == 40 and sum(row["native"] in want for row in rows.values()) == 40)
    expected, nodes, payload = current.packet_plan("sha1", 40, result["tree"], listing, request, sizes, packet)
    need(nodes == 52 and payload == census["uniqueBytes"])
    reader, finish = current.packet_reader(expected, packet)
    new_bodies = {}
    for oid, extent, _header in expected:
        n, chunks = reader(oid)
        need(n == extent)
        if oid not in want:
            continue
        path, wanted, strong = want[oid]
        need(n == wanted and path not in new_bodies)
        body = bytearray()
        for chunk in chunks:
            need(type(chunk) is bytes and 0 < len(chunk) <= min(MIB, n - len(body)))
            body.extend(chunk)
        raw = bytes(body)
        need(c1_pin(raw) == (wanted, strong, oid))
        new_bodies[path] = raw
    finish()
    need(
        len(new_bodies) == 40
        and sum(map(len, new_bodies.values())) == 1818486
        and new_bodies[M3_PROFILE_PATH] == verifier_entry["raw"]
    )
    changed = {path: before for path, _mode, before, _after in C1_DELTA}
    old_bodies = {p: new_bodies[p] for p in C1_COMMON}
    for path, before in changed.items():
        if before is not None:
            need(c1_pin(prior[path]) == before)
            old_bodies[path] = prior[path]
    need(len(old_bodies) == 39)
    old_approval = c1_approval(shadow, old_actual, C1_ACTUAL_RELATIONS[0], old_census, old_bodies, C1_OLD_COUNTS)
    new_approval = c1_approval(
        shadow, enrollment_actual, C1_ACTUAL_RELATIONS[1], enrolled_census, new_bodies, C1_NEW_COUNTS
    )
    approval = shadow.FsV1EnrollmentApproval(old_approval, new_approval, C1_OLD_PARENT, C1_DELTA)
    old_snapshot = c1_snapshot(shadow, old_actual, old_rows, prior["commit:" + C1_OLD_HEAD], old_bodies)
    new_snapshot = c1_snapshot(shadow, enrollment_actual, enrolled_rows, prior["commit:" + C1_ENROLL_HEAD], new_bodies)
    projected = shadow.verify_fs_v1_enrollment_migration(
        approval,
        old_snapshot,
        new_snapshot,
        C1_ACTUAL_RELATIONS[0],
        C1_ACTUAL_RELATIONS[1],
        old_census,
        enrolled_census,
        M3_HISTORY,
    )
    need(
        projected["schema"] == "flitz-fs-v1-enrollment-migration/1"
        and projected["state"] == "BOUND_NATIVE_RELATION_SHADOW_ONLY"
        and projected["deltaRoles"] == 14
        and projected["historicalPreserved"] == 25
        and projected["generation"] == 1
        and projected["coverage"] == projected["rights"] == "UNASSESSED"
        and all(
            projected[k] is False
            for k in (
                "scannerExecution",
                "invocationAuthorized",
                "uploadAuthorized",
                "newSkipAuthorized",
                "historicalRearm",
            )
        )
    )
    return projected | {
        "actualV2Authority": "HOLD",
        "hostHead": result["head"],
        "hostTree": result["tree"],
        "hostRun": result["run"],
        "hostCensusSHA256": result["censusSHA256"],
        "interimHead": C1_HOST_BEFORE,
        "interimCensusSHA256": prehost_actual["censusSHA256"],
        "priorPacketSHA256": C1_PRIOR_PACKET_PIN[1],
        "priorObjectRoles": len(C1_PRIOR_OBJECTS),
        "currentSelectedRoles": len(new_bodies),
        "currentSelectedBytes": sum(map(len, new_bodies.values())),
        "priorSelectedRoles": len(old_bodies),
        "priorSelectedBytes": sum(map(len, old_bodies.values())),
        "physicalAuthority": "OBSERVED_SAME_JOB_HELD_BYTES",
        "sourceAuthority": "OBSERVED_CURRENT_NATIVE_SOURCE_RELATION",
    }


C1_ARCHIVE_PIN = (200365, "4a427c8309941cce335064b9e9598acf5290e00cbb09a5019d276d94c1b3deb9")


def held_c1_prior(custody, temporary, env, current):
    root = temporary / ("flitz-c1-prior-" + env["GITHUB_RUN_ID"])
    prior_mark = custody.private_dir(root, ["prior.json", "prior.pack"])
    entry = custody.file(root / "prior.pack", C1_PRIOR_PACKET_PIN[0], custody.owner, (0o600,), collect=True)
    receipt_entry = custody.file(root / "prior.json", 4096, custody.owner, (0o600,), collect=True)
    raw = entry["raw"]
    receipt = current.json_record(receipt_entry["raw"], 4096)
    expect = {
        "schema": "flitz-c1-prior-object-capture/1",
        "state": "PASS",
        "hostHead": env["GITHUB_SHA"],
        "run": env["GITHUB_RUN_ID"],
        "parent": C1_HOST_BEFORE,
        "shallow": C1_OLD_HEAD,
        "packetBytes": C1_PRIOR_PACKET_PIN[0],
        "packetSHA256": C1_PRIOR_PACKET_PIN[1],
        "objectRoles": len(C1_PRIOR_OBJECTS),
        "requestSHA256": C1_PRIOR_REQUEST_PIN[1],
        "stockRepeat": True,
        "sourceCustody": "PRIVATE_SAME_JOB_FIXED_OBJECTS",
        "successor": "NO",
        "direct": {"created": True, "retired": True, "dualEOF": True, "knownClose": True, "rc": 0, "cause": "NATURAL"},
    }
    need(
        receipt == expect
        and c1_digest(receipt_entry["raw"])
        == c1_digest(
            (json.dumps(expect, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")
        )
    )
    need((len(raw), c1_digest(raw)) == C1_PRIOR_PACKET_PIN)
    return raw, root, prior_mark


def perform(mode, custody):
    global PHASE
    PHASE = "stock-before"
    deadline = custody.deadline
    boundary(mode)
    enrollment_only = mode == "enrollment-only"
    shadow_only = mode in ("shadow-only", "enrollment-only")
    module_names = MODULE_NAMES + (M3_PROFILE_MODULE,) if shadow_only else MODULE_NAMES
    if shadow_only:
        # Stock stdlib import before archive-only path and audit registration.
        import dataclasses

        need(type(dataclasses) is types.ModuleType and sys.modules.get("dataclasses") is dataclasses)
    # Fixed date operation warms the stock-only lazy date parser before the
    # closed archive path is selected. Nothing is imported from a checkout.
    need(datetime.datetime.strptime("20261129", "%Y%m%d").strftime("%Y%m%d") == "20261129")
    hooks = identity_roster()
    cached = stock_cache()
    modules_before = dict(sys.modules)
    need(not set(module_names) & set(modules_before))
    stock = stock_snapshot(mode, deadline)
    fd_roster(custody.owned)
    source = None
    verifier_entry = None
    c1_prior_root = c1_prior_mark = None
    if mode != "stock-only":
        PHASE = "source-admission"
        workspace, temporary, event, work, env, expected = current_paths()
        need(custody.directory(temporary) >= 3)
        source = held_sources(custody, workspace, expected)
        rows = tuple((name + ".py", source["tools/ci/" + name + ".py"]["raw"]) for name in MODULE_NAMES)
        archive_pin = ACTUAL_ARCHIVE_PIN
        if shadow_only:
            need(env["GITHUB_REPOSITORY"] == M3_PROFILE_REPO)
            verifier_entry = custody.file(
                workspace / M3_PROFILE_PATH, SOURCE_CAP, custody.owner, (0o644,), collect=True
            )
            if enrollment_only:
                c1_want = dict((p, (n, s, g)) for p, n, s, g in C1_SELECTED)[M3_PROFILE_PATH]
                need(c1_pin(verifier_entry["raw"]) == c1_want)
                archive_pin = C1_ARCHIVE_PIN
            else:
                need(pin(verifier_entry["raw"]) == M3_PROFILE_FIXED[-1][1:3])
                archive_pin = M3_PROFILE_ARCHIVE
            rows += ((M3_PROFILE_MODULE + ".py", verifier_entry["raw"]),)
    else:
        rows = SYNTHETIC_ROWS
        archive_pin = SYNTHETIC_ARCHIVE_PIN
    PHASE = "archive"
    need(tuple(name for name, body in rows) == tuple(name + ".py" for name in module_names))
    need(all(type(body) is bytes and 0 < len(body) <= SOURCE_CAP for name, body in rows))
    raw = stock_zip(rows)
    archive_sha = validate_zip(raw, rows)
    need(
        len(raw) == sum(76 + 2 * len(name) + len(body) for name, body in rows) + 22
        and (len(raw), archive_sha) == archive_pin
    )
    custody.repeat()
    PHASE = "sealed-source"
    fd, archive_mark, archive_path = sealed_archive(custody, raw)
    # The only writes were to the newly allocated private memfd before the
    # immutable seal. There is no named-file write or executable mmap.
    resource.setrlimit(resource.RLIMIT_FSIZE, (0, 0))
    PHASE = "audit-registration"
    sys.addaudithook(audit)
    sys.audit("flitz.current_held.audit_probe", "fixed-current-held-registration", 1)
    need(AUDIT_PROBE_COUNT == 1 and not STICKY)
    PHASE = "import-preflight"
    resolved, importer = selected_imports(archive_path, cached, modules_before, hooks, module_names)
    import_repeat(resolved, importer, archive_path, cached, modules_before, hooks, module_names)
    coverage, producer, route, event_module, current, held = resolved[:6]
    if mode == "stock-only":
        PHASE = "synthetic"
        need(tuple(module.VALUE for module in resolved) == (7, 18, 13, 20, 58, 71))
        need(producer.coverage is coverage and held.current is current)
        result = {
            "schema": "flitz-native-current-held-stock/1",
            "state": "STOCK_SEALED_STATIC_PURE",
            "source": "NO_CHECKOUT_BODY",
            "actualCoverage": "UNASSESSED",
            "scannerExecution": False,
            "invocationAuthorized": False,
            "uploadAuthorized": False,
            "newSkipAuthorized": False,
        }
    else:
        PHASE = "current-held"
        need(
            source is not None
            and producer.FIELD_NAMES == FIELD_NAMES
            and producer.IMAGE == IMAGE
            and producer.WORKFLOW == WORKFLOW
            and current.LABELS == LABELS
            and current.CAPS == STDOUT_CAPS
            and held.SOURCE_ROLES == SOURCE_ROLES
            and held.PRIVATE_CAPS == PRIVATE_CAPS
            and held.DIRECTORY_NAMES == DIRECTORY_NAMES
            and event_module.EVENT == "flitz-native-route-event/1"
            and {name: profile[0] for name, profile in route.PROFILES.items()} == coverage.FORMATS
        )
        snapshot = held_snapshot(custody, workspace, event, work, source, stock)
        PHASE = "current-relation"
        result = closed_result(
            held.validate_held(
                snapshot, {key: list(v) for key, v in expected.items()}, env, str(workspace), custody.owner
            )
        )
        PHASE = "held-repeat"
        repeat_private(custody, work, workspace / ".git", snapshot)
        if enrollment_only:
            PHASE = "current-v1-enrollment"
            prior_raw, c1_prior_root, c1_prior_mark = held_c1_prior(custody, temporary, env, current)
            result = current_enrollment_projection(
                current, coverage, resolved[6], result, snapshot, verifier_entry, prior_raw
            )
        elif shadow_only:
            PHASE = "current-v1-shadow"
            projected = current_shadow_projection(current, coverage, resolved[6], result, snapshot, verifier_entry)
            result = projected | {
                "nativePrivateLeaves": result["privateLeaves"],
                "nativeSourceLeaves": result["sourceLeaves"],
                "nativeDeclaredDistinctObjects": result["declaredDistinctObjects"],
                "physicalAuthority": "OBSERVED_SAME_JOB_HELD_BYTES",
                "sourceAuthority": "OBSERVED_CURRENT_NATIVE_SOURCE_RELATION",
            }
        else:
            result = result | {
                "state": "CURRENT_HELD_OBSERVATION",
                "physicalAuthority": "OBSERVED_SAME_JOB_HELD_BYTES",
                "sourceAuthority": "OBSERVED_CURRENT_NATIVE_SOURCE_RELATION",
            }
    PHASE = "repeat"
    import_repeat(resolved, importer, archive_path, cached, modules_before, hooks, module_names)
    verify_sealed(fd, raw, archive_mark, archive_path, custody.owned)
    custody.repeat()
    if mode != "stock-only":
        repeat_private(custody, work, workspace / ".git", snapshot)
    if enrollment_only:
        need(custody.private_dir(c1_prior_root, ["prior.json", "prior.pack"]) == c1_prior_mark)
    need(stock_snapshot(mode, deadline) == stock)
    import_repeat(resolved, importer, archive_path, cached, modules_before, hooks, module_names)
    verify_sealed(fd, raw, archive_mark, archive_path, custody.owned)
    # No later archive import. Remove only the exact known cache entries,
    # and keep the held archive descriptor until final reverse retirement.
    need(sys.path_importer_cache.pop(archive_path) is importer)
    need(type(zipimport._zip_directory_cache.pop(archive_path)) is dict)
    need(cache_matches(cached) and not zipimport._zip_directory_cache and not STICKY)
    need(AUDIT_PROBE_COUNT == 1 and stock_modules_match(modules_before) and time.monotonic() <= deadline)
    stock_bytes = sum(item[0][6] for item in stock.values())
    stock_sha = hashlib.sha256(
        json.dumps(stock, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")
    ).hexdigest()
    return result | {
        "protectedStockFiles": len(stock),
        "protectedStockBytes": stock_bytes,
        "protectedStockSHA256": stock_sha,
        "archiveBytes": len(raw),
        "archiveSHA256": archive_sha,
        "seals": SEALS,
        "staticImports": len(module_names),
        "auditRegistration": AUDIT_PROBE_COUNT,
        "stockRepeat": True,
        "successor": "NO",
    }


def main():
    global PHASE
    result = None
    custody = None
    PHASE = "startup"
    try:
        need(len(sys.argv) == 2)
        mode = sys.argv[1]
        boundary(mode)
        fd_roster({0, 1, 2})
        resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
        resource.setrlimit(resource.RLIMIT_AS, (512 * MIB, 512 * MIB))
        resource.setrlimit(resource.RLIMIT_CPU, (120, 120))
        custody = Custody((os.getuid(), os.getgid()), time.monotonic() + 120)
        result = perform(mode, custody)
    except Exception:
        result = None
    finally:
        if custody is not None:
            try:
                closed = custody.close()
            except Exception:
                closed = False
            if not closed:
                PHASE = "close"
                result = None
    if result is None or STICKY:
        print("FLITZ_COMMON_CURRENT_HELD_R2C HOLD phase=" + PHASE + " scanner=NO upload=NO successor=NO", flush=True)
        return 78
    result = result | {"knownClose": True}
    payload = json.dumps(result, sort_keys=True, separators=(",", ":"), ensure_ascii=True)
    if len(payload) > 4096 or not payload.isascii():
        print("FLITZ_COMMON_CURRENT_HELD_R2C HOLD phase=report scanner=NO upload=NO successor=NO", flush=True)
        return 78
    print("FLITZ_COMMON_CURRENT_HELD_R2C " + payload, flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
