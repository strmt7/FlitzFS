"""Check exact selected transform inventories and refusal semantics."""

import unittest

from evaluate_transform_shadow import validate


def fixture():
    record = dict(object=3, base=1, inode=0, block=0, original=100, existing=90,
                  byte_best=80, bit_best=90, local_best=90, shadow=80, examined=18,
                  local_trials=0, baseline_evaluated=1, bits=0, local=0)
    record.update({f"w{i}": 80 if i == 0 else 0 for i in range(18)})
    summary = dict(exact=1, eligible=1, ordinary=0, bases=1, image=16384,
                   existing_image=16384, byte_image=8192, global_image=8192, shadow_image=8192,
                   original_charge=100, existing_charge=90, shadow_charge=80, trials=18,
                   local_trials=0, bit_wins=0, local_wins=0, existing_wins=1, transform_wins=1)
    return summary, [record], [dict(object=4, inode=7, block=0, base=3)]


class ShadowReceipts(unittest.TestCase):
    def test_exact(self):
        validate(*fixture())

    def test_missing_dependency(self):
        summary, rows, deps = fixture()
        deps[0]["base"] = 8
        with self.assertRaises(ValueError):
            validate(summary, rows, deps)

    def test_selected_lower_charge(self):
        summary, rows, deps = fixture()
        rows[0]["shadow"] = 85
        with self.assertRaises(ValueError):
            validate(summary, rows, deps)

    def test_incomplete_baseline(self):
        summary, rows, deps = fixture()
        rows[0]["baseline_evaluated"] = 0
        with self.assertRaises(ValueError):
            validate(summary, rows, deps)


if __name__ == "__main__":
    unittest.main()
