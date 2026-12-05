"""Regression checks for causal ownership-budget scoring and matrix coverage."""

from itertools import product
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from evaluate_ownership_budget import OPERATIONS, POLICIES, SELECTOR_BYTES, parse, scores, select_policy


def synthetic_holdout():
    """Create the exact fixed case and policy coverage with simple verified costs."""
    lines = []
    for unit, packed, operation in product((4096, 65536), (0, 1), OPERATIONS):
        key = f"population=128 unit={unit} packed={packed} operation={operation}"
        lines.append(f"selected_ownership {key} image_read_bytes=50 selector_read_bytes={SELECTOR_BYTES} "
                     f"full_audit_bytes=100 full_total_bytes={100 + SELECTOR_BYTES}")
        for quarters, object_cap in POLICIES:
            cap = 100 * quarters // 4
            admitted = int(cap >= 50)
            comparison = 50 + SELECTOR_BYTES if admitted else cap
            fallback = 0 if admitted else 100 + SELECTOR_BYTES
            lines.append(f"ownership_budget {key} interior_edit=1 quarters={quarters} object_cap={object_cap} "
                         f"prior_full_bytes=100 cap_bytes={cap} admitted={admitted} comparison_read_bytes={comparison} "
                         f"fallback_read_bytes={fallback} total_read_bytes={comparison + fallback} full_total_bytes={100 + SELECTOR_BYTES}")
    return "\n".join(lines) + "\nPASS: 1 prospective ownership budget checks\n"


class OwnershipBudget(unittest.TestCase):
    def test_exact_coverage_and_fallback_scoring(self):
        with TemporaryDirectory() as directory:
            path = Path(directory) / "profile.log"
            path.write_text(synthetic_holdout())
            reference, trials, _ = parse(path, "holdout")
            self.assertEqual((len(reference), len(trials)), (16, 128))
            results, full, shadow = scores(reference, trials)
            self.assertEqual(full, 16 * (100 + SELECTOR_BYTES))
            self.assertEqual(shadow, 16 * (50 + SELECTOR_BYTES))
            self.assertEqual(results[0]["wasted_read_bytes"], 16 * 25)
            self.assertEqual(select_policy(results, full), {"kind": "bounded", "quarters": 2, "object_cap": 0})
            self.assertEqual(select_policy(results, 1), {"kind": "full_only"})

    def test_refuses_incomplete_or_noncausal_rows(self):
        with TemporaryDirectory() as directory:
            path = Path(directory) / "profile.log"
            text = synthetic_holdout()
            for invalid in (text.replace("PASS:", "FAIL:"), text.replace("cap_bytes=25", "cap_bytes=24", 1),
                            text.replace("quarters=1 object_cap=0", "quarters=1 object_cap=1", 1)):
                path.write_text(invalid)
                with self.assertRaises(ValueError):
                    parse(path, "holdout")


if __name__ == "__main__":
    unittest.main()
