#!/usr/bin/env python3
"""Capture official dependency releases and installed build tools off-host."""
import argparse
import datetime
import hashlib
import http.client
import errno
import json
import os
import re
from pathlib import Path
import shutil
import stat
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
from prepare_hosted_tools import ARTIFACTS
from hosted_semantic import SOURCE_COMMIT as SEMANTIC_COMMIT, VERSION as SEMANTIC_VERSION, WHEEL_BYTES, WHEEL_URL, WHEEL_SHA

REPO="strmt7/FlitzFS"
PINS=(
    ("cocoindex-io/cocoindex-code","v"+SEMANTIC_VERSION,SEMANTIC_COMMIT),
    ("meta/zstd","v1.6.0","916e8e70b33317d469a41ee837e47317807815c8"),
    ("lz4/lz4","v1.12.0","36f36d0f3e59668936da3d2b3a48e85cd1613062"),
    ("BLAKE3-team/BLAKE3","1.8.9","3d2992d47ca48a023da9f20dd458d1dadc3ab895"),
    ("winfsp/winfsp",None,None),
    ("actions/checkout","v7.0.1","3d3c42e5aac5ba805825da76410c181273ba90b1"),
    ("actions/setup-python","v7.1.0","6d4fd22b20465ccc0f7354476588e8df7c9ca0e0"),
    ("actions/upload-artifact","v7.0.2","cf430e030ddbb5b0abf93d22962f4752f3646cd9"),
)

# Exact fixed release-audit GET authority. The retry exception is deliberately
# narrower than urllib's general URLError or OSError hierarchy.
_DEPENDENCY_REPOS = frozenset({
    "cocoindex-io/cocoindex-code", "meta/zstd", "lz4/lz4",
    "BLAKE3-team/BLAKE3", "winfsp/winfsp", "actions/checkout",
    "actions/setup-python", "actions/upload-artifact",
})
_TOOL_REPOS = frozenset({"Kitware/CMake", "llvm/llvm-project"})
_RETRY_DELAYS = (0.5, 1.0)
_RESPONSE_CAP = 1024 * 1024
_MAX_LOGICAL_GETS = 36
_MAX_TRANSPORT_EVENTS = 252
_RUNTIME_SOURCE_PINS = (
    (http.client, "http/client.py", 61275,
     "a7cbea0d057eb87747c590e88cbf8a24e2e35ca3bc26b99b69f21c91a0f1c857"),
    (urllib.request, "urllib/request.py", 80700,
     "f22a2c1373ed9232e2feab802acbe48fb6beddd18aa64c708a6e36cadd3a2050"),
)


class ApiTransportHold(RuntimeError):
    """No complete current authoritative release report follows a transport HOLD."""


class NoApiRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        # A redirect is a response to the original request, not authority to
        # make another request or to forward a bearer header to its target.
        return None


def direct_api_opener(build=urllib.request.build_opener):
    # Suppress the default environment-derived proxy and redirect handlers.
    return build(urllib.request.ProxyHandler({}), NoApiRedirect())


def take_api_token(environment):
    # Remove the workflow's sole API credential before any child/tool work.
    token = environment.pop("GH_TOKEN", None)
    if token is not None and type(token) is not str:
        raise ApiTransportHold("API_TOKEN_SHAPE")
    return token


def version_environment(environment):
    # A detached child environment, not the live parent mapping. Refuse an
    # unexpected credential rather than inheriting or forwarding it.
    snapshot = dict(environment)
    if "GH_TOKEN" in snapshot or "GITHUB_TOKEN" in snapshot:
        raise ApiTransportHold("TOKEN_ENV")
    return snapshot


def fixed_api_role(path):
    if type(path) is not str or not path.isascii() or not 1 <= len(path) <= 512:
        raise ApiTransportHold("API_PATH")
    parts = path.split("/", 3)
    if len(parts) != 4 or parts[0] != "repos":
        raise ApiTransportHold("API_PATH")
    repo = parts[1] + "/" + parts[2]
    endpoint = parts[3]
    if repo not in _DEPENDENCY_REPOS | _TOOL_REPOS:
        raise ApiTransportHold("API_REPOSITORY")
    if endpoint == "releases/latest":
        return repo, "LATEST"
    if repo == "winfsp/winfsp" and endpoint == "releases?per_page=10":
        return repo, "DRIVER_RELEASE_LIST"
    for prefix, operation in (("git/ref/tags/", "TAG_REF"),
                              ("releases/tags/", "DRIVER_RELEASE")):
        if endpoint.startswith(prefix):
            if (operation == "TAG_REF" and repo not in _DEPENDENCY_REPOS
                    or operation == "DRIVER_RELEASE" and repo != "winfsp/winfsp"):
                raise ApiTransportHold("API_OPERATION")
            encoded = endpoint[len(prefix):]
            try:
                decoded = urllib.parse.unquote_to_bytes(encoded).decode("utf-8", "strict")
            except UnicodeError:
                raise ApiTransportHold("API_TAG") from None
            if (not 1 <= len(decoded) <= 256
                    or any(c.isspace() or ord(c) < 32 or ord(c) == 127 for c in decoded)
                    or any(p in ("", ".", "..") for p in decoded.split("/"))
                    or urllib.parse.quote(decoded, safe="") != encoded):
                raise ApiTransportHold("API_TAG")
            return repo, operation
    if (repo in _DEPENDENCY_REPOS
            and re.fullmatch(r"git/tags/[0-9a-f]{40}", endpoint)):
        return repo, "ANNOTATED_TAG"
    raise ApiTransportHold("API_OPERATION")


def retry_runtime_qualified():
    """Only enable retry for the exact primary CPython close/rethrow source."""
    # v3.15.3 urllib do_open closes its connection before re-raising a
    # getresponse exception; HTTPConnection.getresponse independently closes
    # on ConnectionError. A version string alone is not the source pin.
    prefix = Path("/opt/hostedtoolcache/Python/3.15.3/x64")
    if (sys.platform != "linux" or sys.implementation.name != "cpython"
            or tuple(sys.version_info) != (3, 15, 3, "final", 0)
            or Path(sys.base_prefix) != prefix):
        return False

    def mark(info):
        return (info.st_dev, info.st_ino, info.st_mode, info.st_nlink,
                info.st_size, info.st_mtime_ns, info.st_ctime_ns)

    try:
        for module, name, size, digest in _RUNTIME_SOURCE_PINS:
            path = prefix / "lib/python3.15" / name
            if Path(module.__file__) != path or path.resolve(strict=True) != path:
                return False
            before = path.lstat()
            if not stat.S_ISREG(before.st_mode) or before.st_size != size:
                return False
            fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
            try:
                if mark(os.fstat(fd)) != mark(before):
                    return False
                body = os.read(fd, size + 1)
                if (len(body) != size or os.read(fd, 1)
                        or os.lseek(fd, 0, os.SEEK_SET) != 0
                        or os.read(fd, size + 1) != body or os.read(fd, 1)
                        or mark(os.fstat(fd)) != mark(before)
                        or hashlib.sha256(body).hexdigest() != digest):
                    return False
            finally:
                os.close(fd)
            try:
                os.fstat(fd)
            except OSError as error:
                if error.errno != errno.EBADF:
                    return False
            else:
                return False
            if mark(path.lstat()) != mark(before):
                return False
    except (OSError, ValueError, TypeError, AttributeError):
        return False
    return True


def bounded_release_get(path, headers, end, *, open_request, clock, sleep,
                        retry_authority, observe):
    """Own one fixed public GET at a time; never replay an acquired response."""
    repo, operation = fixed_api_role(path)
    url = "https://api.github.com/" + path
    path_digest = hashlib.sha256(path.encode("ascii")).hexdigest()

    def event(attempt, kind, owner, delay=0, status=None):
        # No raw response, exception text, URL tag, token or Authorization
        # header is included in this separate bounded transport receipt.
        observe({"repository": repo, "operation": operation,
                 "path_sha256": path_digest, "attempt": attempt, "event": kind,
                 "response_owner": owner, "delay_seconds": delay,
                 "http_status": status})

    def hold(attempt, reason, owner, status=None):
        event(attempt, reason, owner, status=status)
        raise ApiTransportHold(reason)

    for attempt in range(1, len(_RETRY_DELAYS) + 2):
        remaining = end - clock()
        if not remaining > 0:
            hold(attempt, "DEADLINE_BEFORE_OPEN", "NONE_RETURNED")
        request = urllib.request.Request(url, headers=headers, method="GET")
        response = None
        try:
            response = open_request(request, timeout=min(15.0, remaining))
        except urllib.error.HTTPError as error:
            response = error
        except http.client.RemoteDisconnected as error:
            # CPython exact stock source closes the pre-response connection.
            # A subclass or a different exception (even a ConnectionResetError)
            # is not that observed disposition.
            if type(error) is not http.client.RemoteDisconnected:
                hold(attempt, "OPEN_TRANSPORT_HOLD", "UNASSESSED")
            event(attempt, "REMOTE_DISCONNECTED", "NONE_RETURNED")
            if attempt > len(_RETRY_DELAYS):
                hold(attempt, "DISCONNECT_EXHAUSTED", "NONE_RETURNED")
            delay = _RETRY_DELAYS[attempt - 1]
            if not end - clock() > delay:
                hold(attempt, "DISCONNECT_DEADLINE", "NONE_RETURNED")
            if retry_authority() is not True:
                hold(attempt, "DISCONNECT_RUNTIME_UNQUALIFIED", "NONE_RETURNED")
            if not end - clock() > delay:
                hold(attempt, "DISCONNECT_DEADLINE", "NONE_RETURNED")
            event(attempt, "RETRY_SAME_GET", "NONE_RETURNED", delay=delay)
            sleep(delay)
            continue
        except (urllib.error.URLError, http.client.HTTPException, OSError):
            hold(attempt, "OPEN_TRANSPORT_HOLD", "UNASSESSED")
        if response is None:
            hold(attempt, "RESPONSE_OWNER_MISSING", "UNASSESSED")
        # A returned response, including HTTPError, is acquired only here.
        # Neither an HTTP status nor a read/retirement fault authorizes retry.
        late = False
        try:
            with response:
                late = not end - clock() > 0
                if not late:
                    status = response.status
                    body = response.read(_RESPONSE_CAP + 1)
                    link = response.headers.get("Link", "")
        except (http.client.HTTPException, OSError, urllib.error.URLError):
            hold(attempt, "RESPONSE_OR_RETIRE_HOLD", "UNASSESSED")
        if late:
            hold(attempt, "DEADLINE_WITH_RESPONSE", "KNOWN_CLOSED")
        if not end - clock() > 0:
            hold(attempt, "DEADLINE_AFTER_RESPONSE", "KNOWN_CLOSED")
        if (type(status) is not int or not 100 <= status <= 599
                or type(body) is not bytes or type(link) is not str):
            hold(attempt, "RESPONSE_SHAPE_HOLD", "KNOWN_CLOSED")
        if len(body) > _RESPONSE_CAP:
            hold(attempt, "RESPONSE_EXTENT_HOLD", "KNOWN_CLOSED", status)
        if attempt != 1:
            event(attempt, "RESPONSE_CLOSED_AFTER_RETRY", "KNOWN_CLOSED", status=status)
        return status, body, link
    raise AssertionError("bounded GET loop")


def transport_self_test():
    """Invented deterministic GET/clock/retirement fixtures; never open a socket."""
    import io

    path = "repos/meta/zstd/git/ref/tags/v1.6.0"
    url = "https://api.github.com/" + path
    headers = {"Accept": "application/vnd.github+json", "Authorization": "Bearer FIXTURE_ONLY"}

    def need(ok):
        if ok is not True:
            raise AssertionError("fixed release transport fixture")

    class Response:
        def __init__(self, *, status=200, body=b"{}", read_error=False,
                     close_error=False, read_advance=0):
            self.status = status
            self.body = body
            self.headers = {}
            self.read_error = read_error
            self.close_error = close_error
            self.read_advance = read_advance
            self.entered = 0
            self.reads = 0
            self.closed = 0
            self.state = None

        def __enter__(self):
            self.entered += 1
            return self

        def read(self, size):
            need(size == _RESPONSE_CAP + 1 and self.entered == 1 and self.closed == 0)
            self.reads += 1
            self.state["now"] += self.read_advance
            if self.read_error:
                raise http.client.RemoteDisconnected("invented acquired-read fault")
            return self.body

        def __exit__(self, *_args):
            if self.close_error:
                raise OSError("invented close unknown")
            self.closed += 1

    class SubDisconnect(http.client.RemoteDisconnected):
        pass

    def fake(items, *, path_value=path, end=180.0, qualified=True,
             sleep_extra=0.0, open_advance=0.0, authority_advance=0.0,
             record_fail=False, sleep_fail=False):
        state = {"now": 0.0, "calls": [], "sleeps": [], "events": [], "authority": 0}
        queue = list(items)

        def opened(request, timeout):
            need(request.full_url == url and request.get_method() == "GET"
                 and request.data is None and request.get_header("Authorization") == "Bearer FIXTURE_ONLY")
            need(0 < timeout <= 15.0 and bool(queue))
            state["calls"].append((request.full_url, timeout))
            state["now"] += open_advance
            entry = queue.pop(0)
            if isinstance(entry, BaseException):
                raise entry
            if isinstance(entry, Response):
                entry.state = state
            return entry

        def waited(delay):
            state["sleeps"].append(delay)
            if sleep_fail:
                raise OSError("invented sleep failure")
            state["now"] += delay + sleep_extra

        def authority():
            state["authority"] += 1
            state["now"] += authority_advance
            return qualified

        def observed(row):
            need(type(row) is dict and "FIXTURE_ONLY" not in json.dumps(row))
            if record_fail:
                raise OSError("invented receipt write failure")
            state["events"].append(row)

        try:
            state["result"] = bounded_release_get(path_value, headers, end,
                open_request=opened, clock=lambda: state["now"], sleep=waited,
                retry_authority=authority, observe=observed)
            state["hold"] = None
        except ApiTransportHold as error:
            state["hold"] = str(error)
        except OSError:
            state["hold"] = "FIXTURE_OPERATION_HOLD"
        state["remaining"] = len(queue)
        return state

    def disconnect():
        return http.client.RemoteDisconnected("invented pre-response close")

    def labels(state):
        return [row["event"] for row in state["events"]]

    def check_calls(state, number, delays=(), auth=0):
        need(len(state["calls"]) == number and state["sleeps"] == list(delays)
             and state["authority"] == auth
             and all(x[0] == url for x in state["calls"]))

    positive = 0
    refused = 0
    r = Response()
    state = fake([r])
    check_calls(state, 1)
    need(state["result"] == (200, b"{}", "") and state["hold"] is None
         and (r.entered, r.reads, r.closed) == (1, 1, 1) and not labels(state))
    positive += 1
    r = Response()
    state = fake([disconnect(), r])
    check_calls(state, 2, (0.5,), 1)
    need(state["result"] == (200, b"{}", "") and r.closed == 1
         and labels(state) == ["REMOTE_DISCONNECTED", "RETRY_SAME_GET", "RESPONSE_CLOSED_AFTER_RETRY"])
    positive += 1
    r = Response()
    state = fake([disconnect(), disconnect(), r])
    check_calls(state, 3, (0.5, 1.0), 2)
    need(state["result"] == (200, b"{}", "") and r.closed == 1
         and labels(state) == ["REMOTE_DISCONNECTED", "RETRY_SAME_GET",
                                "REMOTE_DISCONNECTED", "RETRY_SAME_GET",
                                "RESPONSE_CLOSED_AFTER_RETRY"])
    positive += 1
    for status in (302, 403, 429):
        fp = io.BytesIO(b"{}")
        response = urllib.error.HTTPError(url, status, "fixture", {}, fp)
        state = fake([response])
        check_calls(state, 1)
        need(state["result"] == (status, b"{}", "") and fp.closed and not labels(state))
        positive += 1

    state = fake([disconnect(), disconnect(), disconnect(), Response()])
    check_calls(state, 3, (0.5, 1.0), 2)
    need(state["hold"] == "DISCONNECT_EXHAUSTED" and state["remaining"] == 1
         and labels(state) == ["REMOTE_DISCONNECTED", "RETRY_SAME_GET",
                               "REMOTE_DISCONNECTED", "RETRY_SAME_GET",
                               "REMOTE_DISCONNECTED", "DISCONNECT_EXHAUSTED"])
    refused += 1
    state = fake([disconnect(), Response()], qualified=False)
    check_calls(state, 1, auth=1)
    need(state["hold"] == "DISCONNECT_RUNTIME_UNQUALIFIED" and state["remaining"] == 1)
    refused += 1
    state = fake([Response()], end=0)
    check_calls(state, 0)
    need(state["hold"] == "DEADLINE_BEFORE_OPEN" and state["remaining"] == 1)
    refused += 1
    state = fake([disconnect(), Response()], end=0.5)
    check_calls(state, 1)
    need(state["hold"] == "DISCONNECT_DEADLINE" and state["remaining"] == 1)
    refused += 1
    state = fake([disconnect(), Response()], end=2, authority_advance=1.6)
    check_calls(state, 1, auth=1)
    need(state["hold"] == "DISCONNECT_DEADLINE" and state["remaining"] == 1)
    refused += 1
    state = fake([disconnect(), Response()], end=2, sleep_extra=3)
    check_calls(state, 1, (0.5,), 1)
    need(state["hold"] == "DEADLINE_BEFORE_OPEN" and state["remaining"] == 1)
    refused += 1
    for error in (urllib.error.URLError(disconnect()), TimeoutError("fixture"),
                  ConnectionResetError("fixture"), SubDisconnect("fixture"),
                  http.client.BadStatusLine("fixture")):
        state = fake([error, Response()])
        check_calls(state, 1)
        need(state["hold"] == "OPEN_TRANSPORT_HOLD" and state["remaining"] == 1
             and labels(state) == ["OPEN_TRANSPORT_HOLD"])
        refused += 1
    for mode in ("read", "close"):
        r = Response(read_error=mode == "read", close_error=mode == "close")
        state = fake([r, Response()])
        check_calls(state, 1)
        need(state["hold"] == "RESPONSE_OR_RETIRE_HOLD" and state["remaining"] == 1
             and state["events"][-1]["response_owner"] == "UNASSESSED")
        refused += 1
    r = Response()
    state = fake([r, Response()], end=1, open_advance=2)
    check_calls(state, 1)
    need(state["hold"] == "DEADLINE_WITH_RESPONSE" and r.closed == 1 and r.reads == 0
         and state["events"][-1]["response_owner"] == "KNOWN_CLOSED")
    refused += 1
    r = Response(read_advance=2)
    state = fake([r, Response()], end=1)
    check_calls(state, 1)
    need(state["hold"] == "DEADLINE_AFTER_RESPONSE" and r.closed == 1
         and state["events"][-1]["response_owner"] == "KNOWN_CLOSED")
    refused += 1
    for response, reason in ((Response(status=True), "RESPONSE_SHAPE_HOLD"),
                             (Response(body=b"x" * (_RESPONSE_CAP + 1)), "RESPONSE_EXTENT_HOLD")):
        state = fake([response, Response()])
        check_calls(state, 1)
        need(state["hold"] == reason and response.closed == 1 and state["remaining"] == 1)
        refused += 1
    state = fake([disconnect(), Response()], record_fail=True)
    check_calls(state, 1)
    need(state["hold"] == "FIXTURE_OPERATION_HOLD" and state["remaining"] == 1)
    refused += 1
    state = fake([disconnect(), Response()], sleep_fail=True)
    check_calls(state, 1, (0.5,), 1)
    need(state["hold"] == "FIXTURE_OPERATION_HOLD" and state["remaining"] == 1)
    refused += 1
    for bad in ("repositories/123/releases/latest", "https://else.invalid/",
                "repos/unreviewed/repo/releases/latest",
                "repos/Kitware/CMake/git/ref/tags/v1",
                "repos/meta/zstd/releases?per_page=10",
                "repos/meta/zstd/git/tags/" + "g" * 40,
                "repos/meta/zstd/git/ref/tags/v1%0A",
                "repos/meta/zstd/git/ref/tags/foo%2fbar",
                "repos/meta/zstd/git/ref/tags/a%2F..%2Fb",
                "repos/meta/zstd/git/ref/tags/v1?redirect=1",
                "repos/meta/zstd/git/ref/tags/"):
        state = fake([Response()], path_value=bad)
        check_calls(state, 0)
        need(state["hold"] in ("API_PATH", "API_REPOSITORY", "API_OPERATION", "API_TAG")
             and state["remaining"] == 1)
        refused += 1
    handler = NoApiRedirect()
    req = urllib.request.Request(url)
    need(handler.redirect_request(req, None, 302, "fixture", {},
                                  "https://else.invalid/") is None)
    # Exercise stdlib redirect dispatcher without an opener or network. A
    # non-null redirect would need parent.open, which is deliberately absent.
    need(handler.http_error_302(req, None, 302, "fixture",
                                {"location": "https://else.invalid/"}) is None)
    refused += 1
    r = Response()
    state = fake([disconnect(), r], end=1.5)
    check_calls(state, 2, (0.5,), 1)
    need(state["result"] == (200, b"{}", "") and state["calls"][0][1] == 1.5
         and state["calls"][1][1] == 1.0)
    positive += 1
    # No actual opener, socket, token or child. The exact explicit instances
    # suppress build_opener's default proxy and redirect handlers.
    sentinel = object()

    def build(proxy, redirect):
        need(type(proxy) is urllib.request.ProxyHandler and proxy.proxies == {}
             and type(redirect) is NoApiRedirect)
        return sentinel

    need(direct_api_opener(build) is sentinel)
    positive += 1
    environment = {"GH_TOKEN": "FIXTURE_ONLY", "PATH": "fixture"}
    token = take_api_token(environment)
    child = version_environment(environment)
    need(token == "FIXTURE_ONLY" and environment == {"PATH": "fixture"}
         and child == environment and child is not environment)
    environment["UNRELATED"] = "later"
    need(child == {"PATH": "fixture"})
    positive += 1
    environment = {"PATH": "fixture"}
    need(take_api_token(environment) is None and version_environment(environment) == environment)
    positive += 1
    for name in ("GH_TOKEN", "GITHUB_TOKEN"):
        try:
            version_environment({"PATH": "fixture", name: "FIXTURE_ONLY"})
            raise AssertionError("child credential not refused")
        except ApiTransportHold as error:
            need(str(error) == "TOKEN_ENV")
        refused += 1
    environment = {"GH_TOKEN": object(), "PATH": "fixture"}
    try:
        take_api_token(environment)
        raise AssertionError("non-string fixture credential not refused")
    except ApiTransportHold as error:
        need(str(error) == "API_TOKEN_SHAPE" and environment == {"PATH": "fixture"})
    refused += 1
    need((positive, refused) == (10, 34))
    print("FLITZ_DEPENDENCY_AUDIT_TRANSPORT_FIXTURE PASS positive=10 refused=34 "
          "max_attempts=3 same_get=YES redirect=NO proxy=NO child_token=NO "
          "actualHTTP=NO actualToken=NO actualChild=NO")


class Capture:
    def __init__(self,root,token):
        self.root=root;self.receipts=[];self.end=time.monotonic()+180
        self.token=token
        self.logical_gets=0
        self.transport_events=0
        if (_DEPENDENCY_REPOS != frozenset(row[0] for row in PINS)
                or len(PINS) != len(_DEPENDENCY_REPOS)):
            raise ApiTransportHold("API_ROSTER")
        self.opener=direct_api_opener()

    def record_transport(self,row):
        if self.transport_events >= _MAX_TRANSPORT_EVENTS:
            raise ApiTransportHold("TRANSPORT_RECEIPT_CAP")
        self.transport_events+=1
        target=self.root/("transport-"+str(self.transport_events)+".json")
        # A fresh bounded receipt is closed before a possible next attempt.
        # Any write/close error propagates and stops this entire audit.
        with target.open("x",encoding="utf-8") as stream:
            stream.write(json.dumps({"logical_get":self.logical_gets,**row},
                                    sort_keys=True,separators=(",",":"))+"\n")

    def api(self,path):
        if self.logical_gets >= _MAX_LOGICAL_GETS:
            raise ApiTransportHold("API_CALL_BUDGET")
        fixed_api_role(path)
        self.logical_gets+=1
        url="https://api.github.com/"+path
        headers={"Accept":"application/vnd.github+json","X-GitHub-Api-Version":"2022-11-28",
                 "User-Agent":"FlitzFS-hosted-dependency-audit"}
        if self.token:
            headers["Authorization"]="Bearer "+self.token
        status,body,link=bounded_release_get(path,headers,self.end,
            open_request=self.opener.open,clock=time.monotonic,sleep=time.sleep,
            retry_authority=retry_runtime_qualified,observe=self.record_transport)
        name="api-"+str(len(self.receipts)+1)+".json"
        (self.root/name).write_bytes(body)
        self.receipts.append(dict(url=url,status=status,native_file=name,
            sha256=hashlib.sha256(body).hexdigest(),
            captured_utc=datetime.datetime.now(datetime.timezone.utc).isoformat()))
        (self.root/"receipts.json").write_text(json.dumps(self.receipts,indent=2)+"\n",encoding="utf-8")
        return status,json.loads(body),link
    def tag(self,repo,tag):
        path="repos/"+repo+"/git/ref/tags/"+urllib.parse.quote(tag,safe="")
        for _ in range(3):
            status,value,_=self.api(path)
            if status!=200:
                return None
            item=value["object"]
            if item["type"]=="commit":
                return item["sha"]
            if item["type"]!="tag":
                return None
            path="repos/"+repo+"/git/tags/"+item["sha"]
        raise RuntimeError("annotated tag depth budget")

def command_version(command):
    path=shutil.which(command)
    if not path:
        return None
    result=subprocess.run([path,"--version"],capture_output=True,text=True,timeout=5,check=True,
                          env=version_environment(os.environ))
    return result.stdout[:4096].splitlines()[:3]

def main():
    parser=argparse.ArgumentParser()
    choice=parser.add_mutually_exclusive_group(required=True)
    choice.add_argument("--output",type=Path)
    choice.add_argument("--transport-self-test",action="store_true")
    args=parser.parse_args()
    if args.transport_self_test:
        if "GH_TOKEN" in os.environ or "GITHUB_TOKEN" in os.environ:
            raise ApiTransportHold("FIXTURE_TOKEN_PRESENT")
        transport_self_test()
        return
    token=take_api_token(os.environ)
    root=args.output.resolve()
    temporary=Path(os.environ["RUNNER_TEMP"]).resolve()
    if not root.is_relative_to(temporary) or root==temporary or shutil.disk_usage(temporary).free<4*1024**3:
        raise RuntimeError("fresh bounded hosted output/headroom required")
    root.mkdir(exist_ok=False)
    capture=Capture(root,token);token=None;rows=[]
    for repo,declared,pin in PINS:
        status,value,_=capture.api("repos/"+repo+"/releases/latest")
        if status!=200 or value.get("prerelease") or value.get("draft"):
            raise RuntimeError("official stable release unavailable: "+repo)
        if repo=="winfsp/winfsp":
            recipe=json.loads((Path(__file__).resolve().parents[1]/"winfsp-sdk-lock.json").read_text(encoding="utf-8"))
            declared=recipe["tag"];pin=recipe["source_commit"]
            stable=value["tag_name"]
            selected_status,selected,_=capture.api("repos/"+repo+"/releases/tags/"+urllib.parse.quote(declared,safe=""))
            newest_status,releases,_=capture.api("repos/"+repo+"/releases?per_page=10")
            if selected_status!=200 or newest_status!=200 or selected.get("draft") or not isinstance(releases,list):
                raise RuntimeError("source-bound security-fix driver candidate unavailable")
            eligible=[release for release in releases if not release.get("draft")]
            if not eligible:
                raise RuntimeError("driver release inventory is empty")
            newest=max(eligible,key=lambda release:release["published_at"])
            resolved=capture.tag(repo,declared)
            asset=next((a for a in selected["assets"] if a["browser_download_url"]==recipe["url"]),None)
            if recipe["repository"]!=repo or asset is None or asset["size"]!=recipe["bytes"] or asset.get("digest")!="sha256:"+recipe["sha256"]:
                raise RuntimeError("driver package differs from official source-bound asset")
            if selected["prerelease"]!=recipe["prerelease"]:
                raise RuntimeError("driver release channel differs from declared candidate")
            rows.append(dict(repository=repo,declared_tag=declared,declared_commit=pin,
                latest_stable=stable,latest_available=newest["tag_name"],latest_commit=resolved,
                current=declared==newest["tag_name"] and pin==resolved,
                selected_prerelease=selected["prerelease"],release_url=selected["html_url"],
                published_at=selected["published_at"],policy=recipe["policy"],
                official_asset=dict(url=recipe["url"],bytes=recipe["bytes"],sha256=recipe["sha256"]),
                release_inventory=[dict(tag=r["tag_name"],prerelease=r["prerelease"],published=r["published_at"])
                                   for r in eligible]))
            continue
        tag=value["tag_name"];resolved=capture.tag(repo,tag)
        rows.append(dict(repository=repo,declared_tag=declared,latest_stable=tag,
            declared_commit=pin,latest_commit=resolved,
            current=tag==declared and (pin is None or pin==resolved),
            release_url=value["html_url"],published_at=value["published_at"]))
        if repo=="cocoindex-io/cocoindex-code":
            asset=next((a for a in value["assets"] if a["browser_download_url"]==WHEEL_URL),None)
            if asset is None or asset["size"]!=WHEEL_BYTES or asset.get("digest")!="sha256:"+WHEEL_SHA:
                raise RuntimeError("semantic provider wheel differs from official latest release identity")
            rows[-1]["official_wheel"]=dict(url=WHEEL_URL,bytes=asset["size"],sha256=WHEEL_SHA)
    tools={}
    for repo in ("Kitware/CMake","llvm/llvm-project"):
        status,value,_=capture.api("repos/"+repo+"/releases/latest")
        if status!=200 or value.get("prerelease") or value.get("draft"):
            raise RuntimeError(f"official stable build-tool release unavailable for {repo}")
        release_tag=value["tag_name"]
        tools[repo]=dict(latest_stable=release_tag,release_url=value["html_url"])
        tool="cmake" if repo=="Kitware/CMake" else "llvm"
        for (kind,platform),artifact in ARTIFACTS.items():
            if kind!=tool:
                continue
            artifact_version,url,size,digest=artifact
            asset=next((a for a in value["assets"] if a["browser_download_url"]==url),None)
            if asset is None or asset["size"]!=size or asset.get("digest")!="sha256:"+digest:
                raise RuntimeError(f"{repo} {platform} artifact pin {artifact_version} "
                                   f"differs from official release {release_tag}")
            if release_tag not in ("v"+artifact_version,"llvmorg-"+artifact_version):
                raise RuntimeError(f"{repo} {platform} staged version {artifact_version} "
                                   f"differs from official release {release_tag}")
    # No further API calls; release the local reference before tool children.
    capture.token=None
    report=dict(experimental=True,commit=os.environ["GITHUB_SHA"],
        scope="Known native dependency pins and Actions; installed-tool inventory. Dependabot is checked separately in authenticated GitHub Security UI.",
        dependencies=rows,build_tool_releases=tools,
        installed=dict(python=sys.version,cmake=command_version("cmake"),ctest=command_version("ctest"),clang=command_version("clang++")),
        declared_tool_work_remaining=dict(reviewed_research_python="3.13",
            note="Research-provider lock/runtime freshness and broader portability qualification remain open"),
        dependabot=dict(scope="Not queried by this workflow; authenticated GitHub Security UI is authoritative"),
        transport_receipt_count=capture.transport_events,native_api_receipts=capture.receipts)
    (root/"audit.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    print(json.dumps(dict(commit=report["commit"],pins_current=all(x["current"] for x in rows),
        build_tools=tools,installed=report["installed"],transport_receipt_count=capture.transport_events,
        outdated_pins=[dict(repository=row["repository"],declared_tag=row["declared_tag"],
            latest_available=row.get("latest_available",row["latest_stable"]),
            declared_commit=row["declared_commit"],latest_commit=row["latest_commit"])
            for row in rows if not row["current"]])))
    if not all(row["current"] for row in rows):
        raise RuntimeError("Dependency/action pin is behind its declared current-release policy or tag identity differs")
if __name__=="__main__":
    try:
        main()
    except ApiTransportHold as error:
        print("FLITZ_DEPENDENCY_AUDIT_TRANSPORT HOLD reason="+str(error)+" complete_metadata=UNESTABLISHED")
        raise SystemExit(78) from None
