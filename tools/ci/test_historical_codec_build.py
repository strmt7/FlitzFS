"""Pure old-script source proof; no historical PowerShell or vendor execution."""
import argparse
from pathlib import Path
import unittest

from historical_codec_build import PINS, identity, supplier_variant, supplier_contract
from retirement_reference import read_regular

ROLE = None
DATA = None


class HistoricalSupplierTests(unittest.TestCase):
    def test_exact_source_variant_and_inverse(self):
        spec = PINS[ROLE]
        self.assertEqual(identity(DATA), spec["original"])
        output = supplier_variant(DATA, ROLE)
        self.assertEqual(identity(output), spec["supplier_variant"])
        for old, new in reversed(spec["edits"]):
            self.assertEqual(output.count(new.encode("ascii")), 1)
            output = output.replace(new.encode("ascii"), old.encode("ascii"), 1)
        self.assertEqual(output, DATA)
        record = supplier_contract(ROLE)
        self.assertEqual(record["historical_commit"], spec["commit"])
        self.assertFalse(record["historical_tracked_source_modified"])
        self.assertFalse(record["archived_binary_replayed"])

    def test_reject_modified_or_already_generated_source(self):
        spec = PINS[ROLE]
        first = spec["edits"][0][0].encode("ascii")
        second = spec["edits"][0][1].encode("ascii")
        for changed in (DATA+b"\n", DATA[:-1], DATA.replace(first, second, 1),
                        DATA.replace(first, first+first, 1), DATA.replace(b"Set-StrictMode", b"Set-StrictM0de", 1),
                        supplier_variant(DATA, ROLE)):
            with self.subTest(length=len(changed)), self.assertRaises(ValueError):
                supplier_variant(changed, ROLE)
        with self.assertRaises(ValueError):
            supplier_variant(DATA, "retirement" if ROLE=="explorer" else "explorer")
        with self.assertRaises(ValueError):
            supplier_variant(DATA, "unrecognized")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("role", choices=tuple(PINS))
    parser.add_argument("source", type=Path)
    args = parser.parse_args()
    ROLE = args.role
    raw = read_regular(args.source)
    DATA = raw
    if identity(DATA) != PINS[ROLE]["original"]:
        canonical = raw.replace(b"\r\n", b"\n")
        if b"\r" in canonical or canonical.replace(b"\n", b"\r\n") != raw or identity(canonical) != PINS[ROLE]["original"]:
            raise ValueError("fixed historical source representation required")
        DATA = canonical
    unittest.main(argv=[__file__], verbosity=2)
