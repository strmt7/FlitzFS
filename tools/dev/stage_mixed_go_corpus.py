#!/usr/bin/env python3
"""Rebuild the mixed Go revision fixture from its committed evidence."""

import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import struct
from urllib.parse import quote
from urllib.request import urlopen


def payload_for(source, size):
    seed = source.get("shake256_seed")
    if seed is not None:
        return hashlib.shake_256(seed.encode()).digest(size)

    commit = source["commit"]
    path = PurePosixPath(source["upstream_path"])
    if (
        not re.fullmatch(r"[a-f0-9]{40}", commit)
        or path.parts[:1] != ("src",)
        or ".." in path.parts
    ):
        raise ValueError(f"invalid Go source reference {source}")
    url = f"https://raw.githubusercontent.com/golang/go/{commit}/{quote(str(path))}"
    with urlopen(url, timeout=15) as response:
        if response.status != 200 or response.geturl() != url:
            raise ValueError(f"unexpected source response for {path}")
        return response.read(size + 1)


def stage(receipt, destination):
    corpus = json.loads(receipt.read_text(encoding="utf-8"))["corpus"]
    files = corpus["files"]
    if not 0 < len(files) <= 4096 or not 12 < corpus["fixture_bytes"] <= 96 * 1024 * 1024:
        raise ValueError("invalid mixed corpus dimensions")
    if destination.exists():
        raise FileExistsError(destination)

    fixture = bytearray(b"FLSTREE1" + struct.pack("<I", len(files)))
    paths = set()
    for entry in files:
        name = entry["path"]
        path = name.encode("utf-8")
        size = entry["bytes"]
        if (
            not 0 < size <= 1024 * 1024
            or not 0 < len(path) <= 1024
            or any(component in ("", ".", "..") for component in name.split("/"))
            or any(character in name for character in "\\:\0")
            or name in paths
            or len(fixture) + 8 + len(path) + size > corpus["fixture_bytes"]
        ):
            raise ValueError(f"invalid mixed corpus entry {name}")
        payload = payload_for(entry["source"], size)
        if len(payload) != size or hashlib.sha256(payload).hexdigest() != entry["sha256"]:
            raise ValueError(f"source length or digest changed for {name}")
        paths.add(name)
        fixture.extend(struct.pack("<II", len(path), size))
        fixture.extend(path)
        fixture.extend(payload)

    digest = hashlib.sha256(fixture).hexdigest()
    if len(fixture) != corpus["fixture_bytes"] or digest != corpus["fixture_sha256"]:
        raise ValueError("mixed corpus fixture does not match the recorded bytes")
    with destination.open("xb") as output:
        output.write(fixture)
    print(f"{len(files)} files, {len(fixture)} bytes, SHA-256 {digest}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("receipt", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    stage(args.receipt, args.destination)


if __name__ == "__main__":
    main()
