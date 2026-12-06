"""Verify disposable compatibility admission without launching a Windows child."""

from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import Mock, patch

import run_packed_inode_compatibility as compatibility


class DisposableAdmission(unittest.TestCase):
    def setUp(self):
        self.programs = {name: Path(name) for name in ("prepacked", "current", "cli")}
        self.progress = {}
        self.slot = Mock(return_value={"active": 1})

    def test_full_model_budget_is_required_before_output_creation(self):
        with TemporaryDirectory() as directory, \
                patch.object(compatibility, "free_fixture_bytes", return_value=(2 * compatibility.MODEL_CAPACITY - 2, 1)), \
                patch.object(compatibility.subprocess, "run") as launch:
            root = Path(directory)
            with self.assertRaisesRegex(RuntimeError, "Insufficient disposable fixture space"):
                compatibility.run_matrix(self.programs, root, self.progress, job_slot=self.slot)
            self.assertEqual(list(root.iterdir()), [])
            self.slot.assert_not_called()
            launch.assert_not_called()

    def test_timeout_retains_partial_output_and_original_error(self):
        self.slot.side_effect = [{"active": 1}, RuntimeError("retirement not confirmed")]
        with TemporaryDirectory() as directory, \
                patch.object(compatibility, "free_fixture_bytes", return_value=(512 * 1024**2, 1)), \
                patch.object(compatibility.subprocess, "run", side_effect=subprocess.TimeoutExpired("owned fixture", 60)):
            root = Path(directory)
            with self.assertRaises(subprocess.TimeoutExpired):
                compatibility.run_matrix(self.programs, root, self.progress, job_slot=self.slot)
            self.assertEqual([path.name for path in root.iterdir()], ["linear-4096-old.inline"])
            self.assertIn("retirement not confirmed", self.progress["invocation"]["job_retirement_error"])

    def test_oversized_serialized_model_is_retained_and_refused(self):
        def produce(_command, *, stdout, **_options):
            stdout.write(bytes(17))
            return subprocess.CompletedProcess([], 0, stderr=b"")

        with TemporaryDirectory() as directory, \
                patch.object(compatibility, "MODEL_CAPACITY", 16), \
                patch.object(compatibility, "free_fixture_bytes", return_value=(1024, 1)), \
                patch.object(compatibility.subprocess, "run", side_effect=produce):
            root = Path(directory)
            with self.assertRaisesRegex(RuntimeError, "Serialized model exceeds its capacity"):
                compatibility.run_matrix(self.programs, root, self.progress, job_slot=self.slot)
            self.assertEqual((root / "linear-4096-old.inline").read_bytes(), bytes(17))
            self.assertEqual(self.slot.call_count, 2)

    def test_codec_profile_requires_raw_reader_before_launch(self):
        with TemporaryDirectory() as directory, patch.object(compatibility.subprocess, "run") as launch:
            root = Path(directory)
            with self.assertRaisesRegex(ValueError, "same-source raw reader"):
                compatibility.run_matrix(self.programs, root, self.progress, job_slot=self.slot, profile="zstd")
            self.assertEqual(list(root.iterdir()), [])
            launch.assert_not_called()
            self.slot.assert_not_called()

    def test_codec_profile_bound_to_child_invocation(self):
        self.programs["raw_reader"] = Path("raw")
        with TemporaryDirectory() as directory, \
                patch.object(compatibility, "free_fixture_bytes", return_value=(512 * 1024**2, 1)), \
                patch.object(compatibility.subprocess, "run", side_effect=subprocess.TimeoutExpired("owned fixture", 60)) as launch:
            with self.assertRaises(subprocess.TimeoutExpired):
                compatibility.run_matrix(self.programs, Path(directory), self.progress,
                                         job_slot=self.slot, profile="lz4")
            self.assertEqual(launch.call_args.args[0], ["prepacked", "make", "4096", "linear", "--profile=lz4"])


if __name__ == "__main__":
    unittest.main()
