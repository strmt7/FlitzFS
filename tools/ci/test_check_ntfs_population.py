#!/usr/bin/env python3
"""Exercise the independent matched-population receipt checks without Windows."""
import hashlib
import json
from pathlib import Path
import struct
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import MagicMock, Mock, patch

import check_ntfs_population as population
from check_ntfs_population import (FILES, POPULATION_BLAKE3, named_fixture, operation_plan,
                                  verify_mounted_prefix, verify_named_pair, verify_native_summary,
                                  verify_pair, verify_transcript)


def encode(rows):
    return ("\n".join(json.dumps(row) for row in rows) + "\n").encode()


def fixture():
    rows, writes = [], {}
    for i, (operation, path, count, status, target) in enumerate(operation_plan(), 1):
        row = dict(id=i, cycle=1, operation=operation, path=path, status=status,
                   offset=0, requested=count, transferred=count)
        if target:
            row["target"] = target
        if operation == "write":
            writes[path] = row["blake3"] = hashlib.sha256(f"{path}:{count}".encode()).hexdigest()
        elif operation == "rename_replace":
            writes[target] = writes.pop(path)
        elif operation == "read":
            row["blake3"] = writes[path]
        rows.append(row)
    final, _ = verify_transcript(encode(rows))
    def allocation(compressed):
        mode = 0x800 if compressed else 0
        return [dict(path="Population", attributes=0x10 | mode, format=2 if compressed else 0,
                     logical=0, allocation=0, stored=0)] + [
            dict(path=path, attributes=0x20 | mode, format=2 if compressed else 0,
                 logical=count, allocation=4096, stored=count)
            for path, (count, _) in final.items()
        ]
    return rows, allocation(False), allocation(True)


class PopulationSupervisorTests(unittest.TestCase):
    def test_refusal_retains_partial_transcript_before_reporting(self):
        parser = Mock()
        parser.parse_args.return_value = Mock(named_corpus=None, named_fixture=None, mounted_transcript=None)
        process = Mock()
        process.check_output.return_value = "source\ntree\n"
        detail = "insufficient development-output free space"
        refusal = Mock(returncode=1, stdout="", stderr=f"private-path\nRuntimeError: {detail}\n")
        process.run.side_effect = [None, refusal]
        root, work, evidence = MagicMock(), MagicMock(), MagicMock()
        root.resolve.return_value = root
        root.__truediv__.side_effect = {"trial": work, "evidence": evidence}.__getitem__
        work.__truediv__.return_value.is_file.side_effect = [True, False, False, False]
        system = SimpleNamespace(name="nt", environ={"RUNNER_TEMP": "fixture"})
        with patch.multiple(population, os=system, Path=Mock(return_value=root), tempfile=Mock(),
                            argparse=Mock(ArgumentParser=Mock(return_value=parser)), subprocess=process,
                            read_bounded=Mock(return_value=b"partial")), patch("builtins.print") as echo:
            with self.assertRaises(RuntimeError) as caught:
                population.main()
        self.assertEqual(str(caught.exception), f"Windows supervisor returned no receipt (exit 1): {detail}")
        self.assertEqual(process.run.call_count, 2)  # Git diff, then the one supervisor.
        evidence.__truediv__.assert_called_once_with("plain-client.jsonl")
        output = evidence.__truediv__.return_value.open
        output.assert_called_once_with("xb")
        output.return_value.__enter__.return_value.write.assert_called_once_with(b"partial")
        echo.assert_called_once_with(f"Population fixture: {root}", flush=True)


class PopulationReceiptTests(unittest.TestCase):
    def test_exact_pair(self):
        rows, plain, compressed = fixture()
        pair = verify_pair(encode(rows), encode(rows), encode(plain), encode(compressed))
        self.assertEqual(pair["operations"], 4109)
        self.assertEqual(pair["plain"]["files"], FILES)
        self.assertEqual(pair["plain"]["logical_bytes"], pair["compressed"]["logical_bytes"])

    def test_changed_arm_and_changed_operation(self):
        rows, plain, compressed = fixture()
        other = [dict(row) for row in rows]
        other[-1]["blake3"] = "f" * 64
        with self.assertRaisesRegex(ValueError, "different operation"):
            verify_pair(encode(rows), encode(other), encode(plain), encode(compressed))
        with self.assertRaisesRegex(ValueError, "changed last written bytes"):
            verify_pair(encode(other), encode(other), encode(plain), encode(compressed))
        rows[3]["status"] = 1
        with self.assertRaisesRegex(ValueError, "operation differs"):
            verify_pair(encode(rows), encode(rows), encode(plain), encode(compressed))

    def test_mode_attribute_and_eof(self):
        rows, plain, compressed = fixture()
        for key, value, error in (("format", 0, "compression mode"),
                                  ("attributes", 0x20, "compression mode"),
                                  ("logical", 1, "Allocation EOF")):
            with self.subTest(key=key):
                other = [dict(row) for row in compressed]
                other[1][key] = value
                with self.assertRaisesRegex(ValueError, error):
                    verify_pair(encode(rows), encode(rows), encode(plain), encode(other))

    def test_missing_or_duplicate_inventory(self):
        rows, plain, compressed = fixture()
        for other in (compressed[:-1], compressed[:-1] + [compressed[-2]]):
            with self.assertRaisesRegex(ValueError, "inventory|path differs"):
                verify_pair(encode(rows), encode(rows), encode(plain), encode(other))

    def test_mounted_prefix(self):
        rows, _, _ = fixture()
        data = encode(rows)
        self.assertEqual(verify_mounted_prefix(data, data + b'{"later_cycle":2}\n')["operations"], 4109)
        for other in (data[:-1], b'changed\n' + data):
            with self.assertRaisesRegex(ValueError, "prefix differs"):
                verify_mounted_prefix(data, other)

    def test_frozen_native_summary(self):
        log = "ntfs_population_reference volume_serial=123 allocation_unit=4096 native_compression=1\n"
        for arm in ("plain", "compressed"):
            log += f"ntfs_population_reference mode={arm} files=1024 records=4109 blake3={POPULATION_BLAKE3}\n"
        self.assertEqual(verify_native_summary(log, 4109)["allocation_unit"], 4096)
        with self.assertRaisesRegex(ValueError, "frozen witness"):
            verify_native_summary(log.replace(POPULATION_BLAKE3, "a" * 64), 4109)

    def test_named_pair(self):
        payloads = {"prior/Modules/a.cmake": b"old\n", "current/Modules/a.cmake": b"new\n"}
        data = b"FLSTREE1" + struct.pack("<I", len(payloads))
        records = {}
        for name, payload in payloads.items():
            path = name.encode("ascii")
            data += struct.pack("<II", len(path), len(payload)) + path + payload
            records[name] = dict(bytes=len(payload), sha256=hashlib.sha256(payload).hexdigest())
        manifest = dict(schema=1, records=records, fixtures={"ordered": dict(
            files=list(payloads), fixture_bytes=len(data), fixture_sha256=hashlib.sha256(data).hexdigest())})
        final, directories = named_fixture(data, manifest, "ordered")
        with self.assertRaisesRegex(ValueError, "differs from its manifest"):
            named_fixture(data[:-1], manifest, "ordered")
        work = Path(tempfile.mkdtemp(prefix="flitzfs-named-receipt-"))
        artifacts = {}
        log = ""
        for arm in ("plain", "compressed"):
            mode = 0x800 if arm == "compressed" else 0
            root = work / arm
            root.mkdir()
            for directory in directories:
                (root / directory).mkdir()
            for name, payload in payloads.items():
                with (root / name).open("xb") as output:
                    output.write(payload)
            rows = [dict(path=path, attributes=0x10 | mode, format=2 if mode else 0,
                         logical=0, allocation=0, stored=0) for path in directories]
            rows.extend(dict(path=path, attributes=0x20 | mode, format=2 if mode else 0,
                             logical=count, allocation=4096, stored=count) for path, (count, _) in final.items())
            artifacts[f"{arm}-allocation.jsonl"] = encode(rows)
            log += f"ntfs_named_reference mode={arm} files=2 directories=4 logical_bytes=8\n"
        pair = verify_named_pair(work, artifacts, final, directories, log)
        self.assertEqual((pair["files"], pair["directories"], pair["plain"]["logical_bytes"]), (2, 4, 8))
        with self.assertRaisesRegex(ValueError, "summaries differ"):
            verify_named_pair(work, artifacts, final, directories, log.replace("logical_bytes=8", "logical_bytes=9"))
        extra = work / "plain" / "unexpected-directory"
        extra.mkdir()
        with self.assertRaisesRegex(ValueError, "inventory differs"):
            verify_named_pair(work, artifacts, final, directories, log)
        extra.rmdir()
        (work / "compressed" / "prior/Modules/a.cmake").write_bytes(b"bad\n")
        with self.assertRaisesRegex(ValueError, "readback differs"):
            verify_named_pair(work, artifacts, final, directories, log)

        for arm in ("plain", "compressed"):
            root = work / arm
            for name in payloads:
                (root / name).unlink()
            for directory in reversed(directories):
                (root / directory).rmdir()
            root.rmdir()
        work.rmdir()


if __name__ == "__main__":
    unittest.main()
