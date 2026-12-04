#!/usr/bin/env python3
"""Portable byte-witness checks for the mounted Windows client transcript."""

import json
import unittest

from verify_mounted_client_trace import validate_transcript


def matched_trace():
    rows = []
    cycle = 1

    def add(operation, path, *, status=0, offset=0, size=0, digest=None, target=None):
        row = dict(id=len(rows) + 1, cycle=cycle, operation=operation, path=path, status=status,
                   offset=offset, requested=size, transferred=size)
        if digest is not None:
            row["blake3"] = digest
        if target is not None:
            row["target"] = target
        rows.append(row)

    add("mkdir", "Population")
    add("create", "Population/source")
    add("write", "Population/source", size=8, digest="1" * 64)
    add("create", "Population/destination")
    add("write", "Population/destination", size=8, digest="2" * 64)
    add("conflicting_open", "Population/source", status=32)
    add("rename_replace", "Population/source", target="Population/destination")
    add("read", "Population/destination", size=8, digest="1" * 64)
    add("create", "cached.bin")
    add("write", "cached.bin", size=8, digest="3" * 64)
    add("create", "witness.bin")
    add("write", "witness.bin", size=8, digest="4" * 64)
    add("create", "payload.bin")
    # Old rows omit the initial mapped byte range.
    add("create", "Population/mapped")
    add("write", "Population/mapped", size=8, digest="8" * 64)
    add("flush_view", "Population/mapped")
    add("flush_mapped", "Population/mapped")
    for cycle in range(1, 4):
        if cycle > 1:
            add("unlink", "payload.bin")
            add("lookup_deleted", "payload.bin", status=2)
            add("create", "payload.bin")
        add("write", "payload.bin", size=8, digest="5" * 64)
        add("write", "cached.bin", offset=2, size=1, digest="9" * 64)
        add("flush_view", "payload.bin", offset=2, size=4, digest="6" * 64)
        add("flush_mapped", "payload.bin")
        add("flush_cached", "cached.bin")
        add("enumerate", "Population", status=18, size=2)
        add("range_read", "payload.bin", offset=2, size=4, digest="6" * 64)
        add("held_read", "witness.bin", size=8, digest="4" * 64)
        add("cpu_verified", "Population", size=2, digest="7" * 64)
    return rows


def validate(rows):
    data = "".join(json.dumps(row) + "\n" for row in rows).encode()
    return validate_transcript(data)


class MountedClientTraceTests(unittest.TestCase):
    def test_rename_and_mapped_write_preserve_expected_bytes(self):
        report = validate(matched_trace())
        self.assertEqual(report["cycles"], 3)
        self.assertEqual(report["files"], 5)
        self.assertEqual(report["logical_bytes"], 40)

    def test_rejects_displaced_bytes_after_replacement(self):
        rows = matched_trace()
        next(row for row in rows if row["operation"] == "read")["blake3"] = "2" * 64
        with self.assertRaisesRegex(ValueError, "Read differs from the written bytes"):
            validate(rows)

    def test_rejects_old_bytes_after_mapped_write(self):
        rows = matched_trace()
        next(row for row in rows if row["operation"] == "range_read")["blake3"] = "5" * 64
        with self.assertRaisesRegex(ValueError, "Read differs from the written bytes"):
            validate(rows)

    def test_rejects_missing_cycle_witness_hidden_by_an_extra_later_read(self):
        rows = matched_trace()
        first = next(index for index, row in enumerate(rows) if row["operation"] == "range_read")
        moved = rows.pop(first)
        second = next(index for index, row in enumerate(rows)
                      if row["operation"] == "range_read" and row["cycle"] == 2)
        rows.insert(second, {**moved, "cycle": 2})
        for index, row in enumerate(rows, 1):
            row["id"] = index
        with self.assertRaisesRegex(ValueError, "Cycle 1 is missing required operations"):
            validate(rows)

    def test_order_and_status_fields_require_integers(self):
        for name, value in (("id", True), ("cycle", 1.0), ("status", False)):
            rows = matched_trace()
            rows[0][name] = value
            with self.subTest(field=name), self.assertRaisesRegex(ValueError, "Invalid record fields"):
                validate(rows)

    def test_subrange_within_flushed_view_is_supported(self):
        rows = matched_trace()
        next(row for row in rows if row["operation"] == "range_read").update(
            offset=3, requested=2, transferred=2, blake3="b" * 64)
        self.assertEqual(validate(rows)["cycles"], 3)

    def test_rejects_unrelated_or_incomplete_witnesses(self):
        controls = (
            ("flush_mapped", "payload.bin", {"path": "witness.bin"}, "No preceding view flush"),
            ("flush_cached", "cached.bin", {"path": "witness.bin"}, "No matching cached write"),
            ("range_read", "payload.bin", {"offset": 0}, "Range read missed the flushed view"),
            ("held_read", "witness.bin", {"requested": 4, "transferred": 4}, "Held read missed"),
            ("lookup_deleted", "payload.bin", {"path": "unused.bin"}, "Missing matching payload unlink"),
        )
        for operation, name, changed, error in controls:
            rows = matched_trace()
            next(row for row in rows if (row["operation"], row["path"]) == (operation, name)).update(changed)
            with self.subTest(operation=operation), self.assertRaisesRegex(ValueError, error):
                validate(rows)

    def test_requires_flush_witnesses_in_order(self):
        controls = (
            ("flush_view", "flush_mapped", "payload.bin", "No preceding view flush"),
            ("flush_mapped", "range_read", "payload.bin", "Range read missed the flushed view"),
            ("write", "flush_cached", "cached.bin", "No matching cached write"),
        )
        for first, second, name, error in controls:
            rows = matched_trace()
            indices = [max(i for i, row in enumerate(rows) if row["operation"] == op and row["path"] == name)
                       for op in (first, second)]
            a, b = indices
            rows[a], rows[b] = rows[b], rows[a]
            rows[a]["id"], rows[b]["id"] = a + 1, b + 1
            with self.subTest(operation=first), self.assertRaisesRegex(ValueError, error):
                validate(rows)

    def test_seed_write_cannot_stand_in_for_first_cached_patch(self):
        rows = matched_trace()
        patch = next(row for row in rows if row["operation"] == "write" and row["path"] == "cached.bin"
                     and row["offset"] > 0)
        patch["path"] = "payload.bin"
        with self.assertRaisesRegex(ValueError, "No matching cached write"):
            validate(rows)


if __name__ == "__main__":
    unittest.main()
