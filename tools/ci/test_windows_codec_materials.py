"""Data-only Windows portable receipt tests. No builds, processes or physical fixture."""
import hashlib
import io
from pathlib import Path
import stat
from types import SimpleNamespace
import unittest
from unittest import mock

import check_portable_cpu as portable


class MaterialsTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(__file__).absolute().parent / "virtual-tree"
        self.build = self.root / "build-portable"
        self.exe = self.build / "Release/flitzfs.exe"
        self.cache = self.build / "CMakeCache.txt"
        deps = self.root / ".ci-deps"
        self.zstd = deps / "zstd-build/lib/Release/zstd_static.lib"
        self.lz4 = deps / "lz4-build/Release/lz4.lib"
        self.header = deps / "zstd/lib/zstd_errors.h"
        self.files = {
            self.zstd: b"Z", self.lz4: b"L", self.header: b"E",
            deps / "zstd/lib/zstd.h": b"H", deps / "lz4/lib/lz4.h": b"Q",
            self.cache: (
                "CMAKE_PROJECT_NAME:STATIC=FlitzFS\nCMAKE_GENERATOR_PLATFORM:INTERNAL=x64\n"
                "FLITZFS_PORTABLE_CPU:BOOL=ON\nFLITZFS_WITH_ZSTD:BOOL=ON\nFLITZFS_WITH_LZ4:BOOL=ON\n"
                "FLITZFS_REQUIRE_ZSTD:BOOL=ON\nFLITZFS_REQUIRE_LZ4:BOOL=ON\n"
                f"FLITZFS_LZ4_LIBRARY:FILEPATH={self.lz4.as_posix()}\n"
                f"FLITZFS_ZSTD_LIBRARY:FILEPATH={self.zstd.as_posix()}\n"
                f"FLITZFS_LZ4_INCLUDE:PATH={deps.as_posix()}/lz4/lib\n"
                f"FLITZFS_ZSTD_INCLUDE:PATH={deps.as_posix()}/zstd/lib\n"
                "UNRELATED:STRING=not-in-receipt\n"
            ).encode(),
        }
        self.alias = None
        self.opened = []
        self.env = {"FLITZFS_PORTABLE_ZSTD_HEAD": "a"*40, "FLITZFS_PORTABLE_LZ4_HEAD": "b"*40}
        self.progress = {"commands": ["preserved"]}

    def metadata(self, path):
        if path in self.files:
            return SimpleNamespace(st_mode=stat.S_IFREG, st_size=len(self.files[path]), st_file_attributes=0)
        if any(path in leaf.parents for leaf in self.files):
            return SimpleNamespace(st_mode=stat.S_IFDIR, st_size=0,
                                   st_file_attributes=0x400 if path == self.alias else 0)
        raise FileNotFoundError

    def read(self, path, mode):
        self.assertEqual(mode, "rb")
        self.opened.append(path)
        return io.BytesIO(self.files[path])

    def observe(self):
        with (mock.patch.object(Path, "lstat", autospec=True, side_effect=self.metadata),
              mock.patch.object(Path, "open", autospec=True, side_effect=self.read),
              mock.patch.object(portable, "os", SimpleNamespace(environ=self.env))):
            portable.note_windows_codecs(self.progress, self.root, self.exe)
        self.assertEqual(self.progress["commands"], ["preserved"])
        return self.progress["windows_codec_materials"]

    def test_multi_config_release_and_selected_bytes(self):
        first = self.observe()
        self.assertNotIn("after", first)
        report = self.observe()
        self.assertEqual(report["schema"], "flitzfs.windows-portable-codec-materials.v1")
        self.assertEqual(report["source_commits"], {"zstd":"a"*40, "lz4":"b"*40})
        self.assertTrue(report["same_observations"])
        self.assertCountEqual(self.opened, list(self.files)*2)
        self.assertNotIn("not-in-receipt", str(report))
        for point in "before", "after":
            now = report[point]
            self.assertEqual(now["cmake_cache"]["sha256"], hashlib.sha256(self.files[self.cache]).hexdigest())
            for codec, archive, headers in (("zstd", self.zstd, {"zstd.h", "zstd_errors.h"}),
                                             ("lz4", self.lz4, {"lz4.h"})):
                material = now["codecs"][codec]
                self.assertEqual(set(material["headers"]), headers)
                for expected, identity in [(archive, material["archive"])] + [
                    (self.root / ".ci-deps" / codec / "lib" / key, val)
                    for key, val in material["headers"].items()
                ]:
                    self.assertEqual(identity, {"path": str(expected),
                                                "sha256": hashlib.sha256(self.files[expected]).hexdigest()})

    def test_missing_or_inexact_checkout_has_no_fallback(self):
        self.env = {"FLITZFS_PORTABLE_ZSTD_HEAD": "a"*40+"\n"}
        report = self.observe()
        self.assertEqual(report["source_commits"], {"zstd": None, "lz4": None})
        self.assertIsNotNone(report["before"])

    def test_changed_endpoints_are_not_equivalence(self):
        self.observe()
        self.files[self.header] = b"e"
        self.files[self.lz4] = b"l"
        result = self.observe()
        self.assertIs(result["same_observations"], False)
        self.assertNotEqual(result["before"]["codecs"]["lz4"], result["after"]["codecs"]["lz4"])
        self.assertNotEqual(result["before"]["codecs"]["zstd"], result["after"]["codecs"]["zstd"])

    def test_unavailable_endpoint_is_not_a_match_or_gate(self):
        self.observe()
        del self.files[self.lz4]
        result = self.observe()
        self.assertIsNone(result["after"])
        self.assertIsNone(result["same_observations"])

    def test_no_read_outside_selected_roots_or_through_alias(self):
        original = self.files[self.cache]
        for cache in (
            original.replace(b"/lz4-build/Release", b"/elsewhere/Release"),
            original.replace(b"/lz4-build/Release", b"/lz4-build/../Release"),
            original.replace(b"/lz4/lib", b"/elsewhere/lib"),
            original.replace(b"WITH_LZ4:BOOL=ON", b"WITH_LZ4:BOOL=OFF"),
            original + b"FLITZFS_LZ4_LIBRARY:FILEPATH=unexpected\n",
        ):
            self.progress.pop("windows_codec_materials", None)
            self.files[self.cache] = cache
            self.assertIsNone(self.observe()["before"])
        self.files[self.cache] = original
        self.alias = self.lz4.parent
        self.progress.pop("windows_codec_materials")
        self.assertIsNone(self.observe()["before"])
        self.assertNotIn(self.lz4, self.opened)


if __name__ == "__main__":
    unittest.main()
