"""Check actual vector capacity and fixed control charge admission."""

import unittest

from evaluate_cold_success_capacity import price_cache, validate_arm
from evaluate_cold_trial_reuse import frozen_large_sample_references


class ColdSuccessCapacity(unittest.TestCase):
    def test_capacity_not_size(self):
        rows = [dict(winning_payload=10, actual_capacity=60, logical=100) for _ in range(3)]
        kept, cost = price_cache(rows, slots=3, cap=100, slot_bytes=10)
        self.assertEqual(len(kept), 1)
        self.assertEqual(cost, dict(retained=1, logical=100, capacity=60, peak=90))

    def test_slot_limit_and_control(self):
        rows = [dict(actual_capacity=1, logical=100) for _ in range(3)]
        kept, cost = price_cache(rows, slots=2, cap=100, slot_bytes=10)
        self.assertEqual(len(kept), 2)
        self.assertEqual(cost["peak"], 22)
        with self.assertRaises(ValueError):
            price_cache(rows, slots=2, cap=19, slot_bytes=10)

    def test_exact_receipt_rejects_drift(self):
        selected = dict(arm="grouped", unit=4096, original=65536, shadow=49152, data_records=65,
                        grouped_records=2, rank_samples=14, byte_admit=1, byte_unique=1)
        summary = dict(selected, exact=1, slot_bytes=104, control_bytes=832, cap=131072)
        expected = dict(ordinal=0, object=100, logical=128, old=100, cold=60)
        row = dict(expected, winning_payload=60, actual_capacity=99, retained=1)
        complete = dict(exact=1, unique=1, wins=1, payload=60, capacity=99, retained=1,
                        retained_logical=128, peak=931, encoder_peak=1024, decoder_peak=512)
        self.assertEqual(validate_arm(summary, complete, [row], selected, [expected])[0], [row])
        for field, value in (("object", 101), ("actual_capacity", 59), ("retained", 0)):
            with self.subTest(field=field), self.assertRaises(ValueError):
                validate_arm(summary, complete, [dict(row, **{field: value})], selected, [expected])

    def test_frozen_published_samples(self):
        stages, samples = frozen_large_sample_references()
        accepted = [r for name, arms in stages.items() for a in arms if a["published"]
                    for r in samples[(name, a["arm"])] if r["cold"] < r["old"]]
        self.assertEqual(len(accepted), 470)
        self.assertEqual(sum(r["cold"] for r in accepted), 8568355)


if __name__ == "__main__":
    unittest.main()
