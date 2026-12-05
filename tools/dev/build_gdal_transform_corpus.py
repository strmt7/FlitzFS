"""Rebuild the exact public GDAL transform holdout, without executing its data."""

import argparse
import hashlib
import json
from pathlib import Path
import struct

from build_frozen_corpus import ROOT, MAX_FIXTURE_BYTES, append_record, publisher_bytes, require


def build(manifest):
    """Verify publisher Git identities, complete bytes and frozen fixture digest."""
    repo = manifest["publisher"]
    require(manifest["schema"] == 1 and repo == "OSGeo/gdal", "unexpected GDAL publisher")
    records = manifest["records"]
    require(len(records) == 10 and len({r["name"] for r in records}) == 10, "changed GDAL file inventory")
    result = bytearray(b"FLSTREE1" + struct.pack("<I", len(records)))
    for r in records:
        path, commit = r["path"], manifest["commit"]
        require(path.startswith("autotest/gdrivers/data/") and 0 < r["bytes"] <= 1024*1024,
                "GDAL source outside frozen fixture scope")
        url = f"https://github.com/{repo}/blob/{commit}/{path}"
        data = publisher_bytes(dict(url=url, git_blob=r["git_blob"]), {repo}, r["bytes"])
        require(len(data) == r["bytes"] and hashlib.sha256(data).hexdigest() == r["sha256"],
                "GDAL source bytes differ")
        append_record(result, r["name"], data, MAX_FIXTURE_BYTES)
    require(len(result) == manifest["fixture_bytes"] and
            hashlib.sha256(result).hexdigest() == manifest["fixture_sha256"], "GDAL fixture differs")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    evidence = ROOT/"docs/evidence/cloud-adaptive-transform-shadow-2026-12-05.json"
    manifest = json.loads(evidence.read_text())["gdal_manifest"]
    result = build(manifest)
    with args.output.open("xb") as file:
        file.write(result)
    print(f"GDAL fixture: {len(result)} bytes; sha256={manifest['fixture_sha256']}")


if __name__ == "__main__":
    main()
