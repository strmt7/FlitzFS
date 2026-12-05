"""Validation controls for identical-file-set ordering comparisons."""

import copy
import unittest

from evaluate_numeric_scale import ORDERS, POLICIES, compare, read_profile


def receipt(order="clustered", policy="default"):
    return (
        "numeric_scale cohort=stride8 families=32 members_per_family=4 unit=4096 "
        f"capacity=536870912 related=1 order={order} policy={policy} files=128 "
        "logical_bytes=8388608 input_digest="+"a"*64+"\n"
        "numeric_scale_profile independent=16384 independent_head=8192 grouped=16384 "
        "grouped_head=8192 ingested=32768 maintained=32768 members=0 bases=0 "
        "published=0 attempted=0 sampled=128 reused=0 ordinal_samples=0 postings=0 "
        "nominations=0 peak_samples=0 peak_grant=0 peak_granted_bytes=0 "
        "maintenance_reads=100 maintenance_calls=2 maintenance_writes=0 minimum_saving=0 "
        "cpu_exact=1 retained_exact=1 idle_io=0\n"
    ).encode()


class TestNumericScale(unittest.TestCase):
    def test_scope_and_comparison(self):
        arms={(o,p):read_profile(receipt(o,p),"stride8",32,4096,"related",o,p)
              for o in ORDERS for p in POLICIES}
        self.assertEqual(compare(arms)["ordinal_group_saving_lost_to_spread"],0)
        arms["clustered","ordinal"]["grouped"]-=4096
        self.assertEqual(compare(arms)["ordinal_group_saving_lost_to_spread"],4096)
        with self.assertRaises(ValueError):
            compare(arms,"unrelated")

    def test_reject_scope_or_authority(self):
        for old,new in (
            (b"capacity=536870912",b"capacity=67108864"),
            (b"files=128",b"files=127"),
            (b"cpu_exact=1",b"cpu_exact=0"),
            (b"idle_io=0",b"idle_io=1"),
            (b"grouped=16384",b"grouped=16385"),
            (b"peak_samples=0",b"peak_samples=1"),
            (b"ordinal_samples=0",b"ordinal_samples=1"),
            (b"members=0",b"members=1"),
        ):
            with self.subTest(old=old), self.assertRaises(ValueError):
                read_profile(receipt().replace(old,new,1),"stride8",32,4096,"related","clustered","default")

    def test_reject_unmatched_file_set_or_baseline(self):
        arms={(o,p):read_profile(receipt(o,p),"stride8",32,4096,"related",o,p)
              for o in ORDERS for p in POLICIES}
        for field,value in (("input_digest","b"*64),("independent",20480)):
            wrong=copy.deepcopy(arms)
            wrong["spread","ordinal"][field]=value
            with self.assertRaises(ValueError):
                compare(wrong)


if __name__=="__main__":
    unittest.main()
