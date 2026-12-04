#!/usr/bin/env python3
"""Measure verified static archives at the dense rewrite profile's final edit."""

import argparse
import hashlib
import io
import json
from pathlib import Path, PurePosixPath
import struct
import subprocess
import tarfile

from build_frozen_corpus import MAX_FIXTURE_BYTES, MAX_RECORD_BYTES, require


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def read_fixture(path, digest):
    with path.open("rb") as source:
        data = source.read(MAX_FIXTURE_BYTES + 1)
    require(len(data) <= MAX_FIXTURE_BYTES and sha256(data) == digest, "frozen fixture size or SHA-256 differs")
    require(len(data) >= 12 and data[:8] == b"FLSTREE1", "invalid named fixture header")
    count, = struct.unpack_from("<I", data, 8)
    require(0 < count <= 32, "invalid named fixture file count")
    files = {}
    offset = 12
    for _ in range(count):
        require(offset + 8 <= len(data), "incomplete named fixture record")
        name_size, size = struct.unpack_from("<II", data, offset)
        offset += 8
        end = offset + name_size + size
        require(0 < name_size <= 1024 and 0 < size <= MAX_RECORD_BYTES and end <= len(data), "invalid named fixture record")
        name = data[offset:offset + name_size].decode("utf-8")
        require(name not in files and all(part not in ("", ".", "..") for part in name.split("/")), "invalid or repeated fixture path")
        files[name] = data[offset + name_size:end]
        offset = end
    require(offset == len(data), "extra named fixture bytes")
    return files


def final_profile_edit(data):
    """Return the file after the default dense profile's final foreground write."""
    offset, count = 65517, 3119
    require(len(data) >= offset + count, "selected file cannot hold the cross-boundary profile edit")
    state, limit = 0x452821E638D01377 + 12938, (1 << 64) - 1
    replacement = bytearray()
    for _ in range(count):
        state ^= (state << 13) & limit
        state ^= state >> 7
        state ^= (state << 17) & limit
        replacement.append((state >> 21) & 255)
    return data[:offset] + replacement + data[offset + count:]


def serialize(files, directories, order):
    output = io.BytesIO()
    with tarfile.open(fileobj=output, mode="w", format=tarfile.USTAR_FORMAT) as archive:
        for directory in sorted(directories):
            member = tarfile.TarInfo(directory)
            member.type, member.mode = tarfile.DIRTYPE, 0o755
            archive.addfile(member)
        for path in order:
            member = tarfile.TarInfo(path)
            member.size = len(files[path])
            archive.addfile(member, io.BytesIO(files[path]))
    data = output.getvalue()
    with tarfile.open(fileobj=io.BytesIO(data), mode="r:") as archive:
        require({member.name for member in archive if member.isdir()} == directories, "archive directories differ")
        require({member.name: archive.extractfile(member).read() for member in archive if member.isfile()} == files,
                "archive payloads differ")
    return data


def run(command, data=None):
    return subprocess.run(command, input=data, capture_output=True, check=True, timeout=60).stdout


def measure(files, directories, xz, zstd):
    encoders = {
        "xz-6": ([xz, "--threads=1", "-6", "--stdout"], [xz, "--threads=1", "--decompress", "--stdout"]),
        "xz-9": ([xz, "--threads=1", "-9", "--stdout"], [xz, "--threads=1", "--decompress", "--stdout"]),
        "zstd-19": ([zstd, "--single-thread", "-19", "--quiet", "--stdout"],
                    [zstd, "--decompress", "--quiet", "--stdout"]),
    }
    orders = {"lexical": sorted(files), "suffix-adjacent": sorted(files, key=lambda path: (path.partition("/")[2], path))}
    results = {}
    for order, paths in orders.items():
        data = serialize(files, directories, paths)
        sizes = {}
        for name, (encode, decode) in encoders.items():
            compressed = run(encode, data)
            require(run(decode, compressed) == data, "full archive decode differs")
            sizes[name] = {"bytes": len(compressed), "sha256": sha256(compressed)}
        results[order] = {"tar_bytes": len(data), "tar_sha256": sha256(data), "encodings": sizes}
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fixture", type=Path)
    parser.add_argument("--fixture-sha256", required=True)
    parser.add_argument("--edit-target", required=True)
    parser.add_argument("--retire-prefix", default="prior/")
    parser.add_argument("--xz", default="xz")
    parser.add_argument("--zstd", default="zstd")
    args = parser.parse_args()
    try:
        files = read_fixture(args.fixture, args.fixture_sha256)
        prefix = args.retire_prefix
        require(prefix.endswith("/") and not args.edit_target.startswith(prefix) and
                any(path.startswith(prefix) for path in files), "retirement prefix does not select independent files")
        files[args.edit_target] = final_profile_edit(files[args.edit_target])
        directories = {str(parent) for path in files for parent in PurePosixPath(path).parents if str(parent) != "."}
        require(not directories.intersection(files), "fixture file is also a parent directory")
        retained = {path: data for path, data in files.items() if not path.startswith(prefix)}
        tools = {"xz": run([args.xz, "--version"]).decode().splitlines()[0],
                 "zstd": run([args.zstd, "--version"]).decode().strip()}
        result = {"fixture_sha256": args.fixture_sha256, "edited_sha256": sha256(files[args.edit_target]),
                  "tools": tools, "directories": len(directories), "roles": {}}
        for role, selected in (("kept", files), ("retired", retained)):
            result["roles"][role] = {"files": len(selected), "logical_bytes": sum(map(len, selected.values())),
                                     "orders": measure(selected, directories, args.xz, args.zstd)}
        print(json.dumps(result, indent=2))
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Cannot measure frozen solid archives. {error}\n")


if __name__ == "__main__":
    main()
