"""Check exact no-gain proof and funded publication receipt admission."""

import unittest

from evaluate_cold_allocation import validate


def receipt():
    row = dict(exact=1, funded=1, original=655360, shadow=655360, exact_lower_end=655360,
               estimated_lower_end=655360, unit=65536, before_charge=159208, shadow_charge=141287,
               rank_saved=13133, rank_compared=116971, rank_admit=1, rank_samples=8, data_records=11,
               grouped_records=0, phase11=12, source_writes=0, source_fences=0, published=0, ready=0,
               selected=655360, next_settlement=0, settled=0)
    row.update({f"{area}_{metric}": 0 for area in ("target", "head", "advice")
                for metric in ("writes", "fences")})
    return row


class ColdAllocationReceipts(unittest.TestCase):
    def test_no_gain(self):
        validate(receipt())

    def test_estimate_alone_not_proof(self):
        row = receipt()
        row["exact_lower_end"] -= 131072
        with self.assertRaises(ValueError):
            validate(row)

    def test_decline_writes(self):
        row = receipt()
        row["advice_writes"] = 131072
        with self.assertRaises(ValueError):
            validate(row)

    def test_publish(self):
        row = receipt()
        row.update(published=1, ready=1, selected=524288, shadow=524288, exact_lower_end=524288,
                   target_writes=532480, head_writes=131072, advice_writes=131072, next_settlement=462848)
        validate(row)
        row["selected"] = 655360
        with self.assertRaises(ValueError):
            validate(row)


if __name__ == "__main__":
    unittest.main()
