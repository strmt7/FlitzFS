"""Test exact trial-count and unchanged-stage receipt requirements."""

import unittest

from evaluate_cold_trial_reuse import compare_arm, frozen_references


class ColdTrialReuse(unittest.TestCase):
    def test_exact_ready(self):
        old = dict(ready=1, selected=8192, target_writes=8192)
        before = dict(old, cold_trials=17, cold_reused=0)
        after = dict(old, cold_trials=13, cold_reused=4)
        self.assertEqual(compare_arm(old, before, after, (17, 4))["reused"], 4)
        with self.assertRaises(ValueError):
            compare_arm(old, before, after, (17, 5))

    def test_provider_drift(self):
        old = dict(ready=1, selected=8192, target_writes=8192)
        before = dict(old, cold_trials=17, cold_reused=0)
        after = dict(old, cold_trials=13, cold_reused=4, target_writes=8193)
        with self.assertRaises(ValueError):
            compare_arm(old, before, after)

    def test_declined_no_complete_receipt(self):
        old = dict(ready=0, selected=8192)
        self.assertEqual(compare_arm(old, old, old), {})
        with self.assertRaises(ValueError):
            compare_arm(old, old, dict(old, cold_trials=1))

    def test_frozen_reference_matrix(self):
        prior, expected = frozen_references()
        self.assertEqual((len(prior["large"]), len(prior["small"]), len(expected)), (72, 8, 144))


if __name__ == "__main__":
    unittest.main()
