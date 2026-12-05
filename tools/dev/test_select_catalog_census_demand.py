"""Controls for the frozen training threshold selection rule."""

import copy
import unittest

from select_catalog_census_demand import CANDIDATES, EAGER_TRAINING_SAVING, TOLERANCE, TRAINING_ARMS, choose


def report(threshold, saving, loss=False):
    """Build an internally reconciled fixed-shape synthetic training receipt."""
    traces = [{"cohort": cohort, "failure_unit": unit, "owner_cadence": cadence,
               "mode": mode, "baseline_sha256": f"{index:064x}",
               "windows": [{"delta": {"read_bytes": 0}} for _ in range(4)]}
              for index, (cohort, unit, cadence, mode) in enumerate(TRAINING_ARMS)]
    traces[0]["windows"][0]["delta"]["read_bytes"] = -saving - int(loss)
    traces[0]["windows"][1]["delta"]["read_bytes"] = int(loss)
    return {"minimum_empty_per_step": threshold, "arms": 36, "quiet_windows": 144, "traces": traces,
            "aggregate": {"delta": {"read_bytes": -saving}}}


class SelectCatalogDemandTest(unittest.TestCase):
    def setUp(self):
        self.neutral = dict.fromkeys(CANDIDATES, True)
        self.reports = {threshold: report(threshold, EAGER_TRAINING_SAVING - delta)
                        for threshold, delta in ((2, 0), (8, TOLERANCE), (16, TOLERANCE + 1))}

    def test_largest_within_exact_frozen_tolerance(self):
        self.assertEqual(choose(self.reports, self.neutral)["selected_minimum_empty_per_step"], 8)

    def test_exclude_window_loss_sparse_cost_or_insufficient_saving(self):
        self.reports[2] = report(2, EAGER_TRAINING_SAVING, loss=True)
        self.neutral[8] = False
        self.reports[16] = report(16, EAGER_TRAINING_SAVING * 94 // 100)
        self.assertIsNone(choose(self.reports, self.neutral)["selected_minimum_empty_per_step"])

    def test_reject_changed_baseline_and_inconsistent_aggregate(self):
        changed = copy.deepcopy(self.reports)
        changed[8]["traces"][0]["baseline_sha256"] = "f" * 64
        with self.assertRaisesRegex(ValueError, "baseline"):
            choose(changed, self.neutral)
        changed = copy.deepcopy(self.reports)
        changed[16]["aggregate"]["delta"]["read_bytes"] += 1
        with self.assertRaisesRegex(ValueError, "unreconciled"):
            choose(changed, self.neutral)


if __name__ == "__main__":
    unittest.main()
