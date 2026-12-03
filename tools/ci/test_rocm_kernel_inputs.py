#!/usr/bin/env python3
"""CPU-only checks for the bytes named in ROCm compiler receipts."""

import hashlib
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from qualify_rocm_sdk import KERNEL_SOURCES, stage_kernel_sources, verify_kernel_sources


class KernelInputs(unittest.TestCase):
    def setUp(self):
        fixture = tempfile.TemporaryDirectory(prefix="flitzfs-rocm-inputs-")
        self.addCleanup(fixture.cleanup)
        root = Path(fixture.name).resolve()
        self.repo = root / "source"
        self.staged = root / "staged"
        for original, _ in KERNEL_SOURCES:
            path = self.repo / original
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes((original + "\n").encode())

    def test_receipt_matches_each_staged_file(self):
        records = stage_kernel_sources(self.repo, self.staged)
        self.assertEqual(len(records), 8)
        for (original, relative), record in zip(KERNEL_SOURCES, records, strict=True):
            data = (self.staged / relative).read_bytes()
            self.assertEqual(data, (self.repo / original).read_bytes())
            self.assertEqual(record, dict(path=original, bytes=len(data), sha256=hashlib.sha256(data).hexdigest()))
        verify_kernel_sources(self.repo, self.staged, records)

    def test_source_change_after_read_does_not_change_the_staged_digest(self):
        original, relative = KERNEL_SOURCES[0]
        source = self.repo / original
        target = self.staged / relative
        data = source.read_bytes()
        real_open = Path.open

        def mutate_at_staging(path, mode="r", *args, **kwargs):
            if path == target and mode == "xb":
                source.write_bytes(b"!" + data[1:])
            return real_open(path, mode, *args, **kwargs)

        with patch.object(Path, "open", mutate_at_staging):
            records = stage_kernel_sources(self.repo, self.staged)
        self.assertEqual(target.read_bytes(), data)
        self.assertEqual(records[0]["sha256"], hashlib.sha256(data).hexdigest())
        with self.assertRaisesRegex(RuntimeError, "ROCm kernel input changed"):
            verify_kernel_sources(self.repo, self.staged, records)

    def test_changed_staged_header_is_refused_after_compilation(self):
        records = stage_kernel_sources(self.repo, self.staged)
        _, relative = KERNEL_SOURCES[-1]
        path = self.staged / relative
        data = path.read_bytes()
        path.write_bytes(b"!" + data[1:])
        with self.assertRaisesRegex(RuntimeError, "ROCm kernel input changed"):
            verify_kernel_sources(self.repo, self.staged, records)

    def test_oversized_source_is_refused_before_it_is_read_or_staged(self):
        original, relative = KERNEL_SOURCES[0]
        path = self.repo / original
        with path.open("r+b") as output:
            output.truncate(1024 * 1024 + 1)
        with patch.object(Path, "open", side_effect=AssertionError("oversized source opened")), \
             self.assertRaisesRegex(ValueError, "regular-file bound"):
            stage_kernel_sources(self.repo, self.staged)
        self.assertFalse((self.staged / relative).exists())


if __name__ == "__main__":
    unittest.main()
