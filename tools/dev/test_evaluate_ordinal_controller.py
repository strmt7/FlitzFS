"""Synthetic validation controls for matched ordinal-controller receipts."""
import copy
import unittest

from evaluate_ordinal_controller import compare, read_arm
from test_evaluate_numeric_collective import fixture


def arm(enabled):
    lines = fixture().decode().splitlines()
    for i, line in enumerate(lines):
        if line.startswith("similarity_packing "):
            lines[i] += " attempts=1 maintenance_read_bytes=500 maintenance_read_calls=6 maintenance_write_bytes=100"
        elif line.startswith("cold_order "):
            lines[i] += " range_read_bytes=600"
            if "arm=cold_then_group " in line:
                lines[i] += " groups=1"
    for name in ("cold_then_group", "group_only"):
        lines.insert(-1, f"ordinal_controller arm={name} enabled={int(enabled)} samples={2 if enabled else 0} "
                         f"postings={4 if enabled else 0} nominations={int(enabled)} "
                         f"peak_samples={2 if enabled else 0} peak_grant={2 if enabled else 0} "
                         f"peak_granted_bytes={4096 if enabled else 0} published=1 attempted=1")
    return "\n".join(lines).encode()


class TestOrdinalController(unittest.TestCase):
    def test_related(self):
        a = read_arm(arm(False), "calibrated", "related", 4096, False)
        b = read_arm(arm(True), "calibrated", "related", 4096, True)
        self.assertFalse(any(compare(a, b, "related")["saving"].values()))

    def test_reject_changes(self):
        a = read_arm(arm(False), "calibrated", "related", 4096, False)
        b = read_arm(arm(True), "calibrated", "related", 4096, True)
        with self.assertRaises(ValueError):
            compare(a, b, "unrelated")
        wrong = copy.deepcopy(b)
        wrong["totals"]["group_only"] += 4096
        with self.assertRaises(ValueError):
            compare(a, wrong, "related")
        wrong = copy.deepcopy(b)
        wrong["layout"]["cold_only"]["image_bytes"] += 4096
        with self.assertRaises(ValueError):
            compare(a, wrong, "related")
        for before, after in (
            (b"peak_samples=2", b"peak_samples=3"),
            (b"attempted=1", b"attempted=0"),
            (b"cpu_exact=1", b"cpu_exact=0"),
            (b"retained_snapshot_exact=1", b"retained_snapshot_exact=0"),
        ):
            with self.subTest(before=before), self.assertRaises(ValueError):
                read_arm(arm(True).replace(before, after, 1), "calibrated", "related", 4096, True)


if __name__ == "__main__":
    unittest.main()
