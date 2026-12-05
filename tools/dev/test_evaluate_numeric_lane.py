"""Synthetic receipt controls for the ordinal nomination shadow."""
import unittest

from evaluate_numeric_lane import read_profile

FIXTURE = b"""lane_shadow cohort=cmake relation=named extents=2 grid=1
lane_extent index=0 accepted=8 independent=60000 base=55000 representative=100
lane_extent index=1 accepted=8 independent=60000 base=55000 representative=100
lane_pair a=0 b=1 intended=1 modular=0 shifted=0 positional=0 lane=4 lane_pairs=6 duplicate=0 delta_frame=4000 delta_stored=1000 independent4=262144 independent64=655360 saving4=131072 saving64=131072 exact=1
PASS lane_shadow extents=2 pairs=1 exact=1
"""


class TestNumericLane(unittest.TestCase):
    def test_new_pair(self):
        result = read_profile(FIXTURE, "cmake", "named")
        self.assertEqual(result["counts"]["new_profitable"], 1)
        self.assertEqual(result["maximum_new_fanout"], 1)
        duplicate = read_profile(FIXTURE.replace(b"duplicate=0", b"duplicate=1"), "cmake", "named")
        self.assertEqual(duplicate["counts"]["duplicates"], 1)
        self.assertNotIn("new_profitable", duplicate["counts"])

    def test_bad_receipt(self):
        for before, after in (
            (b"lane_pairs=6", b"lane_pairs=7"),
            (b"lane=4", b"lane=9"),
            (b"delta_frame=4000", b"delta_frame=0"),
            (b"saving4=131072", b"saving4=131073"),
            (b"b=1", b"b=0"),
            (b"grid=1", b"grid=2"),
            (b"PASS lane_shadow", b"FAIL lane_shadow"),
        ):
            with self.subTest(before=before), self.assertRaises(ValueError):
                read_profile(FIXTURE.replace(before, after, 1), "cmake", "named")


if __name__ == "__main__":
    unittest.main()
