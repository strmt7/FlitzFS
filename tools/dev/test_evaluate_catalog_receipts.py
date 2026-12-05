"""Controls for exact checked outcome and shadow accounting."""

import unittest

from evaluate_catalog_receipts import CAPACITIES, aggregate, reconcile_receipts


class CatalogReceiptTest(unittest.TestCase):
    def setUp(self):
        self.window = {"window": 1, "total": {"lookups": 5, "matches": 1},
                       "categories": {"lookup": {"read_bytes": 300}}}
        self.receipt = {"window": 1, "representatives": 2, "empty": 2, "alternate_collisions": 1, "nominations": 1}
        self.shadows = [{"window": 1, "capacity": size, "hits": i, "lookup_turn_read_bytes": i * 30, "mismatches": 0}
                        for i, size in enumerate(CAPACITIES)]

    def test_checked_results_and_reuse(self):
        result = reconcile_receipts(self.window, self.receipt, self.shadows)
        self.assertEqual(aggregate([result, result])["representatives"], 4)
        self.assertEqual(aggregate([result, result])["shadow"]["512"]["lookup_turn_read_bytes"], 120)

    def test_reject_lost_query_or_nomination(self):
        for changed in (dict(self.receipt, empty=3), dict(self.receipt, nominations=0)):
            with self.assertRaisesRegex(ValueError, "do not reconcile"):
                reconcile_receipts(self.window, changed, self.shadows)

    def test_reject_missing_capacity_and_reuse_mismatch(self):
        with self.assertRaisesRegex(ValueError, "capacity"):
            reconcile_receipts(self.window, self.receipt, self.shadows[:-1])
        for changed in (dict(self.shadows[2], hits=0), dict(self.shadows[2], lookup_turn_read_bytes=301),
                        dict(self.shadows[2], mismatches=1)):
            with self.assertRaisesRegex(ValueError, "inconsistent"):
                reconcile_receipts(self.window, self.receipt, [*self.shadows[:2], changed])


if __name__ == "__main__":
    unittest.main()
