"""Focused controls for the matched dense advice receipt evaluator."""

from pathlib import Path
import tempfile
import unittest

from evaluate_advice_cadence import WINDOW_BYTES, fields, load_arm


def short_restart_receipt():
    """Construct two unfunded windows in distinct owners with reconciled counters."""
    yield f"advice_cadence unit=4096 mode=deferred cadence=1 files=1 input_bytes={2 * WINDOW_BYTES}"
    for window in (1, 2):
        yield (f"advice_owner window={window} owner={window} deferred=1 "
               f"loss_baseline={(window - 1) * WINDOW_BYTES} settled_input=0")
        yield f"advice_foreground window={window} input={WINDOW_BYTES}"
        yield (f"advice_offer window={window} funded=0 materialized=0 ready=0 deferred=1 "
               "settled_input=0 read_bytes=0 written_bytes=0 fences=0")
        yield f"advice_groups window={window} turns=1 samples=1 reused=0 groups=0 restored=0 checkpoints=0"
        yield (f"advice_scrub window={window} turns=8 records=8 verified_bytes=500 "
               "matching_cursor=0 saved_after=0 first_object=1 checkpoints=0")
        yield (f"advice_window window={window} owner={window} input={window * WINDOW_BYTES} "
               "file_bytes=1024 advice_bytes=0 verified_reads=1024 map_reads=32 "
               "read_calls=5 read_bytes=100 written_bytes=200 fences=1")
    yield ("advice_final windows=2 owners=2 first_ready=0 file_bytes=1024 read_bytes=200 "
           f"read_calls=10 written_bytes=400 fences=2 image_digest={'a' * 64}")
    yield "PASS advice_cadence_exact=1"


class AdviceCadenceTest(unittest.TestCase):
    def score(self, content):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "fixture.log"
            path.write_text(content, encoding="utf-8")
            return load_arm(path, 4096, 1, "deferred")

    def test_exact_short_restart(self):
        result = self.score("\n".join(short_restart_receipt()))
        self.assertEqual((result["owners"], result["first_ready"], result["file_byte_windows"]), (2, 0, 2048))
        self.assertEqual(result["scrub_records"], 16)

    def test_reject_reused_input_and_spurious_io(self):
        receipt = "\n".join(short_restart_receipt())
        with self.assertRaisesRegex(ValueError, "old input reused"):
            self.score(receipt.replace(f"loss_baseline={WINDOW_BYTES}", "loss_baseline=0"))
        with self.assertRaisesRegex(ValueError, "performed I/O"):
            self.score(receipt.replace("read_bytes=0 written_bytes=0", "read_bytes=1 written_bytes=0", 1))
        with self.assertRaisesRegex(ValueError, "unreconciled"):
            self.score(receipt.replace("read_calls=10", "read_calls=11"))

    def test_reject_duplicate_or_unmapped_transition(self):
        receipt = "\n".join(short_restart_receipt())
        with self.assertRaisesRegex(ValueError, "duplicate field"):
            fields("advice_offer window=1 window=2")
        with self.assertRaisesRegex(ValueError, "incorrect advisory transition"):
            self.score(receipt.replace("advice_bytes=0", "advice_bytes=131072", 1))
        with self.assertRaisesRegex(ValueError, "missing or out-of-order window"):
            self.score(receipt.replace("advice_groups window=1", "advice_groups window=2"))


if __name__ == "__main__":
    unittest.main()
