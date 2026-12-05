"""Append independent deterministic noise to a verified frozen source fixture."""

import argparse
import hashlib
import json
from pathlib import Path
import struct

from build_frozen_corpus import MAX_FIXTURE_BYTES, append_record, require
from measure_frozen_solid import read_fixture

COHORTS = ("cmake", "go")
NOISE_MEMBERS = 24
NOISE_BYTES = 256 * 1024
LIMIT = MAX_FIXTURE_BYTES + NOISE_MEMBERS * (NOISE_BYTES + 1024 + 8)


def mix_fixture(source, digest, cohort):
    """Return the exact ordered source plus 24 distinct, cohort-bound noise files."""
    require(cohort in COHORTS, "unknown held-out catalog cohort")
    original = read_fixture(source, digest)
    require(all(name.split("/")[0] != "mixed-noise" for name in original), "reserved noise namespace")
    result = bytearray(b"FLSTREE1" + struct.pack("<I", len(original) + NOISE_MEMBERS))
    for name, payload in original.items():
        append_record(result, name, payload, LIMIT)
    for index in range(NOISE_MEMBERS):
        seed = f"FlitzFS catalog census heldout v1 {cohort} {index}".encode("utf-8")
        append_record(result, f"mixed-noise/{index:02}.bin", hashlib.shake_256(seed).digest(NOISE_BYTES), LIMIT)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("source_sha256")
    parser.add_argument("cohort", choices=COHORTS)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    mixed = mix_fixture(args.source, args.source_sha256, args.cohort)
    with args.output.open("xb") as target:
        target.write(mixed)
    print(json.dumps({"cohort": args.cohort, "source_sha256": args.source_sha256,
                      "mixed_sha256": hashlib.sha256(mixed).hexdigest(), "fixture_bytes": len(mixed),
                      "noise_members": NOISE_MEMBERS, "noise_bytes": NOISE_BYTES}))


if __name__ == "__main__":
    main()
