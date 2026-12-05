"""Exact receipt contracts for the partial-cache comparison."""

import unittest

from evaluate_partial_cache import compare


def fixture(mode="batch", count=90, admission=20):
    return ("numeric_scale_profile grouped=4096\n"
            f"read_trace arm=selected mode={mode} trace=hot requests=2 logical_bytes=256 "
            f"open_read_bytes={admission} open_read_calls=1 open_write_bytes=0 "
            f"open_fences={int(mode == 'retained')} range_read_bytes={count} range_read_calls=3 "
            "range_write_bytes=0 range_fences=0 exact=1\n").encode()


class PartialCacheReceipts(unittest.TestCase):
    def test_signed(self):
        self.assertEqual(compare(fixture(), fixture(count=40)), {"selected/batch/hot": (50, 0)})
        self.assertEqual(compare(fixture(), fixture(count=100)), {"selected/batch/hot": (-10, 0)})

    def test_immutable_selection_and_admission(self):
        for candidate in (fixture(admission=21), fixture().replace(b"grouped=4096", b"grouped=8192"),
                          fixture().replace(b"range_fences=0", b"range_fences=1")):
            with self.assertRaises(ValueError):
                compare(fixture(), candidate)

    def test_direct_control(self):
        with self.assertRaises(ValueError):
            compare(fixture(mode="direct"), fixture(mode="direct", count=40))


if __name__ == "__main__":
    unittest.main()
