"""Controls for per-arm portfolio selection and cumulative costs."""

import unittest

from evaluate_scale_portfolio import DELTA_FIELDS, aggregate, compare_arm


def arm():
    row = dict.fromkeys(DELTA_FIELDS, 10)
    row.update(input_digest="a"*64, independent=100, independent_head=10, ingested=200, sha256="b"*64)
    return row


class TestScalePortfolio(unittest.TestCase):
    def test_smaller_allocation_and_more_work(self):
        original, candidate = arm(), arm()
        candidate.update(grouped=8, grouped_head=9, members=11, maintenance_reads=15, sha256="c"*64)
        result = compare_arm(original, candidate, "related")
        self.assertEqual(result["delta"]["size"], -3)
        self.assertEqual(result["delta"]["maintenance_reads"], 5)
        self.assertEqual(result["delta"]["members"], 1)
        self.assertFalse(result["exact"])

    def test_losses_and_ties_are_not_hidden(self):
        original, candidate = arm(), arm()
        candidate.update(grouped=12, sha256="c"*64)
        loss = compare_arm(original, candidate, "related")
        win = compare_arm(candidate, original, "related")
        tie = compare_arm(original, original, "unrelated")
        result = aggregate([loss, win, tie])
        self.assertEqual((result["wins"], result["ties"], result["losses"], result["exact"]), (1, 1, 1, 1))
        self.assertEqual(result["delta"]["size"], 0)

    def test_independent_and_unrelated_refusal(self):
        for key in ("input_digest", "independent", "independent_head", "ingested"):
            original, candidate = arm(), arm()
            candidate[key] = "changed" if key == "input_digest" else 1000
            with self.subTest(key=key), self.assertRaises(ValueError):
                compare_arm(original, candidate, "related")
        original, candidate = arm(), arm()
        candidate.update(sha256="c"*64, maintenance_calls=11)
        with self.assertRaises(ValueError):
            compare_arm(original, candidate, "unrelated")


if __name__ == "__main__":
    unittest.main()
