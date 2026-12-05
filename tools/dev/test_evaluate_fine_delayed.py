"""Controls for qualified geometry, exact fallback and one checked retry."""

import unittest

from evaluate_fine_delayed import compare_qualified
from test_evaluate_ordinal_deferred import arms


def samples():
    eager, delayed = arms()
    delayed.update(price_ties=0, price_retries=0)
    return eager, delayed


class TestFineDelayed(unittest.TestCase):
    def test_fine_tie_read_saving(self):
        eager, delayed = samples()
        delayed["maintenance_reads"] -= 1
        self.assertEqual(compare_qualified(eager, delayed, 4096, "related")["maintenance_reads"], 1)

    def test_checked_retry_bounds(self):
        eager, delayed = samples()
        delayed.update(price_ties=1, price_retries=1, attempted=1)
        self.assertEqual(compare_qualified(eager, delayed, 65536, "related")["size_saved"], 0)
        delayed["price_retries"] = 2
        with self.assertRaises(ValueError):
            compare_qualified(eager, delayed, 65536, "related")

    def test_raw_and_other_geometry_exact(self):
        eager, delayed = samples()
        delayed.update(deferred_groups=0, history_only_groups=0)
        for unit, raw in ((8192, False), (16384, False), (32768, False), (4096, True)):
            self.assertEqual(compare_qualified(eager, delayed, unit, "related", raw)["size_saved"], 0)
        delayed["postings"] += 1
        for unit, raw in ((8192, False), (16384, False), (32768, False), (4096, True)):
            with self.assertRaises(ValueError):
                compare_qualified(eager, delayed, unit, "related", raw)

    def test_unrelated_posting_drift_refused(self):
        eager, delayed = samples()
        for arm in (eager, delayed):
            arm.update(nominations=0, history_groups=0)
        delayed.update(deferred_groups=0, history_only_groups=0)
        self.assertEqual(compare_qualified(eager, delayed, 4096, "unrelated")["size_saved"], 0)
        delayed["postings"] += 1
        with self.assertRaises(ValueError):
            compare_qualified(eager, delayed, 4096, "unrelated")


if __name__ == "__main__":
    unittest.main()
