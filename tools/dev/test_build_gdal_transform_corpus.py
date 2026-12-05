"""Offline checks for the exact publisher corpus reconstruction."""

import hashlib
import struct
import unittest
from unittest.mock import patch

from build_gdal_transform_corpus import build


class GDALFixture(unittest.TestCase):
    def test_exact_inventory(self):
        data = b"binary fixture"
        records = [dict(name=f"data/file{i}", path=f"autotest/gdrivers/data/file{i}",
                        bytes=len(data), git_blob="0"*40, sha256=hashlib.sha256(data).hexdigest())
                   for i in range(10)]
        expected = bytearray(b"FLSTREE1"+struct.pack("<I", len(records)))
        for row in records:
            name = row["name"].encode()
            expected.extend(struct.pack("<II", len(name), len(data)))
            expected.extend(name)
            expected.extend(data)
        manifest = dict(schema=1, publisher="OSGeo/gdal", commit="1"*40, records=records,
                        fixture_bytes=len(expected), fixture_sha256=hashlib.sha256(expected).hexdigest())
        with patch("build_gdal_transform_corpus.publisher_bytes", return_value=data):
            self.assertEqual(build(manifest), expected)
        with patch("build_gdal_transform_corpus.publisher_bytes", return_value=b"wrong"):
            with self.assertRaises(ValueError):
                build(manifest)


if __name__ == "__main__":
    unittest.main()
