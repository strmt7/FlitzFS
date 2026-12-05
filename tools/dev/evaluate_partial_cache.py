"""Compare checked partial-read cache receipts without changing selected images."""

import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re

from evaluate_advice_cadence import fields, require
from evaluate_numeric_collective import keyed

RANGE = ("range_read_bytes", "range_read_calls")


def selected_rows(raw):
    """Return all non-read rows, normalizing only wall timing and check count."""
    selected = b"\n".join(line for line in raw.splitlines() if not line.startswith(b"read_trace "))
    selected = re.sub(rb"\bwork_ns=\d+", b"work_ns=<timing>", selected)
    return re.sub(rb"^PASS: \d+ automatic group maintenance checks;",
                  b"PASS: <checks> automatic group maintenance checks;", selected, flags=re.M)


def read_rows(raw):
    """Load checked logical read receipts with an exact arm/API/trace key."""
    rows = keyed([fields(line) for line in raw.decode("utf-8").splitlines()
                  if line.startswith("read_trace ")], ("arm", "mode", "trace"))
    require(rows, "missing read receipts")
    for row in rows.values():
        require(row["exact"] == 1 and not any(row[k] for k in
                ("open_write_bytes", "range_write_bytes", "range_fences")), "read-only contract failed")
        require(row["open_fences"] == int(row["mode"] == "retained"),
                "admission fence changed")
        require(all(isinstance(row[k], int) and row[k] >= 0 for k in RANGE),
                "invalid provider counters")
    return rows


def compare(before, after):
    """Return signed byte/call savings after checking immutable selected receipts."""
    require(selected_rows(before) == selected_rows(after), "selected profile changed")
    old, new = read_rows(before), read_rows(after)
    require(old.keys() == new.keys(), "read matrix changed")
    result = {}
    for key, a in old.items():
        b = new[key]
        require(a.keys() == b.keys() and all(a[k] == b[k] for k in a if k not in RANGE),
                "logical read or admission changed")
        if a["mode"] == "direct":
            require(a == b, "independent direct read changed")
        result["/".join(key)] = tuple(a[k] - b[k] for k in RANGE)
    return result


def evaluate(baseline, candidate):
    """Compare every log in two identical named cohorts; retain every loss."""
    a = {p.name: p for p in baseline.glob("*.log")}
    b = {p.name: p for p in candidate.glob("*.log")}
    require(a and a.keys() == b.keys(), "profile inventory changed")
    counts = Counter()
    aggregate = {}
    reports = []
    for name in sorted(a):
        before, after = a[name].read_bytes(), b[name].read_bytes()
        deltas = compare(before, after)
        for key, (byte_saving, call_saving) in deltas.items():
            state = "win" if byte_saving > 0 else "loss" if byte_saving < 0 else "tie"
            for counter in (counts, aggregate.setdefault(key, Counter())):
                counter.update({state: 1, "bytes_saved": byte_saving, "calls_saved": call_saving})
        reports.append(dict(name=name, sha256=[hashlib.sha256(raw).hexdigest() for raw in (before, after)],
                            deltas=deltas))
    return dict(schema=1, columns=RANGE, profiles=len(reports), totals=counts,
                by_trace=aggregate, reports=reports)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    args = parser.parse_args()
    print(json.dumps(evaluate(args.baseline, args.candidate), indent=2))


if __name__ == "__main__":
    main()
