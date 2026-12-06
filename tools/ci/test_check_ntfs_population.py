#!/usr/bin/env python3
"""Exercise the independent matched-population receipt checks without Windows."""
import hashlib
import json
import unittest

from check_ntfs_population import (FILES, POPULATION_BLAKE3, operation_plan, verify_mounted_prefix,
                                  verify_native_summary, verify_pair, verify_transcript)


def encode(rows):
    return ("\n".join(json.dumps(row) for row in rows) + "\n").encode()


def fixture():
    rows, writes = [], {}
    for i, (operation, path, count, status, target) in enumerate(operation_plan(), 1):
        row = dict(id=i, cycle=1, operation=operation, path=path, status=status,
                   offset=0, requested=count, transferred=count)
        if target:
            row["target"] = target
        if operation == "write":
            writes[path] = row["blake3"] = hashlib.sha256(f"{path}:{count}".encode()).hexdigest()
        elif operation == "rename_replace":
            writes[target] = writes.pop(path)
        elif operation == "read":
            row["blake3"] = writes[path]
        rows.append(row)
    final, _ = verify_transcript(encode(rows))
    def allocation(compressed):
        mode = 0x800 if compressed else 0
        return [dict(path="Population", attributes=0x10 | mode, format=2 if compressed else 0,
                     logical=0, allocation=0, stored=0)] + [
            dict(path=path, attributes=0x20 | mode, format=2 if compressed else 0,
                 logical=count, allocation=4096, stored=count)
            for path, (count, _) in final.items()
        ]
    return rows, allocation(False), allocation(True)


class PopulationReceiptTests(unittest.TestCase):
    def test_exact_pair(self):
        rows, plain, compressed = fixture()
        pair = verify_pair(encode(rows), encode(rows), encode(plain), encode(compressed))
        self.assertEqual(pair["operations"], 4109)
        self.assertEqual(pair["plain"]["files"], FILES)
        self.assertEqual(pair["plain"]["logical_bytes"], pair["compressed"]["logical_bytes"])

    def test_changed_arm_and_changed_operation(self):
        rows, plain, compressed = fixture()
        other = [dict(row) for row in rows]
        other[-1]["blake3"] = "f" * 64
        with self.assertRaisesRegex(ValueError, "different operation"):
            verify_pair(encode(rows), encode(other), encode(plain), encode(compressed))
        with self.assertRaisesRegex(ValueError, "changed last written bytes"):
            verify_pair(encode(other), encode(other), encode(plain), encode(compressed))
        rows[3]["status"] = 1
        with self.assertRaisesRegex(ValueError, "operation differs"):
            verify_pair(encode(rows), encode(rows), encode(plain), encode(compressed))

    def test_mode_attribute_and_eof(self):
        rows, plain, compressed = fixture()
        for key, value, error in (("format", 0, "compression mode"),
                                  ("attributes", 0x20, "compression mode"),
                                  ("logical", 1, "Allocation EOF")):
            with self.subTest(key=key):
                other = [dict(row) for row in compressed]
                other[1][key] = value
                with self.assertRaisesRegex(ValueError, error):
                    verify_pair(encode(rows), encode(rows), encode(plain), encode(other))

    def test_missing_or_duplicate_inventory(self):
        rows, plain, compressed = fixture()
        for other in (compressed[:-1], compressed[:-1] + [compressed[-2]]):
            with self.assertRaisesRegex(ValueError, "inventory|path differs"):
                verify_pair(encode(rows), encode(rows), encode(plain), encode(other))

    def test_mounted_prefix(self):
        rows, _, _ = fixture()
        data = encode(rows)
        self.assertEqual(verify_mounted_prefix(data, data + b'{"later_cycle":2}\n')["operations"], 4109)
        for other in (data[:-1], b'changed\n' + data):
            with self.assertRaisesRegex(ValueError, "prefix differs"):
                verify_mounted_prefix(data, other)

    def test_frozen_native_summary(self):
        log = "ntfs_population_reference volume_serial=123 allocation_unit=4096 native_compression=1\n"
        for arm in ("plain", "compressed"):
            log += f"ntfs_population_reference mode={arm} files=1024 records=4109 blake3={POPULATION_BLAKE3}\n"
        self.assertEqual(verify_native_summary(log, 4109)["allocation_unit"], 4096)
        with self.assertRaisesRegex(ValueError, "frozen witness"):
            verify_native_summary(log.replace(POPULATION_BLAKE3, "a" * 64), 4109)


if __name__ == "__main__":
    unittest.main()
