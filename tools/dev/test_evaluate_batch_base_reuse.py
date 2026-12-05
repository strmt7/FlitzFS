"""Validation controls for matched batch-cache provider receipts."""

import copy
import unittest

from evaluate_batch_base_reuse import compare_traces
from evaluate_ordinal_read_trace import read_traces
from test_evaluate_ordinal_read_trace import receipt


class TestBatchBaseReuse(unittest.TestCase):
    def test_admitted_related_batch(self):
        before = read_traces(receipt())
        after = copy.deepcopy(before)
        key = ("group_then_cold", "batch", "interleaved")
        after[key]["range_read_bytes"] -= 10
        self.assertEqual(compare_traces(before, after, "related")["/".join(key)]["range_read_bytes"], 10)
        with self.assertRaises(ValueError):
            compare_traces(before, after, "unrelated")

    def test_refuse_changed_schema(self):
        before = read_traces(receipt())
        after = copy.deepcopy(before)
        key = ("group_then_cold", "batch", "hot")
        after[key]["unexpected"] = 1
        with self.assertRaises(ValueError):
            compare_traces(before, after, "related")
        del after[key]
        with self.assertRaises(ValueError):
            compare_traces(before, after, "related")

    def test_refuse_regression_or_unmatched_control(self):
        before = read_traces(receipt())
        for key, counter, change in (
            (("group_then_cold", "batch", "hot"), "range_read_calls", 1),
            (("group_then_cold", "batch", "hot"), "open_read_bytes", -1),
            (("group_then_cold", "direct", "hot"), "range_read_bytes", -1),
            (("cold_only", "batch", "hot"), "range_read_bytes", -1),
        ):
            with self.subTest(key=key, counter=counter), self.assertRaises(ValueError):
                after = copy.deepcopy(before)
                after[key][counter] += change
                compare_traces(before, after, "related")


if __name__ == "__main__":
    unittest.main()
