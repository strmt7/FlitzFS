"""Exact prior hosted public PEP740 wheel acquisition and verification + bounded local child custody.
No package install, no credential use; supplier release signature and RECORD reverified for each producer.
"""

from __future__ import annotations

import base64
import csv
import hashlib
import io
import json
import os
import re
import resource
import signal
import ssl
import stat
import struct
import subprocess
import tarfile
import time
import urllib.parse
import urllib.request
import zipfile
import zlib
from datetime import UTC, datetime
from pathlib import Path

NAME = "coverage-7.18.1-py3-none-any.whl"
WHEEL_SHA = "486a562b751ef2c6126841d18bfdea0b74ad499ddebf2ed9b0ed229102f85610"
WHEEL_URL = (
    "https://files.pythonhosted.org/packages/e4/2d/27ee839feb643c61e1c836a1f259e7e8189368a27dfdd10729c4c1d8296e/" + NAME
)
PROV_URL = "https://pypi.org/integrity/coverage/7.18.1/" + NAME + "/provenance"
PROV_SHA = "41f335e60dedd7393f93475ecd35e1f7e43686d70b5aed2dd1d04fd7c109f07b"
BUNDLE_SHA = "f42d4c053a30b70c02c9310eae28fba9b2445cb215746cfbf403e7821e5c9cbd"
SOURCE = "5e23de7c3db27eaead6e140f96b8f6e6d4a3c6c7"
CERT = "https://github.com/coveragepy/coveragepy/.github/workflows/publish.yml@refs/heads/main"
ISSUER = "https://token.actions.githubusercontent.com"
PREDICATE = "https://docs.pypi.org/attestations/publish/v1"


class Hold(RuntimeError):
    pass


def need(ok: bool, label: str) -> None:
    if not ok:
        raise Hold(label)


def sha(raw: bytes) -> str:
    return hashlib.sha256(raw).hexdigest()


def strict_json(raw: bytes):
    def pairs(xs):
        d = {}
        for k, v in xs:
            need(k not in d, "duplicate-json")
            d[k] = v
        return d

    need(0 < len(raw) <= 1024 * 1024, "json-size")
    return json.loads(raw.decode("utf-8"), object_pairs_hook=pairs)


def exact_file(path: Path, size: int, digest: str) -> bytes:
    before = path.lstat()
    need(stat.S_ISREG(before.st_mode) and before.st_nlink == 1 and before.st_size == size, "file-shape")
    mark = (
        before.st_dev,
        before.st_ino,
        before.st_mode,
        before.st_nlink,
        before.st_size,
        before.st_mtime_ns,
        before.st_ctime_ns,
    )
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)

    def held_mark():
        st = os.fstat(fd)
        return (st.st_dev, st.st_ino, st.st_mode, st.st_nlink, st.st_size, st.st_mtime_ns, st.st_ctime_ns)

    def held_read():
        chunks = []
        remaining = size
        while remaining:
            part = os.read(fd, min(65536, remaining))
            need(bool(part), "file-short")
            chunks.append(part)
            remaining -= len(part)
        need(os.read(fd, 1) == b"" and held_mark() == mark, "file-mark")
        return b"".join(chunks)

    try:
        need(held_mark() == mark, "file-mark")
        raw = held_read()
        os.lseek(fd, 0, os.SEEK_SET)
        need(held_read() == raw, "file-repeat")
    finally:
        os.close(fd)
    after = path.lstat()
    need(
        mark
        == (
            after.st_dev,
            after.st_ino,
            after.st_mode,
            after.st_nlink,
            after.st_size,
            after.st_mtime_ns,
            after.st_ctime_ns,
        )
        and sha(raw) == digest,
        "file-pin",
    )
    return raw


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        raise Hold("download-redirect")


def acquire(url: str, out: Path, extent: int, digest: str, *, context=None) -> bytes:
    request = urllib.request.Request(
        url, headers={"Accept-Encoding": "identity", "User-Agent": "Flitz-coverage-qualification"}
    )
    deadline = time.monotonic() + 40
    if context is None:
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}), NoRedirect())
    else:
        need(
            type(context) is ssl.SSLContext and context.check_hostname and context.verify_mode == ssl.CERT_REQUIRED,
            "download-private-tls",
        )
        opener = urllib.request.build_opener(
            urllib.request.ProxyHandler({}), NoRedirect(), urllib.request.HTTPSHandler(context=context)
        )
    with opener.open(request, timeout=10) as response:
        need(
            response.geturl() == url
            and response.status == 200
            and response.headers.get("Content-Encoding", "identity") == "identity",
            "download-origin",
        )
        parts = []
        remaining = extent
        while remaining:
            need(time.monotonic() < deadline, "download-deadline")
            part = response.read(min(remaining, 65536))
            need(bool(part), "download-short")
            parts.append(part)
            remaining -= len(part)
        need(time.monotonic() < deadline and response.read(1) == b"" and time.monotonic() < deadline, "download-eof")
        raw = b"".join(parts)
        need(len(raw) == extent and sha(raw) == digest, "download-pin")
    exclusive(out, raw)
    return exact_file(out, extent, digest)


def bundle_from_pep740(raw: bytes) -> bytes:
    p = strict_json(raw)
    need(type(p) is dict and p.get("version") == 1 and len(p.get("attestation_bundles", [])) == 1, "provenance")
    b = p["attestation_bundles"][0]
    need(
        b["publisher"]
        == {"environment": "pypi", "kind": "GitHub", "repository": "coveragepy/coveragepy", "workflow": "publish.yml"}
        and len(b["attestations"]) == 1,
        "publisher",
    )
    a = b["attestations"][0]
    need(a["version"] == 1 and len(a["verification_material"]["transparency_entries"]) == 1, "attestation")
    env = a["envelope"]
    material = a["verification_material"]
    statement = strict_json(base64.b64decode(env["statement"], validate=True))
    need(
        statement["predicateType"] == PREDICATE
        and statement["subject"] == [{"name": NAME, "digest": {"sha256": WHEEL_SHA}}],
        "statement",
    )
    converted = {
        "mediaType": "application/vnd.dev.sigstore.bundle.v0.3+json",
        "verificationMaterial": {
            "certificate": {"rawBytes": material["certificate"]},
            "tlogEntries": material["transparency_entries"],
        },
        "dsseEnvelope": {
            "payload": env["statement"],
            "payloadType": "application/vnd.in-toto+json",
            "signatures": [{"keyid": "", "sig": env["signature"]}],
        },
    }
    out = (json.dumps(converted, separators=(",", ":")) + "\n").encode("utf-8")
    need(len(out) == 9553 and sha(out) == BUNDLE_SHA, "converted-bundle")
    return out


def inert_wheel(raw: bytes) -> None:
    with zipfile.ZipFile(io.BytesIO(raw)) as archive:
        info = archive.infolist()
        need(len(info) == 61 and len({i.filename for i in info}) == 61, "wheel-roster")
        contents = {}
        total = 0
        for i in info:
            name = i.filename
            need(
                name == "a1_coverage.pth" or name.startswith(("coverage/", "coverage-7.18.1.dist-info/")), "member-root"
            )
            need(
                all(part and part not in (".", "..") for part in name.split("/"))
                and name.isascii()
                and not any(c in name for c in ("\\", ":"))
                and not stat.S_ISLNK(i.external_attr >> 16),
                "member-path",
            )
            need(
                not i.flag_bits & 1
                and i.compress_type in (0, 8)
                and 0 <= i.file_size <= 512 * 1024
                and i.file_size <= max(4096, 100 * max(i.compress_size, 1)),
                "member-shape",
            )
            total += i.file_size
            need(total <= 2 * 1024 * 1024, "wheel-expand")
            contents[name] = archive.read(i)
            need(len(contents[name]) == i.file_size, "member-size")
        need(total == 732500 and not any(n.endswith((".dll", ".exe", ".so", ".pyd")) for n in contents), "wheel-pure")
        record = "coverage-7.18.1.dist-info/RECORD"
        rows = list(csv.reader(io.StringIO(contents[record].decode("utf-8"), newline="")))
        need(len(rows) == len(contents) and len({r[0] for r in rows}) == len(rows), "record-roster")
        for name, digest, length in rows:
            need(name in contents, "record-member")
            if name == record:
                need(digest == length == "", "record-self")
            else:
                b = contents[name]
                need(
                    length == str(len(b))
                    and digest
                    == "sha256=" + base64.urlsafe_b64encode(hashlib.sha256(b).digest()).rstrip(b"=").decode(),
                    "record-pin",
                )
        meta = contents["coverage-7.18.1.dist-info/METADATA"].decode()
        wheel = contents["coverage-7.18.1.dist-info/WHEEL"].decode()
        need(
            "Version: 7.18.1\n" in meta
            and not any(x.startswith("Requires-Dist:") for x in meta.splitlines())
            and "Tag: py3-none-any\n" in wheel
            and "Root-Is-Purelib: true\n" in wheel,
            "wheel-metadata",
        )
        need(
            sha(contents["a1_coverage.pth"]) == "ef2ed06d19867ec669c09a804060666a9cd5e383af0a9d11aa2de79b77d448e8",
            "pth-pin",
        )


def stock_observation(path: Path) -> tuple:
    before = path.lstat()
    need(
        stat.S_ISREG(before.st_mode)
        and before.st_uid == 0
        and not before.st_mode & 0o022
        and not os.access(path, os.W_OK)
        and 0 < before.st_size <= 64 * 1024 * 1024,
        "stock-shape",
    )

    def mark(st):
        return (st.st_dev, st.st_ino, st.st_mode, st.st_uid, st.st_nlink, st.st_size, st.st_mtime_ns, st.st_ctime_ns)

    expected = mark(before)
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    try:
        need(mark(os.fstat(fd)) == expected, "stock-mark")

        def digest():
            remaining = before.st_size
            h = hashlib.sha256()
            while remaining:
                part = os.read(fd, min(remaining, 65536))
                need(bool(part), "stock-short")
                h.update(part)
                remaining -= len(part)
            need(os.read(fd, 1) == b"" and mark(os.fstat(fd)) == expected, "stock-mark")
            return h.hexdigest()

        first = digest()
        os.lseek(fd, 0, os.SEEK_SET)
        need(digest() == first, "stock-repeat")
    finally:
        os.close(fd)
    need(mark(path.lstat()) == expected, "stock-name")
    return expected, first


def identity(s):
    return (s.st_dev, s.st_ino, s.st_mode, s.st_nlink, s.st_uid, s.st_gid, s.st_size, s.st_ctime_ns, s.st_mtime_ns)


def exclusive(path, raw):
    need(type(raw) is bytes and 0 <= len(raw) <= 16 * 1024 * 1024, "exclusive-extent")
    f = os.open(path, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o400)
    try:
        old = identity(os.fstat(f))
        need(old == identity(path.lstat()) and old[6] == 0, "exclusive-owner")
        view = memoryview(raw)
        while view:
            n = os.write(f, view)
            need(n > 0, "exclusive-short")
            view = view[n:]
        os.fsync(f)
        m = identity(os.fstat(f))
        need(m == identity(path.lstat()) and m[:6] == old[:6] and m[6] == len(raw), "exclusive-mark")
        need(
            os.pread(f, len(raw) + 1, 0) == raw == os.pread(f, len(raw) + 1, 0) and os.pread(f, 1, len(raw)) == b"",
            "exclusive-repeat",
        )
    finally:
        os.close(f)
    need(identity(path.lstat()) == m, "exclusive-close")


def restricted_child():
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    resource.setrlimit(resource.RLIMIT_CPU, (120, 120))
    resource.setrlimit(resource.RLIMIT_FSIZE, (16 * 1024 * 1024, 16 * 1024 * 1024))
    resource.setrlimit(resource.RLIMIT_AS, (2 * 1024**3, 2 * 1024**3))


class ChildTerminalHold(Hold):
    def __init__(self, label, rc):
        need(
            type(label) is str
            and re.fullmatch(r"[a-z0-9-]+", label)
            and type(rc) is int
            and 0 < rc <= 255
            and rc != 79,
            "known-terminal-shape",
        )
        super().__init__("known-child-terminal-refusal")
        self.label = label
        self.rc = rc


QUALIFY_PHASE = "NOT_STARTED"


def child_environment(work):
    return {
        "PATH": "/usr/bin:/bin",
        "HOME": str(work),
        "GH_CONFIG_DIR": str(work / "gh-config"),
        "TMPDIR": str(work),
        "LANG": "C.UTF-8",
        "LC_ALL": "C.UTF-8",
        "GH_PROMPT_DISABLED": "1",
        "GH_NO_UPDATE_NOTIFIER": "1",
        "GH_TELEMETRY": "false",
        "DO_NOT_TRACK": "true",
        "GIT_CONFIG_NOSYSTEM": "1",
        "GIT_CONFIG_GLOBAL": "/dev/null",
        "GIT_OPTIONAL_LOCKS": "0",
        "GIT_NO_REPLACE_OBJECTS": "1",
        "GIT_NO_LAZY_FETCH": "1",
        "GIT_TERMINAL_PROMPT": "0",
    }


def validate_environment(env, work):
    need(
        type(env) is dict
        and env == child_environment(work)
        and env.get("GH_TELEMETRY") == "false"
        and env.get("DO_NOT_TRACK") == "true"
        and not any(
            k in env
            for k in (
                "GITHUB_TOKEN",
                "GH_TOKEN",
                "CODECOV_TOKEN",
                "HTTP_PROXY",
                "HTTPS_PROXY",
                "ALL_PROXY",
                "PYTHONPATH",
            )
        ),
        "child-environment",
    )


def environment_controls(work):
    env = child_environment(work)
    validate_environment(env, work)
    for edit in (
        lambda x: x.pop("GH_TELEMETRY"),
        lambda x: x.update(GH_TELEMETRY="true"),
        lambda x: x.pop("DO_NOT_TRACK"),
        lambda x: x.update(GH_TOKEN="invented-not-a-token"),
        lambda x: x.update(PATH="/invented"),
    ):
        bad = dict(env)
        edit(bad)
        try:
            validate_environment(bad, work)
        except Hold:
            continue
        raise Hold("environment-false-accept")
    return 6


def run_known(label, argv, work, timeout):
    need(
        type(label) is str
        and re.fullmatch(r"[a-z0-9-]+", label)
        and type(argv) is list
        and argv
        and type(timeout) is int
        and 1 <= timeout <= 180,
        "child-shape",
    )
    env = child_environment(work)
    validate_environment(env, work)
    fds = {}
    paths = {}
    marks = {}
    proc = None
    closed = False
    try:
        for name in ("stdout", "stderr"):
            p = work / (label + "-" + name)
            f = os.open(p, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o600)
            fds[name] = f
            paths[name] = p
            m = identity(os.fstat(f))
            need(m == identity(p.lstat()) and m[6] == 0, "child-capture-owner")
            marks[name] = m
        proc = subprocess.Popen(
            argv,
            cwd=work,
            env=env,
            stdin=subprocess.DEVNULL,
            stdout=fds["stdout"],
            stderr=fds["stderr"],
            start_new_session=True,
            preexec_fn=restricted_child,
        )
        rc = proc.wait(timeout=timeout)
        need(type(rc) is int and 0 <= rc <= 255 and rc != 79, "child-terminal-unadmitted")
        try:
            os.killpg(proc.pid, 0)
        except ProcessLookupError:
            closed = True
        else:
            raise Hold("child-group-open")
        if rc != 0:
            raise ChildTerminalHold(label, rc)
        final = {}
        for name, f in fds.items():
            m = identity(os.fstat(f))
            need(
                m == identity(paths[name].lstat()) and m[:6] == marks[name][:6] and 0 <= m[6] <= 16 * 1024 * 1024,
                "child-capture-postmark",
            )
            final[name] = m
        result = {}
        for name, f in fds.items():
            m = final[name]
            need(identity(os.fstat(f)) == m == identity(paths[name].lstat()), "child-capture-prebody")
            raw = os.pread(f, m[6] + 1, 0)
            need(
                len(raw) == m[6]
                and os.pread(f, m[6] + 1, 0) == raw
                and os.pread(f, 1, m[6]) == b""
                and identity(os.fstat(f)) == m == identity(paths[name].lstat()),
                "child-capture-repeat",
            )
            result[name] = raw
        for name, f in reversed(list(fds.items())):
            del fds[name]
            os.close(f)
            need(identity(paths[name].lstat()) == final[name], "child-capture-close")
        return result["stdout"], result["stderr"]
    except BaseException:
        if proc is not None and not closed:
            # Only the positively live original direct Popen; never signal an unverified process group.
            try:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait(timeout=5)
            except (OSError, subprocess.SubprocessError):
                pass
        raise
    finally:
        for f in reversed(list(fds.values())):
            os.close(f)


def qualify(work, *, private_ca_pin=None, private_profile_sha=None):
    global QUALIFY_PHASE
    private = private_ca_pin is not None
    context = None
    tls = None
    private_record = None
    tuf_record = None
    binding = None
    if private:
        QUALIFY_PHASE = "PRIVATE_GH_CA_RESOLVER"
        need(
            type(private_profile_sha) is str and re.fullmatch(r"[0-9a-f]{64}", private_profile_sha),
            "private-image-profile-sha",
        )
        QUALIFY_PHASE = "PRIVATE_LIVE_SOURCE_CONTROLS"
        need(resolver_service_controls() == 19 and resolver_live_custody_controls() == 7
             and private_owned_stage_controls() == 8 and private_acquisition_controls() == 17
             and private_child_terminal_controls() == 11 and frozen_wheel_controls() == 10
             and private_prelaunch_controls() == 5 and private_tuf_controls() == 22,
             "private-live-source-controls")
        QUALIFY_PHASE = "PRIVATE_GH_CA_RESOLVER"
        tls = RootTLS(work, private_ca_pin)
        context = tls.start()
        QUALIFY_PHASE = "PRIVATE_GH_INERT"
        gh, stock, private_record = acquire_private_gh(tls, context)
        tls.rejoin()
        QUALIFY_PHASE = "PRIVATE_GH_VERSION"
        version, err = invoke_private_gh(work, gh, tls, "gh-version", ["--version"], 15)
        need(
            not err
            and re.fullmatch(
                rb"gh version 2\.108\.0(?: \([0-9]{4}-[0-9]{2}-[0-9]{2}\))?\n"
                rb"https://github\.com/cli/cli/releases/tag/v2\.108\.0\n",
                version,
            )
            is not None,
            "private-gh-version",
        )
        QUALIFY_PHASE = "PRIVATE_GH_TUF"
        tuf_record = prepare_trusted_root(work, gh, tls)
    else:
        need(private_profile_sha is None, "stock-gh-profile-absent")
        QUALIFY_PHASE = "GH_STOCK"
        gh = Path("/usr/bin/gh")
        stock = stock_observation(gh)
        need(
            stock[0][5] == 41722016 and stock[1] == GH_BINARY_SHA,
            "qualified-gh-exact",
        )
        QUALIFY_PHASE = "GH_VERSION"
        version, err = run_known("gh-version", [str(gh), "--version"], work, 15)
        need(not err and version.splitlines()[0].startswith(b"gh version 2.108.0 "), "gh-version")
    wheel = work / NAME
    QUALIFY_PHASE = "WHEEL_FETCH"
    if private:
        raw, wheel_expected = fetch_private_input(tls, context, NAME)
        private_owned_write(tls, "work", NAME, raw, wheel_expected)
        tls.rejoin()
    else:
        raw = acquire(WHEEL_URL, wheel, 222806, WHEEL_SHA, context=context)
    QUALIFY_PHASE = "PROVENANCE_FETCH"
    if private:
        provenance, provenance_expected = fetch_private_input(tls, context, "provenance.json")
        private_owned_write(tls, "work", "provenance.json", provenance, provenance_expected)
        tls.rejoin()
    else:
        provenance = acquire(PROV_URL, work / "provenance.json", 9602, PROV_SHA, context=context)
    QUALIFY_PHASE = "INERT_RECORD_BUNDLE"
    bundle = work / "bundle.json"
    if private:
        private_owned_write(tls, "work", "bundle.json", bundle_from_pep740(provenance), (9553, BUNDLE_SHA))
    else:
        exclusive(bundle, bundle_from_pep740(provenance))
    inert_wheel(raw)
    cmd = [
        str(gh),
        "attestation",
        "verify",
        str(wheel),
        "--bundle",
        str(bundle),
        "--repo",
        "coveragepy/coveragepy",
        "--predicate-type",
        PREDICATE,
        "--cert-identity",
        CERT,
        "--cert-oidc-issuer",
        ISSUER,
        "--signer-digest",
        SOURCE,
        "--source-ref",
        "refs/heads/main",
        "--source-digest",
        SOURCE,
        "--deny-self-hosted-runners",
        "--format",
        "json",
    ]
    QUALIFY_PHASE = "ATTESTATION_CHILD"
    if private:
        out, private_err = invoke_private_gh(
            work, gh, tls, "attestation", expected_private_args(work, "attestation"), 90
        )
        need(not private_err, "private-attestation-stderr")
    else:
        out, _ = run_known("attestation", cmd, work, 90)
    QUALIFY_PHASE = "ATTESTATION_RESULT"
    verified = strict_json(out)
    need(
        type(verified) is list and len(verified) == 1 and set(verified[0]) == {"attestation", "verificationResult"},
        "verified-schema",
    )
    v = verified[0]["verificationResult"]
    need(
        type(v["signature"]["certificate"]) is dict
        and type(v["verifiedTimestamps"]) is list
        and bool(v["verifiedTimestamps"])
        and v["statement"]["predicateType"] == PREDICATE
        and v["statement"]["subject"] == [{"name": NAME, "digest": {"sha256": WHEEL_SHA}}],
        "verified-subject",
    )
    cert = v["signature"]["certificate"]
    expected_cert = {
        "subjectAlternativeName": CERT,
        "issuer": ISSUER,
        "sourceRepositoryURI": "https://github.com/coveragepy/coveragepy",
        "sourceRepositoryDigest": SOURCE,
        "sourceRepositoryRef": "refs/heads/main",
        "sourceRepositoryIdentifier": "138421996",
        "sourceRepositoryOwnerIdentifier": "216156418",
        "buildSignerURI": CERT,
        "buildSignerDigest": SOURCE,
        "runnerEnvironment": "github-hosted",
        "buildConfigURI": CERT,
        "buildConfigDigest": SOURCE,
        "sourceRepositoryOwnerURI": "https://github.com/coveragepy",
        "buildTrigger": "repository_dispatch",
        "runInvocationURI": "https://github.com/coveragepy/coveragepy/actions/runs/52046553819/attempts/1",
        "sourceRepositoryVisibilityAtSigning": "public",
    }
    need(all(cert.get(key) == value for key, value in expected_cert.items()), "verified-certificate-identity")
    expected_time = datetime.fromtimestamp(1798339767, UTC)
    matched_tlog = False
    for stamp in v["verifiedTimestamps"]:
        need(
            type(stamp) is dict
            and type(stamp.get("type")) is str
            and type(stamp.get("uri")) is str
            and stamp["uri"].startswith("https://")
            and type(stamp.get("timestamp")) is str,
            "verified-time-shape",
        )
        moment = datetime.fromisoformat(stamp["timestamp"].replace("Z", "+00:00"))
        need(moment.tzinfo is not None, "verified-time-zone")
        if stamp["type"] == "Tlog" and moment.astimezone(UTC) == expected_time:
            matched_tlog = True
    need(matched_tlog, "verified-tlog-time")
    QUALIFY_PHASE = "STOCK_REJOIN"
    if private:
        need(private_gh_original(tls, gh) == stock[0], "private-gh-postjoin")
        tls.rejoin()
        private_input_original_rejoin(tls, wheel)
        binding = tls.retire()
        need(type(binding) is FrozenWheel and binding.path == wheel, "private-wheel-qualified-handoff")
        binding.rejoin()
    else:
        need(stock_observation(gh) == stock, "gh-postjoin")
        exact_file(wheel, 222806, WHEEL_SHA)
    result = {
        "wheel_sha256": WHEEL_SHA,
        "bundle_sha256": BUNDLE_SHA,
        "provenance_sha256": PROV_SHA,
        "publisher_commit": SOURCE,
        "verified_attestation": True,
        "gh_sha256": GH_BINARY_SHA if private else stock[1],
    }
    if private:
        result.update(
            gh_origin="PRIVATE_PINNED_OFFICIAL_DEB",
            private_gh=private_record,
            private_runtime_verified=True,
            private_profile_sha256=private_profile_sha,
            private_ca_pin=list(private_ca_pin),
            trusted_root=tuf_record,
        )
    return (wheel, result, binding) if private else (wheel, result)


GH_DEB_NAME = "gh_2.108.0_linux_amd64.deb"


GH_DEB_URL = "https://github.com/cli/cli/releases/download/v2.108.0/" + GH_DEB_NAME


GH_DEB_EXTENT = 15_327_042


GH_DEB_SHA = "76a64c047e63e296c7dc193ec56918dd852b6da8f1dbeeab5e60eb1faed01b7f"


GH_BINARY_SHA = "2b97bfda7384af0f6015b4dbe90e5179e85d875e0f074d83b29a38c62ac11bba"


GH_DATA_CAP = 96 * 1024 * 1024


GH_BINARY_CAP = 64 * 1024 * 1024


class GhReleaseRedirect(urllib.request.HTTPRedirectHandler):
    count = 0

    def redirect_request(self, req, fp, code, msg, headers, newurl):
        self.count += 1
        target = urllib.parse.urlsplit(newurl)
        need(
            self.count <= 3
            and target.scheme == "https"
            and target.hostname == "release-assets.githubusercontent.com"
            and target.port in (None, 443)
            and target.username is None
            and target.password is None,
            "gh-deb-redirect",
        )
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def acquire_gh_deb(context: ssl.SSLContext) -> bytes:
    need(
        type(context) is ssl.SSLContext and context.check_hostname and context.verify_mode == ssl.CERT_REQUIRED,
        "gh-deb-tls-context",
    )
    request = urllib.request.Request(
        GH_DEB_URL, headers={"Accept-Encoding": "identity", "User-Agent": "Flitz-coverage-qualification"}
    )
    deadline = time.monotonic() + 120
    opener = urllib.request.build_opener(
        urllib.request.ProxyHandler({}), GhReleaseRedirect(), urllib.request.HTTPSHandler(context=context)
    )
    with opener.open(request, timeout=15) as response:
        final = urllib.parse.urlsplit(response.geturl())
        need(
            response.status == 200
            and final.scheme == "https"
            and final.hostname in ("github.com", "release-assets.githubusercontent.com")
            and final.username is None
            and final.password is None
            and final.port in (None, 443)
            and response.headers.get("Content-Encoding", "identity") == "identity",
            "gh-deb-origin",
        )
        length = response.headers.get("Content-Length")
        need(length is None or length == str(GH_DEB_EXTENT), "gh-deb-length")
        parts = []
        remaining = GH_DEB_EXTENT
        while remaining:
            need(time.monotonic() < deadline, "gh-deb-deadline")
            part = response.read(min(remaining, 65536))
            need(bool(part), "gh-deb-short")
            parts.append(part)
            remaining -= len(part)
        need(time.monotonic() < deadline and response.read(1) == b"" and time.monotonic() < deadline, "gh-deb-eof")
    raw = b"".join(parts)
    need(len(raw) == GH_DEB_EXTENT and sha(raw) == GH_DEB_SHA, "gh-deb-pin")
    return raw


def ar_members(raw: bytes) -> dict[str, bytes]:
    need(type(raw) is bytes and 8 < len(raw) <= 32 * 1024 * 1024 and raw[:8] == b"!<arch>\n", "gh-ar-magic")
    at = 8
    expected = ("debian-binary", "control.tar.gz", "data.tar.gz")
    result = {}
    for name in expected:
        need(at + 60 <= len(raw), "gh-ar-header")
        header = raw[at : at + 60]
        field = header[:16].rstrip(b" ")
        need(field in (name.encode("ascii"), name.encode("ascii") + b"/") and header[58:60] == b"`\n", "gh-ar-name")
        for field in (header[16:28], header[28:34], header[34:40]):
            need(re.fullmatch(rb"[0-9]+ *", field) is not None, "gh-ar-numeric")
        need(
            re.fullmatch(rb"[0-7]+ *", header[40:48]) is not None
            and re.fullmatch(rb"[0-9]+ *", header[48:58]) is not None,
            "gh-ar-extent",
        )
        size = int(header[48:58])
        at += 60
        need(0 < size <= len(raw) - at, "gh-ar-member-extent")
        body = raw[at : at + size]
        at += size
        if size % 2:
            need(raw[at : at + 1] == b"\n", "gh-ar-padding")
            at += 1
        result[name] = body
    need(
        at == len(raw)
        and result["debian-binary"] == b"2.0\n"
        and result["control.tar.gz"].startswith(b"\x1f\x8b")
        and result["data.tar.gz"].startswith(b"\x1f\x8b"),
        "gh-ar-roster",
    )
    return result


def bounded_gzip(raw: bytes, cap: int) -> bytes:
    need(type(cap) is int and 1 <= cap <= GH_DATA_CAP, "gh-gzip-cap")
    dec = zlib.decompressobj(31)
    result = dec.decompress(raw, cap + 1)
    need(len(result) <= cap and dec.eof and not dec.unused_data and not dec.unconsumed_tail, "gh-gzip-extent")
    return result


def deb_binary_member(raw: bytes) -> tuple[bytes, tuple]:
    members = ar_members(raw)
    # The control archive remains opaque. Neither dpkg nor a maintainer script is invoked.
    data = bounded_gzip(members["data.tar.gz"], GH_DATA_CAP)
    need(len(data) % 512 == 0 and len(data) >= 1024, "gh-tar-extent")
    rows = []
    names = set()
    extracted = None
    with tarfile.open(fileobj=io.BytesIO(data), mode="r:") as archive:
        for member in archive:
            name = member.name
            root_directory = name in (".", "./") and member.isdir() and member.size == 0
            if root_directory:
                name = "."
            elif name.startswith("./"):
                name = name[2:]
            safe_path = (
                name.isascii()
                and len(name) <= 512
                and all(v not in ("", ".", "..") for v in name.split("/"))
                and "\\" not in name
                and (name == "usr" or name.startswith("usr/"))
            )
            need(
                (root_directory or safe_path)
                and name not in names
                and len(rows) < 4096
                and not member.pax_headers
                and member.offset % 512 == member.offset_data % 512 == 0
                and 0 <= member.size <= GH_BINARY_CAP
                and member.offset_data + member.size <= len(data)
                and (member.isdir() or member.isfile()),
                "gh-tar-role",
            )
            names.add(name)
            rows.append((name, member.isdir(), member.size, member.mode))
            if name == "usr/bin/gh":
                need(
                    extracted is None and member.isfile() and member.mode & 0o111 and not member.mode & 0o6000,
                    "gh-tar-binary",
                )
                stream = archive.extractfile(member)
                need(stream is not None, "gh-tar-member")
                with stream:
                    extracted = stream.read(member.size + 1)
                    need(len(extracted) == member.size and stream.read(1) == b"", "gh-tar-member-eof")
        end = archive.offset
        need(end % 512 == 0 and end + 1024 <= len(data) and not any(data[end:]), "gh-tar-zero-eof")
    need(extracted is not None, "gh-tar-binary-absent")
    return extracted, tuple(rows)


def static_elf(raw: bytes) -> tuple:
    need(64 <= len(raw) <= GH_BINARY_CAP and raw[:7] == b"\x7fELF\x02\x01\x01", "gh-elf-ident")
    fields = struct.unpack_from("<HHIQQQIHHHHHH", raw, 16)
    kind, machine, version, entry, phoff, _, flags, ehsize, phentsize, phnum, _, _, _ = fields
    need(
        kind in (2, 3)
        and machine == 62
        and version == 1
        and flags == 0
        and ehsize == 64
        and phentsize == 56
        and 1 <= phnum <= 128
        and 64 <= phoff <= len(raw) - phnum * phentsize,
        "gh-elf-header",
    )
    executable = False
    loads = 0
    for i in range(phnum):
        typ, flg, offset, vaddr, _, filesz, memsz, align = struct.unpack_from("<IIQQQQQQ", raw, phoff + i * phentsize)
        need(typ not in (2, 3) and offset <= len(raw) and filesz <= len(raw) - offset, "gh-elf-no-dynamic-loader")
        if typ == 1:
            need(
                filesz <= memsz and vaddr + memsz <= 1 << 64 and (align in (0, 1) or align & (align - 1) == 0),
                "gh-elf-load",
            )
            loads += 1
            executable |= bool(flg & 1 and vaddr <= entry < vaddr + filesz)
    need(loads >= 1 and executable, "gh-elf-entry")
    return kind, machine, phnum, loads


GH_BINARY_EXTENT = 41_722_016


PRIVATE_NAME = "gh-private-2.108.0"




def private_candidate(binary: bytes) -> tuple:
    need(
        type(binary) is bytes and len(binary) == GH_BINARY_EXTENT and sha(binary) == GH_BINARY_SHA,
        "gh-private-exact-binary-identity",
    )
    geometry = static_elf(binary)
    need(geometry == (2, 62, 6, 3), "gh-private-exact-elf-geometry")
    return geometry






def private_input_expected(name, expected):
    need(type(name) is str and type(expected) is tuple and len(expected) == 2 and
         type(expected[0]) is int and type(expected[1]) is str and
         re.fullmatch(r"[a-f0-9]{64}", expected[1]) is not None and expected[1] != "0"*64,
         "private-input-expected-type")
    fixed = {NAME: (222806, WHEEL_SHA), "provenance.json": (9602, PROV_SHA),
             "bundle.json": (9553, BUNDLE_SHA)}
    need(expected == fixed[name] if name in fixed else
         name == "trusted_root.jsonl" and 0 < expected[0] <= ROOT_CAP, "private-input-expected-role")
    return expected


def private_work_file_mark(tls, name):
    roles = {NAME, "provenance.json", "bundle.json", "trusted_root.jsonl"} | {
        label + "-" + side for label in ("gh-version", "trusted-root", "attestation")
        for side in ("stdout", "stderr")
    }
    need(type(tls) is RootTLS and type(name) is str and name in roles and name in tls.work_names,
         "private-work-file-role")
    tls._work_join()
    mark = identity(os.stat(name, dir_fd=tls.work_fd, follow_symlinks=False))
    need(mark == identity((tls.work / name).lstat()), "private-work-original-name")
    tls._work_join()
    return mark


def private_gh_root_join(tls, allow_birth=False):
    need(type(tls) is RootTLS and type(allow_birth) is bool and type(tls.gh_dir_fd) is int
         and tls.gh_dir_mark is not None, "private-gh-root-owner")
    before = tls._work_join()
    path = tls.work / PRIVATE_NAME
    mark = identity(os.stat(PRIVATE_NAME, dir_fd=tls.work_fd, follow_symlinks=False))
    need(mark == identity(path.lstat()) and stat.S_ISDIR(mark[2]) and stat.S_IMODE(mark[2]) == 0o700
         and (mark[4], mark[5]) == (os.geteuid(), os.getegid()), "private-gh-root-named")
    if allow_birth:
        need(work_identity(mark) == work_identity(tls.gh_dir_mark), "private-gh-root-birth-original")
    else:
        need(mark == tls.gh_dir_mark, "private-gh-root-original")
    need(mark == identity(os.fstat(tls.gh_dir_fd)), "private-gh-root-held")
    if not allow_birth:
        tls._dir_names(tls.gh_dir_fd, mark, tls.gh_names)
    need(tls._work_join() == before and mark ==
         identity(os.stat(PRIVATE_NAME, dir_fd=tls.work_fd, follow_symlinks=False)), "private-gh-root-rejoin")
    return mark


def private_gh_record_birth(tls, before, name):
    need(before == tls.gh_dir_mark and name not in tls.gh_names and
         name in (GH_DEB_NAME + ".inert", "gh"), "private-gh-file-birth-authority")
    grown = private_gh_root_join(tls, True)
    private_owned_transition(before, grown, False)
    names = tls.gh_names | {name}
    tls._dir_names(tls.gh_dir_fd, grown, names)
    tls.gh_dir_mark, tls.gh_names = grown, names
    need(private_gh_root_join(tls) == grown, "private-gh-file-birth-rejoin")


def private_gh_file_mark(tls, name):
    need(type(name) is str and name in tls.gh_names and name in (GH_DEB_NAME + ".inert", "gh"),
         "private-gh-file-role")
    private_gh_root_join(tls)
    mark = identity(os.stat(name, dir_fd=tls.gh_dir_fd, follow_symlinks=False))
    need(mark == identity((tls.work / PRIVATE_NAME / name).lstat()), "private-gh-file-original-name")
    private_gh_root_join(tls)
    return mark


def private_config_join(tls):
    need(type(tls) is RootTLS and type(tls.config_fd) is int and tls.config_mark is not None,
         "private-gh-config-owner")
    tls._work_join()
    mark = tls.config_mark
    need(mark == identity(os.stat("gh-config", dir_fd=tls.work_fd, follow_symlinks=False)) ==
         identity((tls.work / "gh-config").lstat()) == identity(os.fstat(tls.config_fd)),
         "private-gh-config-original-held")
    tls._dir_names(tls.config_fd, mark, set())
    tls._work_join()


def private_gh_dir_birth(tls):
    need(type(tls) is RootTLS and tls.phase == "READY" and not tls.gh_names and
         tls.gh_dir_fd is tls.gh_dir_mark is tls.gh_original is tls.gh_package_mark is
         tls.config_fd is tls.config_mark is None, "private-gh-root-single-use")
    _, tls.config_fd, tls.config_mark = tls._work_directory_birth("gh-config")
    private_config_join(tls)
    _, tls.gh_dir_fd, tls.gh_dir_mark = tls._work_directory_birth(PRIVATE_NAME)
    private_gh_root_join(tls)


def private_owned_expected(role, name, expected):
    if role == "work":
        return private_input_expected(name, expected)
    need(role == "gh" and type(name) is str and name in (GH_DEB_NAME + ".inert", "gh"),
         "private-owned-file-role")
    wanted = (GH_BINARY_EXTENT, GH_BINARY_SHA) if name == "gh" else (GH_DEB_EXTENT, GH_DEB_SHA)
    need(expected == wanted and type(expected) is tuple and type(expected[0]) is int and
         type(expected[1]) is str, "private-gh-file-expected-pin")
    return wanted


def private_owned_mark(tls, role, name):
    return private_work_file_mark(tls, name) if role == "work" else private_gh_file_mark(tls, name)


def private_owned_body(tls, role, name, fd, mark, expected):
    need(type(fd) is int and fd >= 3 and type(mark) is tuple and len(mark) == 9
         and mark[6] == expected[0] and private_owned_expected(role, name, expected) == expected,
         "private-owned-body-authority")
    for _ in range(2):
        digest, offset = hashlib.sha256(), 0
        while offset < mark[6]:
            need(private_owned_mark(tls, role, name) == mark == identity(os.fstat(fd)),
                 "private-owned-body-original")
            part = os.pread(fd, min(65536, mark[6] - offset), offset)
            need(type(part) is bytes and 0 < len(part) <= min(65536, mark[6] - offset),
                 "private-owned-body-short")
            digest.update(part); offset += len(part)
        need(digest.hexdigest() == expected[1] and os.pread(fd, 1, mark[6]) == b""
             and private_owned_mark(tls, role, name) == mark == identity(os.fstat(fd)),
             "private-owned-body-pin-eof")


def private_owned_write(tls, role, name, raw, expected):
    # Reject all content/role errors before any owned named contact.
    need(type(tls) is RootTLS and tls.phase == "READY" and type(raw) is bytes and
         private_owned_expected(role, name, expected) == expected and
         (len(raw), sha(raw)) == expected, "private-owned-write-authority")
    if role == "gh" and name == "gh":
        private_candidate(raw)
    if role == "work":
        before, parent_fd = tls._work_join(), tls.work_fd
        need(name not in tls.work_names and tls.work / name not in tls.input_originals,
             "private-work-file-fresh")
    else:
        before, parent_fd = private_gh_root_join(tls), tls.gh_dir_fd
        need(name not in tls.gh_names, "private-gh-file-fresh")
    fd = os.open(name, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW |
                 os.O_NONBLOCK | os.O_CLOEXEC, 0o400, dir_fd=parent_fd)
    try:
        if role == "work":
            tls._work_record_birth(before, name, False)
        else:
            private_gh_record_birth(tls, before, name)
        first = identity(os.fstat(fd))
        need(stat.S_ISREG(first[2]) and stat.S_IMODE(first[2]) == 0o400 and first[3] == 1
             and (first[4], first[5]) == (os.geteuid(), os.getegid()) and first[6] == 0
             and private_owned_mark(tls, role, name) == first and os.pread(fd, 1, 0) == b"",
             "private-owned-empty-original")
        private_write_all(fd, raw)
        final = identity(os.fstat(fd))
        need(final[:6] == first[:6] and final[6] == len(raw) and private_owned_mark(tls, role, name) == final,
             "private-owned-write-original")
        private_owned_body(tls, role, name, fd, final, expected)
        if role == "gh" and name == "gh":
            os.fchmod(fd, 0o500)
            ready = identity(os.fstat(fd))
            need(ready[:2] == final[:2] and ready[3:7] == final[3:7] and ready[8] == final[8]
                 and stat.S_ISREG(ready[2]) and stat.S_IMODE(ready[2]) == 0o500
                 and private_owned_mark(tls, role, name) == ready, "private-gh-binary-mode-original")
            final = ready
            private_owned_body(tls, role, name, fd, final, expected)
        close, fd = fd, None
        checked_private_close(close)
        need(private_owned_mark(tls, role, name) == final, "private-owned-write-close")
        if role == "work":
            tls.input_originals[tls.work / name] = (final, expected)
        elif name != "gh":
            tls.gh_package_mark = final
        return final
    except BaseException:
        tls.phase = "UNKNOWN"
        raise
    finally:
        if fd is not None:
            checked_private_close(fd)


def fetch_private_input(tls, context, name):
    need(type(tls) is RootTLS and tls.phase == "READY" and type(context) is ssl.SSLContext
         and context.check_hostname and context.verify_mode == ssl.CERT_REQUIRED
         and name in (NAME, "provenance.json"), "private-fetch-role")
    url, expected = (WHEEL_URL, (222806, WHEEL_SHA)) if name == NAME else (PROV_URL, (9602, PROV_SHA))
    tls.rejoin()
    request = urllib.request.Request(url, headers={"Accept-Encoding": "identity", "User-Agent": "Flitz-coverage-qualification"})
    deadline = time.monotonic() + 40
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}), NoRedirect(),
                                         urllib.request.HTTPSHandler(context=context))
    with opener.open(request, timeout=10) as response:
        need(response.status == 200 and response.geturl() == url and
             response.headers.get("Content-Encoding", "identity") == "identity", "private-fetch-origin")
        length = response.headers.get("Content-Length")
        need(length is None or length == str(expected[0]), "private-fetch-length")
        remaining, parts = expected[0], []
        while remaining:
            need(time.monotonic() < deadline, "private-fetch-deadline")
            part = response.read(min(remaining, 65536))
            need(type(part) is bytes and 0 < len(part) <= min(remaining, 65536), "private-fetch-short")
            parts.append(part); remaining -= len(part)
        need(time.monotonic() < deadline and response.read(1) == b"" and
             time.monotonic() < deadline, "private-fetch-eof")
    raw = b"".join(parts)
    need((len(raw), sha(raw)) == expected, "private-fetch-pin")
    tls.rejoin()
    return raw, expected


def private_gh_original(tls, path, fd=None, body=False):
    need(type(tls) is RootTLS and path == tls.work / PRIVATE_NAME / "gh"
         and tls.gh_original is not None and type(body) is bool, "private-gh-original-authority")
    binding, root_mark = tls.gh_original
    need(private_gh_root_join(tls) == root_mark and tls.gh_names == {GH_DEB_NAME + ".inert", "gh"},
         "private-gh-original-root")
    package, mark = tls.gh_package_mark, binding[0]
    need(type(package) is tuple and len(package) == 9 and all(type(n) is int for n in package)
         and stat.S_ISREG(package[2]) and stat.S_IMODE(package[2]) == 0o400 and package[3] == 1
         and (package[4], package[5]) == (os.geteuid(), os.getegid()) and package[6] == GH_DEB_EXTENT
         and private_gh_file_mark(tls, GH_DEB_NAME + ".inert") == package
         and private_gh_file_mark(tls, "gh") == mark and mark[:2] != package[:2]
         and private_gh_root_join(tls) == root_mark, "private-gh-original-files")
    if fd is not None:
        need(type(fd) is int and fd >= 3 and identity(os.fstat(fd)) == mark, "private-gh-original-fd")
        if body:
            private_owned_body(tls, "gh", "gh", fd, mark, (GH_BINARY_EXTENT, GH_BINARY_SHA))
    else:
        need(not body, "private-gh-body-needs-held-fd")
    return mark


def acquire_private_gh(tls, context):
    need(type(tls) is RootTLS and tls.phase == "READY" and type(context) is ssl.SSLContext
         and context.check_hostname and context.verify_mode == ssl.CERT_REQUIRED,
         "private-gh-acquisition-authority")
    try:
        private_gh_dir_birth(tls)
        tls.rejoin()
        raw = acquire_gh_deb(context)
        private_gh_root_join(tls); tls.rejoin()
        private_owned_write(tls, "gh", GH_DEB_NAME + ".inert", raw, (GH_DEB_EXTENT, GH_DEB_SHA))
        binary, rows = deb_binary_member(raw)
        geometry = private_candidate(binary)
        mark = private_owned_write(tls, "gh", "gh", binary, (GH_BINARY_EXTENT, GH_BINARY_SHA))
        root = private_gh_root_join(tls)
        binding = (mark, (work_identity(tls._work_join()), work_identity(root)), GH_BINARY_SHA)
        tls.gh_original = (binding, root)
        path = tls.work / PRIVATE_NAME / "gh"
        need(private_gh_original(tls, path) == mark, "private-gh-acquired-original")
        tls.rejoin()
        return path, binding, {"source": "PRIVATE_PINNED_OFFICIAL_DEB",
            "deb": [GH_DEB_EXTENT, GH_DEB_SHA], "binary": [GH_BINARY_EXTENT, GH_BINARY_SHA],
            "elf": list(geometry), "tar_roles": len(rows), "installed": False, "executed": False}
    except BaseException:
        tls.phase = "UNKNOWN"
        raise



def private_input_mark(tls, path, expected):
    need(type(tls) is RootTLS and path.parent == tls.work and path in tls.input_originals
         and private_input_expected(path.name, expected) == expected, "private-input-original-authority")
    first, registered = tls.input_originals[path]
    need(registered == expected and stat.S_ISREG(first[2]) and stat.S_IMODE(first[2]) == 0o400
         and first[3] == 1 and (first[4], first[5]) == (os.geteuid(), os.getegid())
         and first[6] == expected[0] and private_work_file_mark(tls, path.name) == first,
         "private-input-original-mark")
    return first


def private_original_input_open(tls, path, expected):
    mark = private_input_mark(tls, path, expected)
    fd = os.open(path.name, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW | os.O_CLOEXEC,
                 dir_fd=tls.work_fd)
    try:
        need(identity(os.fstat(fd)) == mark == private_input_mark(tls, path, expected),
             "private-input-original-fd")
        private_owned_body(tls, "work", path.name, fd, mark, expected)
        return fd, mark, expected
    except BaseException:
        checked_private_close(fd)
        raise


def private_input_original_rejoin(tls, path):
    need(path in tls.input_originals, "private-input-rejoin-role")
    mark, expected = tls.input_originals[path]
    fd, first, _ = private_original_input_open(tls, path, expected)
    checked_private_close(fd)
    need(mark == first == private_input_mark(tls, path, expected), "private-input-original-close")


def private_acquisition_controls():
    # Entire invented fixture of exact expected roles + refuse before contact.
    import sys
    from unittest import mock
    module = sys.modules.get("flitz_python_static_wheel")
    need(type(module) is type(sys) and module.__dict__ is globals(), "private-acquisition-fake-module")
    count = 0
    def reject(call):
        nonlocal count
        try:
            call()
        except Hold:
            count += 1
        else:
            raise Hold("private-acquisition-fake-accepted")
    for name, pin in ((NAME, (222806, WHEEL_SHA)), ("provenance.json", (9602, PROV_SHA)),
                      ("bundle.json", (9553, BUNDLE_SHA)), ("trusted_root.jsonl", (1, "1"*64))):
        need(private_input_expected(name, pin) == pin, "private-acquisition-fake-pin"); count += 1
    for name, pin in ((NAME, (222807, WHEEL_SHA)), ("provenance.json", (9602, "0"*64)),
                      ("bundle.json", (True, BUNDLE_SHA)), ("trusted_root.jsonl", (ROOT_CAP+1, "2"*64)),
                      ("other", (1, "1"*64)), ("trusted_root.jsonl", (1, "Z"*64))):
        reject(lambda name=name, pin=pin: private_input_expected(name, pin))
    for role, name, pin in (("gh", "gh", (GH_BINARY_EXTENT, GH_BINARY_SHA)),
                            ("gh", GH_DEB_NAME + ".inert", (GH_DEB_EXTENT, GH_DEB_SHA))):
        need(private_owned_expected(role, name, pin) == pin, "private-acquisition-fake-gh-pin")
        count += 1
    reject(lambda: private_owned_expected("gh", "gh", (GH_DEB_EXTENT, GH_DEB_SHA)))
    reject(lambda: private_owned_expected("other", NAME, (222806, WHEEL_SHA)))
    tls = object.__new__(RootTLS); tls.phase = "READY"; tls.work = Path("/invented/owner/wheel")
    tls._work_join = mock.Mock(side_effect=AssertionError("premature owned contact"))
    reject(lambda: private_owned_write(tls, "work", NAME, b"x", (222806, WHEEL_SHA)))
    reject(lambda: private_owned_write(tls, "gh", "gh", b"x", (GH_BINARY_EXTENT, GH_BINARY_SHA)))
    tls._work_join.assert_not_called()
    tls.phase = "UNKNOWN"
    reject(lambda: private_gh_dir_birth(tls))
    tls._work_join.assert_not_called()
    need(count == 17, "private-acquisition-fake-count")
    return count


CA_PATH = Path("/etc/ssl/certs/ca-certificates.crt")


RESOLVER_ALIAS = Path("/etc/resolv.conf")


RESOLVER_TARGETS = (
    Path("/run/systemd/resolve/stub-resolv.conf"),
    Path("/run/systemd/resolve/resolv.conf"),
)


RESOLVER_FILES = (Path("/etc/hosts"), Path("/etc/nsswitch.conf"))


def resolver_target(link: str) -> Path:
    need(type(link) is str, "private-tls-resolver-link-type")
    for target in RESOLVER_TARGETS:
        if link in (str(target), "../" + str(target).lstrip("/")):
            return target
    raise Hold("private-tls-resolver-link")



def resolver_service_identity(passwd, group):
    # Fixed local files only. No NSS, user lookup, external contact or account
    # field leaves this function except the independently joined service IDs.
    def check(ok):
        if not ok:
            raise ValueError("private-resolver-service-account")

    def records(raw, count):
        check(type(raw) is bytes and 0 < len(raw) <= 65536)
        check(raw.endswith(b"\n") and b"\r" not in raw and b"\0" not in raw)
        rows = [line.split(b":") for line in raw[:-1].split(b"\n")]
        check(0 < len(rows) <= 2048 and all(len(row) == count and row[0] for row in rows))
        return rows

    def number(field):
        check(re.fullmatch(rb"(?:0|[1-9][0-9]{0,9})", field) is not None)
        value = int(field)
        check(0 <= value < 2**32 - 1)
        return value

    users, groups = records(passwd, 7), records(group, 4)
    name = b"systemd-resolve"
    user = [row for row in users if row[0] == name]
    named_group = [row for row in groups if row[0] == name]
    check(len(user) == len(named_group) == 1)
    uid, gid = number(user[0][2]), number(user[0][3])
    check(number(named_group[0][2]) == gid and 0 < uid < 1000 and 0 < gid < 1000)
    check(sum(number(row[2]) == uid for row in users) == 1)
    check(sum(number(row[2]) == gid for row in groups) == 1)
    return uid, gid


def resolver_service_role_shape(path, mark, directory, owner, cap):
    # Exact observed .36 root/service exception: only the fixed service
    # directory and stub file, never a generic non-root-owner allowance.
    need(type(directory) is bool and type(owner) is tuple and len(owner) == 2
         and all(type(n) is int for n in owner) and owner == (989, 989)
         and type(mark) is tuple and len(mark) == 9
         and all(type(n) is int for n in mark), "private-resolver-service-shape")
    if directory:
        need(path == Path("/run/systemd/resolve") and type(cap) is int and cap == 0,
             "private-resolver-service-directory")
    else:
        need(path == RESOLVER_TARGETS[0] and type(cap) is int and cap == 65536,
             "private-resolver-service-stub")
    return {
        "type_ok": stat.S_ISDIR(mark[2]) if directory else stat.S_ISREG(mark[2]),
        "owner_ok": (mark[4], mark[5]) == owner,
        "mode_ok": stat.S_IMODE(mark[2]) == (0o755 if directory else 0o644),
        "link_ok": mark[3] == (2 if directory else 1),
        "extent_ok": directory or 0 < mark[6] <= cap,
    }


def resolver_service_controls():
    # Only invented marks and bounded local-account text, no system I/O.
    directory, target, owner = Path("/run/systemd/resolve"), RESOLVER_TARGETS[0], (989, 989)
    dm = (1, 2, stat.S_IFDIR | 0o755, 2, 989, 989, 0, 1, 1)
    fm = (1, 3, stat.S_IFREG | 0o644, 1, 989, 989, 945, 1, 1)
    need(all(resolver_service_role_shape(directory, dm, True, owner, 0).values())
         and all(resolver_service_role_shape(target, fm, False, owner, 65536).values()),
         "private-resolver-service-positive")
    count = 2
    for path, mark, is_dir, cap, index, value in (
        (directory, dm, True, 0, 4, 0),
        (directory, dm, True, 0, 2, stat.S_IFDIR | 0o777),
        (target, fm, False, 65536, 4, 0),
        (target, fm, False, 65536, 5, 0),
        (target, fm, False, 65536, 2, stat.S_IFLNK | 0o644),
        (target, fm, False, 65536, 2, stat.S_IFREG | 0o664),
        (target, fm, False, 65536, 2, stat.S_IFREG | 0o4644),
        (target, fm, False, 65536, 3, 2),
        (target, fm, False, 65536, 6, 0),
        (target, fm, False, 65536, 6, 65537),
    ):
        changed = list(mark); changed[index] = value
        need(not all(resolver_service_role_shape(path, tuple(changed), is_dir, owner, cap).values()),
             "private-resolver-service-negative-shape")
        count += 1
    for path, mark, is_dir, service, cap in (
        (Path("/etc/hosts"), fm, False, owner, 65536),
        (RESOLVER_TARGETS[1], fm, False, owner, 65536),
        (target, fm, False, (990, 990), 65536),
        (target, fm, False, owner, 0),
    ):
        try:
            resolver_service_role_shape(path, mark, is_dir, service, cap)
        except Hold:
            count += 1
        else:
            raise Hold("private-resolver-service-negative-role")
    passwd = b"systemd-resolve:x:989:989:resolver:/nonexistent:/usr/sbin/nologin\n"
    group = b"systemd-resolve:x:989:\n"
    need(resolver_service_identity(passwd, group) == owner, "private-resolver-service-account-positive")
    count += 1
    for users, groups in ((passwd + b"other:x:989:990:other:/nonexistent:/usr/sbin/nologin\n", group),
                          (passwd, group + b"other:x:989:\n")):
        try:
            resolver_service_identity(users, groups)
        except ValueError:
            count += 1
        else:
            raise Hold("private-resolver-service-negative-account")
    need(count == 19, "private-resolver-service-control-count")
    return count


def work_identity(mark: tuple) -> tuple:
    need(type(mark) is tuple and len(mark) == 9, "private-tls-work-mark")
    return mark[:3] + mark[4:6]



def private_owned_transition(before, after, added_directory):
    # A single exclusive owned birth can change extent/timestamps and exactly
    # one directory link; it cannot change the original inode/owner/mode.
    need(type(before) is tuple and type(after) is tuple and len(before) == len(after) == 9
         and all(type(n) is int for row in (before, after) for n in row)
         and type(added_directory) is bool and stat.S_ISDIR(before[2]) and stat.S_ISDIR(after[2])
         and work_identity(before) == work_identity(after)
         and after[3] == before[3] + int(added_directory), "private-owned-parent-birth")


def checked_private_close(fd):
    need(type(fd) is int and fd >= 3, "private-close-vector")
    os.close(fd)
    try:
        os.fstat(fd)
    except OSError as error:
        need(error.errno == 9, "private-close-EBADF")
    else:
        raise Hold("private-close-fd-live")


def private_write_all(fd, raw):
    need(type(fd) is int and fd >= 3 and type(raw) is bytes and 0 < len(raw) <= GH_BINARY_CAP,
         "private-write-vector")
    view = memoryview(raw)
    while view:
        count = os.write(fd, view[:65536])
        need(type(count) is int and 0 < count <= min(len(view), 65536), "private-write-progress")
        view = view[count:]
    os.fsync(fd)


def private_owned_stage_controls():
    # Entire invented directory transition shape; no descriptor or path I/O.
    before = (1, 2, stat.S_IFDIR | 0o700, 2, 1000, 1000, 4096, 1, 1)
    directory = (1, 2, stat.S_IFDIR | 0o700, 3, 1000, 1000, 4096, 2, 2)
    regular = (1, 2, stat.S_IFDIR | 0o700, 2, 1000, 1000, 4096, 2, 2)
    private_owned_transition(before, directory, True)
    private_owned_transition(before, regular, False)
    count = 2
    for after, kind in ((directory, False), (regular, True),
                        (directory[:1] + (3,) + directory[2:], True),
                        (directory[:4] + (1001,) + directory[5:], True), (directory, 1),
                        (directory[:2] + (stat.S_IFDIR | 0o777,) + directory[3:], True)):
        try:
            private_owned_transition(before, after, kind)
        except Hold:
            count += 1
        else:
            raise Hold("private-owned-stage-negative")
    need(count == 8, "private-owned-stage-fake-count")
    return count


def check_work_birth(before, after, parent_before, parent_after, before_names, after_names):
    need(
        work_identity(before) == work_identity(after)
        and after[3] == before[3] + 1
        and parent_before == parent_after
        and before_names == set()
        and after_names == {"private-gh-tls"},
        "private-tls-work-birth-closure",
    )


ROOT_CAP = 128 * 1024


ROOT_MEDIA = {
    "application/vnd.dev.sigstore.trustedroot+json;version=0.1",
    "application/vnd.dev.sigstore.trustedroot.v0.1+json",
    "application/vnd.dev.sigstore.trustedroot.v0.2+json",
}


def trusted_root_inventory(raw):
    def need(ok):
        if not ok:
            raise Hold("private-trusted-root-shape")

    need(type(raw) is bytes and 0 < len(raw) <= ROOT_CAP and raw.endswith(b"\n"))
    need(b"\r" not in raw and b"\0" not in raw and raw.count(b"\n") == 2)
    lines = raw[:-1].split(b"\n")
    need(len(lines) == 2 and lines[0] != lines[1])

    def unique(items):
        result = {}
        for k, v in items:
            need(k not in result)
            result[k] = v
        return result

    def integer(token):
        need(len(token) <= 128)
        return int(token)

    def reject(_token):
        raise Hold("private-trusted-root-number")

    scopes = []
    arrays = ("tlogs", "certificateAuthorities", "ctlogs", "timestampAuthorities")
    for line in lines:
        need(0 < len(line) <= 65536)
        data = json.loads(
            line.decode("ascii"),
            object_pairs_hook=unique,
            parse_int=integer,
            parse_float=reject,
            parse_constant=reject,
        )
        need(type(data) is dict and set(data) <= {"mediaType", *arrays} and data.get("mediaType") in ROOT_MEDIA)
        counts = []
        for key in arrays:
            items = data.get(key, [])
            need(type(items) is list and len(items) <= 128 and all(type(item) is dict and item for item in items))
            counts.append(len(items))
        need(counts[1] > 0 and counts[0] + counts[3] > 0)
        scopes.append(counts)
    need(scopes[0][0] > 0)
    return scopes


class RootTLS:
    def __init__(self, work: Path, ca_expected: tuple):
        # Expected CA pin must come from an independently accepted exact same-image profile,
        # not arbitrary caller metadata. The future outer owner binds that authority.
        need(
            type(ca_expected) is tuple
            and len(ca_expected) == 2
            and type(ca_expected[0]) is int
            and 0 < ca_expected[0] <= 2 * 1024**2
            and type(ca_expected[1]) is str
            and re.fullmatch(r"[0-9a-f]{64}", ca_expected[1]) is not None,
            "private-tls-authority-shape",
        )
        need(
            isinstance(work, Path)
            and work.is_absolute()
            and work.name == "wheel"
            and re.fullmatch(r"flitz-python-static-produce-[A-Za-z0-9_]+", work.parent.name) is not None
            and work.parent.parent == Path(os.environ["RUNNER_TEMP"])
            and str(work.parent.parent) == os.environ["RUNNER_TEMP"] and ".." not in work.parts,
            "private-tls-work",
        )
        self.work = work
        self.expected = ca_expected
        self.held = {}
        self.service_owner = None
        self.alias = None
        self.stage = None
        self.outer_fd = self.work_fd = self.stage_fd = self.ca_fd = self.empty_fd = None
        self.work_rows = self.work_state = None
        self.work_names = set()
        self.stage_names = set()
        self.gh_dir_fd = self.gh_dir_mark = self.gh_original = self.gh_package_mark = None
        self.config_fd = self.config_mark = None
        self.gh_names = set()
        self.input_originals = {}
        self.ca_mark = None
        self.empty_mark = None
        self.stage_mark = None
        self.work_mark = None
        self.parent_mark = None
        self.phase = "NEW"
        self.trust_pin = None
        self.trust_mark = None
        self.tuf_scratch = None

    def _ancestor_marks(self, path):
        need(isinstance(path, Path) and path.is_absolute() and ".." not in path.parts,
             "private-tls-root-name")
        for parent in reversed(path.parents):
            need(parent in self.held, "private-tls-original-ancestor")
            fd, first, _ = self.held[parent]
            need(stat.S_ISDIR(first[2]) and identity(parent.lstat()) == first == identity(os.fstat(fd)),
                 "private-tls-original-ancestor-mark")

    def _held_name(self, path):
        self._ancestor_marks(path)
        need(path in self.held, "private-tls-original-held-role")
        fd, first, digest = self.held[path]
        need(identity(path.lstat()) == first == identity(os.fstat(fd)), "private-tls-original-held-mark")
        return fd, first, digest

    def _node(self, path, directory, cap=0, service_owner=None):
        self._ancestor_marks(path)
        need(type(directory) is bool and type(cap) is int and cap >= 0, "private-tls-node-role")
        if path in self.held:
            fd, mark, _ = self._held_name(path)
        else:
            mark, fd = identity(path.lstat()), None
        if service_owner is not None:
            need(service_owner == self.service_owner and all(resolver_service_role_shape(
                path, mark, directory, service_owner, cap).values()), "private-tls-service-role-shape")
        else:
            need(mark[4] == mark[5] == 0 and not mark[2] & 0o7022,
                 "private-tls-root-owner")
            if directory:
                need(stat.S_ISDIR(mark[2]) and mark[3] >= 1 and mark[2] & stat.S_IXUSR,
                     "private-tls-root-directory")
            else:
                need(stat.S_ISREG(mark[2]) and mark[3] == 1 and 0 < mark[6] <= cap,
                     "private-tls-root-file")
        need(mark[2] & stat.S_IRUSR and os.access in os.supports_follow_symlinks and
             os.access in os.supports_effective_ids, "private-tls-root-access-support")
        self._ancestor_marks(path)
        need(identity(path.lstat()) == mark and not os.access(
             path, os.W_OK, effective_ids=True, follow_symlinks=False), "private-tls-root-effective-nonwrite")
        self._ancestor_marks(path)
        need(identity(path.lstat()) == mark, "private-tls-root-preopen-name")
        if fd is None:
            flag = os.O_DIRECTORY if directory else os.O_NONBLOCK
            fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC | flag)
            self.held[path] = (fd, mark, None)
        self._held_name(path)
        need(path.resolve(strict=True) == path, "private-tls-root-canonical")
        self._held_name(path)
        return fd, mark

    def _parents(self, path):
        for parent in reversed(path.parents):
            self._node(parent, True, service_owner=(
                self.service_owner if parent == Path("/run/systemd/resolve") else None))

    def _body(self, path, fd, mark):
        need(self._held_name(path)[:2] == (fd, mark), "private-tls-body-start")
        raw = os.pread(fd, mark[6] + 1, 0)
        need(len(raw) == mark[6] and os.pread(fd, 1, mark[6]) == b"", "private-tls-body-length")
        need(self._held_name(path)[:2] == (fd, mark), "private-tls-body-repeat-name")
        need(os.pread(fd, mark[6] + 1, 0) == raw and os.pread(fd, 1, mark[6]) == b"",
             "private-tls-body-repeat")
        need(self._held_name(path)[:2] == (fd, mark), "private-tls-body-final-name")
        return raw

    def _file(self, path, cap, expected=None, service_owner=None):
        self._parents(path)
        fd, mark = self._node(path, False, cap, service_owner)
        if expected is not None:
            need(mark[6] == expected[0], "private-tls-expected-extent")
        raw = self._body(path, fd, mark)
        digest = sha(raw)
        need(expected is None or (mark[6], digest) == expected, "private-tls-expected-pin")
        need(self._held_name(path)[:2] == (fd, mark), "private-tls-held-file")
        self.held[path] = (fd, mark, digest)
        return raw

    def _alias_named(self, mark, link):
        self._ancestor_marks(RESOLVER_ALIAS)
        need(identity(RESOLVER_ALIAS.lstat()) == mark and os.readlink(RESOLVER_ALIAS) == link,
             "private-tls-resolver-alias-original")
        self._ancestor_marks(RESOLVER_ALIAS)
        need(identity(RESOLVER_ALIAS.lstat()) == mark, "private-tls-resolver-alias-after-link")

    def _alias_rejoin(self, mark, link, target):
        self._alias_named(mark, link)
        self._held_name(target)
        need(RESOLVER_ALIAS.resolve(strict=True) == target, "private-tls-resolver-target")
        self._alias_named(mark, link)
        self._held_name(target)

    def _resolver(self):
        for path in RESOLVER_FILES:
            self._file(path, 65536)
        self._parents(RESOLVER_ALIAS)
        self._ancestor_marks(RESOLVER_ALIAS)
        mark = identity(RESOLVER_ALIAS.lstat())
        if stat.S_ISLNK(mark[2]):
            need(mark[4] == mark[5] == 0 and mark[3] == 1, "private-tls-resolver-alias-owner")
            self._ancestor_marks(RESOLVER_ALIAS)
            need(identity(RESOLVER_ALIAS.lstat()) == mark, "private-tls-resolver-alias-prelink")
            link = os.readlink(RESOLVER_ALIAS)
            self._alias_named(mark, link)
            target = resolver_target(link)
            if target == RESOLVER_TARGETS[0]:
                users = self._file(Path("/etc/passwd"), 65536)
                groups = self._file(Path("/etc/group"), 65536)
                owner = resolver_service_identity(users, groups)
                need(owner == (989, 989), "private-tls-service-account-exact")
                self.service_owner = owner
                self._alias_named(mark, link)
                self._file(target, 65536, service_owner=owner)
            else:
                # The existing root-owned alternate is not widened to a new
                # service-owner exception; unqualified targets still refuse.
                self._file(target, 65536)
            self._alias_rejoin(mark, link, target)
            self.alias = (mark, link, target)
        else:
            self._file(RESOLVER_ALIAS, 65536)

    def _system_names(self):
        for path, row in self.held.items():
            need(self._held_name(path) == row, "private-tls-original-system-role")
        if self.alias is not None:
            self._alias_rejoin(*self.alias)

    def _work_chain(self, allow_work_birth=False):
        need(type(allow_work_birth) is bool, "private-tls-work-chain-mode")
        paths = tuple(reversed((self.work, *self.work.parents)))
        need(4 <= len(paths) <= 24 and paths[0] == Path("/") and paths[-2] == self.work.parent,
             "private-tls-work-chain-roster")
        if self.work_rows is not None:
            need(tuple(p for p, _ in self.work_rows) == paths, "private-tls-original-work-paths")
        rows = []
        for ordinal, path in enumerate(paths):
            for prior, mark in rows:
                need(identity(prior.lstat()) == mark, "private-tls-work-prefix")
            mark = identity(path.lstat())
            need(stat.S_ISDIR(mark[2]) and mark[2] & stat.S_IXUSR and not mark[2] & 0o7022
                 and mark[4] in (0, os.geteuid()), "private-tls-work-chain-shape")
            if self.work_rows is not None:
                original = self.work_rows[ordinal][1]
                if path == self.work and allow_work_birth:
                    need(work_identity(mark) == work_identity(original), "private-tls-work-birth-original")
                elif path == self.work:
                    need(mark == self.work_state, "private-tls-work-original-state")
                else:
                    need(mark == original, "private-tls-original-parent")
            rows.append((path, mark))
        for path, mark in rows:
            need(identity(path.lstat()) == mark, "private-tls-work-chain-final")
        return tuple(rows)

    def _dir_names(self, fd, mark, expected):
        need(type(fd) is int and fd >= 3 and type(expected) is set and len(expected) <= 16
             and identity(os.fstat(fd)) == mark, "private-tls-owned-directory-roster")
        seen = set()
        with os.scandir(fd) as entries:
            for entry in entries:
                need(entry.name in expected and entry.name not in seen and len(seen) < len(expected),
                     "private-tls-owned-directory-extra")
                seen.add(entry.name)
        need(seen == expected and identity(os.fstat(fd)) == mark, "private-tls-owned-directory-rejoin")

    def _work_join(self, allow_birth=False):
        rows = self._work_chain(allow_birth)
        outer, mark = rows[-2][1], rows[-1][1]
        need(type(self.outer_fd) is int and type(self.work_fd) is int
             and self.outer_fd != self.work_fd and identity(os.fstat(self.outer_fd)) == outer
             and identity(os.stat("wheel", dir_fd=self.outer_fd, follow_symlinks=False)) == mark
             and identity(os.fstat(self.work_fd)) == mark and self._work_chain(allow_birth) == rows,
             "private-tls-work-held-directory")
        if not allow_birth:
            self._dir_names(self.work_fd, mark, self.work_names)
        return mark

    def _work_record_birth(self, before, name, directory):
        need(before == self.work_state and type(name) is str and name not in self.work_names
             and type(directory) is bool, "private-tls-owned-birth-authority")
        grown = self._work_join(True)
        private_owned_transition(before, grown, directory)
        next_names = self.work_names | {name}
        self._dir_names(self.work_fd, grown, next_names)
        self.work_state, self.work_names = grown, next_names
        need(self._work_join() == grown, "private-tls-owned-birth-rejoin")
        return grown

    def _work_directory_birth(self, name):
        need(name in ("private-gh-tls", PRIVATE_NAME, "gh-config", "gh-cache", "gh-tmp"),
             "private-tls-directory-role")
        before = self._work_join()
        need(name not in self.work_names, "private-tls-directory-fresh")
        os.mkdir(name, mode=0o700, dir_fd=self.work_fd)
        self._work_record_birth(before, name, True)
        path = self.work / name
        mark = identity(os.stat(name, dir_fd=self.work_fd, follow_symlinks=False))
        need(mark == identity(path.lstat()) and stat.S_ISDIR(mark[2]) and stat.S_IMODE(mark[2]) == 0o700
             and (mark[4], mark[5]) == (os.geteuid(), os.getegid()), "private-tls-directory-birth")
        self._work_join()
        fd = os.open(name, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC,
                     dir_fd=self.work_fd)
        need(identity(os.fstat(fd)) == mark == identity(os.stat(name, dir_fd=self.work_fd,
             follow_symlinks=False)) and mark == identity(path.lstat()), "private-tls-directory-original-held")
        self._dir_names(fd, mark, set())
        self._work_join()
        return path, fd, mark

    def _stage_dir_join(self, allow_birth=False):
        self._work_join()
        need(self.stage == self.work / "private-gh-tls" and type(self.stage_fd) is int
             and self.stage_mark is not None, "private-tls-stage-owner-born")
        mark = identity(os.stat("private-gh-tls", dir_fd=self.work_fd, follow_symlinks=False))
        need(mark == identity(self.stage.lstat()) == identity(os.fstat(self.stage_fd)),
             "private-tls-stage-original-held")
        if allow_birth:
            need(work_identity(mark) == work_identity(self.stage_mark), "private-tls-stage-birth-original")
        else:
            need(mark == self.stage_mark, "private-tls-stage-original-state")
            self._dir_names(self.stage_fd, mark, self.stage_names)
        self._work_join()
        return mark

    def _stage_record_birth(self, before, name, directory):
        need(before == self.stage_mark and name not in self.stage_names
             and name in ("ca.pem", "empty-certs"), "private-tls-stage-birth-authority")
        grown = self._stage_dir_join(True)
        private_owned_transition(before, grown, directory)
        expected = self.stage_names | {name}
        self._dir_names(self.stage_fd, grown, expected)
        self.stage_mark, self.stage_names = grown, expected
        need(self._stage_dir_join() == grown, "private-tls-stage-birth-final")

    def _stage_leaf(self, name, fd, mark):
        self._stage_dir_join()
        need(name in self.stage_names and name in ("ca.pem", "empty-certs")
             and identity(os.stat(name, dir_fd=self.stage_fd, follow_symlinks=False)) == mark ==
                 identity((self.stage / name).lstat()) == identity(os.fstat(fd)),
             "private-tls-stage-leaf-original")
        self._stage_dir_join()

    def _stage_join(self, body=True):
        self._stage_dir_join()
        need(type(body) is bool and self.stage_names == {"ca.pem", "empty-certs"}
             and all(type(fd) is int and fd >= 3 for fd in
                     (self.outer_fd, self.work_fd, self.stage_fd, self.ca_fd, self.empty_fd))
             and len({self.outer_fd, self.work_fd, self.stage_fd, self.ca_fd, self.empty_fd}) == 5
             and len({self.work_rows[-2][1][:2], self.work_state[:2], self.stage_mark[:2],
                      self.ca_mark[:2], self.empty_mark[:2]}) == 5,
             "private-tls-stage-roster")
        self._stage_leaf("ca.pem", self.ca_fd, self.ca_mark)
        self._stage_leaf("empty-certs", self.empty_fd, self.empty_mark)
        self._dir_names(self.empty_fd, self.empty_mark, set())
        if body:
            for _ in range(2):
                self._stage_leaf("ca.pem", self.ca_fd, self.ca_mark)
                raw = os.pread(self.ca_fd, self.ca_mark[6] + 1, 0)
                need((len(raw), sha(raw)) == self.expected and os.pread(self.ca_fd, 1, self.ca_mark[6]) == b"",
                     "private-tls-stage-ca-body-eof")
                self._stage_leaf("ca.pem", self.ca_fd, self.ca_mark)
        self._stage_dir_join()

    def _stage_birth(self, ca):
        need(type(ca) is bytes and (len(ca), sha(ca)) == self.expected and not self.stage_names,
             "private-tls-stage-ca-authority")
        self.stage, self.stage_fd, self.stage_mark = self._work_directory_birth("private-gh-tls")
        before = self._stage_dir_join()
        self.ca_fd = os.open("ca.pem", os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW |
                             os.O_NONBLOCK | os.O_CLOEXEC, 0o400, dir_fd=self.stage_fd)
        self._stage_record_birth(before, "ca.pem", False)
        start = identity(os.fstat(self.ca_fd))
        need(stat.S_ISREG(start[2]) and stat.S_IMODE(start[2]) == 0o400 and start[3] == 1
             and (start[4], start[5]) == (os.geteuid(), os.getegid()) and start[6] == 0,
             "private-tls-stage-ca-empty-owner")
        self._stage_leaf("ca.pem", self.ca_fd, start)
        need(os.pread(self.ca_fd, 1, 0) == b"", "private-tls-stage-ca-empty")
        private_write_all(self.ca_fd, ca)
        final = identity(os.fstat(self.ca_fd))
        need(final[:6] == start[:6] and final[6] == len(ca), "private-tls-stage-ca-original-write")
        self.ca_mark = final
        self._stage_leaf("ca.pem", self.ca_fd, final)
        before = self._stage_dir_join()
        os.mkdir("empty-certs", mode=0o500, dir_fd=self.stage_fd)
        self._stage_record_birth(before, "empty-certs", True)
        self.empty_mark = identity(os.stat("empty-certs", dir_fd=self.stage_fd, follow_symlinks=False))
        need(stat.S_ISDIR(self.empty_mark[2]) and stat.S_IMODE(self.empty_mark[2]) == 0o500
             and (self.empty_mark[4], self.empty_mark[5]) == (os.geteuid(), os.getegid()),
             "private-tls-stage-empty-dir")
        self.empty_fd = os.open("empty-certs", os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW |
                                os.O_NONBLOCK | os.O_CLOEXEC, dir_fd=self.stage_fd)
        self._stage_join()

    def _acquisition_names(self):
        if self.tuf_scratch is not None:
            self.tuf_scratch.rejoin(self)
        if self.config_fd is not None:
            private_config_join(self)
        if self.gh_dir_fd is not None:
            private_gh_root_join(self)
        if self.gh_original is not None:
            private_gh_original(self, self.work / PRIVATE_NAME / "gh")
        for path, (mark, expected) in self.input_originals.items():
            need(private_input_mark(self, path, expected) == mark, "private-tls-input-original-name")

    def rejoin_names(self):
        need(self.phase == "READY", "private-tls-name-state")
        self._system_names()
        self._stage_join(False)
        self._acquisition_names()
        self._system_names()

    def _rejoin(self):
        self._system_names()
        for path, (fd, mark, digest) in self.held.items():
            if digest is not None:
                need(sha(self._body(path, fd, mark)) == digest, "private-tls-root-repeat")
        self._system_names()
        if self.stage is not None:
            self._stage_join()
        self._acquisition_names()
        for path in self.input_originals:
            private_input_original_rejoin(self, path)
        if self.trust_pin is not None:
            path = self.work / "trusted_root.jsonl"
            need(private_input_mark(self, path, self.trust_pin) == self.trust_mark,
                 "private-tuf-rejoin-mark")
        self._acquisition_names()

    def rejoin(self):
        need(self.phase == "READY", "private-tls-rejoin-state")
        self._rejoin()

    def start(self) -> ssl.SSLContext:
        need(self.phase == "NEW" and not self.held and self.stage is None, "private-tls-single-use")
        self.phase = "UNKNOWN"
        self.work_rows = self._work_chain()
        outer, mark = self.work_rows[-2][1], self.work_rows[-1][1]
        self.work_state = mark
        for row in (outer, mark):
            need(stat.S_ISDIR(row[2]) and (row[4], row[5]) == (os.geteuid(), os.getegid())
                 and stat.S_IMODE(row[2]) == 0o700, "private-tls-work-owner")
        need(self._work_chain() == self.work_rows, "private-tls-work-preouter")
        self.outer_fd = os.open(self.work.parent, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW |
                                os.O_NONBLOCK | os.O_CLOEXEC)
        need(identity(os.fstat(self.outer_fd)) == outer and self._work_chain() == self.work_rows
             and identity(os.stat("wheel", dir_fd=self.outer_fd, follow_symlinks=False)) == mark,
             "private-tls-work-original-outer")
        self.work_fd = os.open("wheel", os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW |
                               os.O_NONBLOCK | os.O_CLOEXEC, dir_fd=self.outer_fd)
        need(self._work_join() == mark and self.work.resolve(strict=True) == self.work and
             self.work.parent.resolve(strict=True) == self.work.parent and self._work_join() == mark,
             "private-tls-work-original-held")
        ca = self._file(CA_PATH, 2 * 1024**2, self.expected)
        self._resolver()
        self._rejoin()
        need(self._work_join() == mark, "private-tls-work-prebirth")
        self._stage_birth(ca)
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
        context.load_verify_locations(cadata=ca.decode("ascii", "strict"))
        need(context.check_hostname and context.verify_mode == ssl.CERT_REQUIRED and
             context.cert_store_stats()["x509"] > 0, "private-tls-context")
        self._rejoin()
        self.phase = "READY"
        return context

    def environment(self):
        need(self.phase == "READY" and self.stage is not None, "private-tls-env-state")
        self.rejoin()
        return child_environment(self.work) | {
            "GH_HOST": "github.com",
            "GH_NO_EXTENSION_UPDATE_NOTIFIER": "1",
            "TERM": "dumb",
            "NO_COLOR": "1",
            "SSL_CERT_FILE": str(self.stage / "ca.pem"),
            "SSL_CERT_DIR": str(self.stage / "empty-certs"),
            "GODEBUG": "netdns=go",
        }

    def _retire_system_stage(self):
        # Original system and TLS-stage descriptors only, in reverse order.
        # The outer/work owner remains held for the future frozen handoff.
        need(self.phase == "UNKNOWN", "private-tls-stage-retire-state")
        self._stage_join()
        need(type(self.tuf_scratch) is PrivateTufScratch, "private-tuf-scratch-retire-required")
        self.tuf_scratch.retire(self)
        self.tuf_scratch = None
        if self.gh_dir_fd is not None:
            root = private_gh_root_join(self)
            fd, self.gh_dir_fd = self.gh_dir_fd, None
            checked_private_close(fd)
            self._work_join()
            need(identity(os.stat(PRIVATE_NAME, dir_fd=self.work_fd, follow_symlinks=False)) ==
                 root == identity((self.work / PRIVATE_NAME).lstat()), "private-gh-root-close-name")
        if self.config_fd is not None:
            private_config_join(self)
            fd, self.config_fd = self.config_fd, None
            checked_private_close(fd)
            self._work_join()
            need(identity(os.stat("gh-config", dir_fd=self.work_fd, follow_symlinks=False)) ==
                 self.config_mark == identity((self.work / "gh-config").lstat()),
                 "private-gh-config-close-name")
        for name, fd, mark in (("empty-certs", self.empty_fd, self.empty_mark),
                               ("ca.pem", self.ca_fd, self.ca_mark)):
            self._stage_leaf(name, fd, mark)
            checked_private_close(fd)
            if name == "empty-certs":
                self.empty_fd = None
            else:
                self.ca_fd = None
            self._stage_dir_join()
            need(identity(os.stat(name, dir_fd=self.stage_fd, follow_symlinks=False)) == mark ==
                 identity((self.stage / name).lstat()), "private-tls-stage-leaf-close-name")
        stage = self._stage_dir_join()
        fd, self.stage_fd = self.stage_fd, None
        checked_private_close(fd)
        self._work_join()
        need(identity(os.stat("private-gh-tls", dir_fd=self.work_fd, follow_symlinks=False)) == stage ==
             identity(self.stage.lstat()), "private-tls-stage-close-name")
        system_marks = tuple((path, row[1]) for path, row in self.held.items())
        for path in reversed(tuple(self.held)):
            fd, first, _ = self._held_name(path)
            self.held.pop(path)
            checked_private_close(fd)
            self._ancestor_marks(path)
            need(identity(path.lstat()) == first, "private-tls-system-close-name")
        seen = []
        for path, first in system_marks:
            for prior, mark in seen:
                need(identity(prior.lstat()) == mark, "private-tls-system-retired-prefix")
            need(identity(path.lstat()) == first, "private-tls-system-retired-name")
            seen.append((path, first))
        if self.alias is not None:
            first, link, target = self.alias
            need(target in dict(system_marks) and identity(RESOLVER_ALIAS.lstat()) == first and
                 os.readlink(RESOLVER_ALIAS) == link, "private-tls-alias-retired-name")

    def retire(self):
        need(self.phase == "READY", "private-tls-retire-state")
        self._rejoin()
        leaf = self.work / NAME
        leaf_fd = None
        try:
            leaf_fd, leaf_mark, expected = private_original_input_open(self, leaf, (222806, WHEEL_SHA))
            self.phase = "UNKNOWN"
            self._retire_system_stage()
            before = self._work_join()
            need(private_input_mark(self, leaf, expected) == leaf_mark == identity(os.fstat(leaf_fd)),
                 "private-wheel-original-before-freeze")
            os.fchmod(self.work_fd, 0o500)
            after = identity(os.fstat(self.work_fd))
            frozen_directory_transition(before, after)
            need(after == identity(os.stat("wheel", dir_fd=self.outer_fd, follow_symlinks=False)) ==
                 identity(self.work.lstat()), "private-wheel-original-frozen-name")
            # Admit only this exact same held inode mode transition before
            # any successor or transfer. All original parent marks remain.
            self.work_state = after
            rows = self._work_chain()
            need(self._work_join() == after and identity(os.fstat(leaf_fd)) == leaf_mark ==
                 identity(os.stat(NAME, dir_fd=self.work_fd, follow_symlinks=False)) ==
                 identity(leaf.lstat()), "private-wheel-original-frozen-held")
            binding = FrozenWheel(rows, self.outer_fd, self.work_fd, leaf_fd, leaf_mark)
            self.outer_fd = self.work_fd = leaf_fd = None
            self.phase = "RETIRED"
            return binding
        except BaseException:
            self.phase = "UNKNOWN"
            raise
        finally:
            if leaf_fd is not None:
                checked_private_close(leaf_fd)


def frozen_directory_transition(before,after):
    need(type(before)is tuple and type(after)is tuple and len(before)==len(after)==9 and
         all(type(x)is int for m in (before,after)for x in m) and stat.S_ISDIR(before[2])
         and stat.S_ISDIR(after[2]) and stat.S_IMODE(before[2])==0o700 and stat.S_IMODE(after[2])==0o500
         and before[:2]==after[:2] and before[3:7]==after[3:7] and before[8]==after[8],
         "private-wheel-frozen-original-mode")


class FrozenWheel:
    """Original held acquired data, with two explicit sibling-stage births only."""
    def __init__(self,rows,outer_fd,wheel_fd,leaf_fd,leaf):
        need(type(rows)is tuple and len(rows)>=4 and all(type(r)is tuple and len(r)==2 and
             isinstance(r[0],Path) and type(r[1])is tuple and len(r[1])==9 and
             all(type(n)is int for n in r[1])for r in rows),"private-wheel-chain-shape")
        self.directory=rows[-1][0];self.work=rows[-2][0];self.path=self.directory/NAME
        need(self.directory==self.work/"wheel" and self.directory.is_absolute() and
             tuple(p for p,m in rows)==tuple(reversed((self.directory,*self.directory.parents))) and
             stat.S_ISDIR(rows[-1][1][2]) and stat.S_IMODE(rows[-1][1][2])==0o500 and
             type(leaf)is tuple and len(leaf)==9 and all(type(n)is int for n in leaf) and
             stat.S_ISREG(leaf[2]) and stat.S_IMODE(leaf[2])==0o400 and leaf[3]==1 and
             leaf[4]==os.geteuid() and leaf[5]==os.getegid() and leaf[6]==222806,
             "private-wheel-original-shape")
        need(all(type(f)is int and f>=3 for f in (outer_fd,wheel_fd,leaf_fd)) and
             len({outer_fd,wheel_fd,leaf_fd})==3 and
             len({rows[-2][1][:2],rows[-1][1][:2],leaf[:2]})==3,"private-wheel-distinct-held")
        self.rows=rows;self.outer_fd=outer_fd;self.wheel_fd=wheel_fd;self.leaf_fd=leaf_fd
        self.leaf=leaf;self.links=rows[-2][1][3];self.stages={};self.pending=None;self.phase="READY"
        self.rejoin()

    def _chain(self,links):
        need(type(links)is int and links>=1 and type(self.rows)is tuple,"private-wheel-chain-authority")
        seen=[]
        for path,original in self.rows:
            for prior,mark in seen:need(identity(prior.lstat())==mark,"private-wheel-prefix-original")
            mark=identity(path.lstat())
            if path==self.work:
                need(work_identity(mark)==work_identity(original) and mark[3]==links,
                     "private-wheel-outer-parent-original")
            else:
                need(mark==original,"private-wheel-chain-original")
            seen.append((path,mark))
        for path,mark in seen:need(identity(path.lstat())==mark,"private-wheel-chain-repeat")
        return tuple(seen)

    def _named(self,links,held_outer=True,held_wheel=True,held_leaf=True):
        chain=self._chain(links);outer=chain[-2][1];directory=chain[-1][1]
        if held_outer:
            need(identity(os.fstat(self.outer_fd))==outer and
                 identity(os.stat("wheel",dir_fd=self.outer_fd,follow_symlinks=False))==directory,
                 "private-wheel-original-held-outer")
        if held_wheel:
            need(identity(os.fstat(self.wheel_fd))==directory and
                 identity(os.stat(NAME,dir_fd=self.wheel_fd,follow_symlinks=False))==self.leaf,
                 "private-wheel-original-held-directory")
        need(identity(self.path.lstat())==self.leaf,"private-wheel-original-named-leaf")
        if held_leaf:
            need(identity(os.fstat(self.leaf_fd))==self.leaf,"private-wheel-original-held-leaf")
        need(self._chain(links)==chain and identity(self.path.lstat())==self.leaf,
             "private-wheel-original-name-repeat")
        return outer

    def rejoin(self,body=True):
        need(self.phase=="READY" and self.pending is None and type(body)is bool,"private-wheel-handoff-state")
        outer=self._named(self.links)
        if body:
            for _ in range(2):
                h=hashlib.sha256();at=0
                while at<self.leaf[6]:
                    need(self._named(self.links)==outer,"private-wheel-before-body")
                    part=os.pread(self.leaf_fd,min(65536,self.leaf[6]-at),at)
                    need(type(part)is bytes and 0<len(part)<=min(65536,self.leaf[6]-at),"private-wheel-short")
                    h.update(part);at+=len(part)
                need(h.hexdigest()==WHEEL_SHA and os.pread(self.leaf_fd,1,self.leaf[6])==b"" and
                     os.pread(self.leaf_fd,1,self.leaf[6])==b"" and self._named(self.links)==outer,
                     "private-wheel-exact-body-eof")
        # Every previously admitted stage root remains the same ordinary named directory.
        for name,mark in self.stages.items():
            need(self._named(self.links)==outer and
                 identity(os.stat(name,dir_fd=self.outer_fd,follow_symlinks=False))==mark==
                 identity((self.work/name).lstat()),"private-wheel-stage-original")
        need(self._named(self.links)==outer,"private-wheel-final-join")
        return outer

    def before_stage(self,name):
        need(self.phase=="READY" and self.pending is None and
             ((not self.stages and name=="neutral") or
              (tuple(self.stages)==("neutral",) and name=="current")),"private-wheel-stage-order")
        prior=self.rejoin()
        try:os.stat(name,dir_fd=self.outer_fd,follow_symlinks=False)
        except FileNotFoundError:pass
        else:raise Hold("private-wheel-stage-not-fresh")
        need(self._named(self.links)==prior,"private-wheel-stage-prebirth")
        self.pending=(name,prior)
        return prior

    def after_stage(self,name,before):
        need(self.phase=="READY" and self.pending==(name,before) and name in ("neutral","current"),
             "private-wheel-stage-pending")
        grown=self._named(self.links+1)
        private_owned_transition(before,grown,True)
        mark=identity(os.stat(name,dir_fd=self.outer_fd,follow_symlinks=False))
        need(stat.S_ISDIR(mark[2]) and stat.S_IMODE(mark[2])==0o700 and mark[4]==os.geteuid()
             and mark[5]==os.getegid() and mark==identity((self.work/name).lstat()) and
             self._named(self.links+1)==grown,"private-wheel-stage-named-original")
        self.links+=1;self.stages[name]=mark;self.pending=None
        self.rejoin()
        return mark

    def finish(self):
        need(self.phase=="READY" and self.pending is None and tuple(self.stages)==("neutral","current"),
             "private-wheel-finish-state")
        self.rejoin()
        self.phase="UNKNOWN"
        outer=self._named(self.links)
        f=self.leaf_fd;self.leaf_fd=None;checked_private_close(f)
        need(self._named(self.links,held_leaf=False)==outer,"private-wheel-leaf-retire-name")
        f=self.wheel_fd;self.wheel_fd=None;checked_private_close(f)
        need(self._named(self.links,held_wheel=False,held_leaf=False)==outer,"private-wheel-dir-retire-name")
        f=self.outer_fd;self.outer_fd=None;checked_private_close(f)
        need(self._named(self.links,held_outer=False,held_wheel=False,held_leaf=False)==outer,
             "private-wheel-outer-retire-name")
        self.phase="RETIRED"


def frozen_wheel_controls():
    # Fake-only transition and order checks, no real file, FD, stage or child.
    from unittest import mock
    count=0
    before=(1,2,stat.S_IFDIR|0o700,4,1000,1000,4096,10,10)
    frozen=(1,2,stat.S_IFDIR|0o500,4,1000,1000,4096,11,10)
    frozen_directory_transition(before,frozen);count+=1
    for after in (before,frozen[:1]+(3,)+frozen[2:],frozen[:3]+(5,)+frozen[4:],
                  frozen[:4]+(1001,)+frozen[5:],frozen[:-1]+(11,)):
        try:frozen_directory_transition(before,after)
        except Hold:count+=1
        else:raise Hold("private-wheel-fake-mode")
    owner=object.__new__(FrozenWheel);owner.phase="READY";owner.pending=None;owner.stages={}
    owner.rejoin=mock.Mock(side_effect=AssertionError("premature stage contact"))
    for name in ("current","other"):
        try:owner.before_stage(name)
        except Hold:count+=1
        else:raise Hold("private-wheel-fake-stage-order")
    owner.pending=("neutral",before)
    try:owner.before_stage("neutral")
    except Hold:count+=1
    else:raise Hold("private-wheel-fake-stage-pending")
    owner.rejoin.assert_not_called()
    owner._named=mock.Mock(side_effect=AssertionError("wrong stage successor"))
    try:owner.after_stage("current",before)
    except Hold:count+=1
    else:raise Hold("private-wheel-fake-stage-successor")
    owner._named.assert_not_called()
    need(count==10,"private-wheel-fake-count")
    return count


PRIVATE_CP=Path("/usr/bin/python3.14")
PRIVATE_CP_PIN=(7468968,"be9a2a5eada8c89c1c399fdfb8397179e877c20d8db0739c802f726d4d0e69fd")
PRIVATE_ANALYZER_REL=Path("tools/ci/flitz_python_static_analyzer.py")


def private_analyzer_authority(workspace,source_oid,stock):
    need(isinstance(workspace,Path) and workspace.is_absolute() and ".." not in workspace.parts and
         str(workspace)==os.environ.get("GITHUB_WORKSPACE") and type(source_oid)is str and
         re.fullmatch(r"[a-f0-9]{40}",source_oid) is not None and source_oid!="0"*40 and
         type(stock)is tuple and len(stock)==2 and type(stock[0])is tuple and len(stock[0])==8 and
         all(type(x)is int for x in stock[0]) and stock[0][5]==PRIVATE_CP_PIN[0] and
         stock[1]==PRIVATE_CP_PIN[1],"private-analyzer-exact-authority")
    return workspace/PRIVATE_ANALYZER_REL


class PrivateAnalyzerInputs:
    def __init__(self,workspace,source_oid,stock):
        source=private_analyzer_authority(workspace,source_oid,stock)
        self.roles={};self.phase="UNKNOWN"
        try:
            for label,path in (("CP",PRIVATE_CP),("ANALYZER",source)):
                parents=self._ancestor_rows(path,label)
                mark=identity(path.lstat())
                need(stat.S_ISREG(mark[2]) and mark[3]==1 and mark[2]&stat.S_IRUSR and not mark[2]&0o7022,
                     "private-analyzer-role-file")
                if label=="CP":
                    compact=(mark[0],mark[1],mark[2],mark[4],mark[3],mark[6],mark[8],mark[7])
                    need(compact==stock[0] and mark[4]==mark[5]==0 and mark[2]&stat.S_IXUSR and
                         not os.access(path,os.W_OK,effective_ids=True,follow_symlinks=False),
                         "private-analyzer-original-cp")
                else:
                    need(mark[4]==os.geteuid() and 0<mark[6]<=1024*1024,"private-analyzer-source-shape")
                need(self._ancestor_rows(path,label,parents)==parents and identity(path.lstat())==mark,
                     "private-analyzer-original-name-preopen")
                fd=os.open(path,os.O_RDONLY|os.O_NOFOLLOW|os.O_NONBLOCK|os.O_CLOEXEC)
                self.roles[label]=(path,parents,mark,fd,None)
                need(self._name(label)==mark and path.resolve(strict=True)==path and self._name(label)==mark,
                     "private-analyzer-original-canonical")
                actual=self._body(label)
                need(actual[0]==PRIVATE_CP_PIN[1] if label=="CP" else actual[1]==source_oid,
                     "private-analyzer-exact-content")
                self.roles[label]=(path,parents,mark,fd,actual)
            need(len({r[3]for r in self.roles.values()})==2 and len({r[2][:2]for r in self.roles.values()})==2,
                 "private-analyzer-distinct-owner-inputs")
            self.phase="READY"
            self.rejoin()
        except BaseException:
            self.phase="UNKNOWN"
            for label,(path,parents,mark,fd,digest) in reversed(tuple(self.roles.items())):
                self.roles[label]=(path,parents,mark,None,digest)
                if fd is not None:
                    try:os.close(fd)
                    except BaseException:pass
            raise PrivateChildUnknown("private-analyzer-input-birth-unknown") from None

    def _ancestor_rows(self,path,label,expected=None):
        need(label in ("CP","ANALYZER") and isinstance(path,Path) and path.is_absolute() and
             ".." not in path.parts,"private-analyzer-ancestor-authority")
        paths=tuple(reversed(path.parents))
        if expected is not None:need(tuple(p for p,m in expected)==paths,"private-analyzer-parent-roster")
        rows=[]
        for i,p in enumerate(paths):
            for prior,mark in rows:need(identity(prior.lstat())==mark,"private-analyzer-parent-prefix")
            mark=identity(p.lstat())
            need(stat.S_ISDIR(mark[2]) and mark[2]&stat.S_IXUSR and not mark[2]&0o7022 and
                 (mark[4]==mark[5]==0 if label=="CP" else mark[4] in (0,os.geteuid())),
                 "private-analyzer-parent-shape")
            if expected is not None:need(mark==expected[i][1],"private-analyzer-original-parent")
            if label=="CP":
                need(not os.access(p,os.W_OK,effective_ids=True,follow_symlinks=False),
                     "private-analyzer-cp-parent-nonwrite")
            rows.append((p,mark))
        for p,m in rows:need(identity(p.lstat())==m,"private-analyzer-parent-final")
        return tuple(rows)

    def _name(self,label,held=True):
        need(label in self.roles and type(held)is bool,"private-analyzer-fixed-role")
        path,parents,mark,fd,_=self.roles[label]
        need(self._ancestor_rows(path,label,parents)==parents and identity(path.lstat())==mark,
             "private-analyzer-original-name")
        if held:need(identity(os.fstat(fd))==mark,"private-analyzer-original-fd")
        need(self._ancestor_rows(path,label,parents)==parents and identity(path.lstat())==mark,
             "private-analyzer-original-name-repeat")
        return mark

    def _body(self,label):
        mark=self._name(label);fd=self.roles[label][3];pair=None
        for _ in range(2):
            h=hashlib.sha256();g=hashlib.sha1(usedforsecurity=False)
            g.update(b"blob "+str(mark[6]).encode()+b"\0");at=0
            while at<mark[6]:
                need(self._name(label)==mark,"private-analyzer-before-body")
                part=os.pread(fd,min(65536,mark[6]-at),at)
                need(type(part)is bytes and 0<len(part)<=min(65536,mark[6]-at),"private-analyzer-short-body")
                h.update(part);g.update(part);at+=len(part)
            need(os.pread(fd,1,mark[6])==b"" and os.pread(fd,1,mark[6])==b"" and
                 self._name(label)==mark,"private-analyzer-body-eof")
            result=(h.hexdigest(),g.hexdigest())
            need(pair is None or pair==result,"private-analyzer-repeat-pin")
            pair=result
        return pair

    def rejoin(self,body=True):
        need(self.phase=="READY" and tuple(self.roles)==("CP","ANALYZER") and type(body)is bool,
             "private-analyzer-input-state")
        for label,row in self.roles.items():
            need(self._name(label)==row[2],"private-analyzer-role-original")
            if body:need(self._body(label)==row[4],"private-analyzer-original-input-pin")
        for label,row in self.roles.items():need(self._name(label)==row[2],"private-analyzer-role-final")

    def launch_paths(self, body=True):
        need(type(body) is bool, "private-analyzer-launch-body-mode")
        self.rejoin(body)
        result=[]
        for label in ("CP","ANALYZER"):
            original,_,mark,fd,_=self.roles[label]
            path=f"/proc/self/fd/{fd}"
            need(os.readlink(path)==str(original) and identity(os.stat(path))==mark and
                 self._name(label)==mark,"private-analyzer-exact-proc-fd")
            result.append(path)
        self.rejoin(False)
        return tuple(result)

    def finish(self):
        self.rejoin();self.phase="UNKNOWN"
        for label in ("ANALYZER","CP"):
            mark=self._name(label);path,parents,_,fd,digest=self.roles[label]
            self.roles[label]=(path,parents,mark,None,digest)
            checked_private_close(fd)
            need(self._name(label,False)==mark,"private-analyzer-input-retire-name")
        for label,row in self.roles.items():need(self._name(label,False)==row[2],"private-analyzer-all-retired-names")
        self.phase="RETIRED"


def private_analyzer_capture_mark(binding,label,side,fd,original=None):
    need(type(binding)is FrozenWheel and label in ("neutral-static","current-static")
         and side in ("stdout","stderr") and type(fd)is int and fd>=3,"private-analyzer-capture-role")
    outer=binding._named(binding.links)
    name=label+"-"+side
    mark=identity(os.fstat(fd))
    need(mark==identity(os.stat(name,dir_fd=binding.outer_fd,follow_symlinks=False))==
         identity((binding.work/name).lstat()) and stat.S_ISREG(mark[2]) and mark[3]==1
         and mark[4]==os.geteuid() and mark[5]==os.getegid() and stat.S_IMODE(mark[2])==0o600
         and 0<=mark[6]<=16*1024*1024 and binding._named(binding.links)==outer,
         "private-analyzer-capture-original")
    need(mark[6]==0 if original is None else mark[:6]==original[:6],
         "private-analyzer-capture-birth-transition")
    return mark


def wait_private_analyzer_direct(proc,timeout):
    original_pid=proc.pid
    need(type(original_pid)is int and original_pid>1 and type(timeout)is int and timeout==170,
         "private-analyzer-original-pid")
    try:
        rc=proc.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        try:
            if type(proc.pid)is int and proc.pid==original_pid and proc.poll() is None and os.getpgid(original_pid)==original_pid:
                need(type(proc.pid)is int and proc.pid==original_pid,"private-analyzer-timeout-pid")
                os.killpg(original_pid,signal.SIGTERM)
                proc.wait(timeout=5)
        except BaseException:pass
        raise PrivateChildUnknown("private-analyzer-wait-timeout") from None
    except BaseException:
        raise PrivateChildUnknown("private-analyzer-wait-unknown") from None
    need(type(rc)is int and 0<=rc<=255 and rc!=79 and type(proc.pid)is int and proc.pid==original_pid,
         "private-analyzer-terminal-unadmitted")
    try:os.killpg(original_pid,0)
    except ProcessLookupError:return rc
    raise PrivateChildUnknown("private-analyzer-group-open")


def run_private_analyzer(binding,inputs,label,root,argv,work,timeout):
    need(type(binding)is FrozenWheel and type(inputs)is PrivateAnalyzerInputs and isinstance(root,Path)
         and isinstance(work,Path) and binding.work==work and type(inputs.roles)is dict and
         tuple(inputs.roles)==("CP","ANALYZER") and type(label)is str and (label,root.name) in (("neutral-static","neutral"),("current-static","current"))
         and root.parent==work and root.name in binding.stages and type(argv)is list and len(argv)==11
         and argv[:4]==[str(PRIVATE_CP),"-I","-S","-B"] and
         argv[4]==str(inputs.roles["ANALYZER"][0]) and argv[5:7]==[str(root),str(binding.path)]
         and all(type(argv[i])is str and re.fullmatch(r"[1-9][0-9]{0,7}",argv[i]) for i in (7,9))
         and all(type(argv[i])is str and re.fullmatch(r"[0-9a-f]{64}",argv[i]) for i in (8,10))
         and type(timeout)is int and timeout==170,"private-analyzer-child-authority")
    env=child_environment(work);validate_environment(env,work)
    fds={};originals={};final={}
    try:
        binding.rejoin();inputs.rejoin()
        for side in ("stdout","stderr"):
            before=binding.rejoin(False);name=label+"-"+side
            f=os.open(name,os.O_RDWR|os.O_CREAT|os.O_EXCL|os.O_NOFOLLOW|os.O_NONBLOCK|os.O_CLOEXEC,
                      0o600,dir_fd=binding.outer_fd)
            fds[side]=f
            private_owned_transition(before,binding.rejoin(False),False)
            originals[side]=private_analyzer_capture_mark(binding,label,side,f)
        all_fds=[binding.outer_fd,binding.wheel_fd,binding.leaf_fd,
                 *[r[3]for r in inputs.roles.values()],*fds.values()]
        need(len(set(all_fds))==len(all_fds) and
             len({identity(os.fstat(f))[:2]for f in all_fds})==len(all_fds),
             "private-analyzer-capture-distinct")
        binding.rejoin();cp,script=inputs.launch_paths()
        vector=list(argv);vector[4]=script
        for side,f in fds.items():
            need(private_analyzer_capture_mark(binding,label,side,f)==originals[side],
                 "private-analyzer-capture-prelaunch")
        private_analyzer_prelaunch_names(binding,inputs,cp,script)
        proc=subprocess.Popen(vector,executable=cp,pass_fds=tuple(row[3]for row in inputs.roles.values()),
            cwd=work,env=env,stdin=subprocess.DEVNULL,stdout=fds["stdout"],stderr=fds["stderr"],
            start_new_session=True,close_fds=True,preexec_fn=restricted_child)
        rc=wait_private_analyzer_direct(proc,timeout)
        # Both exact named/FD captures and original shapes BEFORE either body or successor.
        for side,f in fds.items():final[side]=private_analyzer_capture_mark(binding,label,side,f,originals[side])
        binding.rejoin(rc==0);inputs.rejoin(rc==0)
        result={}
        if rc==0:
            for side,f in fds.items():
                for other,g in fds.items():
                    need(private_analyzer_capture_mark(binding,label,other,g,originals[other])==final[other],
                         "private-analyzer-both-prebody")
                mark=final[side];raw=os.pread(f,mark[6]+1,0)
                need(len(raw)==mark[6] and os.pread(f,mark[6]+1,0)==raw and os.pread(f,1,mark[6])==b"",
                     "private-analyzer-capture-body")
                for other,g in fds.items():
                    need(private_analyzer_capture_mark(binding,label,other,g,originals[other])==final[other],
                         "private-analyzer-both-postbody")
                result[side]=raw
        for side in reversed(tuple(fds)):
            f=fds.pop(side)
            need(private_analyzer_capture_mark(binding,label,side,f,originals[side])==final[side],
                 "private-analyzer-capture-final")
            checked_private_close(f)
            binding.rejoin(False)
            name=label+"-"+side
            need(identity(os.stat(name,dir_fd=binding.outer_fd,follow_symlinks=False))==
                 final[side]==identity((work/name).lstat()),"private-analyzer-capture-close-name")
        binding.rejoin(rc==0);inputs.rejoin(rc==0)
        if rc!=0:
            binding.phase=inputs.phase="UNKNOWN"
            raise ChildTerminalHold(label,rc)
        need(set(result)=={"stdout","stderr"},"private-analyzer-capture-closed")
        return result["stdout"],result["stderr"]
    except ChildTerminalHold:
        raise
    except BaseException:
        binding.phase=inputs.phase="UNKNOWN"
        raise PrivateChildUnknown("private-analyzer-child-unknown") from None
    finally:
        uncertain=False
        for f in reversed(tuple(fds.values())):
            try:checked_private_close(f)
            except BaseException:uncertain=True
        if uncertain:
            binding.phase=inputs.phase="UNKNOWN"
            raise PrivateChildUnknown("private-analyzer-capture-close-unknown") from None


def private_analyzer_controls():
    # Entire authority and process lifecycle fixture is fake, with no actual child or path.
    from unittest import mock
    count=0
    workspace=Path("/invented/checkout");oid="1"*40
    stock=((1,2,stat.S_IFREG|0o755,0,1,PRIVATE_CP_PIN[0],3,4),PRIVATE_CP_PIN[1])
    with mock.patch.dict(os.environ,{"GITHUB_WORKSPACE":str(workspace)}):
        need(private_analyzer_authority(workspace,oid,stock)==workspace/PRIVATE_ANALYZER_REL,
             "private-analyzer-fake-authority");count+=1
        for w,g,p in ((workspace/"other",oid,stock),(workspace,"0"*40,stock),
                      (workspace,oid,(stock[0],"0"*64)),
                      (workspace,oid,(stock[0][:5]+(True,)+stock[0][6:],stock[1]))):
            try:private_analyzer_authority(w,g,p)
            except Hold:count+=1
            else:raise Hold("private-analyzer-fake-authority-refusal")
    for rc in (0,9):
        proc=mock.Mock();proc.pid=123;proc.wait.return_value=rc
        with mock.patch.object(os,"killpg",side_effect=ProcessLookupError) as group, \
             mock.patch.object(os,"getpgid",side_effect=AssertionError("unexpected group lookup")):
            need(wait_private_analyzer_direct(proc,170)==rc,"private-analyzer-fake-known")
            proc.wait.assert_called_once_with(timeout=170);proc.poll.assert_not_called()
            group.assert_called_once_with(123,0)
        count+=1
    for rc in (True,79,-9,None):
        proc=mock.Mock();proc.pid=123;proc.wait.return_value=rc
        with mock.patch.object(os,"killpg",side_effect=AssertionError("post-terminal group")), \
             mock.patch.object(os,"getpgid",side_effect=AssertionError("post-terminal lookup")):
            try:wait_private_analyzer_direct(proc,170)
            except Hold:count+=1
            else:raise Hold("private-analyzer-fake-terminal-shape")
        proc.wait.assert_called_once_with(timeout=170);proc.poll.assert_not_called()
    proc=mock.Mock();proc.pid=123;proc.wait.side_effect=RuntimeError("unknown wait")
    with mock.patch.object(os,"killpg",side_effect=AssertionError("generic signal")), \
         mock.patch.object(os,"getpgid",side_effect=AssertionError("generic lookup")):
        try:wait_private_analyzer_direct(proc,170)
        except PrivateChildUnknown:count+=1
        else:raise Hold("private-analyzer-fake-generic-wait")
    proc.wait.assert_called_once_with(timeout=170);proc.poll.assert_not_called()
    for pgid in (123,456):
        proc=mock.Mock();proc.pid=123;proc.wait.side_effect=[subprocess.TimeoutExpired("inert",170),0]
        proc.poll.return_value=None
        with mock.patch.object(os,"killpg") as group,mock.patch.object(os,"getpgid",return_value=pgid) as lookup:
            try:wait_private_analyzer_direct(proc,170)
            except PrivateChildUnknown:count+=1
            else:raise Hold("private-analyzer-fake-timeout")
        proc.poll.assert_called_once_with();lookup.assert_called_once_with(123)
        if pgid==123:
            group.assert_called_once_with(123,signal.SIGTERM)
            need(proc.wait.call_args_list==[mock.call(timeout=170),mock.call(timeout=5)],
                 "private-analyzer-fake-owned-timeout")
        else:
            group.assert_not_called();proc.wait.assert_called_once_with(timeout=170)
    proc=mock.Mock();proc.pid=123;proc.wait.return_value=0
    with mock.patch.object(os,"killpg",return_value=None) as group, \
         mock.patch.object(os,"getpgid",side_effect=AssertionError("post-terminal group lookup")):
        try:wait_private_analyzer_direct(proc,170)
        except PrivateChildUnknown:count+=1
        else:raise Hold("private-analyzer-fake-open-group")
    group.assert_called_once_with(123,0);proc.poll.assert_not_called()
    proc=mock.Mock();proc.pid=123
    def changed(*,timeout):
        proc.pid=456;return 0
    proc.wait.side_effect=changed
    with mock.patch.object(os,"killpg",side_effect=AssertionError("changed PID")), \
         mock.patch.object(os,"getpgid",side_effect=AssertionError("changed PID lookup")):
        try:wait_private_analyzer_direct(proc,170)
        except Hold:count+=1
        else:raise Hold("private-analyzer-fake-changed-pid")
    proc.poll.assert_not_called();proc.wait.assert_called_once_with(timeout=170)
    proc=mock.Mock();proc.pid=123
    try:wait_private_analyzer_direct(proc,90)
    except Hold:count+=1
    else:raise Hold("private-analyzer-fake-wrong-timeout")
    proc.wait.assert_not_called();proc.poll.assert_not_called()
    need(count==17,"private-analyzer-fake-count")
    return count

def private_analyzer_prelaunch_names(binding,inputs,cp,script):
    need(type(binding)is FrozenWheel and type(inputs)is PrivateAnalyzerInputs and
         type(cp)is str and type(script)is str,"private-analyzer-final-prelaunch-authority")
    binding.rejoin(False)
    need(inputs.launch_paths(False)==(cp,script),"private-analyzer-final-original-procfds")


def private_prelaunch_controls():
    # Entire fake name/FD-only final launch seam. No child/body/stock contact.
    import sys
    from unittest import mock
    module=sys.modules.get("flitz_python_static_wheel")
    need(type(module)is type(sys) and module.__dict__ is globals(),"private-prelaunch-fake-module")
    count=0
    b=object.__new__(FrozenWheel);i=object.__new__(PrivateAnalyzerInputs)
    b.rejoin=mock.Mock();i.launch_paths=mock.Mock(return_value=("/proc/self/fd/31","/proc/self/fd/32"))
    private_analyzer_prelaunch_names(b,i,"/proc/self/fd/31","/proc/self/fd/32");count+=1
    b.rejoin.assert_called_once_with(False);i.launch_paths.assert_called_once_with(False)
    b.rejoin.reset_mock();i.launch_paths.reset_mock()
    try:private_analyzer_prelaunch_names(b,i,"/proc/self/fd/31","/proc/self/fd/33")
    except Hold:count+=1
    else:raise Hold("private-analyzer-fake-final-procfd")
    b.rejoin.assert_called_once_with(False);i.launch_paths.assert_called_once_with(False)
    b.rejoin=mock.Mock(side_effect=Hold("lost-wheel"));i.launch_paths.reset_mock()
    try:private_analyzer_prelaunch_names(b,i,"/proc/self/fd/31","/proc/self/fd/32")
    except Hold:count+=1
    else:raise Hold("private-analyzer-fake-final-wheel")
    i.launch_paths.assert_not_called()
    tls=object.__new__(RootTLS);tls.work=Path("/invented/owner/wheel")
    path=tls.work/PRIVATE_NAME/"gh";target=tls.work/NAME
    mark=(1,2,stat.S_IFREG|0o500,1,1000,1000,GH_BINARY_EXTENT,3,4)
    fd=31;row=(42,mark,(222806,WHEEL_SHA))
    calls=[];tls.rejoin_names=mock.Mock(side_effect=lambda:calls.append("tls"))
    with mock.patch.object(module,"private_gh_original",side_effect=lambda *a:(calls.append("gh"),mark)[1]) as gh, \
         mock.patch.object(module,"verify_input_rejoin",side_effect=lambda *a:calls.append("input")) as vi, \
         mock.patch.object(os,"readlink",side_effect=lambda p:(calls.append("procname"),str(path))[1]), \
         mock.patch.object(os,"stat",side_effect=lambda p:(calls.append("procmark"),mark)[1]), \
         mock.patch.object(os,"fstat",side_effect=lambda f:(calls.append("fdmark"),mark)[1]), \
         mock.patch.object(module,"identity",side_effect=lambda m:m), \
         mock.patch.object(subprocess,"Popen",side_effect=AssertionError("not a real process")) as popen:
        need(private_gh_prelaunch_names(tls,path,fd,{target:row})=="/proc/self/fd/31" and
             calls==["tls","gh","input","procname","procmark","fdmark","tls"],"private-gh-fake-final-order")
        gh.assert_called_once_with(tls,path,fd,False);vi.assert_called_once_with(tls,target,*row,False)
        popen.assert_not_called();count+=1
    tls.rejoin_names=mock.Mock(side_effect=Hold("changed-original"))
    with mock.patch.object(module,"private_gh_original",side_effect=AssertionError("premature gh")) as gh, \
         mock.patch.object(os,"readlink",side_effect=AssertionError("premature procfd")) as link:
        try:private_gh_prelaunch_names(tls,path,fd,{target:row})
        except Hold:count+=1
        else:raise Hold("private-gh-fake-final-tls")
        gh.assert_not_called();link.assert_not_called()
    need(count==5,"private-prelaunch-fake-count")
    return count
def resolver_live_custody_controls():
    # Entire invented original mark fixture; contact primitives are patched.
    import sys
    from unittest import mock
    module = sys.modules.get("flitz_python_static_wheel")
    need(type(module) is type(sys) and module.__dict__ is globals(), "private-tls-fake-fixed-module")
    root, run, systemd = Path("/"), Path("/run"), Path("/run/systemd")
    service, target, etc = Path("/run/systemd/resolve"), RESOLVER_TARGETS[0], Path("/etc")
    alias = RESOLVER_ALIAS
    link = "../run/systemd/resolve/stub-resolv.conf"

    def dm(i, owner=0):
        return (1, i, stat.S_IFDIR | 0o755, 2, owner, owner, 0, 1, 1)

    def fm(i, owner=989):
        return (1, i, stat.S_IFREG | 0o644, 1, owner, owner, 3, 1, 1)

    base = {root: dm(1), run: dm(2), systemd: dm(3), service: dm(4, 989), etc: dm(5)}
    filemark, aliasmark = fm(6), (1, 7, stat.S_IFLNK | 0o777, 1, 0, 0, 39, 1, 1)

    def setup(include_file=False):
        owner = object.__new__(RootTLS)
        owner.held = {p: (i, mark, None) for i, (p, mark) in enumerate(base.items(), 10)}
        owner.service_owner, owner.alias = (989, 989), None
        if include_file:
            owner.held[target] = (70, filemark, None)
        return owner

    def marks(owner):
        return {fd: mark for fd, mark, _ in owner.held.values()} | {70: filemark}

    count = 0
    owner = setup(); calls = []
    with mock.patch.object(module, "identity", side_effect=lambda x: x), \
         mock.patch.object(Path, "lstat", autospec=True,
                           side_effect=lambda p: (calls.append(p), dm(99))[1]), \
         mock.patch.object(Path, "resolve", autospec=True, side_effect=AssertionError("premature resolve")), \
         mock.patch.object(os, "open", side_effect=AssertionError("premature open")), \
         mock.patch.object(os, "access", side_effect=AssertionError("premature access")):
        try:
            owner._node(target, False, 65536, owner.service_owner)
        except Hold:
            count += 1
        else:
            raise Hold("private-tls-fake-ancestor-refusal")
    need(calls == [root], "private-tls-fake-no-deeper-contact")

    owner = setup(); fdmarks = marks(owner); named = base | {target: fm(6, 0)}
    with mock.patch.object(module, "identity", side_effect=lambda x: x), \
         mock.patch.object(Path, "lstat", autospec=True, side_effect=lambda p: named[p]), \
         mock.patch.object(os, "fstat", side_effect=lambda fd: fdmarks[fd]), \
         mock.patch.object(Path, "resolve", autospec=True, side_effect=AssertionError("premature resolve")), \
         mock.patch.object(os, "open", side_effect=AssertionError("premature open")), \
         mock.patch.object(os, "access", side_effect=AssertionError("premature access")):
        try:
            owner._node(target, False, 65536, owner.service_owner)
        except Hold:
            count += 1
        else:
            raise Hold("private-tls-fake-wrong-owner")
    need(target not in owner.held, "private-tls-fake-no-target-birth")

    owner = setup(); fdmarks = marks(owner); named = base | {target: filemark}; calls = []
    def ls(p):
        calls.append(("name", p)); return named[p]
    def fs(fd):
        calls.append(("fd", fd)); return fdmarks[fd]
    def resolve(p, strict):
        need(strict is True and p == target, "private-tls-fake-resolve-role")
        calls.append(("resolve", p)); return p
    with mock.patch.object(module, "identity", side_effect=lambda x: x), \
         mock.patch.object(Path, "lstat", autospec=True, side_effect=ls), \
         mock.patch.object(Path, "resolve", autospec=True, side_effect=resolve), \
         mock.patch.object(os, "fstat", side_effect=fs), \
         mock.patch.object(os, "open", side_effect=lambda *v: (calls.append(("open", v[0])), 70)[1]), \
         mock.patch.object(os, "access", return_value=False) as access, \
         mock.patch.object(os, "supports_follow_symlinks", {access}), \
         mock.patch.object(os, "supports_effective_ids", {access}):
        need(owner._node(target, False, 65536, owner.service_owner) == (70, filemark),
             "private-tls-fake-held")
    first = calls.index(("open", target)); last = calls.index(("resolve", target))
    need(first < last and ("name", target) in calls[first:last] and ("fd", 70) in calls[first:last]
         and ("name", target) in calls[last+1:] and ("fd", 70) in calls[last+1:],
         "private-tls-fake-original-before-resolve")
    count += 1

    owner = setup(True); fdmarks = marks(owner); named = base | {target: filemark}
    with mock.patch.object(module, "identity", side_effect=lambda x: x), \
         mock.patch.object(Path, "lstat", autospec=True, side_effect=lambda p: named[p]), \
         mock.patch.object(os, "fstat", side_effect=lambda fd: fdmarks[fd]), \
         mock.patch.object(os, "pread", side_effect=[b"abc", b"", b"abc", b""]) as pread:
        need(owner._body(target, 70, filemark) == b"abc" and
             [x.args for x in pread.call_args_list] == [(70, 4, 0), (70, 1, 3), (70, 4, 0), (70, 1, 3)],
             "private-tls-fake-body-eof")
    count += 1
    fdmarks[70] = fm(99)
    with mock.patch.object(module, "identity", side_effect=lambda x: x), \
         mock.patch.object(Path, "lstat", autospec=True, side_effect=lambda p: named[p]), \
         mock.patch.object(os, "fstat", side_effect=lambda fd: fdmarks[fd]), \
         mock.patch.object(os, "pread", side_effect=AssertionError("premature body")):
        try:
            owner._body(target, 70, filemark)
        except Hold:
            count += 1
        else:
            raise Hold("private-tls-fake-body-drift")

    owner = setup(True); fdmarks = marks(owner); named = base | {target: filemark, alias: aliasmark}; calls = []
    def resolve_alias(p, strict):
        need(strict is True and p == alias, "private-tls-fake-alias-role")
        calls.append(("resolve", p)); return target
    with mock.patch.object(module, "identity", side_effect=lambda x: x), \
         mock.patch.object(Path, "lstat", autospec=True, side_effect=ls), \
         mock.patch.object(os, "fstat", side_effect=fs), \
         mock.patch.object(os, "readlink", return_value=link), \
         mock.patch.object(Path, "resolve", autospec=True, side_effect=resolve_alias):
        owner._alias_rejoin(aliasmark, link, target)
    at = calls.index(("resolve", alias))
    need(("name", target) in calls[:at] and ("fd", 70) in calls[:at] and
         ("name", target) in calls[at+1:] and ("fd", 70) in calls[at+1:],
         "private-tls-fake-alias-target-original")
    count += 1
    fdmarks[70] = fm(99)
    with mock.patch.object(module, "identity", side_effect=lambda x: x), \
         mock.patch.object(Path, "lstat", autospec=True, side_effect=lambda p: named[p]), \
         mock.patch.object(os, "fstat", side_effect=lambda fd: fdmarks[fd]), \
         mock.patch.object(os, "readlink", return_value=link), \
         mock.patch.object(Path, "resolve", autospec=True, side_effect=AssertionError("premature alias resolve")):
        try:
            owner._alias_rejoin(aliasmark, link, target)
        except Hold:
            count += 1
        else:
            raise Hold("private-tls-fake-alias-drift")
    need(count == 7, "private-tls-fake-count")
    return count


def expected_private_args(work: Path, label: str) -> list:
    need(
        type(label) is str and label in ("gh-version", "trusted-root", "attestation"),
        "gh-private-command-label",
    )
    if label == "gh-version":
        return ["--version"]
    if label == "trusted-root":
        return ["attestation", "trusted-root", "--hostname", "github.com"]
    return [
        "attestation",
        "verify",
        str(work / NAME),
        "--bundle",
        str(work / "bundle.json"),
        "--custom-trusted-root",
        str(work / "trusted_root.jsonl"),
        "--repo",
        "coveragepy/coveragepy",
        "--predicate-type",
        PREDICATE,
        "--cert-identity",
        CERT,
        "--cert-oidc-issuer",
        ISSUER,
        "--signer-digest",
        SOURCE,
        "--source-ref",
        "refs/heads/main",
        "--source-digest",
        SOURCE,
        "--deny-self-hosted-runners",
        "--format",
        "json",
    ]




class PrivateChildUnknown(Hold):
    # No raw capture or exception disclosure; no successor or fallback.
    pass


def wait_private_direct(proc, timeout):
    pid = proc.pid
    need(type(pid) is int and pid > 1 and type(timeout) is int and timeout in (15, 85, 90),
         "private-child-original-pid")
    try:
        rc = proc.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        # Only an actual wait timeout before any terminal return permits
        # bounded positive original direct-process/group cleanup.
        try:
            if type(proc.pid) is int and proc.pid == pid and proc.poll() is None and os.getpgid(pid) == pid:
                need(type(proc.pid) is int and proc.pid == pid, "private-child-timeout-pid")
                os.killpg(pid, signal.SIGTERM)
                proc.wait(timeout=5)
        except BaseException:
            pass
        raise PrivateChildUnknown("private-child-wait-timeout") from None
    except BaseException:
        raise PrivateChildUnknown("private-child-wait-unknown") from None
    # Return observed: no further poll, signal or wait on invalid type/PID.
    need(type(rc) is int and 0 <= rc <= 255 and rc != 79 and type(proc.pid) is int and proc.pid == pid,
         "private-child-terminal-unadmitted")
    try:
        os.killpg(pid, 0)
    except ProcessLookupError:
        return rc
    raise PrivateChildUnknown("private-child-group-open")


def private_child_terminal_controls():
    # Entire fake process/terminal fixture. All group/poll contacts mocked.
    from unittest import mock
    count = 0
    for rc in (0, 9):
        proc = mock.Mock(); proc.pid = 123; proc.wait.return_value = rc
        with mock.patch.object(os, "killpg", side_effect=ProcessLookupError) as group, \
             mock.patch.object(os, "getpgid", side_effect=AssertionError("unexpected group lookup")):
            need(wait_private_direct(proc, 15) == rc, "private-child-fake-known")
            proc.wait.assert_called_once_with(timeout=15); proc.poll.assert_not_called()
            group.assert_called_once_with(123, 0)
        count += 1
    for rc in (True, 79, -9, None):
        proc = mock.Mock(); proc.pid = 123; proc.wait.return_value = rc
        with mock.patch.object(os, "killpg", side_effect=AssertionError("post-terminal group")), \
             mock.patch.object(os, "getpgid", side_effect=AssertionError("post-terminal lookup")):
            try: wait_private_direct(proc, 15)
            except Hold: count += 1
            else: raise Hold("private-child-fake-terminal-shape")
        proc.wait.assert_called_once_with(timeout=15); proc.poll.assert_not_called()
    proc = mock.Mock(); proc.pid = 123; proc.wait.side_effect = RuntimeError("unknown wait")
    with mock.patch.object(os, "killpg", side_effect=AssertionError("generic signal")), \
         mock.patch.object(os, "getpgid", side_effect=AssertionError("generic lookup")):
        try: wait_private_direct(proc, 15)
        except PrivateChildUnknown: count += 1
        else: raise Hold("private-child-fake-generic-wait")
    proc.wait.assert_called_once_with(timeout=15); proc.poll.assert_not_called()
    for pgid in (123, 456):
        proc = mock.Mock(); proc.pid = 123
        proc.wait.side_effect = [subprocess.TimeoutExpired("inert", 15), 0]; proc.poll.return_value = None
        with mock.patch.object(os, "killpg") as group, mock.patch.object(os, "getpgid", return_value=pgid) as lookup:
            try: wait_private_direct(proc, 15)
            except PrivateChildUnknown: count += 1
            else: raise Hold("private-child-fake-timeout")
        proc.poll.assert_called_once_with(); lookup.assert_called_once_with(123)
        if pgid == 123:
            group.assert_called_once_with(123, signal.SIGTERM)
            need(proc.wait.call_args_list == [mock.call(timeout=15), mock.call(timeout=5)],
                 "private-child-fake-owned-timeout")
        else:
            group.assert_not_called(); proc.wait.assert_called_once_with(timeout=15)
    proc = mock.Mock(); proc.pid = 123; proc.wait.return_value = 0
    with mock.patch.object(os, "killpg", return_value=None) as group, \
         mock.patch.object(os, "getpgid", side_effect=AssertionError("post-terminal lookup")):
        try: wait_private_direct(proc, 15)
        except PrivateChildUnknown: count += 1
        else: raise Hold("private-child-fake-open-group")
    group.assert_called_once_with(123, 0); proc.poll.assert_not_called()
    proc = mock.Mock(); proc.pid = 123
    def changed(*, timeout):
        proc.pid = 456; return 0
    proc.wait.side_effect = changed
    with mock.patch.object(os, "killpg", side_effect=AssertionError("changed PID")), \
         mock.patch.object(os, "getpgid", side_effect=AssertionError("changed PID lookup")):
        try: wait_private_direct(proc, 15)
        except Hold: count += 1
        else: raise Hold("private-child-fake-changed-pid")
    proc.poll.assert_not_called(); proc.wait.assert_called_once_with(timeout=15)
    need(count == 11, "private-child-fake-terminal-count")
    return count


def private_capture_name(label, side):
    need(type(label) is str and label in ("gh-version", "trusted-root", "attestation")
         and type(side) is str and side in ("stdout", "stderr"), "private-child-capture-vector")
    return label + "-" + side


def private_capture_mark(tls, label, side, fd, original=None):
    need(type(tls) is RootTLS and type(fd) is int and fd >= 3, "private-child-capture-authority")
    name = private_capture_name(label, side)
    mark = identity(os.fstat(fd))
    need(mark == private_work_file_mark(tls, name) and stat.S_ISREG(mark[2]) and mark[3] == 1
         and (mark[4], mark[5]) == (os.geteuid(), os.getegid()) and stat.S_IMODE(mark[2]) == 0o600
         and 0 <= mark[6] <= 16*1024*1024
         and (original is None and mark[6] == 0 or original is not None and mark[:6] == original[:6]),
         "private-child-capture-original")
    return mark


def private_capture_birth(tls, label, side):
    name = private_capture_name(label, side)
    need(type(tls) is RootTLS and tls.phase == "READY", "private-child-capture-state")
    before = tls._work_join()
    need(name not in tls.work_names, "private-child-capture-fresh")
    fd = os.open(name, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW |
                 os.O_NONBLOCK | os.O_CLOEXEC, 0o600, dir_fd=tls.work_fd)
    try:
        tls._work_record_birth(before, name, False)
        mark = private_capture_mark(tls, label, side, fd)
        need(os.pread(fd, 1, 0) == b"", "private-child-capture-empty")
        return fd, mark
    except BaseException:
        tls.phase = "UNKNOWN"
        checked_private_close(fd)
        raise PrivateChildUnknown("private-child-capture-birth-unknown") from None


def private_capture_read(tls, label, side, fd, original, final):
    need(private_capture_mark(tls, label, side, fd, original) == final,
         "private-child-capture-before-body")
    raw = os.pread(fd, final[6] + 1, 0)
    need(len(raw) == final[6] and os.pread(fd, 1, final[6]) == b"" and
         private_capture_mark(tls, label, side, fd, original) == final,
         "private-child-capture-body-length")
    need(os.pread(fd, final[6]+1, 0) == raw and os.pread(fd, 1, final[6]) == b"" and
         private_capture_mark(tls, label, side, fd, original) == final,
         "private-child-capture-repeat")
    return raw


def verify_input_rejoin(tls, path, fd, mark, expected, body=True):
    need(type(body) is bool and type(fd) is int and fd >= 3 and
         private_input_mark(tls, path, expected) == mark == identity(os.fstat(fd)),
         "private-attestation-input-original-fd")
    if body:
        private_owned_body(tls, "work", path.name, fd, mark, expected)
    need(private_input_mark(tls, path, expected) == mark == identity(os.fstat(fd)),
         "private-attestation-input-rejoin")


def private_gh_prelaunch_names(tls, path, fd, inputs):
    need(type(tls) is RootTLS and type(fd) is int and fd >= 3 and
         path == tls.work / PRIVATE_NAME / "gh" and type(inputs) is dict,
         "private-gh-final-prelaunch-authority")
    tls.rejoin_names()
    mark = private_gh_original(tls, path, fd, False)
    for target, (input_fd, original, expected) in inputs.items():
        verify_input_rejoin(tls, target, input_fd, original, expected, False)
    procfd = f"/proc/self/fd/{fd}"
    need(os.readlink(procfd) == str(path) and identity(os.stat(procfd)) == mark == identity(os.fstat(fd)),
         "private-gh-final-original-procfd")
    tls.rejoin_names()
    return procfd



TUF_MIRRORS = ("tuf-repo-cdn.sigstore.dev", "tuf-repo.github.com")
TUF_METADATA = frozenset(("root.json", "timestamp.json", "snapshot.json", "targets.json"))
TUF_MAX_LEAF = 16 * 1024 * 1024
TUF_MAX_TOTAL = 64 * 1024 * 1024


def tuf_cache_roles():
    # gh2.108.0 verification/tuf.go + go-gh2.17.1 config.CacheDir;
    # sigstore-go1.4.2 and go-tuf2.6.0 write only this admitted subset.
    # An unrecognized future delegated role is a typed HOLD, not a
    # broader filename predicate and not a cache/trust-body admission.
    dirs = {(), ("gh",), ("gh", ".sigstore"), ("gh", ".sigstore", "root")}
    files, optional = set(), set()
    for mirror in TUF_MIRRORS:
        base = ("gh", ".sigstore", "root", mirror)
        dirs.update((base, base + ("targets",)))
        files.update(base + (name,) for name in TUF_METADATA)
        files.add(base + ("targets", "trusted_root.json"))
        # Upstream ignores persistence errors for this timestamp cache.
        optional.add(base[:-1] + (mirror + ".json",))
    return frozenset(dirs), frozenset(files), frozenset(optional)


def tuf_cache_leaf_mode(role):
    # go-tuf2.6.0 persistMetadata explicitly chmods metadata to 0644
    # before rename. DownloadTarget and sigstore config persistence
    # use creation modes under the fixed private child umask 077.
    dirs, files, optional = tuf_cache_roles()
    need(type(role) is tuple and role in files | optional,
         "private-tuf-cache-leaf-role")
    return 0o644 if len(role) == 5 and role[-1] in TUF_METADATA else 0o600


def tuf_roster_shape(rows, known_rc):
    need(type(known_rc) is int and 0 <= known_rc <= 255 and known_rc != 79
         and type(rows) is dict and len(rows) <= 24, "private-tuf-cache-terminal-roster")
    dirs, files, optional = tuf_cache_roles()
    need(set(rows) <= dirs | files | optional and () in rows, "private-tuf-cache-role")
    # Source-derived finite success subset; failure may be incomplete but
    # never acquire successor authority from incomplete data.
    if known_rc == 0:
        need(dirs | files <= set(rows), "private-tuf-cache-complete")
    extent, seen = 0, set()
    for role, mark in rows.items():
        need(type(role) is tuple and type(mark) is tuple and len(mark) == 9
             and all(type(n) is int for n in mark)
             and (mark[4], mark[5]) == (os.geteuid(), os.getegid())
             and mark[:2] not in seen and (not role or role[:-1] in rows), "private-tuf-cache-mark")
        seen.add(mark[:2])
        if role in dirs:
            child_dirs = sum(p != role and p[:-1] == role and p in dirs for p in rows)
            need(stat.S_ISDIR(mark[2]) and stat.S_IMODE(mark[2]) == 0o700
                 and mark[3] == 2 + child_dirs, "private-tuf-cache-directory")
        else:
            need(stat.S_ISREG(mark[2]) and stat.S_IMODE(mark[2]) == tuf_cache_leaf_mode(role)
                 and mark[3] == 1 and 0 < mark[6] <= TUF_MAX_LEAF and mark[6] <= TUF_MAX_TOTAL - extent,
                 "private-tuf-cache-leaf")
            extent += mark[6]
    return len(rows), extent


class PrivateTufScratch:
    """One exact private TUF child may change only its two preborn anchors."""
    def __init__(self, tls):
        need(type(tls) is RootTLS and tls.phase == "READY" and tls.tuf_scratch is None,
             "private-tuf-scratch-single-use")
        self.roots = {}
        self.final = None
        self.rc = None
        self.state = "UNKNOWN"
        for name in ("gh-cache", "gh-tmp"):
            path, fd, mark = tls._work_directory_birth(name)
            need(path == tls.work / name and fd not in {f for f, m in self.roots.values()}
                 and mark[:2] not in {m[:2] for f, m in self.roots.values()}
                 and fd not in (tls.outer_fd, tls.work_fd, tls.stage_fd, tls.ca_fd, tls.empty_fd,
                                tls.config_fd, tls.gh_dir_fd), "private-tuf-distinct-anchor")
            self.roots[name] = (fd, mark)
        self.state = "FRESH"
        self.rejoin(tls)

    def anchor(self, tls, name, changed=False):
        need(type(tls) is RootTLS and name in self.roots and type(changed) is bool,
             "private-tuf-anchor-role")
        tls._work_join()
        fd, original = self.roots[name]
        mark = identity(os.stat(name, dir_fd=tls.work_fd, follow_symlinks=False))
        need(mark == identity(os.fstat(fd)) == identity((tls.work / name).lstat())
             and work_identity(mark) == work_identity(original)
             and stat.S_ISDIR(mark[2]) and stat.S_IMODE(mark[2]) == 0o700
             and (changed or mark == original), "private-tuf-anchor-original")
        tls._work_join()
        return mark

    def snapshot(self, tls, known_rc, changed):
        dirs, files, optional = tuf_cache_roles()
        allowed = dirs | files | optional
        seen = {}
        cache = self.anchor(tls, "gh-cache", changed)
        tmp = self.anchor(tls, "gh-tmp", changed)
        tls._dir_names(self.roots["gh-tmp"][0], tmp, set())
        need(tmp[3] == 2 and cache[:2] != tmp[:2], "private-tuf-tmp-empty")
        def walk(fd, role, mark, parent_check):
            def check():
                parent_check()
                need(identity(os.fstat(fd)) == mark, "private-tuf-cache-dir-held")
            check()
            need(role not in seen and len(seen) < 24, "private-tuf-cache-scan-bound")
            seen[role] = mark
            names = set()
            permitted = {p[-1] for p in allowed if p and p[:-1] == role}
            with os.scandir(fd) as entries:
                for entry in entries:
                    name = entry.name
                    need(name in permitted and name not in names and len(names) < len(permitted),
                         "private-tuf-cache-entry-role")
                    names.add(name)
                    check()
                    child = role + (name,)
                    original = identity(os.stat(name, dir_fd=fd, follow_symlinks=False))
                    def child_check():
                        check()
                        need(identity(os.stat(name, dir_fd=fd, follow_symlinks=False)) == original,
                             "private-tuf-cache-child-original")
                    child_check()
                    need(original[4:6] == (os.geteuid(), os.getegid()),
                         "private-tuf-cache-child-owner")
                    if child in dirs:
                        need(stat.S_ISDIR(original[2]) and stat.S_IMODE(original[2]) == 0o700,
                             "private-tuf-cache-child-directory")
                        opened = os.open(name, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW |
                                         os.O_NONBLOCK | os.O_CLOEXEC, dir_fd=fd)
                        try:
                            need(identity(os.fstat(opened)) == original,
                                 "private-tuf-cache-child-held")
                            walk(opened, child, original, child_check)
                        finally:
                            checked_private_close(opened)
                        child_check()
                    else:
                        need(child in files | optional and stat.S_ISREG(original[2])
                             and stat.S_IMODE(original[2]) == tuf_cache_leaf_mode(child)
                             and original[3] == 1 and 0 < original[6] <= TUF_MAX_LEAF and len(seen) < 24,
                             "private-tuf-cache-child-leaf")
                        # Metadata only. Cache bytes are never read, parsed,
                        # executed, reused as trust, or transferred.
                        seen[child] = original
                        child_check()
            check()
        def cache_check():
            need(self.anchor(tls, "gh-cache", changed) == cache, "private-tuf-cache-anchor-rejoin")
        walk(self.roots["gh-cache"][0], (), cache, cache_check)
        need(self.anchor(tls, "gh-tmp", changed) == tmp, "private-tuf-tmp-rejoin")
        tls._dir_names(self.roots["gh-tmp"][0], tmp, set())
        tls._work_join()
        tuf_roster_shape(seen, known_rc)
        return seen, tmp

    def rejoin(self, tls):
        need(self.state in ("FRESH", "FINAL"), "private-tuf-scratch-rejoin-state")
        if self.state == "FRESH":
            need(self.snapshot(tls, 1, False)[0] == {(): self.roots["gh-cache"][1]},
                 "private-tuf-scratch-fresh-empty")
        else:
            need(self.snapshot(tls, self.rc, True) == self.final, "private-tuf-scratch-final-rejoin")

    def begin(self, tls):
        need(self.state == "FRESH", "private-tuf-scratch-begin-state")
        # The immediate final GH prelaunch name/FD check has just
        # rejoined both FRESH anchors. No new path contact here.
        self.state = "ACTIVE"

    def finish(self, tls, rc):
        # Caller has the known exact direct-process terminal AND absent group.
        need(self.state == "ACTIVE" and type(rc) is int and 0 <= rc <= 255 and rc != 79,
             "private-tuf-scratch-terminal-state")
        self.state = "UNKNOWN"
        first = self.snapshot(tls, rc, True)
        need(self.snapshot(tls, rc, True) == first, "private-tuf-scratch-terminal-repeat")
        self.final, self.rc, self.state = first, rc, "FINAL"
        self.rejoin(tls)

    def retire(self, tls):
        need(self.state == "FINAL" and self.rc == 0, "private-tuf-scratch-retire-state")
        self.rejoin(tls)
        self.state = "UNKNOWN"
        final = {name: self.anchor(tls, name, True) for name in self.roots}
        for name in reversed(tuple(self.roots)):
            fd, original = self.roots.pop(name)
            checked_private_close(fd)
            tls._work_join()
            need(final[name] == identity(os.stat(name, dir_fd=tls.work_fd, follow_symlinks=False)) ==
                 identity((tls.work / name).lstat()), "private-tuf-scratch-close-name")
        tls._work_join()
        self.state = "RETIRED"


def private_tuf_child_phase(label, suffix):
    global QUALIFY_PHASE
    need(label in ("gh-version", "trusted-root", "attestation")
         and suffix in ("BIRTH", "ENV", "CAPTURE_BIRTH", "PRELAUNCH", "POPEN", "WAIT",
                        "GROUP_CLOSED", "SCRATCH_FINAL", "CAPTURE_FINAL", "NAME_FINAL",
                        "INVOKE_POST", "OUTPUT"), "private-tuf-phase-roster")
    if label == "trusted-root":
        QUALIFY_PHASE = "PRIVATE_GH_TUF_" + suffix


def private_tuf_controls():
    # Invented metadata only; no TUF network, file contents, subprocesses,
    # credentials or actual owner birth.
    dirs, files, optional = tuf_cache_roles()
    uid, gid = os.geteuid(), os.getegid()
    all_roles = sorted(dirs | files | optional)
    rows = {}
    for i, role in enumerate(all_roles):
        child_dirs = sum(p != role and p[:-1] == role and p in dirs for p in all_roles)
        rows[role] = (1, i+100, stat.S_IFDIR | 0o700, 2+child_dirs, uid, gid, 0, 1, 1) if role in dirs else (
            1, i+100, stat.S_IFREG | tuf_cache_leaf_mode(role), 1, uid, gid, 10, 1, 1)
    need(tuf_roster_shape(rows, 0) == (len(rows), 10*(len(files)+len(optional))),
         "private-tuf-control-complete")
    count = 1
    minimal = {(): (1, 100, stat.S_IFDIR | 0o700, 2, uid, gid, 0, 1, 1)}
    need(tuf_roster_shape(minimal, 9) == (1, 0), "private-tuf-control-partial")
    count += 1
    leaf = sorted(files)[0]
    for bad, rc in ((minimal, 0), (rows, True), (rows, 79), (rows, -1),
                    ({**rows, ("unknown",): rows[leaf]}, 0),
                    ({p:m for p,m in rows.items() if p != leaf}, 0)):
        try: tuf_roster_shape(bad, rc)
        except Hold: count += 1
        else: raise Hold("private-tuf-control-false-accept")
    for pos, value in ((1, rows[()][1]), (2, stat.S_IFLNK | 0o700), (3, 2),
                       (4, uid+1), (6, TUF_MAX_LEAF+1), (6, 0)):
        changed = list(rows[leaf]); changed[pos] = value
        try: tuf_roster_shape({**rows, leaf: tuple(changed)}, 0)
        except Hold: count += 1
        else: raise Hold("private-tuf-control-mark-false-accept")
    # Exact per-role modes, not a broad 0600/0644 set. Held 0700 ancestors
    # restrict other unprivileged accounts; cache bodies are never read.
    mirror = ("gh", ".sigstore", "root", TUF_MIRRORS[0])
    for role, wrong in ((mirror + ("root.json",), 0o600),
                        (mirror + ("targets", "trusted_root.json"), 0o644),
                        (mirror[:-1] + (TUF_MIRRORS[0] + ".json",), 0o644)):
        changed = list(rows[role]); changed[2] = stat.S_IFREG | wrong
        try: tuf_roster_shape({**rows, role: tuple(changed)}, 0)
        except Hold: count += 1
        else: raise Hold("private-tuf-control-role-mode")
    # Multiple individually bounded leaves may exceed the total budget.
    large = {p: m[:6] + (TUF_MAX_LEAF,) + m[7:] if p in files else m for p,m in rows.items()}
    try: tuf_roster_shape(large, 0)
    except Hold: count += 1
    else: raise Hold("private-tuf-control-total-false-accept")
    from unittest import mock
    scratch = object.__new__(PrivateTufScratch)
    scratch.state = "FRESH"
    owner = object()
    scratch.rejoin = mock.Mock(side_effect=AssertionError("unexpected path contact"))
    scratch.begin(owner)
    need(scratch.state == "ACTIVE", "private-tuf-control-begin")
    scratch.rejoin.assert_not_called(); count += 1
    try: scratch.begin(owner)
    except Hold: count += 1
    else: raise Hold("private-tuf-control-duplicate-begin")
    snapshot = (rows, minimal[()])
    scratch.snapshot = mock.Mock(return_value=snapshot)
    scratch.rejoin = mock.Mock()
    scratch.finish(owner, 0)
    need(scratch.state == "FINAL" and scratch.final == snapshot and scratch.rc == 0,
         "private-tuf-control-final")
    need(scratch.snapshot.call_args_list == [mock.call(owner, 0, True)]*2,
         "private-tuf-control-final-repeat")
    scratch.rejoin.assert_called_once_with(owner); count += 1
    scratch.state = "ACTIVE"
    scratch.snapshot = mock.Mock(side_effect=(snapshot, (minimal, minimal[()])))
    scratch.rejoin.reset_mock()
    try: scratch.finish(owner, 0)
    except Hold: count += 1
    else: raise Hold("private-tuf-control-drift")
    need(scratch.state == "UNKNOWN", "private-tuf-control-sticky")
    scratch.rejoin.assert_not_called()
    need(count == 22, "private-tuf-control-count")
    return count


def _run_private_child(label, argv, work, timeout, fd, tls, inputs):
    need(type(label) is str and label in ("gh-version", "trusted-root", "attestation")
         and type(timeout) is int and timeout == {"gh-version": 15, "trusted-root": 85, "attestation": 90}[label]
         and type(tls) is RootTLS and tls.work == work and type(inputs) is dict
         and type(fd) is int and fd >= 3 and type(argv) is list and
         argv == [str(work / PRIVATE_NAME / "gh"), *expected_private_args(work, label)],
         "private-child-fixed-authority")
    private_tuf_child_phase(label, "ENV")
    env = tls.environment()
    need(env == tls.environment() and env["GH_TELEMETRY"] == "false" and env["DO_NOT_TRACK"] == "true"
         and not any(k in env for k in ("GITHUB_TOKEN", "GH_TOKEN", "CODECOV_TOKEN", "HTTP_PROXY",
                    "HTTPS_PROXY", "ALL_PROXY", "PYTHONPATH", "LD_PRELOAD", "LD_LIBRARY_PATH",
                    "SSH_AUTH_SOCK", "ACTIONS_ID_TOKEN_REQUEST_TOKEN", "ACTIONS_ID_TOKEN_REQUEST_URL")),
         "private-child-environment")
    scratch = tls.tuf_scratch if label == "trusted-root" else None
    if label == "trusted-root":
        need(type(scratch) is PrivateTufScratch and scratch.state == "FRESH"
             and "XDG_CACHE_HOME" not in env and env["TMPDIR"] == str(work),
             "private-tuf-child-scratch-authority")
        env = env | {"XDG_CACHE_HOME": str(work / "gh-cache"), "TMPDIR": str(work / "gh-tmp")}
    owned = {}
    try:
        private_tuf_child_phase(label, "CAPTURE_BIRTH")
        for side in ("stdout", "stderr"):
            owned[side] = private_capture_birth(tls, label, side)
        tls.rejoin()
        binary = private_gh_original(tls, Path(argv[0]), fd, True)
        for target, (input_fd, original, expected) in inputs.items():
            verify_input_rejoin(tls, target, input_fd, original, expected)
        all_fds = [fd] + [v[0] for v in inputs.values()] + [v[0] for v in owned.values()]
        all_ids = [binary[:2]] + [v[1][:2] for v in inputs.values()] + [v[1][:2] for v in owned.values()]
        if scratch is not None:
            all_fds += [v[0] for v in scratch.roots.values()]
            all_ids += [v[1][:2] for v in scratch.roots.values()]
        need(len(set(all_fds)) == len(all_fds) and len(set(all_ids)) == len(all_ids),
             "private-child-distinct-original-roles")
        for side, (capture_fd, original) in owned.items():
            need(private_capture_mark(tls, label, side, capture_fd) == original,
                 "private-child-capture-original-prelaunch")
        private_tuf_child_phase(label, "PRELAUNCH")
        procfd = private_gh_prelaunch_names(tls, Path(argv[0]), fd, inputs)
        if scratch is not None:
            scratch.begin(tls)
        private_tuf_child_phase(label, "POPEN")
        proc = subprocess.Popen(argv, executable=procfd, pass_fds=(fd,), cwd=work, env=env,
                                stdin=subprocess.DEVNULL, stdout=owned["stdout"][0],
                                stderr=owned["stderr"][0], start_new_session=True, preexec_fn=restricted_child,
                                umask=0o077 if label == "trusted-root" else -1)
        private_tuf_child_phase(label, "WAIT")
        rc = wait_private_direct(proc, timeout)
        private_tuf_child_phase(label, "GROUP_CLOSED")
        if scratch is not None:
            private_tuf_child_phase(label, "SCRATCH_FINAL")
            scratch.finish(tls, rc)
        private_tuf_child_phase(label, "CAPTURE_FINAL")
        # Exact typed natural result and original group closed. BOTH final
        # capture identities precede either body; known nonzero reads no body.
        final = {side: private_capture_mark(tls, label, side, capture_fd, original)
                 for side, (capture_fd, original) in owned.items()}
        need(final["stdout"][:2] != final["stderr"][:2], "private-child-final-distinct")
        rows = {}
        if rc == 0:
            for side, (capture_fd, original) in owned.items():
                rows[side] = private_capture_read(tls, label, side, capture_fd, original, final[side])
        for side, (capture_fd, original) in tuple(owned.items()):
            need(private_capture_mark(tls, label, side, capture_fd, original) == final[side],
                 "private-child-capture-final")
        for side in ("stderr", "stdout"):
            capture_fd, original = owned.pop(side)
            checked_private_close(capture_fd)
            need(private_work_file_mark(tls, private_capture_name(label, side)) == final[side],
                 "private-child-capture-close")
        private_tuf_child_phase(label, "NAME_FINAL")
        tls.rejoin_names()
        return rc, rows.get("stdout", b""), rows.get("stderr", b"")
    except BaseException:
        tls.phase = "UNKNOWN"
        raise PrivateChildUnknown("private-gh-child-unknown") from None
    finally:
        uncertain = False
        for side in reversed(tuple(owned)):
            capture_fd, _ = owned.pop(side)
            try:
                checked_private_close(capture_fd)
            except BaseException:
                uncertain = True
        if uncertain:
            tls.phase = "UNKNOWN"
            raise PrivateChildUnknown("private-gh-capture-close-unknown") from None


def prepare_trusted_root(work: Path, path: Path, tls: RootTLS) -> dict:
    need(type(tls) is RootTLS and tls.work == work and tls.trust_pin is None,
         "private-tuf-single-use")
    try:
        private_tuf_child_phase("trusted-root", "BIRTH")
        tls.tuf_scratch = PrivateTufScratch(tls)
        out, err = invoke_private_gh(work, path, tls, "trusted-root", expected_private_args(work, "trusted-root"), 85)
        private_tuf_child_phase("trusted-root", "OUTPUT")
        need(not err, "private-tuf-stderr")
        scopes = trusted_root_inventory(out)
        expected = (len(out), sha(out))
        mark = private_owned_write(tls, "work", "trusted_root.jsonl", out, expected)
        tls.trust_mark, tls.trust_pin = mark, expected
        tls.rejoin()
        return {"sha256": expected[1], "extent": expected[0], "scopes": scopes}
    except BaseException:
        tls.phase = "UNKNOWN"
        raise


def invoke_private_gh(work: Path, path: Path, tls: RootTLS, label: str, args: list, timeout: int) -> tuple:
    # Validate fixed command role/argv before any named tool contact.
    need(type(label) is str and label in ("gh-version", "trusted-root", "attestation")
         and type(args) is list and args == expected_private_args(work, label)
         and type(tls) is RootTLS and tls.work == work and path == work / PRIVATE_NAME / "gh"
         and type(timeout) is int and timeout == {"gh-version": 15, "trusted-root": 85, "attestation": 90}[label],
         "gh-private-invoke-authority")
    inputs = {}
    fd = None
    try:
        tls.rejoin()
        if label == "attestation":
            need(tls.trust_pin is not None and tls.trust_mark is not None, "private-tuf-required")
            for name, expected in ((NAME, (222806, WHEEL_SHA)), ("bundle.json", (9553, BUNDLE_SHA)),
                                   ("trusted_root.jsonl", tls.trust_pin)):
                target = work / name
                inputs[target] = private_original_input_open(tls, target, expected)
        mark = private_gh_original(tls, path)
        fd = os.open("gh", os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC,
                     dir_fd=tls.gh_dir_fd)
        need(private_gh_original(tls, path, fd, True) == mark, "private-gh-invoke-original")
        tls.rejoin()
        for target, (input_fd, input_mark, expected) in inputs.items():
            verify_input_rejoin(tls, target, input_fd, input_mark, expected)
        rc, stdout, stderr = _run_private_child(label, [str(path), *args], work, timeout, fd, tls, inputs)
        private_tuf_child_phase(label, "INVOKE_POST")
        # Direct natural/group-known closure precedes source/stock/input
        # retirement. Known nonzero has no capture body and no successor.
        if rc == 0:
            tls.rejoin()
        else:
            tls.rejoin_names()
        need(private_gh_original(tls, path, fd, rc == 0) == mark, "private-gh-invoke-postjoin")
        for target, (input_fd, input_mark, expected) in inputs.items():
            verify_input_rejoin(tls, target, input_fd, input_mark, expected, rc == 0)
        close, fd = fd, None
        checked_private_close(close)
        need(private_gh_original(tls, path) == mark, "private-gh-invoke-close")
        for target in reversed(tuple(inputs)):
            input_fd, input_mark, expected = inputs.pop(target)
            verify_input_rejoin(tls, target, input_fd, input_mark, expected, False)
            checked_private_close(input_fd)
            need(private_input_mark(tls, target, expected) == input_mark, "private-attestation-input-close")
        tls.rejoin_names()
        if rc != 0:
            tls.phase = "UNKNOWN"
            raise ChildTerminalHold(label, rc)
        return stdout, stderr
    except ChildTerminalHold:
        raise
    except BaseException:
        tls.phase = "UNKNOWN"
        raise PrivateChildUnknown("private-gh-invoke-unknown") from None
    finally:
        uncertain = False
        if fd is not None:
            try: checked_private_close(fd)
            except BaseException: uncertain = True
        for target in reversed(tuple(inputs)):
            input_fd, _, _ = inputs.pop(target)
            try: checked_private_close(input_fd)
            except BaseException: uncertain = True
        if uncertain:
            tls.phase = "UNKNOWN"
            raise PrivateChildUnknown("private-gh-input-close-unknown") from None
