#!/usr/bin/env python3
"""Rebuild a named benchmark corpus from its exact publisher and fixture records."""

import argparse
from functools import cache
import hashlib
import json
from pathlib import Path
import re
import struct
from urllib.request import urlopen

ROOT = Path(__file__).resolve().parents[2]
CORPORA = {
    "cmake": ("cloud-cmake-held-out-packing-2026-12-04.json", "fixture_manifest", {"Kitware/CMake"}),
    "go": ("cloud-go-held-out-packing-2026-12-04.json", "fixture_manifest", {"golang/go"}),
    "postgresql": ("cloud-postgresql-held-out-packing-2026-12-02.json", "fixture_manifest", {"postgres/postgres"}),
    "sqlite": ("cloud-sqlite-held-out-packing-2026-12-02.json", "corpus", {"sqlite/sqlite", "Kitware/CMake"}),
}
LAYOUTS = ("revisions-ordered", "revisions-expanded", "revisions-shuffled", "short-records-ordered")
MAX_RECORD_BYTES = 1024 * 1024
MAX_FIXTURE_BYTES = 2 * 1024 * 1024
BLOB_URL = re.compile(r"https://github\.com/([\w.-]+/[\w.-]+)/blob/([0-9a-f]{40})/([\w./-]+)")


def require(condition, message):
    if not condition:
        raise ValueError(message)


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


def encode_fixture(manifest, layout, published):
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
            data = publisher_bytes(record, published, expected)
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
        path = name.encode("utf-8")
        data = read_record(name)
        require(0 < len(path) <= 1024 and len(encoded) + 8 + len(path) + len(data) <= MAX_FIXTURE_BYTES,
                "named fixture record exceeds its budget")
        encoded.extend(struct.pack("<II", len(path), len(data)))
        encoded.extend(path)
        encoded.extend(data)
    require(len(encoded) == fixture["fixture_bytes"] and hashlib.sha256(encoded).hexdigest() == fixture["fixture_sha256"],
            "rebuilt fixture size or SHA-256 differs")
    return encoded, fixture["fixture_sha256"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("corpus", choices=CORPORA)
    parser.add_argument("layout", choices=LAYOUTS)
    parser.add_argument("output", type=Path, help="new .flstree file")
    args = parser.parse_args()
    try:
        if args.output.exists():
            raise FileExistsError(args.output)
        receipt_name, section, published = CORPORA[args.corpus]
        receipt = ROOT / "docs" / "evidence" / receipt_name
        manifest = json.loads(receipt.read_text(encoding="utf-8"))[section]
        require(args.layout in manifest["fixtures"], f"{args.corpus} does not define {args.layout}")
        data, digest = encode_fixture(manifest, args.layout, published)
        with args.output.open("xb") as output:
            output.write(data)
        print(f"{digest}  {args.output}")
    except (OSError, ValueError, KeyError) as error:
        parser.exit(1, f"Cannot build frozen corpus. {error}\n")


if __name__ == "__main__":
    main()
