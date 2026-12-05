"""Validation controls for the selected-image read trace receipt."""

import unittest

from evaluate_ordinal_read_trace import ARMS, MODES, TRACES, read_traces


def receipt():
    return "\n".join(
        f"read_trace arm={arm} mode={mode} trace={trace} requests={count} logical_bytes={logical} "
        "open_read_bytes=64 open_read_calls=1 open_write_bytes=0 open_fences=0 "
        "range_read_bytes=128 range_read_calls=1 range_write_bytes=0 range_fences=0 exact=1"
        for arm in ARMS for mode in MODES for trace, (count, logical) in TRACES.items()
    ).encode()


class TestOrdinalReadTrace(unittest.TestCase):
    def test_complete_matrix(self):
        self.assertEqual(len(read_traces(receipt())), 24)

    def test_missing_or_duplicate_trace(self):
        raw = receipt()
        for changed in (raw.split(b"\n", 1)[1], raw+b"\n"+raw.split(b"\n", 1)[0]):
            with self.assertRaises(ValueError):
                read_traces(changed)

    def test_scope_exactness_and_counters(self):
        for old, new in (
            (b"requests=8", b"requests=9"),
            (b"logical_bytes=1048576", b"logical_bytes=1048575"),
            (b"mode=direct", b"mode=unknown"),
            (b"exact=1", b"exact=0"),
            (b"open_write_bytes=0", b"open_write_bytes=1"),
            (b"range_write_bytes=0", b"range_write_bytes=1"),
            (b"range_fences=0", b"range_fences=1"),
            (b"range_read_calls=1", b"range_read_calls=-1"),
        ):
            with self.subTest(old=old), self.assertRaises(ValueError):
                read_traces(receipt().replace(old,new,1))


if __name__ == "__main__":
    unittest.main()
