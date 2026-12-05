"""Build frozen mixed cold-sampling fixtures from four exact publisher inputs."""

import argparse
import hashlib
import json
from pathlib import Path
import struct

from build_frozen_corpus import ROOT, append_record, require

COHORTS = {"training": ("cmake", "sqlite"), "holdout": ("go-postgresql", "gdal")}
SIZES = (8192, 65536, 16384, 28672)
ORDERS = ("named-first", "named-last", "interleave")
MAX_MIXED_FIXTURE_BYTES = 8*1024*1024


def digest(data):
    """Return the exact byte identity, distinct from the publisher Git blob."""
    return hashlib.sha256(data).hexdigest()


def read_fixture(path, prefix, expected):
    """Verify the frozen fixture and return only its bounded named file records."""
    data = path.read_bytes()
    require(digest(data) == expected, "frozen input fixture differs")
    require(data[:8] == b"FLSTREE1" and len(data) >= 12, "fixture marker")
    count = struct.unpack_from("<I", data, 8)[0]
    require(0 < count <= 4096, "fixture count")
    at, rows = 12, []
    for _ in range(count):
        require(at+8 <= len(data), "truncated fixture record")
        name_bytes, content_bytes = struct.unpack_from("<II", data, at)
        at += 8
        require(0 < name_bytes <= 1024 and content_bytes <= 1024*1024 and
                at+name_bytes+content_bytes <= len(data), "fixture record bounds")
        name = data[at:at+name_bytes].decode()
        at += name_bytes
        rows.append((f"{prefix}/{name}", data[at:at+content_bytes]))
        at += content_bytes
    require(at == len(data), "trailing fixture bytes")
    return rows


def controls(label, size):
    """Generate the same 64 unrelated, reproducible controls for each order."""
    return [(f"noise/control-{i:03}", hashlib.shake_256(
        f"FlitzFS-cold-sampling-v1/{label}/{i}/".encode()).digest(size)) for i in range(64)]


def ordered(named, noise, order):
    """Vary insertion order without changing record names or any bytes."""
    if order == "named-first":
        return named+noise
    if order == "named-last":
        return noise+named
    require(order == "interleave", "unknown insertion order")
    return [rows[i] for i in range(max(len(named), len(noise)))
            for rows in (named, noise) if i < len(rows)]


def build(paths, expected, output):
    """Write only fresh fixtures; return compact exact identities for the matrix."""
    output.mkdir()
    manifest = {}
    for label, names in COHORTS.items():
        named = [record for name in names for record in read_fixture(paths[name], name, expected[name])]
        for size in SIZES:
            noise = controls(label, size)
            for order in ORDERS:
                rows = ordered(named, noise, order)
                data = bytearray(b"FLSTREE1"+struct.pack("<I", len(rows)))
                for name, content in rows:
                    append_record(data, name, content, MAX_MIXED_FIXTURE_BYTES)
                key = f"{label}-{size}-{order}"
                with (output/f"{key}.flstree").open("xb") as file:
                    file.write(data)
                manifest[key] = dict(fixture_sha256=digest(data), bytes=len(data), records=len(rows),
                                     logical=sum(len(content) for _, content in rows))
    with (output/"manifest.json").open("x") as file:
        json.dump(manifest, file, indent=2)
        file.write("\n")
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    for name in ("cmake", "sqlite", "go-postgresql", "gdal"):
        parser.add_argument(name.replace("-", "_"), type=Path)
    args = parser.parse_args()
    evidence = json.loads((ROOT/"docs/evidence/cloud-adaptive-transform-shadow-2026-12-05.json").read_text())
    expected = {name: value["fixture_sha256"] for name, value in evidence["named_text_design"].items()}
    expected["gdal"] = evidence["gdal_manifest"]["fixture_sha256"]
    paths = {"cmake": args.cmake, "sqlite": args.sqlite, "go-postgresql": args.go_postgresql, "gdal": args.gdal}
    print(json.dumps(build(paths, expected, args.output), indent=2))


if __name__ == "__main__":
    main()
