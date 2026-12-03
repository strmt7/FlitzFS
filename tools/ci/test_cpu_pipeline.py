#!/usr/bin/env python3
"""Check failure evidence from the bounded CPU comparison."""

import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


SCRIPT = Path(__file__).with_name("compare_cpu_pipeline.py")


class ComparisonFailure(unittest.TestCase):
    def run_comparison(self, *, noisy_baseline=False):
        root = Path(tempfile.mkdtemp(prefix="flitzfs-cpu-comparison-test-", dir=os.environ.get("RUNNER_TEMP")))
        baseline, candidate = root / "baseline", root / "candidate"
        for binary, byte in ((baseline, b"A"), (candidate, b"B")):
            noise = noisy_baseline and binary == baseline
            with binary.open("x", encoding="utf-8") as stream:
                stream.write(f"""#!{sys.executable}
import pathlib, sys
if sys.argv[1] == "pack":
    with pathlib.Path(sys.argv[3]).open("xb") as archive:
        archive.write({byte!r})
    if {noise!r}:
        sys.stdout.buffer.write(b"x" * 65537)
if sys.argv[1] == "extract":
    source = pathlib.Path(sys.argv[2]).parent / "text-pattern.input"
    with pathlib.Path(sys.argv[3]).open("xb") as restored:
        restored.write(source.read_bytes())
""")
            binary.chmod(0o700)
        report = root / "success.json"
        result = subprocess.run([sys.executable, "-B", str(SCRIPT), "--baseline", str(baseline),
                                 "--candidate", str(candidate), "--output", str(report),
                                 "--fixture-parent", str(root)], capture_output=True, timeout=15)
        self.assertNotEqual(result.returncode, 0)
        self.assertFalse(report.exists())
        failure = json.loads(result.stdout)
        fixture = Path(failure["fixture_directory"])
        self.assertEqual(fixture.parent, root)
        self.assertEqual(json.loads((fixture / "failure.json").read_bytes()), failure)
        return root, fixture, failure

    def clean_checked_fixture(self, root, fixture):
        for path in fixture.iterdir():
            path.unlink()
        fixture.rmdir()
        (root / "baseline").unlink()
        (root / "candidate").unlink()
        root.rmdir()

    def test_equal_size_mismatch_keeps_both_complete_archives(self):
        root, fixture, failure = self.run_comparison()
        self.assertEqual(failure["active_case"], {"fixture": "text-pattern", "chunk_kib": 4,
                                                  "trial": 0, "operation": "archive-parity"})
        self.assertEqual((fixture / "text-pattern-4-0-baseline.flfs").read_bytes(), b"A")
        self.assertEqual((fixture / "text-pattern-4-0-candidate.flfs").read_bytes(), b"B")
        self.assertEqual((fixture / "text-pattern.input").stat().st_size, 8 * 1024**2)
        self.clean_checked_fixture(root, fixture)

    def test_output_budget_keeps_partial_archive_and_child_output(self):
        root, fixture, failure = self.run_comparison(noisy_baseline=True)
        self.assertEqual(failure["active_case"]["operation"], "pack")
        self.assertEqual(failure["active_case"]["lane"], "baseline")
        self.assertEqual(failure["error"], "Unexpected comparison output volume")
        self.assertEqual((fixture / "text-pattern-4-0-baseline.flfs").read_bytes(), b"A")
        self.assertEqual((fixture / "stdout.log").read_bytes(), b"x" * 65537)
        self.clean_checked_fixture(root, fixture)


if __name__ == "__main__":
    unittest.main()
