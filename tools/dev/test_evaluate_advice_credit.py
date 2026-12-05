"""Controls for high-credit owner history and durable advice reconciliation."""

from pathlib import Path
import tempfile
import unittest

from evaluate_advice_credit import WINDOW_BYTES, load_credit_arm


def receipt(cadence, mode):
    """Return a four-window receipt with exact bulk and quiet input."""
    initial = 7_000_000
    bulk = initial + 3 * 24 * 2 * WINDOW_BYTES
    first_ready = 1 if mode == "eager" or cadence == 0 else (2 if cadence == 2 else 0)
    yield (f"credit_cadence unit=4096 mode={mode} cadence={cadence} files=24 input_bytes={initial} "
           "quiet_windows=4 bulk_passes=3 physical_limit=335544320 image_limit=134217728")
    yield (f"credit_bulk input={bulk} file_bytes=1024 advice_bytes={WINDOW_BYTES if mode == 'eager' else 0} "
           f"pending={int(mode == 'deferred')} verified_reads=1000 map_reads=32 "
           "read_calls=5 read_bytes=100 written_bytes=200 fences=1")
    for index in range(4):
        window = index + 1
        owner = index // cadence + 2 if cadence else 1
        reopened = int(bool(cadence and index % cadence == 0))
        deferred = int(mode == "deferred" and (not first_ready or window <= first_ready))
        floor = bulk + index // cadence * cadence * WINDOW_BYTES if cadence else 0
        ready = int(bool(first_ready and window >= first_ready))
        funded = int(mode == "deferred" and window == first_ready)
        yield (f"credit_owner window={window} owner={owner} reopened={reopened} deferred={deferred} "
               f"loss_baseline={floor if deferred else 0} settled_input=0")
        matching = int(mode == "eager" and window > 1)
        yield (f"credit_scrub_probe window={window} turns=1 records=1 verified_bytes=100 "
               f"matching_cursor={matching} saved_after={10 if matching else 0} first_object=11 checkpoints=0 read_bytes=32")
        yield f"advice_foreground window={window} input={WINDOW_BYTES}"
        yield (f"advice_offer window={window} funded={funded} materialized={funded} ready={ready} "
               f"deferred={int(mode == 'deferred' and not ready)} "
               f"settled_input={(bulk if cadence else 0) + 2 * WINDOW_BYTES if funded else 0} "
               "read_bytes=0 written_bytes=0 fences=0")
        yield f"advice_groups window={window} turns=1 samples=1 reused=0 groups=0 restored=0 checkpoints=0"
        yield (f"advice_scrub window={window} turns=96 records=96 verified_bytes=500 "
               "matching_cursor=0 saved_after=0 first_object=1 checkpoints=0 read_bytes=50")
        yield (f"credit_window window={window} owner={owner} input={bulk + window * WINDOW_BYTES} "
               f"file_bytes=1024 advice_bytes={ready * WINDOW_BYTES} verified_reads=1000 map_reads=32 "
               "read_calls=5 read_bytes=100 written_bytes=200 fences=1")
    owners = 1 + (4 // cadence if cadence else 0)
    yield (f"credit_final windows=4 owners={owners} first_ready={first_ready} input={bulk + 4 * WINDOW_BYTES} "
           f"file_bytes=1024 read_bytes=500 read_calls=25 written_bytes=1000 fences=5 image_digest={'a' * 64}")
    yield "PASS advice_credit_exact=1"


class AdviceCreditTest(unittest.TestCase):
    def score(self, content, cadence, mode):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "fixture.log"
            path.write_text(content, encoding="utf-8")
            return load_credit_arm(path, 4096, cadence, mode)

    def test_old_input_not_reused(self):
        value = "\n".join(receipt(1, "deferred"))
        result = self.score(value, 1, "deferred")
        self.assertEqual((result["owners"], result["first_ready"], result["quiet_read_bytes"]), (5, 0, 400))
        with self.assertRaisesRegex(ValueError, "historical input"):
            self.score(value.replace(f"loss_baseline={result['bulk_input']}", "loss_baseline=0", 1), 1, "deferred")

    def test_two_windows_fund_only_fresh_input(self):
        value = "\n".join(receipt(2, "deferred"))
        result = self.score(value, 2, "deferred")
        self.assertEqual(result["first_ready"], 2)
        with self.assertRaisesRegex(ValueError, "incorrect funded settlement"):
            self.score(value.replace(f"settled_input={result['bulk_input'] + 2 * WINDOW_BYTES}",
                                     f"settled_input={2 * WINDOW_BYTES}"), 2, "deferred")

    def test_restore_witness_and_counter_reconciliation(self):
        value = "\n".join(receipt(1, "eager"))
        result = self.score(value, 1, "eager")
        self.assertEqual(result["confirmed_reopened_scrub_cursors"], 3)
        with self.assertRaisesRegex(ValueError, "unreconciled provider counters"):
            self.score(value.replace("read_calls=25", "read_calls=26"), 1, "eager")
        with self.assertRaisesRegex(ValueError, "unbounded quiet work"):
            self.score(value.replace("turns=96", "turns=97", 1), 1, "eager")


if __name__ == "__main__":
    unittest.main()
