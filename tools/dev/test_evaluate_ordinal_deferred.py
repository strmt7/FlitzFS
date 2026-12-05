"""Controls for delayed-publication size and provider accounting."""

import copy
import unittest

from evaluate_numeric_scale import read_profile
from evaluate_ordinal_deferred import compare_deferred
from test_evaluate_ordinal_history import sample
from test_evaluate_numeric_scale import receipt


def arms():
    _,delayed=sample()
    eager=copy.deepcopy(delayed)
    delayed.update(deferred_groups=1,history_only_groups=1)
    return eager,delayed


class TestOrdinalDeferred(unittest.TestCase):
    def test_size_and_work_deltas_preserve_losses(self):
        eager,delayed=arms()
        delayed["grouped"]-=4096
        delayed["maintenance_reads"]-=10
        result=compare_deferred(eager,delayed,"related")
        self.assertEqual(result["size_saved"],4096)
        self.assertEqual(result["reads_saved"],10)
        delayed["grouped"]+=8192
        self.assertEqual(compare_deferred(eager,delayed,"related")["size_saved"],-4096)

    def test_reject_grant_control_and_prior_only_drift(self):
        for field,value in (("peak_history",3),("peak_history_bytes",1),
                            ("history_only_groups",2),("independent",32768),("input_digest","b"*64)):
            with self.subTest(field=field),self.assertRaises(ValueError):
                eager,delayed=arms()
                delayed[field]=value
                compare_deferred(eager,delayed,"related")
        eager,delayed=arms()
        with self.assertRaises(ValueError):
            compare_deferred(eager,delayed,"unrelated")

    def test_fine_geometry_fallback(self):
        eager,delayed=arms()
        delayed.update(deferred_groups=0,history_only_groups=0)
        self.assertEqual(compare_deferred(eager,delayed,"related",4096)["size_saved"],0)
        self.assertEqual(compare_deferred(eager,delayed,"related",65536,True)["size_saved"],0)
        delayed["maintenance_reads"]-=1
        for unit,raw in ((4096,False),(65536,True)):
            with self.assertRaises(ValueError):
                compare_deferred(eager,delayed,"related",unit,raw)

    def test_raw_scope_is_explicit(self):
        lines=receipt().splitlines()
        raw=lines[0]+b" encoding=raw\n"+lines[1]+b"\n"
        self.assertEqual(read_profile(raw,"stride8",32,4096,"related","clustered","default",4,True)["sampled"],128)
        with self.assertRaises(ValueError):
            read_profile(raw,"stride8",32,4096,"related","clustered","default",4)

    def test_variable_width_scope(self):
        raw=receipt().replace(b"members_per_family=4",b"members_per_family=0")
        raw=raw.replace(b"files=128",b"files=112").replace(b"logical_bytes=8388608",b"logical_bytes=7340032")
        self.assertEqual(read_profile(raw,"stride8",32,4096,"related","clustered","default",0)["sampled"],128)
        with self.assertRaises(ValueError):
            read_profile(raw,"stride8",32,4096,"related","clustered","default",4)


if __name__=="__main__":
    unittest.main()
