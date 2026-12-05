"""Controls for exact observed-event turn attribution."""

import unittest

from evaluate_catalog_turn_io import METRICS, pacing_drift, reconcile_window, total


def row(kind, **values):
    """Construct one category with explicit observed event and I/O counters."""
    return {"category": kind, "window": 1, **dict.fromkeys(METRICS, 0), **values}


class CatalogTurnIoTest(unittest.TestCase):
    def setUp(self):
        self.group = {"window": 1, "turns": 3, "read_bytes": 120, "written_bytes": 0,
                      "fences": 0, "samples": 1, "reused": 0, "restored": 0, "checkpoints": 0, "groups": 0}
        self.rows = [row("lookup", turns=1, read_bytes=20, read_calls=1, lookups=1, cached_misses=2),
                     row("cached_miss", turns=1, cached_misses=4),
                     row("sample", turns=1, read_bytes=100, read_calls=2, sampled=1)]

    def test_reconcile_distinct_observed_turns(self):
        result = reconcile_window(self.group, self.rows)
        self.assertEqual(result["total"]["read_calls"], 3)
        self.assertEqual(result["categories"]["cached_miss"]["read_bytes"], 0)
        self.assertEqual(total(item for item in self.rows)["read_bytes"], 120)

    def test_only_group_turn_counts_can_drift(self):
        baseline = ["advice_groups window=1 turns=3 read_bytes=120\n", "credit_final file_bytes=1000\n"]
        changed = [baseline[0].replace("turns=3", "turns=4"), baseline[1]]
        self.assertEqual(pacing_drift(baseline, changed), [{"window": 1, "turn_delta": 1}])
        with self.assertRaisesRegex(ValueError, "measured group results"):
            pacing_drift(baseline, [changed[0].replace("120", "121"), baseline[1]])
        with self.assertRaisesRegex(ValueError, "nonpacing"):
            pacing_drift(baseline, [baseline[0], baseline[1].replace("1000", "1001")])

    def test_reject_lost_or_double_counted_traffic(self):
        with self.assertRaisesRegex(ValueError, "does not reconcile"):
            reconcile_window(self.group, self.rows[:-1])
        with self.assertRaisesRegex(ValueError, "repeated turn category"):
            reconcile_window(self.group, self.rows + [self.rows[0]])

    def test_reject_unproven_or_unbounded_lookup(self):
        with self.assertRaisesRegex(ValueError, "cached-only"):
            reconcile_window(self.group, [self.rows[0], dict(self.rows[1], lookups=1), self.rows[2]])
        with self.assertRaisesRegex(ValueError, "lookup opportunity bound"):
            reconcile_window(self.group, [dict(self.rows[0], lookups=2), *self.rows[1:]])
        with self.assertRaisesRegex(ValueError, "duty-only"):
            reconcile_window(self.group, [row("duty", turns=1, read_bytes=1), *self.rows[1:]])


if __name__ == "__main__":
    unittest.main()
