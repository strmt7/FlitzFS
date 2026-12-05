"""Build frozen mixed cold-sampling fixtures from exact publisher inputs."""

import argparse
import hashlib
import json
from pathlib import Path
import struct

from build_frozen_corpus import ROOT, append_record, publisher_bytes, require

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


def encode_rows(rows):
    """Encode a bounded inert named corpus; all source bytes remain unchanged."""
    data = bytearray(b"FLSTREE1"+struct.pack("<I", len(rows)))
    for name, content in rows:
        append_record(data, name, content, MAX_MIXED_FIXTURE_BYTES)
    return data


def write_matrix(cohorts, output):
    """Write a new mixed matrix and return its compact exact identities."""
    output.mkdir()
    manifest = {}
    for label, named in cohorts.items():
        for size in SIZES:
            noise = controls(label, size)
            for order in ORDERS:
                rows = ordered(named, noise, order)
                data = encode_rows(rows)
                key = f"{label}-{size}-{order}"
                with (output/f"{key}.flstree").open("xb") as file:
                    file.write(data)
                manifest[key] = dict(fixture_sha256=digest(data), bytes=len(data), records=len(rows),
                                     logical=sum(len(content) for _, content in rows))
    with (output/"manifest.json").open("x") as file:
        json.dump(manifest, file, indent=2)
        file.write("\n")
    return manifest


def build(paths, expected, output):
    """Verify four original fixtures and write the primary/boundary matrix."""
    cohorts = {label: [record for name in names for record in read_fixture(paths[name], name, expected[name])]
               for label, names in COHORTS.items()}
    return write_matrix(cohorts, output)


def confirmation_records(manifest):
    """Fetch and verify the frozen independent codec-publisher data only."""
    records = manifest["records"]
    require(len(records) == 18 and len({r["name"] for r in records}) == 18,
            "changed independent publisher inventory")
    rows = []
    publishers = {"meta/zstd", "lz4/lz4"}
    for r in records:
        repo, path, commit = r["publisher"], r["path"], r["commit"]
        require(repo in publishers and path.startswith("lib/") and 0 < r["bytes"] <= 1024*1024,
                "independent publisher input outside frozen scope")
        data = publisher_bytes(dict(url=f"https://github.com/{repo}/blob/{commit}/{path}", git_blob=r["git_blob"]),
                               publishers, r["bytes"])
        require(len(data) == r["bytes"] and digest(data) == r["sha256"], "independent publisher bytes differ")
        rows.append((r["name"], data))
    encoded = encode_rows(rows)
    require(len(encoded) == manifest["fixture_bytes"] and digest(encoded) == manifest["fixture_sha256"],
            "independent publisher fixture differs")
    return [("codec/"+name, content) for name, content in rows]


def build_confirmation(frozen, output):
    """Rebuild the separate, already frozen independent confirmation matrix."""
    rows = confirmation_records(frozen["publisher_manifest"])
    result = write_matrix({"third": rows}, output)
    require(result == frozen["fixture_identities"], "independent mixed fixture differs")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--confirmation", action="store_true", help="rebuild frozen independent publisher confirmation")
    for name in ("cmake", "sqlite", "go-postgresql", "gdal"):
        parser.add_argument(name.replace("-", "_"), type=Path, nargs="?")
    args = parser.parse_args()
    inputs = (args.cmake, args.sqlite, args.go_postgresql, args.gdal)
    if args.confirmation:
        require(not any(inputs), "confirmation does not take local input fixtures")
        evidence = json.loads((ROOT/"docs/evidence/cloud-cold-sampling-shadow-2026-12-05.json").read_text())
        print(json.dumps(build_confirmation(evidence["independent_confirmation_frozen"], args.output), indent=2))
        return
    require(all(inputs), "four original input fixtures required")
    evidence = json.loads((ROOT/"docs/evidence/cloud-adaptive-transform-shadow-2026-12-05.json").read_text())
    expected = {name: value["fixture_sha256"] for name, value in evidence["named_text_design"].items()}
    expected["gdal"] = evidence["gdal_manifest"]["fixture_sha256"]
    paths = {"cmake": args.cmake, "sqlite": args.sqlite, "go-postgresql": args.go_postgresql, "gdal": args.gdal}
    print(json.dumps(build(paths, expected, args.output), indent=2))


if __name__ == "__main__":
    main()
