#!/usr/bin/env python3
"""Rebuild a named benchmark corpus from its exact publisher and fixture records."""

import argparse
import base64
import binascii
from functools import cache
import hashlib
from http.client import HTTPException
import json
import math
import os
from pathlib import Path
import re
import struct
from urllib.error import HTTPError, URLError
from urllib.request import HTTPRedirectHandler, ProxyHandler, Request, build_opener, getproxies, urlopen

ROOT = Path(__file__).resolve().parents[2]
CORPORA = {
    "cmake": ("cloud-cmake-held-out-packing-2026-12-04.json", "fixture_manifest", {"Kitware/CMake"}),
    "go": ("cloud-go-held-out-packing-2026-12-04.json", "fixture_manifest", {"golang/go"}),
    "postgresql": ("cloud-postgresql-held-out-packing-2026-12-02.json", "fixture_manifest", {"postgres/postgres"}),
    "sqlite": ("cloud-sqlite-held-out-packing-2026-12-02.json", "corpus", {"sqlite/sqlite", "Kitware/CMake"}),
}
LAYOUTS = ("revisions-ordered", "revisions-expanded", "revisions-shuffled", "short-records-ordered")
REVISION_PREFIXES = {
    "cmake": ("prior/", "current/"),
    "go": ("prior/", "current/"),
    "postgresql": ("postgres/v18.6/", "postgres/v18.7/"),
    "sqlite": ("sqlite/v3.54.0/", "sqlite/v3.54.1/"),
}
MAX_RECORD_BYTES = 1024 * 1024
MAX_FIXTURE_BYTES = 2 * 1024 * 1024
BLOB_URL = re.compile(r"https://github\.com/([\w.-]+/[\w.-]+)/blob/([0-9a-f]{40})/([\w./-]+)")
# Authenticated mode is only for the four frozen, revisions-ordered witnesses.
# Admit exact Git LF and exact Windows checkout CRLF renderings, not arbitrary normalization.
CONTENTS_MANIFESTS = {
    "cmake": ((34488, "95dc25bc69b26bc478bf3990eda94df7bb69151709419e401f2ef0914a4bbead"),
                   (35152, "760fae219427c9185cb0c2f05a6e2dfec5159f6bc081a9f4c59fae637000ecdc")),
    "go": ((41601, "e43912699da6ed86fae2d883c54a7d65d1daa50eeb77be86249698eb3ffb1037"),
                (42386, "033877bffdd7c4f9f0507047059682a8375f42e5b0b2ced4f6b560f7460287c6")),
    "postgresql": ((33720, "155314c5910bf038efa3c796db214ce851803a6893e4e5db2934249017cba9f4"),
                        (34771, "213a8cfe12d6e75819264475d0bcab5ceeb07586e7d37e928545ee97fe9a3461")),
    "sqlite": ((37695, "325674b1a42a1fc85d2b6a2ee0517e2bd273657d43b44e12cf3f77d828d5d4fe"),
                    (38852, "08f114b173e9d9f6418410807e40d016d174080ac07e62eb65173f4bfe75677a")),
}
CONTENTS_COUNTS = {
    "cmake": (20, 988832),
    "go": (8, 327272),
    "postgresql": (8, 942355),
    "sqlite": (9, 1015807),
}
CONTENTS_REFS = {
    "Kitware/CMake": {"44125a9e977c834f06ac1e5fe8db55355261ef87", "2803b0fd98c2b0e000d36ef834cf5c2d4992e653"},
    "golang/go": {"d90b98e65320778f3b1f99a6951ab20f04d218b3", "7b2881024c95a11ddb86663a616340aa3a88b67f"},
    "postgres/postgres": {"f5c41f6681c910b3f69951bf6fb97c6d74605d25", "724edf9bde9d356724ad384a2e196edc3c9f80f7"},
    "sqlite/sqlite": {"57520227c95396ce39ba6ecaac8d475b78dd3964", "6932c59ee5c280599dfae9e7b431698a7cab9687"},
}
CONTENTS_TOKEN = "FLITZFS_FROZEN_PUBLISHER_TOKEN"
CONTENTS_API_ROOT = "https://api.github.com"
CONTENTS_API_VERSION = "2026-03-10"
CONTENTS_TIMEOUT = 15


def require(condition, message):
    if not condition:
        raise ValueError(message)


def unique_json_object(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, "duplicate JSON field")
        result[key] = value
    return result


def reject_json_constant(_):
    raise ValueError("nonfinite JSON value")


def finite_json_float(value):
    result = float(value)
    require(math.isfinite(result), "nonfinite JSON value")
    return result


def bounded_json_depth(data):
    # Preflight the byte stream before entering the JSON decoder: even a
    # syntactically valid but deeply nested document exceeds this profile.
    # ASCII structural bytes inside quoted/escaped strings do not count.
    depth = 0
    quoted = False
    escaped = False
    for value in data:
        if quoted:
            if escaped:
                escaped = False
            elif value == 92:  # backslash
                escaped = True
            elif value == 34:  # double quote
                quoted = False
        elif value == 34:
            quoted = True
        elif value in (91, 123):  # [ {
            depth += 1
            require(depth <= 64, "publisher JSON nesting exceeds its budget")
        elif value in (93, 125):  # ] }
            depth -= 1
            require(depth >= 0, "publisher JSON closing delimiter")
    require(depth == 0 and not quoted and not escaped, "publisher JSON incomplete structure")


def strict_json(data):
    try:
        bounded_json_depth(data)
        return json.loads(data.decode("utf-8"), object_pairs_hook=unique_json_object,
                          parse_constant=reject_json_constant, parse_float=finite_json_float)
    except (UnicodeError, RecursionError, ValueError):
        raise ValueError("invalid strict publisher JSON") from None


def manifest_for(corpus, *, contents=False):
    receipt_name, section, published = CORPORA[corpus]
    receipt = ROOT / "docs" / "evidence" / receipt_name
    if not contents:
        return json.loads(receipt.read_text(encoding="utf-8"))[section], published
    pins = CONTENTS_MANIFESTS[corpus]
    with receipt.open("rb") as source:
        data = source.read(max(size for size, _ in pins) + 1)
    require((len(data), hashlib.sha256(data).hexdigest()) in pins,
            "authenticated frozen manifest identity differs")
    return strict_json(data)[section], published


def append_record(output, name, payload, limit):
    path = name.encode("utf-8")
    require(0 < len(path) <= 1024 and len(output) + 8 + len(path) + len(payload) <= limit,
            "named fixture record exceeds its budget")
    output.extend(struct.pack("<II", len(path), len(payload)))
    output.extend(path)
    output.extend(payload)


def publisher_bytes(record, published, expected_bytes):
    match = BLOB_URL.fullmatch(record.get("url", record.get("publisher", "")))
    require(match is not None, "expected a commit-pinned publisher URL")
    repository, commit, path = match.groups()
    require(repository in published and all(part not in ("", ".", "..") for part in path.split("/")),
            "publisher source falls outside this corpus")
    url = f"https://raw.githubusercontent.com/{repository}/{commit}/{path}"
    with urlopen(url, timeout=15) as response:
        require(response.status == 200 and response.geturl() == url, "unexpected publisher response")
        data = response.read(expected_bytes + 1)
    header = f"blob {len(data)}\0".encode("ascii")
    require(hashlib.sha1(header + data, usedforsecurity=False).hexdigest() == record["git_blob"], "publisher Git blob differs")
    return data


class NoPublisherRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


def contents_role(record, published, expected_bytes):
    require(type(record) is dict, "invalid authenticated publisher record")
    source_url = record.get("url", record.get("publisher", ""))
    require(type(source_url) is str, "expected a commit-pinned publisher URL")
    match = BLOB_URL.fullmatch(source_url)
    require(match is not None, "expected a commit-pinned publisher URL")
    repository, commit, path = match.groups()
    require(repository in published and commit in CONTENTS_REFS.get(repository, ())
            and re.fullmatch(r"[A-Za-z0-9_./-]+", path) is not None
            and all(part not in ("", ".", "..") for part in path.split("/")),
            "authenticated publisher is outside this exact corpus")
    require(type(expected_bytes) is int and 0 < expected_bytes <= MAX_RECORD_BYTES
            and type(record["bytes"]) is int and record["bytes"] == expected_bytes
            and type(record.get("git_blob")) is str
            and re.fullmatch(r"[0-9a-f]{40}", record["git_blob"]) is not None
            and type(record.get("sha256")) is str
            and re.fullmatch(r"[0-9a-f]{64}", record["sha256"]) is not None,
            "invalid authenticated publisher identity")
    return repository, commit, path, record["git_blob"], record["sha256"], expected_bytes


def contents_payload(data, role):
    _, _, path, git_blob, sha256, size = role
    row = strict_json(data)
    require(type(row) is dict and row.get("type") == "file"
            and row.get("path") == path and row.get("name") == path.split("/")[-1]
            and row.get("sha") == git_blob and type(row.get("size")) is int
            and row["size"] == size and row.get("encoding") == "base64"
            and "target" not in row and "submodule_git_url" not in row
            and type(row.get("content")) is str, "unexpected GitHub Contents file identity")
    expected = 4 * ((size + 2) // 3)
    content = row["content"]
    require(len(content) <= expected + expected // 4 + 1,
            "GitHub Contents base64 exceeds its budget")
    lines = content.split("\n")
    if lines[-1] == "":
        lines.pop()
    require(lines and all(line and len(line) % 4 == 0 for line in lines),
            "invalid GitHub Contents base64 line geometry")
    encoded = "".join(lines)
    require(len(encoded) == expected, "GitHub Contents base64 extent differs")
    try:
        payload = base64.b64decode(encoded.encode("ascii"), validate=True)
    except (binascii.Error, UnicodeError):
        raise ValueError("invalid GitHub Contents base64") from None
    require(base64.b64encode(payload).decode("ascii") == encoded,
            "noncanonical GitHub Contents base64")
    header = f"blob {len(payload)}\0".encode("ascii")
    require(len(payload) == size
            and hashlib.sha1(header + payload, usedforsecurity=False).hexdigest() == git_blob
            and hashlib.sha256(payload).hexdigest() == sha256,
            "authenticated publisher bytes differ from the frozen record")
    return payload


def contents_bytes(role, token):
    # The explicit direct-only authenticated mode must not bypass a normal
    # configured proxy. A recognized HTTP, HTTPS or all-protocol proxy is
    # a terminal hold, even if a no_proxy rule would have excluded this host.
    proxies = getproxies()
    require(type(proxies) is dict and not any(key in proxies for key in ("http", "https", "all")),
            "authenticated publisher direct route is not admitted with a configured proxy")
    repository, commit, path, _, _, size = role
    url = f"{CONTENTS_API_ROOT}/repos/{repository}/contents/{path}?ref={commit}"
    request = Request(url, headers={
        "Accept": "application/vnd.github+json",
        "Authorization": "Bearer " + token,
        "X-GitHub-Api-Version": CONTENTS_API_VERSION,
        "User-Agent": "FlitzFS-frozen-corpus/1",
        "Accept-Encoding": "identity",
    }, method="GET")
    # Refuse even a same-host redirect. Do not query alternate endpoints, use
    # ambient proxies, download_url from the response, or fall back to raw.
    opener = build_opener(ProxyHandler({}), NoPublisherRedirect())
    encoded_size = 4 * ((size + 2) // 3)
    budget = encoded_size + encoded_size // 2 + 65536
    try:
        with opener.open(request, timeout=CONTENTS_TIMEOUT) as response:
            require(response.status == 200 and response.geturl() == url
                    and response.headers.get_content_type() == "application/json"
                    and response.headers.get("Content-Encoding", "identity") == "identity",
                    "unexpected GitHub Contents response")
            data = response.read(budget + 1)
    except HTTPError as error:
        status = error.code
        error.close()
        require(type(status) is int and 100 <= status <= 599, "unexpected publisher HTTP status")
        raise ValueError(f"GitHub Contents publisher HTTP {status}") from None
    except (URLError, OSError, HTTPException):
        raise ValueError("GitHub Contents publisher transport failed") from None
    require(0 < len(data) <= budget, "GitHub Contents response exceeds its budget")
    return contents_payload(data, role)


def authenticated_publisher(corpus, manifest, published, token):
    # This constructor is only used after manifest_for(contents=True) has
    # admitted the exact frozen receipt bytes. It closes the request roster
    # before the first network call.
    require(type(token) is str and re.fullmatch(r"[A-Za-z0-9_.-]{1,2048}", token) is not None,
            "authenticated publisher needs its dedicated token")
    records = manifest["records"]
    names = manifest["fixtures"]["revisions-ordered"]["files"]
    require(len(names) == len(set(names)) and all(name in records for name in names),
            "invalid frozen publisher roster")
    roles = set()
    for name in names:
        record = records[name]
        if "git_blob" in record:
            role = contents_role(record, published, record["bytes"])
            require(role not in roles, "duplicate frozen publisher role")
            roles.add(role)
        elif "source" in record:
            require(record["source"] in names, "publisher recipe outside named fixture")
    require((len(roles), sum(role[-1] for role in roles)) == CONTENTS_COUNTS[corpus],
            "frozen publisher roster differs")
    remaining = set(roles)

    def read(record, allowed_publishers, expected_bytes):
        require(allowed_publishers == published, "publisher roster scope differs")
        role = contents_role(record, published, expected_bytes)
        require(role in remaining, "publisher role is not admitted or was already requested")
        remaining.remove(role)
        return contents_bytes(role, token)

    return read, remaining


def encode_fixture(manifest, layout, published, publisher=None):
    if publisher is None:
        publisher = publisher_bytes
    require(manifest["schema"] == 1, "unsupported corpus manifest")
    records = manifest["records"]
    fixture = manifest["fixtures"][layout]
    names = fixture["files"]
    require(0 < len(names) <= 32 and len(names) == len(set(names)), "unexpected fixture names")
    require(12 < fixture["fixture_bytes"] <= MAX_FIXTURE_BYTES, "unexpected fixture size")

    @cache
    def read_record(name):
        record = records[name]
        expected = record["bytes"]
        require(0 < expected <= MAX_RECORD_BYTES, f"unexpected size for {name}")
        if "git_blob" in record:
            data = publisher(record, published, expected)
        elif "seed" in record:
            data = hashlib.shake_256(record["seed"].encode("utf-8")).digest(expected)
        elif "prefix_hex" in record:
            data = bytes.fromhex(record["prefix_hex"]) + read_record(record["source"])
        elif "offset" in record:
            source = read_record(record["source"])
            offset = record["offset"]
            require(0 <= offset <= len(source), f"invalid slice offset for {name}")
            data = source[offset:offset + expected]
        else:
            raise ValueError(f"unknown source recipe for {name}")
        require(len(data) == expected and hashlib.sha256(data).hexdigest() == record["sha256"],
                f"source size or SHA-256 differs for {name}")
        return data

    encoded = bytearray(b"FLSTREE1" + struct.pack("<I", len(names)))
    for name in names:
        append_record(encoded, name, read_record(name), MAX_FIXTURE_BYTES)
    require(len(encoded) == fixture["fixture_bytes"] and hashlib.sha256(encoded).hexdigest() == fixture["fixture_sha256"],
            "rebuilt fixture size or SHA-256 differs")
    return encoded, fixture["fixture_sha256"]


def compose_revisions(corpora):
    """Return a normalized fixture and digest for distinct ordered source cohorts."""
    require(corpora and len(corpora) == len(set(corpora)), "source cohorts must be distinct")
    layout = "revisions-ordered"
    encoded = bytearray(b"FLSTREE1" + bytes(4))
    count = 0
    for corpus in corpora:
        manifest, published = manifest_for(corpus)
        source, _ = encode_fixture(manifest, layout, published)
        prior, current = REVISION_PREFIXES[corpus]
        found = set()
        offset = 12
        for name in manifest["fixtures"][layout]["files"]:
            path_bytes, payload_bytes = struct.unpack_from("<II", source, offset)
            start = offset + 8 + path_bytes
            offset = start + payload_bytes
            for source_prefix, revision in ((prior, "prior"), (current, "current")):
                if name.startswith(source_prefix):
                    require("git_blob" in manifest["records"][name], "expected a publisher revision file")
                    path = f"{revision}/{corpus}/{name[len(source_prefix):]}"
                    append_record(encoded, path, source[start:offset], len(CORPORA) * MAX_FIXTURE_BYTES)
                    found.add(revision)
                    count += 1
                    break
        require(found == {"prior", "current"}, f"{corpus} needs both publisher revisions")
    struct.pack_into("<I", encoded, 8, count)
    return encoded, hashlib.sha256(encoded).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("corpus", choices=CORPORA)
    parser.add_argument("layout", choices=(*LAYOUTS, "revision-cohorts"))
    parser.add_argument("output", type=Path, help="new .flstree file")
    parser.add_argument("--with-corpus", action="append", default=[], choices=CORPORA,
                        help="append a distinct source cohort in revision-cohorts layout")
    parser.add_argument("--publisher-transport", choices=("raw", "github-contents"), default="raw",
                        help="use authenticated Contents API only for the exact named fixture")
    args = parser.parse_args()
    try:
        if args.output.exists():
            raise FileExistsError(args.output)
        if args.publisher_transport == "github-contents":
            require(args.layout == "revisions-ordered" and not args.with_corpus,
                    "authenticated publisher requires one revisions-ordered fixture")
            manifest, published = manifest_for(args.corpus, contents=True)
            publisher, remaining = authenticated_publisher(
                args.corpus, manifest, published, os.environ.pop(CONTENTS_TOKEN, None))
            data, digest = encode_fixture(manifest, args.layout, published, publisher)
            require(not remaining, "not all frozen publisher roles were requested")
        elif args.layout == "revision-cohorts":
            data, digest = compose_revisions([args.corpus, *args.with_corpus])
        else:
            require(not args.with_corpus, "--with-corpus needs the revision-cohorts layout")
            manifest, published = manifest_for(args.corpus)
            require(args.layout in manifest["fixtures"], f"{args.corpus} does not define {args.layout}")
            data, digest = encode_fixture(manifest, args.layout, published)
        with args.output.open("xb") as output:
            output.write(data)
        print(f"{digest}  {args.output}")
    except (OSError, ValueError, KeyError) as error:
        parser.exit(1, f"Cannot build frozen corpus. {error}\n")


if __name__ == "__main__":
    main()
