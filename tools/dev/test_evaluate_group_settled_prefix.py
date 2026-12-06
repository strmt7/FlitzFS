"""Require real allocation, immutable control and complete read pairs."""
import unittest
from evaluate_group_settled_prefix import validate_arm


class SettledPrefix(unittest.TestCase):
    def test_closure(self):
        summary = dict(arm="grouped", unit=4096, bases=1, packed=0, members=2, packed_members=0,
                       trials=1, wins=1, stored_saved=500, baseline=65536, predicted=57344, actual=57344,
                       capability_before=4, capability_after=8, private_writes=4096, private_fences=4, exact=1)
        prior = dict(arm="grouped", unit=4096, groups=1, packed=0, members=2, packed_members=0,
                     actual_end=65536, control_end=57344, control_wins=1, actual_stored=800, control_stored=300)
        reads = [dict(arm=a, mode=m, trace=t, requests=8 if t=="short" else 1,
                      ticks=1, ticks_per_second=1000000, read_bytes=1024, read_calls=2, exact=1)
                 for a in ("baseline", "recoded") for m in ("direct", "batch") for t in ("whole", "short")]
        timing = dict(trial_ticks=2, total_ticks=5, ticks_per_second=1000000)
        validate_arm(summary, reads, timing, prior)
        for key, value in (("actual", 65536), ("capability_after", 7), ("wins", 2), ("members", 3)):
            with self.subTest(key=key), self.assertRaises(ValueError):
                validate_arm(dict(summary, **{key:value}), reads, timing, prior)
        with self.assertRaises(ValueError):
            validate_arm(summary, reads[:-1], timing)
        with self.assertRaises(ValueError):
            validate_arm(summary, [dict(reads[0],requests=9), *reads[1:]], timing)


if __name__ == "__main__":
    unittest.main()
