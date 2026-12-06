"""Rebuild exact multi-release collective-compression source fixtures."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

from build_frozen_corpus import ROOT, append_record, publisher_bytes, require

PUBLISHERS = {"meta/zstd", "lz4/lz4"}
LIMIT = 4*1024*1024
COHORTS = {
    "section": ("cloud-group-section-placement-2026-12-06.json", "multiversion_fixture", PUBLISHERS, 30),
    "settled-prefix": ("cloud-group-settled-prefix-2026-12-06.json", "holdout_fixture",
                       {"Kitware/CMake", "madler/zlib"}, 32),
}


def encode_order(records, payloads, order):
    """Return the exact named fixture with one of the two frozen ingest orders."""
    require(order in ("version-major", "family-major"), "unknown fixture order")
    columns = ("publisher", "tag", "path") if order == "version-major" else ("publisher", "path", "tag")
    result = bytearray(b"FLSTREE1"+struct.pack("<I", len(records)))
    for record in sorted(records, key=lambda r: tuple(r[k] for k in columns)):
        append_record(result, record["name"], payloads[record["name"]], LIMIT)
    return bytes(result)


def rebuild(manifest, fetch=publisher_bytes, *, publishers=PUBLISHERS, count=30):
    """Verify every publisher blob and both complete frozen fixture digests."""
    records = manifest["records"]
    require(len(records)==count and len({r["name"] for r in records})==count, "frozen source inventory differs")
    payloads = {}
    for record in records:
        publisher, commit, path = (record[k] for k in ("publisher", "commit", "path"))
        require(publisher in publishers and record["name"]==f"{publisher.split('/')[-1]}/{record['tag']}/{path}" and
                0<record["bytes"]<=1024*1024, "invalid frozen source identity")
        url = f"https://github.com/{publisher}/blob/{commit}/{path}"
        payload = fetch(dict(record,url=url),publishers,record["bytes"])
        require(len(payload)==record["bytes"] and hashlib.sha256(payload).hexdigest()==record["sha256"],
                "frozen publisher bytes differ")
        payloads[record["name"]] = payload
    result = {}
    for order in ("version-major", "family-major"):
        payload = encode_order(records,payloads,order)
        expected = manifest["fixtures"][order]
        require(len(payload)==expected["bytes"] and hashlib.sha256(payload).hexdigest()==expected["sha256"],
                "complete frozen fixture differs")
        result[order] = payload
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--cohort", choices=COHORTS, default="section")
    args = parser.parse_args()
    receipt, section, publishers, count = COHORTS[args.cohort]
    evidence = json.loads((ROOT/"docs/evidence"/receipt).read_text())
    args.output.mkdir(parents=True,exist_ok=True)
    for order,payload in rebuild(evidence[section], publishers=publishers, count=count).items():
        with (args.output/(order+".flstree")).open("xb") as f:f.write(payload)


if __name__ == "__main__":
    main()
