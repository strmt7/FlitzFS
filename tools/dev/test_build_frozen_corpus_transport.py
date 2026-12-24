#!/usr/bin/env python3
"""Offline controls for the explicitly authenticated frozen-corpus publisher."""

import base64
from contextlib import redirect_stderr, redirect_stdout
from email.message import Message
import hashlib
from http.client import IncompleteRead
import io
import json
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import MagicMock, patch
from urllib.error import HTTPError, URLError

import build_frozen_corpus as corpus


TOKEN = "fixture_only_not_a_credential"
PAYLOAD = bytes(range(251)) + b"\x00\xff"
REPOSITORY = "Kitware/CMake"
REF = "44125a9e977c834f06ac1e5fe8db55355261ef87"
PATH = "Modules/fixture.cmake"
PUBLISHERS = {REPOSITORY}
URL = f"https://github.com/{REPOSITORY}/blob/{REF}/{PATH}"
API_URL = f"https://api.github.com/repos/{REPOSITORY}/contents/{PATH}?ref={REF}"


def digest(data):
    return hashlib.sha256(data).hexdigest()


def blob(data):
    return hashlib.sha1(f"blob {len(data)}\0".encode("ascii") + data,
                        usedforsecurity=False).hexdigest()


def record(data=PAYLOAD):
    return dict(url=URL, bytes=len(data), git_blob=blob(data), sha256=digest(data))


ROLE = (REPOSITORY, REF, PATH, blob(PAYLOAD), digest(PAYLOAD), len(PAYLOAD))


def response_row(data=PAYLOAD):
    encoded = base64.b64encode(data).decode("ascii")
    return dict(type="file", path=PATH, name="fixture.cmake", sha=blob(data),
                size=len(data), encoding="base64",
                content="\n".join(encoded[i:i + 60] for i in range(0, len(encoded), 60)) + "\n",
                download_url="https://example.invalid/never-follow")


def response_bytes(row=None):
    if row is None:
        row = response_row()
    return json.dumps(row, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def response(data=None):
    if data is None:
        data = response_bytes()
    item = MagicMock()
    item.__enter__.return_value = item
    item.status = 200
    item.geturl.return_value = API_URL
    item.headers = Message()
    item.headers["Content-Type"] = "application/json; charset=utf-8"
    item.read.return_value = data
    return item


class FrozenContentsTransport(unittest.TestCase):
    def setUp(self):
        # Even a regression in the new code must not send a real request.
        self.raw = self.enterContext(patch.object(corpus, "urlopen", side_effect=AssertionError("network")))
        self.factory = self.enterContext(patch.object(corpus, "build_opener",
                                                      side_effect=AssertionError("network")))
        self.proxies = self.enterContext(patch.object(corpus, "getproxies", return_value={}))

    def test_exact_pinned_manifests_and_closed_request_roster(self):
        expected = {"cmake": (20, 988832), "go": (8, 327272),
                    "postgresql": (8, 942355), "sqlite": (9, 1015807)}
        complete = set()
        for name, count in expected.items():
            raw, published = corpus.manifest_for(name)
            fs, admitted = corpus.manifest_for(name, contents=True)
            self.assertEqual(fs, raw)
            self.assertEqual(admitted, published)
            reader, remaining = corpus.authenticated_publisher(name, fs, admitted, TOKEN)
            self.assertEqual((len(remaining), sum(role[-1] for role in remaining)), count)
            self.assertTrue(complete.isdisjoint(remaining))
            complete.update(remaining)
            records = [fs["records"][key] for key in fs["fixtures"]["revisions-ordered"]["files"]
                       if "git_blob" in fs["records"][key]]
            with patch.object(corpus, "contents_bytes", return_value=b"inert") as publisher:
                for row in records:
                    self.assertEqual(reader(row, admitted, row["bytes"]), b"inert")
                self.assertEqual(publisher.call_count, count[0])
                self.assertFalse(remaining)
                with self.assertRaisesRegex(ValueError, "already requested"):
                    reader(records[0], admitted, records[0]["bytes"])
                self.assertEqual(publisher.call_count, count[0])
        self.assertEqual((len(complete), sum(role[-1] for role in complete)), (45, 3274266))
        self.raw.assert_not_called()
        self.factory.assert_not_called()

    def test_exact_windows_and_git_manifest_renderings(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            dest = root / "docs" / "evidence"
            dest.mkdir(parents=True)
            for name, (leaf, _, _) in corpus.CORPORA.items():
                source = corpus.ROOT / "docs" / "evidence" / leaf
                # Independently derive exact uniform CRLF from actual local
                # source while refusing a mixed or noncanonical rendering.
                data = source.read_bytes().replace(b"\r\n", b"\n")
                self.assertNotIn(b"\r", data)
                expected, _ = corpus.manifest_for(name, contents=True)
                target = dest / leaf
                with patch.object(corpus, "ROOT", root):
                    for body in (data, data.replace(b"\n", b"\r\n")):
                        target.write_bytes(body)
                        self.assertEqual(corpus.manifest_for(name, contents=True)[0], expected)
                    for bad in (data + b" ", data.replace(b"\n", b"\r\n", 1),
                                data[:-1], data.replace(b'"schema"', b'"altered"', 1)):
                        target.write_bytes(bad)
                        with self.assertRaisesRegex(ValueError, "manifest identity"):
                            corpus.manifest_for(name, contents=True)

    def test_request_and_response_identity(self):
        self.assertEqual(corpus.contents_role(record(), PUBLISHERS, len(PAYLOAD)), ROLE)
        item = response()
        opener = MagicMock()
        opener.open.return_value = item
        self.factory.side_effect = None
        self.factory.return_value = opener
        self.assertEqual(corpus.contents_bytes(ROLE, TOKEN), PAYLOAD)
        self.factory.assert_called_once()
        handlers = self.factory.call_args.args
        self.assertEqual(len(handlers), 2)
        self.assertEqual(handlers[0].proxies, {})
        self.assertIsInstance(handlers[1], corpus.NoPublisherRedirect)
        for status in (301, 302, 303, 307, 308):
            self.assertIsNone(handlers[1].redirect_request(None, None, status, "", {},
                                                           "https://example.invalid"))
        opener.open.assert_called_once()
        request = opener.open.call_args.args[0]
        self.assertEqual(request.full_url, API_URL)
        self.assertEqual(request.get_method(), "GET")
        headers = dict((key.lower(), value) for key, value in request.header_items())
        self.assertEqual(headers, {"accept": "application/vnd.github+json",
                                   "authorization": "Bearer " + TOKEN,
                                   "x-github-api-version": "2026-03-10",
                                   "user-agent": "FlitzFS-frozen-corpus/1",
                                   "accept-encoding": "identity"})
        self.assertEqual(opener.open.call_args.kwargs, {"timeout": 15})
        encoded = 4 * ((len(PAYLOAD) + 2) // 3)
        item.read.assert_called_once_with(encoded + encoded // 2 + 65536 + 1)
        self.raw.assert_not_called()

    def test_configured_proxy_holds_before_any_request(self):
        for value in ({"http": "http://example.invalid:8080"},
                      {"https": "http://example.invalid:8080"},
                      {"all": "socks5://example.invalid:1080"},
                      {"https": "http://example.invalid:8080", "no": "api.github.com"},
                      {"all": "http://example.invalid:8080", "no": "*"},
                      ["invalid proxy configuration"]):
            self.proxies.return_value = value
            with self.subTest(value=value), self.assertRaisesRegex(ValueError, "configured proxy"):
                corpus.contents_bytes(ROLE, TOKEN)
            self.factory.assert_not_called()
            self.raw.assert_not_called()
        self.assertEqual(self.proxies.call_count, 6)

    def test_no_retry_redirect_or_raw_fallback(self):
        self.factory.side_effect = None
        opener = MagicMock()
        self.factory.return_value = opener
        for status in (301, 302, 307, 401, 403, 404, 429, 500):
            with self.subTest(status=status):
                opener.reset_mock()
                # Both the exception message and body are untrusted; only the
                # numeric status may leave the authentication step.
                opener.open.side_effect = HTTPError(API_URL, status, TOKEN, {},
                                                    io.BytesIO(TOKEN.encode("ascii")))
                with self.assertRaisesRegex(ValueError, f"publisher HTTP {status}$") as error:
                    corpus.contents_bytes(ROLE, TOKEN)
                self.assertNotIn(TOKEN, str(error.exception))
                opener.open.assert_called_once()
        for failure in (URLError(TOKEN), TimeoutError(TOKEN), IncompleteRead(b"partial")):
            opener.reset_mock()
            opener.open.side_effect = failure
            with self.assertRaisesRegex(ValueError, "publisher transport failed$") as caught:
                corpus.contents_bytes(ROLE, TOKEN)
            self.assertNotIn(TOKEN, str(caught.exception))
            opener.open.assert_called_once()
        self.raw.assert_not_called()

    def test_refuse_wrong_response_before_body_or_over_budget(self):
        self.factory.side_effect = None
        opener = MagicMock()
        self.factory.return_value = opener
        for change in ("url", "status", "media", "encoding"):
            item = response()
            if change == "url":
                item.geturl.return_value = "https://example.invalid"
            elif change == "status":
                item.status = 206
            elif change == "media":
                item.headers.replace_header("Content-Type", "text/plain")
            else:
                item.headers["Content-Encoding"] = "gzip"
            opener.reset_mock()
            opener.open.return_value = item
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "unexpected GitHub"):
                corpus.contents_bytes(ROLE, TOKEN)
            opener.open.assert_called_once()
            item.read.assert_not_called()
        size = 4 * ((len(PAYLOAD) + 2) // 3)
        for data in (b"", b"x" * (size + size // 2 + 65536 + 1)):
            opener.reset_mock()
            opener.open.return_value = response(data)
            with self.assertRaisesRegex(ValueError, "response exceeds its budget"):
                corpus.contents_bytes(ROLE, TOKEN)
            opener.open.assert_called_once()
        self.raw.assert_not_called()

    def test_strict_json_and_canonical_base64(self):
        row = response_row()
        for text in (row["content"], row["content"].rstrip("\n"),
                     base64.b64encode(PAYLOAD).decode("ascii")):
            self.assertEqual(corpus.contents_payload(response_bytes(dict(row, content=text)), ROLE),
                             PAYLOAD)
        bad_rows = [
            [], None, dict(row, type="symlink"), dict(row, path="Modules/other.cmake"),
            dict(row, name="other.cmake"), dict(row, sha="0" * 40), dict(row, size=True),
            dict(row, size=str(len(PAYLOAD))), dict(row, size=len(PAYLOAD) + 1),
            dict(row, encoding="none"), dict(row, target=PATH),
            dict(row, submodule_git_url="https://example.invalid"), dict(row, content=17),
            dict(row, content=row["content"].replace("\n", "\r\n")),
            dict(row, content=row["content"].replace("\n", "\n\n", 1)),
            dict(row, content=row["content"].replace("\n", "\t", 1)),
            dict(row, content=row["content"][:-4]), dict(row, content="!" + row["content"][1:]),
            dict(row, content="A" * 100000), dict(row, content="é" + row["content"][1:]),
            dict(row, content=base64.b64encode(b"x" * len(PAYLOAD)).decode("ascii")),
        ]
        for n, bad in enumerate(bad_rows):
            raw = b"null" if bad is None else response_bytes(bad)
            with self.subTest(case=n), self.assertRaises(ValueError):
                corpus.contents_payload(raw, ROLE)
        complete = response_bytes(row)
        for extra in (b'{"size":0,' + complete[1:], b'{"a":NaN,' + complete[1:],
                      b'{"a":1e9999,' + complete[1:], complete + b" []",
                      b"\xff", b"[" * 1100 + b"]" * 1100):
            with self.assertRaisesRegex(ValueError, "invalid strict publisher JSON"):
                corpus.contents_payload(extra, ROLE)
        # Python can parse a valid deeply nested list; the explicit bounded
        # publisher profile must refuse it before the decoder. Strings with
        # escaped quotes/backslashes and bracket characters do not add depth.
        edge = b"[" * 64 + b"0" + b"]" * 64
        with patch.object(corpus.json, "loads", wraps=json.loads) as decoder:
            nested = corpus.strict_json(edge)
            decoder.assert_called_once()
        for _ in range(64):
            self.assertIsInstance(nested, list)
            self.assertEqual(len(nested), 1)
            nested = nested[0]
        self.assertEqual(nested, 0)
        with patch.object(corpus.json, "loads", side_effect=AssertionError("decoder entered")):
            with self.assertRaisesRegex(ValueError, "invalid strict publisher JSON"):
                corpus.strict_json(b"[" * 65 + b"0" + b"]" * 65)
        quoted = {"text": ('a"\\[{]}\\\"' * 100)}
        self.assertEqual(corpus.strict_json(json.dumps(quoted).encode("utf-8")), quoted)
        # Nonzero unused final pad bits are rejected even if a decoder would
        # produce the exact same one-byte payload.
        single = b"f"
        one_role = (REPOSITORY, REF, PATH, blob(single), digest(single), len(single))
        with self.assertRaisesRegex(ValueError, "noncanonical"):
            corpus.contents_payload(response_bytes(dict(response_row(single), content="Zh==")), one_role)

    def test_refuse_unadmitted_roles_tokens_and_layouts(self):
        current, published = corpus.manifest_for("cmake", contents=True)
        for token in ("", None, "a\nInjected: bad", "a\r", "x" * 2049, "a b"):
            with self.assertRaisesRegex(ValueError, "dedicated token"):
                corpus.authenticated_publisher("cmake", current, published, token)
        reader, remaining = corpus.authenticated_publisher("cmake", current, published, TOKEN)
        before = set(remaining)
        for override in (dict(url=URL), dict(url=URL.replace(REF, "0" * 40)),
                         dict(url=URL.replace("github.com", "example.invalid")),
                         dict(url=URL.replace(PATH, "Modules/../fixture.cmake")),
                         dict(url=URL.replace(PATH, "Modules/a%2Fb")),
                         dict(url=12), dict(bytes=True), dict(sha256=17), dict(git_blob=17)):
            mutated = dict(record(), **override)
            with self.assertRaises(ValueError):
                reader(mutated, published, mutated["bytes"])
        with self.assertRaisesRegex(ValueError, "roster scope"):
            reader(record(), {"sqlite/sqlite"}, len(PAYLOAD))
        self.assertEqual(remaining, before)
        self.factory.assert_not_called()
        self.raw.assert_not_called()
        with tempfile.TemporaryDirectory() as work:
            for layout, extra in (("revision-cohorts", []), ("revisions-expanded", []),
                                  ("revisions-ordered", ["--with-corpus", "go"])):
                dest = Path(work) / "not-produced"
                arg = ["build", "cmake", layout, str(dest), "--publisher-transport", "github-contents",
                       *extra]
                with patch("sys.argv", arg), redirect_stderr(io.StringIO()) as err:
                    with self.assertRaises(SystemExit) as exc:
                        corpus.main()
                self.assertEqual(exc.exception.code, 1)
                self.assertIn("requires one revisions-ordered fixture", err.getvalue())
                self.assertFalse(dest.exists())

    def test_raw_default_unchanged_and_fixture_final_identity(self):
        raw = MagicMock()
        raw.__enter__.return_value = raw
        raw.status = 200
        raw.geturl.return_value = f"https://raw.githubusercontent.com/{REPOSITORY}/{REF}/{PATH}"
        raw.read.return_value = PAYLOAD
        self.raw.side_effect = None
        self.raw.return_value = raw
        path = "inert/path"
        encoded = (b"FLSTREE1" + struct.pack("<I", 1) + struct.pack("<II", len(path), len(PAYLOAD))
                   + path.encode("ascii") + PAYLOAD)
        fixture = {"schema": 1, "records": {path: record()},
                   "fixtures": {"revisions-ordered": {"files": [path], "fixture_bytes": len(encoded),
                                                      "fixture_sha256": digest(encoded)}}}
        self.assertEqual(corpus.encode_fixture(fixture, "revisions-ordered", PUBLISHERS),
                         (encoded, digest(encoded)))
        self.raw.assert_called_once_with(raw.geturl.return_value, timeout=15)
        raw.read.assert_called_once_with(len(PAYLOAD) + 1)
        self.factory.assert_not_called()
        with patch.object(corpus, "contents_bytes", return_value=PAYLOAD) as transport:
            callback = lambda row, published, size: transport(corpus.contents_role(row, published, size), TOKEN)
            self.assertEqual(corpus.encode_fixture(fixture, "revisions-ordered", PUBLISHERS, callback),
                             (encoded, digest(encoded)))
            transport.assert_called_once_with(ROLE, TOKEN)
        with patch.object(corpus, "manifest_for", return_value=(fixture, PUBLISHERS)), tempfile.TemporaryDirectory() as work:
            target = Path(work) / "raw.flstree"
            with patch("sys.argv", ["build", "cmake", "revisions-ordered", str(target)]), redirect_stdout(io.StringIO()):
                corpus.main()
            self.assertEqual(target.read_bytes(), encoded)
        self.factory.assert_not_called()


if __name__ == "__main__":
    unittest.main()
