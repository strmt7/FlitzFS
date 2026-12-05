"""Controls for reproducible independent held-out noise fixtures."""

import hashlib
from pathlib import Path
import struct
import tempfile
import unittest

from build_frozen_corpus import append_record
from mix_catalog_heldout_corpus import LIMIT, NOISE_BYTES, NOISE_MEMBERS, mix_fixture


class MixCatalogHeldoutTest(unittest.TestCase):
    def test_verified_source_order_and_separate_noise(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "source.flstree"
            data = bytearray(b"FLSTREE1" + struct.pack("<I", 1))
            append_record(data, "prior/cmake/a", b"frozen source", LIMIT)
            source.write_bytes(data)
            digest = hashlib.sha256(data).hexdigest()
            cmake = mix_fixture(source, digest, "cmake")
            self.assertEqual(cmake, mix_fixture(source, digest, "cmake"))
            self.assertEqual(cmake[12:len(data)], data[12:])
            self.assertEqual(struct.unpack_from("<I", cmake, 8)[0], 1 + NOISE_MEMBERS)
            self.assertNotEqual(cmake[len(data):], mix_fixture(source, digest, "go")[len(data):])
            self.assertEqual(struct.unpack_from("<II", cmake, len(data))[1], NOISE_BYTES)
            with self.assertRaisesRegex(ValueError, "SHA-256"):
                mix_fixture(source, "0" * 64, "cmake")

    def test_reject_reserved_noise_namespace(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "source.flstree"
            data = bytearray(b"FLSTREE1" + struct.pack("<I", 1))
            append_record(data, "mixed-noise/00.bin", b"prior noise", LIMIT)
            source.write_bytes(data)
            with self.assertRaisesRegex(ValueError, "reserved noise"):
                mix_fixture(source, hashlib.sha256(data).hexdigest(), "go")


if __name__ == "__main__":
    unittest.main()
