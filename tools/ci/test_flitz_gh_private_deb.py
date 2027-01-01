"""Invented ar/tar/ELF and private command refusal controls; no real supplier."""

import gzip
import io
import struct
import tarfile
import unittest
from pathlib import Path

from flitz_python_coverage_qualify import (
    Hold,
    ar_members,
    bounded_gzip,
    deb_binary_member,
    invoke_qualified_gh,
    static_elf,
)


def ar_entry(name, body):
    fields = f"{name + '/':<16}{0:<12}{0:<6}{0:<6}{'100644':<8}{len(body):<10}`\n".encode("ascii")
    assert len(fields) == 60
    return fields + body + (b"\n" if len(body) % 2 else b"")


def ar(data, *, control=None, order=None):
    contents = {
        "debian-binary": b"2.0\n",
        "control.tar.gz": gzip.compress(b"opaque", mtime=0) if control is None else control,
        "data.tar.gz": data,
    }
    order = tuple(contents) if order is None else order
    return b"!<arch>\n" + b"".join(ar_entry(name, contents[name]) for name in order)


def tar_roles(rows):
    buffer = io.BytesIO()
    with tarfile.open(fileobj=buffer, mode="w", format=tarfile.USTAR_FORMAT) as archive:
        for name, body, kind, mode in rows:
            info = tarfile.TarInfo(name)
            info.type = kind
            info.mode = mode
            info.size = len(body) if kind == tarfile.REGTYPE else 0
            if kind == tarfile.SYMTYPE:
                info.linkname = "elsewhere"
            archive.addfile(info, io.BytesIO(body) if kind == tarfile.REGTYPE else None)
    return gzip.compress(buffer.getvalue(), mtime=0)


def regular(name, body=b"invented", mode=0o755):
    return name, body, tarfile.REGTYPE, mode


def directory(name):
    return name, b"", tarfile.DIRTYPE, 0o755


def elf(*, machine=62, typ=1, flag=5, entry=0x400080, files=512, memory=512, phoff=64):
    raw = bytearray(512)
    raw[:7] = b"\x7fELF\x02\x01\x01"
    struct.pack_into("<HHIQQQIHHHHHH", raw, 16, 2, machine, 1, entry, phoff, 0, 0, 64, 56, 1, 0, 0, 0)
    struct.pack_into("<IIQQQQQQ", raw, 64, typ, flag, 0, 0x400000, 0x400000, files, memory, 4096)
    return bytes(raw)


class DebPrivateControls(unittest.TestCase):
    def test_exact_ar(self):
        data = tar_roles([regular("./usr/bin/gh")])
        parsed = ar_members(ar(data))
        self.assertEqual(list(parsed), ["debian-binary", "control.tar.gz", "data.tar.gz"])
        self.assertEqual(parsed["data.tar.gz"], data)

    def test_ar_magic(self):
        with self.assertRaises(Hold):
            ar_members(b"bad" + ar(tar_roles([regular("usr/bin/gh")])))

    def test_ar_order(self):
        with self.assertRaises(Hold):
            ar_members(ar(tar_roles([regular("usr/bin/gh")]), order=("debian-binary", "data.tar.gz", "control.tar.gz")))

    def test_ar_duplicate(self):
        with self.assertRaises(Hold):
            ar_members(ar(tar_roles([regular("usr/bin/gh")])) + ar_entry("debian-binary", b"2.0\n"))

    def test_ar_numeric(self):
        raw = bytearray(ar(tar_roles([regular("usr/bin/gh")])))
        raw[8 + 48] = ord("x")
        with self.assertRaises(Hold):
            ar_members(bytes(raw))

    def test_ar_control_opaque(self):
        data = tar_roles([regular("usr/bin/gh", b"the selected binary")])
        body, rows = deb_binary_member(ar(data, control=gzip.compress(b"not a tar or script")))
        self.assertEqual(body, b"the selected binary")
        self.assertEqual(rows[0][0], "usr/bin/gh")

    def test_gzip_cap(self):
        self.assertEqual(bounded_gzip(gzip.compress(b"abcd"), 4), b"abcd")
        with self.assertRaises(Hold):
            bounded_gzip(gzip.compress(b"abcde"), 4)

    def test_gzip_trailing(self):
        with self.assertRaises(Hold):
            bounded_gzip(gzip.compress(b"a") + gzip.compress(b"b"), 8)

    def test_tar_exact_root(self):
        data = tar_roles(
            [
                directory("."),
                directory("./usr"),
                directory("./usr/bin"),
                regular("./usr/bin/gh", b"value"),
                regular("usr/share/man/man1/gh.1", b"inert", 0o644),
            ]
        )
        body, rows = deb_binary_member(ar(data))
        self.assertEqual(body, b"value")
        self.assertEqual([x[0] for x in rows], [".", "usr", "usr/bin", "usr/bin/gh", "usr/share/man/man1/gh.1"])

    def test_tar_duplicate(self):
        with self.assertRaises(Hold):
            deb_binary_member(ar(tar_roles([regular("usr/bin/gh"), regular("./usr/bin/gh")])))

    def test_tar_traversal(self):
        with self.assertRaises(Hold):
            deb_binary_member(ar(tar_roles([regular("usr/bin/gh"), regular("usr/../elsewhere")])))

    def test_tar_symlink(self):
        with self.assertRaises(Hold):
            deb_binary_member(ar(tar_roles([regular("usr/bin/gh"), ("usr/other", b"", tarfile.SYMTYPE, 0o777)])))

    def test_tar_missing_or_mode(self):
        with self.assertRaises(Hold):
            deb_binary_member(ar(tar_roles([regular("usr/bin/other")])))
        with self.assertRaises(Hold):
            deb_binary_member(ar(tar_roles([regular("usr/bin/gh", mode=0o644)])))

    def test_elf_exact(self):
        self.assertEqual(static_elf(elf()), (2, 62, 1, 1))

    def test_elf_dynamic_interp(self):
        for typ in (2, 3):
            with self.subTest(typ=typ), self.assertRaises(Hold):
                static_elf(elf(typ=typ))

    def test_elf_arch_entry_bounds(self):
        for raw in (elf(machine=183), elf(flag=4), elf(entry=0), elf(files=513), elf(memory=511), elf(phoff=500)):
            with self.assertRaises(Hold):
                static_elf(raw)

    def test_private_full_argv_refusal_before_tool_open(self):
        missing = Path("/definitely-not-a-qualified-gh")
        for label, args in (
            ("attestation", ["attestation", "verify", "other"]),
            ("gh-version", ["--version", "extra"]),
            ("extension", ["extension", "upgrade"]),
        ):
            with self.assertRaises(Hold):
                invoke_qualified_gh(label, missing, args, missing, 1, private=True)


if __name__ == "__main__":
    unittest.main()
