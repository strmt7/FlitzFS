"""Original FS live shadow preflight proposal: read-only Git/current event only.

The existing source-evidence workflow can call this after its normal evidence
steps. It never changes heavy job execution, branch policy, or current native
evidence. The Git actor below is prospective source, not a qualified process
containment mechanism. Any incomplete event/diff/stock/output returns KEEP_ALL.
"""

from __future__ import annotations

import errno
import fcntl
import hashlib
import json
import os
import re
import resource
import signal
import stat
import subprocess
import threading
import time
from pathlib import Path

from tools.ci import flitz_fs_heavy_trigger_shadow as shadow

CAP = 1024 * 1024
EVENT_CAP = 256 * 1024
GIT = "/usr/bin/git"
RAW_ROW = re.compile(rb":([0-7]{6}) ([0-7]{6}) ([0-9a-f]{40}) ([0-9a-f]{40}) ([A-Z])")
TREE_ROW = re.compile(rb"100644 blob ([0-9a-f]{40})\t(.+)")
NATIVE = re.compile(rb"[0-9a-f]{40}")
SEALS = fcntl.F_SEAL_SEAL | fcntl.F_SEAL_SHRINK | fcntl.F_SEAL_GROW | fcntl.F_SEAL_WRITE
STICKY_RETAIN = []


class Refuse(ValueError):
    """Closed preflight predicate; no input text."""


def need(ok, reason):
    if type(ok) is not bool or not ok:
        raise Refuse(reason)


def parse_pairs(items):
    result = {}
    for key, value in items:
        need(type(key) is str and key not in result, "EVENT_JSON")
        result[key] = value
    return result


def event_body(raw):
    need(type(raw) is bytes and 0 < len(raw) <= EVENT_CAP, "EVENT_EXTENT")
    try:
        value = json.loads(raw.decode("utf-8", "strict"), object_pairs_hook=parse_pairs)
    except (ValueError, UnicodeError, RecursionError, TypeError) as exc:
        if type(exc) is Refuse:
            raise
        raise Refuse("EVENT_JSON") from exc
    need(type(value) is dict, "EVENT_JSON")
    return value


def sha1_text(value):
    need(type(value) is str and re.fullmatch(r"[0-9a-f]{40}", value) is not None and value != "0" * 40, "EVENT_PIN")
    return value


def current_event(payload, env):
    # The actual service event file and runner environment must be separately
    # admitted by the exact workflow. Paths from payload are not diff authority.
    need(
        type(payload) is dict
        and type(env) is dict
        and all(type(key) is str for key in payload)
        and all(type(key) is str and type(value) is str for key, value in env.items()),
        "EVENT_FIELDS",
    )
    try:
        before = sha1_text(payload["before"])
        after = sha1_text(payload["after"])
        repository = payload["repository"]
        commits = payload["commits"]
        head = payload["head_commit"]
        need(
            type(repository) is dict
            and type(head) is dict
            and type(commits) is list
            and len(commits) == 1
            and type(commits[0]) is dict,
            "EVENT_COMMIT",
        )
        need(all(type(key) is str for row in (repository, head, commits[0]) for key in row), "EVENT_FIELDS")
        need(
            type(commits[0].get("id")) is str
            and type(head.get("id")) is str
            and commits[0]["id"] == after
            and head["id"] == after,
            "EVENT_COMMIT",
        )
        need(
            env["GITHUB_EVENT_NAME"] == "push"
            and env["GITHUB_REPOSITORY"] == shadow.REPOSITORY
            and env["GITHUB_REF"] == "refs/heads/main"
            and env["GITHUB_SHA"] == after
            and type(payload.get("ref")) is str
            and payload["ref"] == env["GITHUB_REF"]
            and env["GITHUB_WORKFLOW_SHA"] == after,
            "EVENT_CONTEXT",
        )
        need(
            type(repository.get("full_name")) is str
            and type(repository.get("visibility")) is str
            and repository["full_name"] == shadow.REPOSITORY
            and repository["visibility"] == "public"
            and type(repository.get("private")) is bool
            and repository["private"] is False,
            "EVENT_CONTEXT",
        )
        return {
            "event_name": "push",
            "repository": shadow.REPOSITORY,
            "ref": env["GITHUB_REF"],
            "actor": env["GITHUB_ACTOR"],
            "triggering_actor": env["GITHUB_TRIGGERING_ACTOR"],
            "public": True,
            "private": repository["private"],
            "forced": payload["forced"],
            "created": payload["created"],
            "deleted": payload["deleted"],
            "before": before,
            "after": after,
            "workflow_sha": env["GITHUB_WORKFLOW_SHA"],
            "run_attempt": 1 if env["GITHUB_RUN_ATTEMPT"] == "1" else 0,
            "commit_count": 1,
        }
    except KeyError as exc:
        raise Refuse("EVENT_FIELDS") from exc


def line_sha(raw):
    need(
        type(raw) is bytes
        and len(raw) == 41
        and raw.endswith(b"\n")
        and NATIVE.fullmatch(raw[:-1]) is not None
        and raw[:-1] != b"0" * 40,
        "GIT_IDENTITY",
    )
    return raw[:-1].decode("ascii")


def parent_row(raw, before, after):
    need(type(raw) is bytes and raw == (after + " " + before + "\n").encode("ascii"), "GIT_PARENT")


def diff_row(raw):
    # Only the exact one-row, no-rename, raw NUL-delimited native diff is useful.
    # An empty/mixed/renamed/ambiguous diff is never dereferenced or logged.
    need(type(raw) is bytes and 0 < len(raw) <= CAP and raw.endswith(b"\0"), "DIFF_RAW")
    pieces = raw[:-1].split(b"\0")
    need(len(pieces) == 2, "DIFF_NOT_EXCLUSIVE")
    matched = RAW_ROW.fullmatch(pieces[0])
    need(matched is not None and pieces[1] == shadow.EXACT_METADATA.encode("ascii"), "DIFF_NOT_FIXED")
    oldmode, newmode, old, new, status = matched.groups()
    need(
        oldmode == newmode == b"100644" and status == b"M" and old != new and old != b"0" * 40 and new != b"0" * 40,
        "DIFF_NOT_FIXED",
    )
    return old.decode("ascii"), new.decode("ascii")


def tree_row(raw, path):
    need(type(raw) is bytes and raw.endswith(b"\0") and raw.count(b"\0") == 1, "TREE_ROW")
    matched = TREE_ROW.fullmatch(raw[:-1])
    need(matched is not None and matched[2] == path.encode("ascii"), "TREE_ROW")
    return matched[1].decode("ascii")


def blob_pin(raw, native):
    need(type(raw) is bytes and 0 < len(raw) <= CAP, "BLOB_EXTENT")
    obj = b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw
    git1 = hashlib.sha1(obj, usedforsecurity=False).hexdigest()
    need(git1 == native, "BLOB_NATIVE")
    return {
        "bytes": len(raw),
        "sha256": hashlib.sha256(raw).hexdigest(),
        "git1": git1,
        "git256": hashlib.sha256(obj).hexdigest(),
    }


def mark(info):
    return (
        info.st_dev,
        info.st_ino,
        info.st_mode,
        info.st_uid,
        info.st_gid,
        info.st_nlink,
        info.st_size,
        info.st_ctime_ns,
        info.st_mtime_ns,
    )


class FdBook:
    """Reserve before acquire; unknown/ambiguous owners never guessed closed."""

    def __init__(self):
        self.rows = [
            {"role": role, "fd": fd, "state": "BORROWED"} for fd, role in enumerate(("STDIN", "STDOUT", "STDERR"))
        ]
        self.sticky = False

    def acquire(self, role, factory):
        need(not self.sticky and type(role) is str and all(row["role"] != role for row in self.rows), "OWNER_ORDER")
        slot = {"role": role, "fd": None, "state": "RESERVED"}
        self.rows.append(slot)
        try:
            fd = factory()
            slot["fd"] = fd
            need(type(fd) is int and fd >= 0, "OWNER_RETURN")
            aliases = [row for row in self.rows if row is not slot and row["state"] != "RETIRED" and row["fd"] == fd]
            if aliases:
                slot["state"] = "AMBIGUOUS"
                for row in aliases:
                    row["state"] = "AMBIGUOUS"
                raise Refuse("OWNER_ALIAS")
            slot["state"] = "LIVE"
            return slot
        except BaseException:
            self.sticky = True
            if slot["state"] == "RESERVED":
                slot["state"] = "ACQUIRE_UNKNOWN"
            raise

    def fd(self, slot):
        need(not self.sticky and any(row is slot for row in self.rows) and slot["state"] == "LIVE", "OWNER_LIVE")
        return slot["fd"]

    def retire(self, slot, close=os.close, fstat=os.fstat):
        fd = self.fd(slot)
        slot["state"] = "RETIRE_RESERVED"
        try:
            close(fd)
            try:
                fstat(fd)
            except OSError as exc:
                need(exc.errno == errno.EBADF, "OWNER_CLOSE")
            else:
                raise Refuse("OWNER_CLOSE")
        except BaseException:
            self.sticky = True
            slot["state"] = "RETIRE_UNKNOWN"
            raise
        slot["state"] = "RETIRED"

    def all_known(self):
        return not self.sticky and all(row["state"] in ("BORROWED", "RETIRED") for row in self.rows)


def owner_scope():
    need(
        sys_platform_linux()
        and threading.current_thread() is threading.main_thread()
        and threading.active_count() == 1
        and os.listdir("/proc/self/task") == [str(os.getpid())]
        and signal.getsignal(signal.SIGCHLD) == signal.SIG_DFL,
        "OWNER_SCOPE",
    )
    for number in signal.valid_signals():
        if number in (signal.SIGKILL, signal.SIGSTOP):
            continue
        value = signal.getsignal(number)
        need(
            value in (signal.SIG_DFL, signal.SIG_IGN)
            or (number == signal.SIGINT and value is signal.default_int_handler),
            "SIGNAL_SCOPE",
        )
    for fd in (0, 1, 2):
        os.fstat(fd)


def sys_platform_linux():
    return os.name == "posix" and os.uname().sysname == "Linux"


def read_exact(fd, extent, cap):
    need(type(extent) is int and 0 <= extent <= cap and os.lseek(fd, 0, os.SEEK_SET) == 0, "READ_EXTENT")
    body = bytearray()
    while len(body) < extent:
        chunk = os.read(fd, min(extent - len(body), 65536))
        need(bool(chunk), "READ_SHORT")
        body += chunk
    need(os.read(fd, 1) == b"", "READ_EOF")
    return bytes(body)


def held_event(path):
    # Closed runner event path, regular/nonblocking/no leaf or ancestor alias.
    # No path from payload and no raw output. Unknown owners are retained;
    # neither guessed cleanup nor Git successor follows an uncertain event.
    need(path.resolve(strict=True) == path, "EVENT_PATH")
    book = FdBook()
    try:
        named = os.lstat(path)
        need(stat.S_ISREG(named.st_mode) and named.st_nlink == 1 and 0 < named.st_size <= EVENT_CAP, "EVENT_EXTENT")
        slot = book.acquire("EVENT", lambda: os.open(path, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW | os.O_CLOEXEC))
        fd = book.fd(slot)
        before = os.fstat(fd)
        need(mark(before) == mark(named) and stat.S_ISREG(before.st_mode), "EVENT_MARK")
        body = read_exact(fd, before.st_size, EVENT_CAP)
        need(
            read_exact(fd, before.st_size, EVENT_CAP) == body
            and mark(os.fstat(fd)) == mark(before) == mark(os.lstat(path)),
            "EVENT_REPEAT",
        )
        book.retire(slot)
        need(book.all_known() and mark(os.lstat(path)) == mark(before), "EVENT_POST")
        return body
    except BaseException:
        if not book.all_known():
            book.sticky = True
            STICKY_RETAIN.append(book)
        raise


def sealed_capture(book, slot):
    fd = book.fd(slot)
    # No mutable named capture or explicit folder cleanup. Sealing succeeds
    # only at this point; not proof of no descendants or prior modification.
    fcntl.fcntl(fd, fcntl.F_ADD_SEALS, SEALS)
    need(fcntl.fcntl(fd, fcntl.F_GET_SEALS) == SEALS, "CAPTURE_SEAL")
    before = os.fstat(fd)
    need(stat.S_ISREG(before.st_mode) and before.st_nlink == 0 and 0 <= before.st_size <= CAP, "CAPTURE_MARK")
    body = read_exact(fd, before.st_size, CAP)
    need(read_exact(fd, before.st_size, CAP) == body and mark(os.fstat(fd)) == mark(before), "CAPTURE_REPEAT")
    return body


class GitActor:
    """Fixed stock Git natural direct-only receipt, not containment."""

    def __init__(self, workspace):
        self.workspace = workspace
        self.blocked = False
        self.direct = None
        self.count = 0

    def run(self, *operands):
        need(not self.blocked and self.direct is None and self.count < 16, "GIT_ORDER")
        owner_scope()
        self.blocked = True
        self.count += 1
        book = FdBook()
        direct = {"phase": "PREPARE", "proc": None, "book": book}
        self.direct = direct
        try:
            streams = [
                book.acquire(role, lambda: os.memfd_create("flitz-git", os.MFD_CLOEXEC | os.MFD_ALLOW_SEALING))
                for role in ("EMPTY_IN", "OUT", "ERR")
            ]
            fin, fout, ferr = [book.fd(slot) for slot in streams]
            need(
                all(
                    stat.S_ISREG(os.fstat(fd).st_mode) and os.fstat(fd).st_size == 0 and os.fstat(fd).st_nlink == 0
                    for fd in (fin, fout, ferr)
                ),
                "GIT_STDIO",
            )
            fcntl.fcntl(fin, fcntl.F_ADD_SEALS, SEALS)
            need(fcntl.fcntl(fin, fcntl.F_GET_SEALS) == SEALS and os.read(fin, 1) == b"", "GIT_EMPTY_INPUT")
            prefix = [
                GIT,
                "--no-pager",
                "--no-optional-locks",
                "--no-lazy-fetch",
                "--no-replace-objects",
                "--literal-pathspecs",
                "-C",
                str(self.workspace),
                "-c",
                "core.hooksPath=/dev/null",
                "-c",
                "core.fsmonitor=false",
            ]
            env = {
                "PATH": "/usr/bin:/bin",
                "LC_ALL": "C",
                "HOME": "/nonexistent",
                "XDG_CONFIG_HOME": "/nonexistent",
                "GIT_CONFIG_NOSYSTEM": "1",
                "GIT_CONFIG_GLOBAL": "/dev/null",
                "GIT_OPTIONAL_LOCKS": "0",
                "GIT_TERMINAL_PROMPT": "0",
                "GIT_NO_REPLACE_OBJECTS": "1",
                "GIT_NO_LAZY_FETCH": "1",
            }
            # Reserve before spawn. No implicit stdio owner or inherited fd,
            # no process-group or numeric signal, no child environment secrets.
            direct["phase"] = "SPAWN_RESERVED"
            p = subprocess.Popen(
                [*prefix, *operands], stdin=fin, stdout=fout, stderr=ferr, cwd=self.workspace, env=env, close_fds=True
            )
            direct["proc"] = p
            direct["phase"] = "RUNNING"
            need(
                type(p.pid) is int
                and p.pid > 0
                and p.returncode is None
                and p.stdin is None
                and p.stdout is None
                and p.stderr is None,
                "GIT_DIRECT",
            )
            ps = book.acquire("PIDFD", lambda: os.pidfd_open(p.pid, 0))
            pfd = book.fd(ps)
            until = time.monotonic() + 5.0
            while True:
                state = os.waitid(os.P_PIDFD, pfd, os.WEXITED | os.WNOHANG | os.WNOWAIT)
                if state is not None:
                    need(
                        state.si_pid == p.pid
                        and state.si_code == os.CLD_EXITED
                        and type(state.si_status) is int
                        and 0 <= state.si_status <= 255,
                        "GIT_NATURAL",
                    )
                    break
                remaining = until - time.monotonic()
                need(remaining > 0, "GIT_DIRECT_HOLD")
                time.sleep(min(0.01, remaining))
            direct["phase"] = "OBSERVED_NATURAL"
            remaining = until - time.monotonic()
            need(remaining > 0 and p.returncode is None, "GIT_DIRECT_HOLD")
            direct["phase"] = "REAP_RESERVED"
            rc = p.wait(timeout=remaining)
            need(type(rc) is int and rc == state.si_status == p.returncode, "GIT_REAP")
            direct["phase"] = "REAPED"
            out = sealed_capture(book, streams[1])
            err = sealed_capture(book, streams[2])
            need(
                fcntl.fcntl(fin, fcntl.F_GET_SEALS) == SEALS
                and os.lseek(fin, 0, os.SEEK_SET) == 0
                and os.read(fin, 1) == b"",
                "GIT_EMPTY_REPEAT",
            )
            for slot in (ps, *reversed(streams)):
                book.retire(slot)
            need(book.all_known(), "GIT_OWNER_CLOSE")
            direct["phase"] = "CLOSED"
            self.direct = None
            # Known natural nonzero is not a successful command and does not
            # unlock a successor. No raw stdout/stderr reaches runner logs.
            need(rc == 0 and err == b"" and 0 < len(out) <= CAP, "GIT_RESULT")
            self.blocked = False
            return out
        except BaseException:
            # Unknown or abnormal direct/owner: no kill/reap/close retry,
            # no named cleanup, no next Git command, no descendant claim.
            # Retain exact owner objects until the outer job/process boundary.
            if self.direct is not None:
                book.sticky = True
                STICKY_RETAIN.append(self)
            raise


def observe(env):
    need(
        type(env) is dict and all(type(key) is str and type(value) is str for key, value in env.items()), "EVENT_FIELDS"
    )
    try:
        workspace = Path(env["GITHUB_WORKSPACE"])
        event_path = Path(env["GITHUB_EVENT_PATH"])
    except KeyError as exc:
        raise Refuse("EVENT_FIELDS") from exc
    need(
        workspace.is_absolute() and workspace.resolve(strict=True) == workspace and event_path.is_absolute(),
        "HOST_PATH",
    )
    owner_scope()
    payload = event_body(held_event(event_path))
    event = current_event(payload, env)
    before, after = event["before"], event["after"]
    try:
        shadow.exact_live_event(event, before, after)
    except shadow.Hold as exc:
        raise Refuse("EVENT_NOT_NORMAL") from exc
    # One-shot actor only; bounded Git files. No system policy or user setting.
    current, maximum = resource.getrlimit(resource.RLIMIT_FSIZE)
    need(
        (current == resource.RLIM_INFINITY or current >= CAP) and (maximum == resource.RLIM_INFINITY or maximum >= CAP),
        "GIT_CAP",
    )
    resource.setrlimit(resource.RLIMIT_FSIZE, (CAP, maximum))
    actor = GitActor(workspace)
    git = actor.run
    need(git("rev-parse", "--show-toplevel") == (str(workspace) + "\n").encode("utf-8"), "GIT_ROOT")
    need(line_sha(git("rev-parse", "--verify", "HEAD^{commit}")) == after, "GIT_HEAD")
    need(line_sha(git("rev-parse", "--verify", before + "^{commit}")) == before, "GIT_PARENT")
    parent_row(git("rev-list", "--parents", "-n1", after), before, after)
    tb = line_sha(git("rev-parse", "--verify", before + "^{tree}"))
    ta = line_sha(git("rev-parse", "--verify", after + "^{tree}"))
    old, new = diff_row(
        git(
            "diff-tree",
            "--raw",
            "-z",
            "--no-commit-id",
            "--no-renames",
            "--no-abbrev",
            "--no-ext-diff",
            "--no-textconv",
            "-r",
            before,
            after,
        )
    )
    # Fixed path rows independently corroborate the raw diff operands.
    need(tree_row(git("ls-tree", "-z", before, "--", shadow.EXACT_METADATA), shadow.EXACT_METADATA) == old, "TREE_DIFF")
    need(tree_row(git("ls-tree", "-z", after, "--", shadow.EXACT_METADATA), shadow.EXACT_METADATA) == new, "TREE_DIFF")
    oldpin = blob_pin(git("cat-file", "blob", old), old)
    newpin = blob_pin(git("cat-file", "blob", new), new)
    workflows = {}
    for path, *_ in shadow.CURRENT_WORKFLOW_ROWS:
        oid = tree_row(git("ls-tree", "-z", after, "--", path), path)
        workflows[path] = blob_pin(git("cat-file", "blob", oid), oid)
    need(line_sha(git("rev-parse", "--verify", "HEAD^{commit}")) == after, "GIT_HEAD_REPEAT")
    need(not actor.blocked and actor.direct is None and actor.count == 16, "GIT_OWNER_CLOSE")
    diff = {
        "authority": "INDEPENDENT_IMMUTABLE_NATIVE_PARENT_DIFF",
        "before": before,
        "after": after,
        "tree_before": tb,
        "tree_after": ta,
        "parents": [before],
        "complete": True,
        "changes": [
            {
                "path": shadow.EXACT_METADATA,
                "status": "modified",
                "old_mode": "100644",
                "new_mode": "100644",
                "old": oldpin,
                "new": newpin,
            }
        ],
    }
    return shadow.classify_shadow("LIVE_SHADOW", diff, workflows, event)


def main():
    try:
        result = observe(dict(os.environ))
    except Refuse as exc:
        result = shadow.result("KEEP_ALL", str(exc), "UNASSESSED")
    except (OSError, ValueError, TypeError, RecursionError, subprocess.SubprocessError):
        result = shadow.result("KEEP_ALL", "PREFLIGHT_UNKNOWN", "UNASSESSED")
    # Future skip receipts must be a distinct source-only/not-run schema; this
    # shadow never creates a current native or inherited actual receipt.
    result["heavy_execution"] = "UNCHANGED_KEEP_ALL"
    result["current_native_evidence_from_shadow"] = "NO"
    result["historical_actual_relabel"] = "NO"
    result["future_skip_receipt"] = "NOT_AUTHORIZED"
    result["live_shadow_probe"] = "POINT_METADATA_ONLY" if result["state"] == "CANDIDATE_ONLY" else "KEEP_ALL"
    result["descendant_containment"] = "UNASSESSED"
    result["unknown_owner_retained"] = bool(STICKY_RETAIN)
    print(json.dumps(result, sort_keys=True, separators=(",", ":"), ensure_ascii=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
