"""Validation controls for cross-window funding and selected-image receipts."""

import copy
import unittest

from evaluate_numeric_scale import read_profile
from evaluate_ordinal_history import compare_history
from test_evaluate_numeric_scale import receipt


def sample():
    before=read_profile(receipt("spread","ordinal"),"stride8",32,4096,"related","spread","ordinal")
    after=copy.deepcopy(before)
    after.update(peak_samples=2,peak_grant=2,peak_granted_bytes=4736,ordinal_samples=4,
                 postings=20,nominations=1,history_samples=2,history_groups=1,
                 peak_history=2,peak_history_grant=2,peak_history_bytes=4736)
    return before,after


class TestOrdinalHistory(unittest.TestCase):
    def test_valid_saving(self):
        before,after=sample()
        after["grouped"]-=4096
        self.assertEqual(compare_history(before,after,"related")["saving"],4096)

    def test_reject_size_grant_or_control_drift(self):
        for field,value in (("grouped",32768),("peak_history",3),("peak_history_bytes",1),
                            ("history_groups",2),("independent",32768),("input_digest","b"*64)):
            with self.subTest(field=field),self.assertRaises(ValueError):
                before,after=sample()
                after[field]=value
                compare_history(before,after,"related")
        before,after=sample()
        with self.assertRaises(ValueError):
            compare_history(before,after,"unrelated")


if __name__=="__main__":
    unittest.main()
