"""Exercise frozen fixture ordering and exact sampling arithmetic."""

from pathlib import Path
import hashlib
import struct
import tempfile
import unittest

from build_cold_sampling_corpus import controls, ordered, read_fixture
from evaluate_cold_sampling import policies, strata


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
