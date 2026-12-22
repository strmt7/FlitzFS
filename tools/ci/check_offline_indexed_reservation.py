#!/usr/bin/env python3
"""Run the exact two-process local NTFS indexed-reservation witness on hosted Windows."""
import contextlib
import ctypes
from ctypes import wintypes
import hashlib
import io
import json
import msvcrt
import os
from pathlib import Path
import re
import runpy
import stat
import sys
import tempfile

IMAGE_CAP = 16 * 1024 * 1024
EXE_CAP = 32 * 1024 * 1024
STOCK_RUNNER_BYTES = 20738
STOCK_RUNNER_LINEFEEDS = 417
STOCK_RUNNER_GIT = "892d27c1368a88272e7e4cbdab427582ddae6a9b"
STOCK_RUNNER_SHA256 = "92a32885381d3aa939aaff8f242e1d2eb4d93020bc72783728f92e3e685667ef"
STOCK_RUNNER_RAW_CAP = STOCK_RUNNER_BYTES + STOCK_RUNNER_LINEFEEDS
WRITER = "--disposable-offline-reservation-write"
READER = "--disposable-offline-reservation-read"


def need(ok, label):
    if not ok:
        raise RuntimeError(label)


def role(path, kind):
    item = path.lstat()
    need(kind(item.st_mode) and not item.st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT,
         "ordinary-owned-role")
    return item


def file_instance(item):
    return item.st_dev, item.st_ino, item.st_size, item.st_mtime_ns


def require_exact_ordinary_path(path, label):
    # Check the literal ordinary role before resolving it. No alternate names.
    try:
        if not path.is_absolute():
            raise ValueError(label)
        before = role(path, stat.S_ISREG)
        resolved = path.resolve(strict=True)
        if resolved != path or not resolved.samefile(path) or \
                file_instance(role(resolved, stat.S_ISREG)) != file_instance(before):
            raise ValueError(label)
    except (OSError, RuntimeError, ValueError):
        raise RuntimeError(label) from None
    return file_instance(before)


def verified_stock_runner(stream, opened):
    raw = stream.read(STOCK_RUNNER_RAW_CAP + 1)
    need(0 < len(raw) == opened[2] <= STOCK_RUNNER_RAW_CAP,
         "exact-hosted-stock-runner-read")
    if b"\r" in raw:
        remaining = raw.replace(b"\r\n", b"")
        need(b"\r" not in remaining and b"\n" not in remaining,
             "mixed-or-bare-stock-runner-line-endings")
        body = raw.replace(b"\r\n", b"\n")
        endings = "CRLF"
    else:
        body = raw
        endings = "LF"
    sha = hashlib.sha256(body).hexdigest()
    git_obj = b"blob " + str(len(body)).encode("ascii") + b"\0" + body
    need(len(body) == STOCK_RUNNER_BYTES and body.count(b"\n") == STOCK_RUNNER_LINEFEEDS and
         sha == STOCK_RUNNER_SHA256 and
         hashlib.sha1(git_obj, usedforsecurity=False).hexdigest() == STOCK_RUNNER_GIT,
         "exact-hosted-stock-runner-git-body")
    return {"canonicalGitBlob": STOCK_RUNNER_GIT, "canonicalSha256": sha,
            "checkoutLineEndings": endings, "rawBytes": len(raw),
            "rawSha256": hashlib.sha256(raw).hexdigest()}


def known_ntfs(temp):
    role(temp, stat.S_ISDIR)
    need(temp.is_absolute() and temp.resolve(strict=True) == temp, "real-ordinary-runner-temp")
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.GetVolumePathNameW.argtypes = (wintypes.LPCWSTR, wintypes.LPWSTR, wintypes.DWORD)
    k.GetVolumePathNameW.restype = wintypes.BOOL
    k.GetDriveTypeW.argtypes = (wintypes.LPCWSTR,)
    k.GetDriveTypeW.restype = wintypes.UINT
    k.GetVolumeInformationW.argtypes = (wintypes.LPCWSTR, wintypes.LPWSTR, wintypes.DWORD,
        wintypes.LPDWORD, wintypes.LPDWORD, wintypes.LPDWORD, wintypes.LPWSTR, wintypes.DWORD)
    k.GetVolumeInformationW.restype = wintypes.BOOL
    root = ctypes.create_unicode_buffer(1024)
    name = ctypes.create_unicode_buffer(32)
    need(k.GetVolumePathNameW(str(temp), root, len(root)) and k.GetDriveTypeW(root.value) == 3 and
         k.GetVolumeInformationW(root.value, None, 0, None, None, None, name, len(name)) and
         name.value == "NTFS", "hosted-fixed-native-ntfs")
    return k


@contextlib.contextmanager
def exact_shared_read(k, path, limit):
    initial = role(path, stat.S_ISREG)
    need(0 < initial.st_size <= limit, "backing-extent")
    k.CreateFileW.argtypes = (wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, ctypes.c_void_p,
                             wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE)
    k.CreateFileW.restype = wintypes.HANDLE
    k.CloseHandle.argtypes = (wintypes.HANDLE,)
    k.CloseHandle.restype = wintypes.BOOL
    # GEN_READ, FILE_SHARE_READ only, OPEN_EXISTING, OPEN_REPARSE_POINT.
    handle = k.CreateFileW(str(path), 0x80000000, 1, None, 3, 0x00200000, None)
    need(handle not in (None, ctypes.c_void_p(-1).value), "held-read-only-file")
    try:
        fd = msvcrt.open_osfhandle(handle, os.O_RDONLY | os.O_BINARY)
    except OSError:
        k.CloseHandle(handle)
        raise
    try:
        with os.fdopen(fd, "rb") as stream:
            fd = -1
            opened = os.fstat(stream.fileno())
            need(file_instance(initial) == file_instance(opened), "same-held-backing-before")
            yield stream, file_instance(opened)
            need(file_instance(role(path, stat.S_ISREG)) == file_instance(os.fstat(stream.fileno())) ==
                 file_instance(initial), "same-held-backing-after")
    finally:
        if fd >= 0:
            os.close(fd)


def sha_exact(stream, known):
    stream.seek(0)
    remaining = known
    sha = hashlib.sha256()
    while remaining:
        body = stream.read(min(remaining, 256 * 1024))
        need(bool(body), "short-held-backing")
        remaining -= len(body)
        sha.update(body)
    need(not stream.read(1), "grown-held-backing")
    return sha.hexdigest()


def bounded_bytes(path, limit):
    st = role(path, stat.S_ISREG)
    need(0 < st.st_size <= limit, "bounded-stock-job-role")
    with path.open("rb") as stream:
        need(file_instance(os.fstat(stream.fileno())) == file_instance(st), "same-stock-job-input")
        data = stream.read(st.st_size + 1)
    need(len(data) == st.st_size and file_instance(role(path, stat.S_ISREG)) ==
         file_instance(st), "bounded-stock-job-extent")
    return data


def run_selected(runner, jobs, exe, args):
    captured = io.StringIO()
    original = sys.argv
    expected = [str(exe), *args]
    sys.argv = [str(runner), "--output-root", str(jobs), "--timeout", "30",
                "--memory-share", "8", "--cpu-percent", "50", "--processes", "4", "--", *expected]
    try:
        with contextlib.redirect_stdout(captured):
            try:
                runpy.run_path(str(runner), run_name="__main__")
            except SystemExit as term:
                rc = term.code
            else:
                raise RuntimeError("stock-job-missing-exit")
    finally:
        sys.argv = original
    text = captured.getvalue()
    need(type(rc) is int and len(text) <= 8192, "bounded-stock-job-envelope")
    envelope = json.loads(text)
    owned = Path(envelope["run"])
    need(owned.parent == jobs and re.fullmatch(r"local-run-[0-9a-f]{32}", owned.name),
         "exact-owned-job-leaf")
    role(owned, stat.S_ISDIR)
    receipt = bounded_bytes(owned / "result.json", 16384)
    report = json.loads(receipt)
    need(envelope == {"success": envelope["success"], "run": str(owned), **report} and
         report["command"][1:] == expected[1:] and Path(report["command"][0]) == exe and
         Path(report["command"][0]).samefile(exe), "same-stock-job-and-selector")
    acct = report["job_accounting"]
    observed = acct["normal_zero"]
    need(rc == 0 and envelope["success"] is True and report["exit_code"] == 0 and
         report["creation_time_job"] is True and report["exit_confirmed"] is True and
         report["tree_retired"] is True and report["timed_out"] is False and
         report["stop_reason"] is None and report["error"] is None and report["post_exit_grace"] == "inactive" and
         report["residual_children"] == 0 and acct["finally_zero"] is None and observed is not None and
         observed["active"] == 0 and observed["terminated_for_limit"] == 0,
         "exact-natural-stock-job")
    output = bounded_bytes(owned / "output.log", 512)
    return output, {"returncode": 0, "treeRetired": True, "receiptSha256": hashlib.sha256(receipt).hexdigest(),
                    "outputSha256": hashlib.sha256(output).hexdigest(), "outputBytes": len(output)}


def main():
    need(sys.platform == "win32" and os.environ.get("GITHUB_ACTIONS") == "true" and
         os.environ.get("RUNNER_OS") == "Windows" and os.environ.get("RUNNER_ENVIRONMENT") == "github-hosted",
         "genuine-hosted-windows-role-required")
    repository = Path(__file__).resolve().parents[2]
    exe = repository / "build-portable" / "Release" / "flitzfs_native_volume_file_tests.exe"
    runner = repository / "tools" / "dev" / "windows_run.py"
    exe_before = require_exact_ordinary_path(exe, "exact-hosted-native-executable-path")
    runner_before = require_exact_ordinary_path(runner, "exact-hosted-stock-runner-path")
    temp = Path(os.environ["RUNNER_TEMP"])
    k = known_ntfs(temp)
    with exact_shared_read(k, runner, STOCK_RUNNER_RAW_CAP) as (runner_stream, runner_stat), \
         exact_shared_read(k, exe, EXE_CAP) as (image_actor, actor):
        need(runner_stat == runner_before and actor == exe_before,
             "same-hosted-held-runner-and-executable")
        runner_proof = verified_stock_runner(runner_stream, runner_stat)
        root = Path(tempfile.mkdtemp(prefix="flitzfs-offline-indexed-reservation-", dir=temp))
        role(root, stat.S_ISDIR)
        fixture = root / "volume"
        jobs = root / "jobs"
        fixture.mkdir()
        jobs.mkdir()
        image = fixture / "volume.flfs"
        exe_sha = sha_exact(image_actor, actor[2])
        output, wrote = run_selected(runner, jobs, exe, [WRITER, str(fixture)])
        match = re.fullmatch(rb"PASS: 13 isolated offline reservation writer checks sequence=([1-9][0-9]{0,18}) inode=([1-9][0-9]{0,18})\r\n", output)
        need(match and {p.name for p in fixture.iterdir()} == {"volume.flfs"}, "exact-13-write-case")
        sequence, inode = (value.decode("ascii") for value in match.groups())
        with exact_shared_read(k, image, IMAGE_CAP) as (held, known):
            before = sha_exact(held, known[2])
            output, read = run_selected(runner, jobs, exe, [READER, str(fixture), sequence, inode])
            need(output == b"PASS: 10 isolated cold offline reservation reader checks\r\n" and
                 sha_exact(held, known[2]) == before, "cold-10-and-exact-original-image")
    need(file_instance(role(image, stat.S_ISREG)) == known, "same-owned-image-before-retirement")
    image.unlink()
    fixture.rmdir()
    need(not fixture.exists(), "owned-backing-absent")
    result = {"scope": "provider-free Windows NTFS owned indexed file, not a mount",
              "commit": os.environ["GITHUB_SHA"], "writerChecks": 13, "readerChecks": 10,
              "committedSequence": int(sequence), "committedInode": int(inode), "payloadBytes": 65555,
              "exactBackingBytes": known[2], "exactBackingSha256": before, "sameBackingAfterReader": True,
              "readerAdmittedShareReadOnly": True, "testedExecutableSha256": exe_sha, "writer": wrote, "reader": read,
              "stockRunnerBody": runner_proof,
              "ownedBackingRetired": True, "mountOrPowerLossClaim": False}
    need(re.fullmatch(r"[a-f0-9]{40}", result["commit"]), "exact-current-commit-form")
    with (root / "offline-indexed-reservation.json").open("x", encoding="ascii", newline="\n") as out:
        json.dump(result, out, sort_keys=True, indent=2)
        out.write("\n")
    print("Provider-free indexed reservation: 13 writer + 10 independent cold reader checks; identical retained backing before retirement")


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        # Keep exact scoped job lines on the disposable runner, not user paths.
        status = str(error) if isinstance(error, RuntimeError) and re.fullmatch(r"[a-z0-9-]{3,100}", str(error)) else "typed-scoped-fixture-hold"
        raise SystemExit("offline indexed reservation stopped: " + status) from None
