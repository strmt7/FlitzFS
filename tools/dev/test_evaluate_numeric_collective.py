"""Synthetic parser controls; no timings or measured compression claims."""
import unittest

from evaluate_numeric_collective import ARMS, COLLECTIVE, PAIR_METHODS, read_profile


def fixture():
    lines = ["numeric_collective cohort=calibrated unit=4096 related=1 files=8 extents_per_file=2 seed_version=1 cold_planes=1"]
    for file in range(1, 8):
        for block in range(2):
            for method in PAIR_METHODS:
                lines.append(f"numeric_pair file={file} block={block} method={method} frame_bytes=500 exact=1")
    for arm in ARMS:
        group = arm in COLLECTIVE
        image = 8192 if group else 16384
        data = 4096 if group else 8192
        lines.append(f"protected_layout arm={arm} objects=20 image_bytes={image} selector_bytes=8192 "
                     f"mirrored_data_object_bytes={data} mirrored_metadata_object_bytes=0 "
                     f"record_index_and_padding_bytes={image-data}")
        method = "delta" if group else "ordinary"
        lines.append(f"numeric_records arm={arm} method={method} objects=16 mirrored_stored_bytes={data-1024 if group else data}")
        if group:
            lines.append(f"numeric_records arm={arm} method=base objects=2 mirrored_stored_bytes=1024")
        if arm in ("cold_only", "group_then_cold", "cold_then_group"):
            lines.append(f"cold_order arm={arm} settled={image} selector=8192 cpu_exact=1 selected=1")
        if arm.startswith("independent_level_"):
            lines.append(f"independent_reencode level={arm[-1]} image_bytes={image} selector_bytes=8192 cpu_exact=1")
    lines.append("similarity_packing files=8 after_compacted=8192 before_compacted=16384 selector_bytes=8192 "
                 "input_bytes=1048576 members=16 cpu_exact=1 retained_snapshot_exact=1 idle_io=0")
    lines.append("PASS: 1 automatic group maintenance checks; 0 injected publication cases; model resource observations; memory CPU only")
    return "\n".join(lines).encode()


class TestNumericCollective(unittest.TestCase):
    def test_reconciled(self):
        result = read_profile(fixture(), "calibrated", 4096, True)
        self.assertEqual((result["independent_best"], result["collective_best"], result["saving"]), (24576, 16384, 8192))

    def test_malformed(self):
        for before, after in (
            (b"frame_bytes=500 exact=1", b"frame_bytes=0 exact=1"),
            (b"mirrored_stored_bytes=3072", b"mirrored_stored_bytes=8192"),
            (b"objects=16 mirrored_stored_bytes", b"objects=15 mirrored_stored_bytes"),
            (b"after_compacted=8192", b"after_compacted=16384"),
            (b"seed_version=1", b"seed_version=2"),
            (b"retained_snapshot_exact=1", b"retained_snapshot_exact=0"),
            (b"selected=1", b"selected=0"),
            (b"PASS:", b"FAIL:"),
        ):
            with self.subTest(before=before):
                with self.assertRaises(ValueError):
                    read_profile(fixture().replace(before, after, 1), "calibrated", 4096, True)


if __name__ == "__main__":
    unittest.main()
