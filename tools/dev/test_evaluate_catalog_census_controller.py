"""Controls for matched, actual census admission and traffic."""

import unittest

from evaluate_catalog_census_controller import check_policy, compare_work, evaluate, match_replay
from evaluate_catalog_turn_io import METRICS


class CatalogCensusControllerTest(unittest.TestCase):
    def setUp(self):
        def totals(**values):
            return {**dict.fromkeys(METRICS, 0), **values}

        self.base = {"window": 1, "total": totals(turns=8, lookups=5, cached_misses=3, read_bytes=100, read_calls=8),
                     "categories": {"lookup": totals(turns=5, lookups=5, read_bytes=100, read_calls=8)}}
        self.trial = {"window": 1, "total": totals(turns=5, lookups=2, cached_misses=6, read_bytes=40, read_calls=3),
                      "categories": {"lookup": totals(turns=2, lookups=2, read_bytes=30, read_calls=2),
                                     "census_build": totals(turns=1, read_bytes=10, read_calls=1)}}
        self.former = {"window": 1, "representatives": 2, "empty": 3, "alternate_collisions": 0, "nominations": 0}
        self.current = dict(self.former, empty=0)
        self.census = {"window": 1, "steps": 1, "ready": 1, "misses": 6, "peak_bytes": 64, "retained_bytes": 64}

    def compare(self, **overrides):
        return compare_work(overrides.get("base", self.base), overrides.get("trial", self.trial),
                            self.former, overrides.get("current", self.current), overrides.get("census", self.census))

    def test_explicit_demand_treatment(self):
        check_policy([], 0)
        check_policy(["catalog_census_policy minimum_empty_per_step=2"], 2)
        for lines, threshold in (([], 2), (["catalog_census_policy minimum_empty_per_step=8"], 2),
                                 (["catalog_census_policy minimum_empty_per_step=2"] * 2, 2),
                                 (["catalog_census_policy minimum_empty_per_step=2"], 0)):
            with self.assertRaisesRegex(ValueError, "demand treatment"):
                check_policy(lines, threshold)
        with self.assertRaisesRegex(ValueError, "invalid census"):
            check_policy([], -1)

    def test_reject_unknown_or_duplicate_source_cohorts(self):
        for cohorts in ((), ("cmake", "cmake"), ("unrecognized",)):
            with self.assertRaisesRegex(ValueError, "distinct supported"):
                evaluate(None, None, cohorts)

    def test_reconcile_actual_cost_and_checked_results(self):
        result = self.compare()
        self.assertEqual(result["delta"]["read_bytes"], -60)
        self.assertEqual(result["delta"]["lookups"], -3)
        self.assertEqual(result["build"]["read_bytes"], 10)

    def test_reject_changed_positive_and_query_set(self):
        with self.assertRaisesRegex(ValueError, "changed checked positive"):
            self.compare(current=dict(self.current, representatives=1, empty=1))
        with self.assertRaisesRegex(ValueError, "query keys"):
            self.compare(trial=dict(self.trial, total=dict(self.trial["total"], cached_misses=5)))

    def test_reject_unaccounted_build_and_memory(self):
        for census in (dict(self.census, peak_bytes=65536 * 8 + 1), dict(self.census, misses=7)):
            with self.assertRaisesRegex(ValueError, "invalid census"):
                self.compare(census=census)
        with self.assertRaisesRegex(ValueError, "nonconstruction work"):
            self.compare(trial=dict(self.trial, categories={"census_build": dict(
                self.trial["categories"]["census_build"], written_bytes=1)}))

    def test_reconcile_window_and_final_read_deltas_only(self):
        result = self.compare()
        old = ["advice_groups window=1 turns=8 read_bytes=100 samples=3",
               "credit_window window=1 read_bytes=300 read_calls=20 file_bytes=1000",
               "credit_final read_bytes=500 read_calls=30 file_bytes=1000"]
        new = ["advice_groups window=1 turns=5 read_bytes=40 samples=3",
               "credit_window window=1 read_bytes=240 read_calls=15 file_bytes=1000",
               "credit_final read_bytes=440 read_calls=25 file_bytes=1000"]
        match_replay(old, new, [result])
        with self.assertRaisesRegex(ValueError, "selected"):
            match_replay(old, [new[0], new[1], new[2].replace("1000", "1001")], [result])
        with self.assertRaisesRegex(ValueError, "read delta"):
            match_replay(old, [new[0], new[1].replace("240", "241"), new[2]], [result])


if __name__ == "__main__":
    unittest.main()
