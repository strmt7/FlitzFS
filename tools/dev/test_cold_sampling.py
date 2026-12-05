"""Exercise frozen fixture ordering and exact sampling arithmetic."""

from pathlib import Path
import hashlib
import struct
import tempfile
import unittest
from unittest.mock import patch

from build_cold_sampling_corpus import confirmation_records, controls, digest, encode_rows, ordered, read_fixture
from evaluate_cold_sampling import compare_stage_arm, policies, strata


class ColdSampling(unittest.TestCase):
    def test_intervals(self):
        s = strata(11, 4)
        self.assertEqual(s, [(1, 3), (4, 3), (7, 3), (10, 2)])
        self.assertEqual(sum(width for _, width in s), 11)

    def test_all_tied(self):
        rows = [dict(cold=100, stored=100, logical=200) for _ in range(10)]
        p, exact = policies(rows, 4)
        self.assertEqual(exact, 0)
        self.assertTrue(all(not v["admit"] and v["unique"] <= 4 for v in p.values()))

    def test_byte_duplicate(self):
        rows = [dict(cold=100, stored=100, logical=200) for _ in range(9)]
        rows.insert(0, dict(cold=80000, stored=100000, logical=100000))
        p, exact = policies(rows, 4)
        self.assertEqual(p["byte"]["unique"], 1)
        self.assertEqual(p["byte"]["decoded"], 100000)
        self.assertTrue(p["byte"]["admit"])
        self.assertFalse(p["rank"]["admit"])
        self.assertGreater(exact, 0)

    def test_exact_fixture_and_mismatch(self):
        raw = b"FLSTREE1"+struct.pack("<III", 1, 1, 2)+b"axy"
        with tempfile.TemporaryDirectory() as directory:
            file = Path(directory)/"fixture"
            file.write_bytes(raw)
            expected = hashlib.sha256(raw).hexdigest()
            self.assertEqual(read_fixture(file, "prefix", expected), [("prefix/a", b"xy")])
            with self.assertRaises(ValueError):
                read_fixture(file, "prefix", "wrong")

    def test_actual_stage_boundary(self):
        rows = [dict(stored=100, cold=100, logical=200) for _ in range(65)]
        p, _ = policies(rows, 14)
        summary = dict(original=655360, shadow=655360, data_records=65, grouped_records=0,
                       rank_samples=14, rank_compared=14*228, rank_saved=0, rank_admit=0)
        before = dict(**summary, arm="independent", unit=4096, input=1000000, settled=0,
                      funded=1, groups=0, members=0, bases=0, exact=1, published=0, ready=0,
                      selected=655360, phase11=14, next_settlement=0)
        before.update({f"{area}_{metric}": 0 for area in ("source", "target", "advice", "head")
                       for metric in ("reads", "calls", "writes", "fences")})
        after = dict(before, byte_admit=0, byte_compared=65*228, byte_saved=0,
                     byte_unique=p["byte"]["unique"], byte_decoded=p["byte"]["decoded"])
        shadow = dict(summary=summary, rows=rows, policies=p, material=0)
        self.assertEqual(compare_stage_arm(shadow, before, after)["kind"], "tie")
        after["byte_saved"] = 1
        with self.assertRaises(ValueError):
            compare_stage_arm(shadow, before, after)
        after["byte_saved"] = 0
        after["advice_writes"] = 1
        with self.assertRaises(ValueError):
            compare_stage_arm(shadow, before, after)

    def test_independent_publisher_binding(self):
        rows = [(f"zstd/v1/lib/file{i}", bytes([i])) for i in range(18)]
        encoded = encode_rows(rows)
        manifest = dict(fixture_bytes=len(encoded), fixture_sha256=digest(encoded), records=[
            dict(name=name, publisher="meta/zstd", path=f"lib/file{i}", commit="a"*40,
                 bytes=len(data), git_blob="b"*40, sha256=digest(data))
            for i, (name, data) in enumerate(rows)])
        with patch("build_cold_sampling_corpus.publisher_bytes", side_effect=[data for _, data in rows]):
            self.assertEqual(confirmation_records(manifest), [("codec/"+name, data) for name, data in rows])
        manifest["records"][0]["publisher"] = "unbound/repository"
        with self.assertRaises(ValueError):
            confirmation_records(manifest)

    def test_order_and_control_identity(self):
        a = [("a", b"a"), ("b", b"b")]
        b = controls("training", 32)
        self.assertEqual(b, controls("training", 32))
        self.assertFalse(b == controls("holdout", 32))
        for order in ("named-first", "named-last", "interleave"):
            self.assertEqual(dict(ordered(a, b, order)), dict(a+b))
        self.assertEqual(ordered(a, b, "interleave")[:4], [a[0], b[0], a[1], b[1]])


if __name__ == "__main__":
    unittest.main()
