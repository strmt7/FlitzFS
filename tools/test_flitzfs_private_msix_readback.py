"""Original in-memory private MSIX readback controls.

All PE/package/notice bodies here are explicitly inert authored synthetic
fixtures. No tool, executable, package installation, file extraction or
real package operation is performed.
"""

from __future__ import annotations

import base64
import hashlib
import struct
import unittest
import zlib

import flitzfs_private_msix_assets as assets
import flitzfs_private_msix_fixture as fixture
import flitzfs_private_msix_readback as readback
import test_flitzfs_private_msix_fixture as synthetic

B = readback.BLOCK


def packed(data, method):
    if method == 0:
        return data, [len(data[i : i + B]) for i in range(0, len(data), B)]
    enc = zlib.compressobj(9, zlib.DEFLATED, -15)
    segments = []
    for i in range(0, len(data), B):
        last = i + B >= len(data)
        segments.append(enc.compress(data[i : i + B]) + enc.flush(zlib.Z_FINISH if last else zlib.Z_FULL_FLUSH))
    return b"".join(segments), [len(x) for x in segments]


def map_xml(rows, meta):
    items = ['<BlockMap xmlns="' + readback.MAP_NS + '" HashMethod="' + readback.HASH_METHOD + '">']
    for name in sorted(rows):
        data = rows[name]
        method, sizes, lfh = meta[name]
        items.append(
            '<File Name="' + name.replace("/", "\\") + '" Size="' + str(len(data)) + '" LfhSize="' + str(lfh) + '">'
        )
        for i, size in enumerate(sizes):
            digest = base64.b64encode(hashlib.sha256(data[i * B : (i + 1) * B]).digest()).decode("ascii")
            items.append('<Block Hash="' + digest + '"' + (' Size="' + str(size) + '"' if method == 8 else "") + "/>")
        items.append("</File>")
    items.append("</BlockMap>")
    return "".join(items).encode("ascii")


def types_xml():
    return (
        '<Types xmlns="' + readback.OPC_NS + '">'
        '<Default Extension="exe" ContentType="application/x-msdownload"/>'
        '<Default Extension="png" ContentType="image/png"/>'
        '<Default Extension="txt" ContentType="text/plain"/>'
        '<Override PartName="/AppxManifest.xml" ContentType="application/vnd.ms-appx.manifest+xml"/>'
        '<Override PartName="/AppxBlockMap.xml" ContentType="application/vnd.ms-appx.blockmap+xml"/>'
        "</Types>"
    ).encode("ascii")


def make_archive(rows=None, *, zip64=False, deflate=True, descriptor=True, map_mutator=None, types_mutator=None):
    if rows is None:
        rows = synthetic.payload("x64")
    local = bytearray()
    central = []
    meta = {}
    locations = {}

    def add(name, data, method, use_descriptor):
        label = name.encode("ascii")
        body, sizes = packed(data, method)
        crc = zlib.crc32(data) & readback.U32
        flags = 0x0800 | (8 if use_descriptor else 0)
        version = 45 if zip64 else 20
        at = len(local)
        locations[name] = {"local": at}
        if zip64:
            extra = struct.pack("<HHQQ", 1, 16, len(data), len(body))
            csize = usize = readback.U32
        else:
            extra = b""
            csize, usize = (0, 0) if use_descriptor else (len(body), len(data))
        lfh = 30 + len(label) + len(extra)
        local.extend(
            struct.pack(
                "<I5H3I2H",
                0x04034B50,
                version,
                flags,
                method,
                0,
                0,
                0 if use_descriptor else crc,
                csize,
                usize,
                len(label),
                len(extra),
            )
        )
        local.extend(label + extra)
        locations[name]["data"] = len(local)
        local.extend(body)
        if use_descriptor:
            locations[name]["descriptor"] = len(local)
            dd = struct.pack("<IQQ" if zip64 else "<III", crc, len(body), len(data))
            local.extend(b"PK\x07\x08" + dd)
        if zip64:
            extra2 = struct.pack("<HHQQQ", 1, 24, len(data), len(body), at)
            csize = usize = position = readback.U32
        else:
            extra2 = b""
            csize, usize, position = len(body), len(data), at
        hdr = struct.pack(
            "<I6H3I5H2I",
            0x02014B50,
            0x0300 | version,
            version,
            flags,
            method,
            0,
            0,
            crc,
            csize,
            usize,
            len(label),
            len(extra2),
            0,
            0,
            0,
            0o100644 << 16,
            position,
        )
        central.append((name, hdr + label + extra2))
        meta[name] = (method, sizes, lfh)

    for i, name in enumerate(sorted(rows)):
        method = 8 if deflate and i % 2 == 0 else 0
        add(name, rows[name], method, descriptor and i % 3 == 0)
    blockmap = map_xml(rows, meta)
    content_types = types_xml()
    if map_mutator:
        blockmap = map_mutator(blockmap)
    if types_mutator:
        content_types = types_mutator(content_types)
    add(readback.MAP, blockmap, 8 if deflate else 0, descriptor)
    add(readback.TYPES, content_types, 0, False)
    offset = len(local)
    for name, body in reversed(central):
        locations[name]["central"] = len(local)
        local.extend(body)
    cd_size = len(local) - offset
    count = len(central)
    if zip64:
        terminal = len(local)
        local.extend(struct.pack("<IQHHIIQQQQ", 0x06064B50, 44, 45, 45, 0, 0, count, count, cd_size, offset))
        local.extend(struct.pack("<IIQI", 0x07064B50, 0, terminal, 1))
        n = readback.U16
        size = start = readback.U32
    else:
        n, size, start = count, cd_size, offset
    locations["eocd"] = len(local)
    local.extend(struct.pack("<IHHHHIIH", 0x06054B50, 0, 0, n, n, size, start, 0))
    return bytes(local), synthetic.pins(rows), locations


def changed(raw, offset, data):
    b = bytearray(raw)
    b[offset : offset + len(data)] = data
    return bytes(b)


def observe(raw, pins):
    return readback.observe_msix(raw, fixture.pin(raw), pins, "x64")


class ReadbackTests(unittest.TestCase):
    def assert_hold(self, reason, action):
        with self.assertRaises(readback.ReadbackHold) as caught:
            action()
        self.assertEqual(str(caught.exception), reason)

    def test_exact_zip32_zip64_and_methods(self):
        for zip64 in (False, True):
            for deflate in (False, True):
                for descriptor in (False, True):
                    raw, pins, _ = make_archive(zip64=zip64, deflate=deflate, descriptor=descriptor)
                    result = observe(raw, pins)
                    self.assertEqual(result["state"], "PRIVATE_UNSIGNED_READBACK_RELATION")
                    self.assertEqual(result["zip64"], zip64)
                    self.assertEqual(result["packageRoles"], 18)
                    self.assertEqual(result["payloadRoles"], 16)
                    self.assertEqual(result["blockMapBlocks"], 17)
                    self.assertEqual(result["storedRoles"] + result["deflatedRoles"], 18)
                    self.assertEqual(result["deflatedRoles"], 9 if deflate else 0)
                    self.assertFalse(result["actualPack"])
                    self.assertFalse(result["signaturePresent"])
                    self.assertFalse(result["packageReady"])
                    self.assertFalse(result["install"])

    def test_original_logo_assets_structural(self):
        pixels = assets.payload()
        self.assertEqual(set(pixels), set(fixture.ASSETS))
        for name, side in fixture.ASSETS.items():
            result = fixture.png(pixels[name], side)
            self.assertEqual((result["width"], result["height"]), (side, side))
            self.assertEqual(pixels[name], assets.logo(side))
        for side in (0, 45, 151, True):
            with self.assertRaises(ValueError):
                assets.logo(side)

    def test_multiple_block_compressed_boundary_math(self):
        rows = synthetic.payload("x64")
        # This is isolated block arithmetic, not a PE or package profile.
        rows[fixture.GUI] = bytes(range(256)) * 512 + b"bounded last"
        meta, files = {}, {}
        for name, data in rows.items():
            method = 8 if name == fixture.GUI else 0
            body, sizes = packed(data, method)
            lfh = 30 + len(name)
            meta[name] = (method, sizes, lfh)
            files[name] = {"body": data, "packed": body, "method": method, "lfh": lfh}
        raw = map_xml(rows, meta)
        self.assertEqual(readback.blockmap(raw, files), 19)
        old = meta[fixture.GUI][1]
        bad = dict(meta)
        bad[fixture.GUI] = (8, [1, old[0] + old[1] - 1, old[2]], meta[fixture.GUI][2])
        self.assert_hold("blockmap-deflate-boundary", lambda: readback.blockmap(map_xml(rows, bad), files))

    def test_external_package_and_prepack_pins(self):
        raw, pins, _ = make_archive()
        self.assert_hold(
            "external-pin", lambda: readback.observe_msix(raw, {"bytes": len(raw), "sha256": "0" * 64}, pins, "x64")
        )
        self.assert_hold("fixture-architecture", lambda: readback.observe_msix(raw, fixture.pin(raw), pins, "arm64"))
        bad = dict(pins)
        del bad[fixture.GUI]
        self.assert_hold("prepack-roles", lambda: observe(raw, bad))
        bad = dict(pins)
        bad[fixture.GUI] = {"bytes": True, "sha256": "a" * 64}
        self.assert_hold("prepack-pin", lambda: observe(raw, bad))
        rows = synthetic.payload("x64")
        notice = fixture.NOTICES[0]
        rows[notice] = bytes([rows[notice][0] ^ 1]) + rows[notice][1:]
        changed_package, _changed_pins, _ = make_archive(rows)
        self.assert_hold("external-pin", lambda: observe(changed_package, pins))

    def test_eocd_zip64_geometry_refusals(self):
        for wide in (False, True):
            raw, pins, locations = make_archive(zip64=wide)
            self.assert_hold("eocd-shape", lambda raw=raw, pins=pins: observe(raw + b"tail", pins))
            self.assert_hold(
                "eocd-shape",
                lambda raw=raw, locations=locations, pins=pins: observe(
                    changed(raw, locations["eocd"] + 4, b"\x01\0"), pins
                ),
            )
            if wide:
                self.assert_hold(
                    "zip64-locator",
                    lambda raw=raw, locations=locations, pins=pins: observe(
                        changed(raw, locations["eocd"] - 16, b"\x01\0\0\0"), pins
                    ),
                )
                self.assert_hold(
                    "zip64-eocd-shape",
                    lambda raw=raw, locations=locations, pins=pins: observe(
                        changed(raw, locations["eocd"] - 76 + 4, struct.pack("<Q", 45)), pins
                    ),
                )
            else:
                self.assert_hold(
                    "central-directory-geometry",
                    lambda raw=raw, locations=locations, pins=pins: observe(
                        changed(raw, locations["eocd"] + 16, struct.pack("<I", 1)), pins
                    ),
                )

    def test_central_role_local_identity_refusals(self):
        raw, pins, loc = make_archive(zip64=False, deflate=False, descriptor=False)
        role = fixture.GUI
        c, local_offset = loc[role]["central"], loc[role]["local"]
        self.assert_hold("central-role", lambda: observe(changed(raw, c + 8, struct.pack("<H", 1)), pins))
        # Change only a known role's ASCII path byte.
        self.assert_hold("archive-role", lambda: observe(changed(raw, c + 46, b"X"), pins))
        self.assert_hold("local-identity", lambda: observe(changed(raw, local_offset + 8, struct.pack("<H", 8)), pins))
        self.assert_hold(
            "local-size-crc",
            lambda: observe(
                changed(
                    raw, local_offset + 14, struct.pack("<I", struct.unpack_from("<I", raw, local_offset + 14)[0] ^ 1)
                ),
                pins,
            ),
        )
        self.assert_hold("local-body-crc", lambda: observe(changed(raw, loc[role]["data"], b"X"), pins))

    def test_zip64_extra_descriptor_and_alias_refusals(self):
        raw, pins, loc = make_archive(zip64=True, deflate=False, descriptor=True)
        role = next(name for name in sorted(fixture.PAYLOAD) if "descriptor" in loc[name])
        at = loc[role]["local"] + 30 + len(role)
        self.assert_hold("zip64-extra-shape", lambda: observe(changed(raw, at, struct.pack("<H", 2)), pins))
        dd = loc[role]["descriptor"]
        self.assert_hold("local-descriptor", lambda: observe(changed(raw, dd, b"BAD!"), pins))
        raw, pins, loc = make_archive(zip64=False, deflate=False, descriptor=False)
        role1, role2 = sorted(fixture.PAYLOAD)[:2]
        self.assert_hold(
            "central-extent",
            lambda: observe(changed(raw, loc[role2]["central"] + 42, struct.pack("<I", loc[role1]["local"])), pins),
        )

    def test_blockmap_source_hash_lfh_roster_refusals(self):
        base, _, _ = make_archive()
        self.assertTrue(base)

        def wrong_hash(raw):
            at = raw.index(b'Hash="') + len(b'Hash="')
            return changed(raw, at, b"A" if raw[at : at + 1] != b"A" else b"B")

        for reason, mutate in (
            ("blockmap-hash", wrong_hash),
            ("blockmap-file-identity", lambda data: data.replace(b'LfhSize="', b'LfhSize="9', 1)),
            ("blockmap-root", lambda data: data.replace(readback.HASH_METHOD.encode(), b"http://invalid", 1)),
        ):
            raw, pins, _ = make_archive(map_mutator=mutate)
            self.assert_hold(reason, lambda raw=raw, pins=pins: observe(raw, pins))
        raw, pins, _ = make_archive(map_mutator=lambda data: data.replace(b"</BlockMap>", b"<File/></BlockMap>"))
        self.assert_hold("blockmap-roster", lambda raw=raw, pins=pins: observe(raw, pins))

    def test_content_types_closed_coverage_refusals(self):
        for reason, mutate in (
            ("content-type-default", lambda data: data.replace(b"image/png", b"image/gif", 1)),
            (
                "content-type-coverage",
                lambda data: data.replace(b'<Default Extension="png" ContentType="image/png"/>', b""),
            ),
            (
                "content-type-default",
                lambda data: data.replace(b"</Types>", b'<Default Extension="png" ContentType="image/png"/></Types>'),
            ),
            ("content-type-override", lambda data: data.replace(b"/AppxManifest.xml", b"/AppxSignature.p7x", 1)),
        ):
            raw, pins, _ = make_archive(types_mutator=mutate)
            self.assert_hold(reason, lambda raw=raw, pins=pins: observe(raw, pins))

    def test_unsigned_boundary_no_native_claim(self):
        raw, pins, _ = make_archive(zip64=True, deflate=True, descriptor=True)
        result = observe(raw, pins)
        self.assertEqual(result["sourceAuthority"], "EXTERNAL_PRECONDITION")
        for field in ("storeCertification", "stockMakeAppx", "runtimeClosure", "noticeRights"):
            self.assertEqual(result[field], "UNASSESSED")
        for field in (
            "actualPack",
            "signaturePresent",
            "packageReady",
            "install",
            "sign",
            "submit",
            "provider",
            "mount",
            "device",
        ):
            self.assertFalse(result[field])


if __name__ == "__main__":
    unittest.main()
