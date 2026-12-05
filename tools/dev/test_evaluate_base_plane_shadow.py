"""Synthetic receipt controls; no measured compression results."""
import unittest

from evaluate_base_plane_shadow import read_shadow
from evaluate_numeric_collective import ARMS


def fixture():
    lines = ["named_base_plane unit=4096 files=2"]
    for arm in ARMS:
        grouped = arm == "group_then_cold"
        lines.append(f"protected_layout arm={arm} image_bytes=16384 selector_bytes=8192")
        lines.append(f"base_plane_shadow arm={arm} bases={int(grouped)} wins={int(grouped)} "
                     f"original_base_bytes={8192 if grouped else 0} modeled_base_bytes={2048 if grouped else 0} "
                     f"actual_total=24576 modeled_total={20480 if grouped else 24576} saved={4096 if grouped else 0}")
        if grouped:
            lines.extend([f"numeric_records arm={arm} method=base objects=1 mirrored_stored_bytes=8192",
                          f"base_plane_trial arm={arm} object=1 original=4096 wrapped_bytes=65560 candidate=1024 "
                          "codec=5 charge=1024 evaluated=1 exact=1"])
    lines.append("PASS: 1 automatic group maintenance checks; 0 injected publication cases; model resource observations; memory CPU only")
    return "\n".join(lines).encode()


class TestBaseShadow(unittest.TestCase):
    def test_reconciled(self):
        result = read_shadow(fixture(), "cmake", 4096, "named")
        self.assertEqual(result["shadows"]["group_then_cold"]["saved"], 4096)

    def test_bad_trial(self):
        for before, after in (
            (b"codec=5", b"codec=4"),
            (b"exact=1", b"exact=0"),
            (b"wrapped_bytes=65560", b"wrapped_bytes=65544"),
            (b"charge=1024", b"charge=2048"),
            (b"modeled_base_bytes=2048", b"modeled_base_bytes=4096"),
            (b"saved=4096", b"saved=8192"),
            (b"PASS:", b"FAIL:"),
        ):
            with self.subTest(before=before), self.assertRaises(ValueError):
                read_shadow(fixture().replace(before, after, 1), "cmake", 4096, "named")


if __name__ == "__main__":
    unittest.main()
