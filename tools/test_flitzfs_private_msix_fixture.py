"""Authored synthetic provider-free package-input controls. No native action."""

from __future__ import annotations

import copy
import struct
import unittest
import zlib

import flitzfs_private_msix_fixture as f

PE = 0x80
COFF = PE + 4
OPTIONAL = COFF + 20
SECTION = OPTIONAL + 240
RD_FILE = 0x200
RD_RVA = 0x1000
RS_FILE = 0x600
RS_RVA = 0x2000


def manifest(arch):
    return (
        '<?xml version="1.0" encoding="UTF-8"?>'
        '<Package xmlns="http://schemas.microsoft.com/appx/manifest/foundation/windows10" '
        'xmlns:uap="http://schemas.microsoft.com/appx/manifest/uap/windows10" '
        'xmlns:uap10="http://schemas.microsoft.com/appx/manifest/uap/windows10/10" '
        'xmlns:rescap="http://schemas.microsoft.com/appx/manifest/foundation/windows10/restrictedcapabilities" '
        'IgnorableNamespaces="uap uap10 rescap">'
        '<Identity Name="FlitzFS.StructuralFixture" Publisher="CN=FlitzFSFixture" '
        'Version="1.0.0.0" ProcessorArchitecture="' + arch + '"/>'
        "<Properties><DisplayName>FlitzFS Structural Fixture</DisplayName>"
        "<PublisherDisplayName>Synthetic Fixture</PublisherDisplayName>"
        "<Description>Provider-free synthetic structure only</Description>"
        "<Logo>resources\\brand\\msix\\StoreLogo.png</Logo></Properties>"
        '<Resources><Resource Language="en-us"/></Resources>'
        '<Dependencies><TargetDeviceFamily Name="Windows.Desktop" MinVersion="10.0.26100.0" '
        'MaxVersionTested="10.0.28000.0"/></Dependencies>'
        '<Capabilities><rescap:Capability Name="runFullTrust"/></Capabilities>'
        '<Applications><Application Id="FlitzFSPreview" Executable="bin\\flitzfs_volume_app.exe" '
        'uap10:RuntimeBehavior="packagedClassicApp" uap10:TrustLevel="mediumIL">'
        '<uap:VisualElements DisplayName="FlitzFS Structural Fixture" '
        'Description="Provider-free synthetic structure only" BackgroundColor="transparent" '
        'Square150x150Logo="resources\\brand\\msix\\Square150x150Logo.png" '
        'Square44x44Logo="resources\\brand\\msix\\Square44x44Logo.png"/>'
        "</Application></Applications></Package>"
    ).encode("ascii")


def embedded(arch):
    machine = "amd64" if arch == "x64" else "arm64"
    return (
        '<?xml version="1.0" encoding="UTF-8"?>'
        '<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">'
        '<assemblyIdentity type="win32" name="FlitzFS.StructuralFixture" '
        'version="1.0.0.0" processorArchitecture="' + machine + '"/>'
        "<description>Provider-free synthetic structure only</description>"
        '<trustInfo xmlns="urn:schemas-microsoft-com:asm.v3"><security><requestedPrivileges>'
        '<requestedExecutionLevel level="asInvoker" uiAccess="false"/>'
        "</requestedPrivileges></security></trustInfo>"
        '<application xmlns="urn:schemas-microsoft-com:asm.v3"><windowsSettings>'
        '<dpiAwareness xmlns="http://schemas.microsoft.com/SMI/2016/WindowsSettings">PerMonitorV2</dpiAwareness>'
        '<longPathAware xmlns="http://schemas.microsoft.com/SMI/2016/WindowsSettings">true</longPathAware>'
        "</windowsSettings></application>"
        '<compatibility xmlns="urn:schemas-microsoft-com:compatibility.v1"><application>'
        '<supportedOS Id="{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"/>'
        "</application></compatibility></assembly>"
    ).encode("ascii")


def pack32(body, offset, value):
    struct.pack_into("<I", body, offset, value)


def pack16(body, offset, value):
    struct.pack_into("<H", body, offset, value)


def changed32(raw, offset, value):
    out = bytearray(raw)
    pack32(out, offset, value)
    return bytes(out)


def changed16(raw, offset, value):
    out = bytearray(raw)
    pack16(out, offset, value)
    return bytes(out)


def changed_bytes(raw, offset, value):
    out = bytearray(raw)
    out[offset : offset + len(value)] = value
    return bytes(out)


def align(value, step):
    return ((value + step - 1) // step) * step


def make_pe(arch, assembly=None, lang=1033):
    """Assemble inert structural fixture bytes, never execute a native file."""
    if assembly is None:
        assembly = embedded(arch)
    resource_size = 88 + len(assembly)
    resource_raw = align(resource_size, 512)
    body = bytearray(RS_FILE + resource_raw)
    body[:2] = b"MZ"
    pack32(body, 0x3C, PE)
    body[PE : PE + 4] = b"PE\0\0"
    pack16(body, COFF, 0x8664 if arch == "x64" else 0xAA64)
    pack16(body, COFF + 2, 2)
    pack16(body, COFF + 16, 240)
    pack16(body, COFF + 18, 0x0022)
    pack16(body, OPTIONAL, 0x20B)
    pack32(body, OPTIONAL + 32, 4096)
    pack32(body, OPTIONAL + 36, 512)
    pack32(body, OPTIONAL + 56, align(RS_RVA + resource_raw, 4096))
    pack32(body, OPTIONAL + 60, 512)
    pack16(body, OPTIONAL + 68, 2)
    pack16(body, OPTIONAL + 70, 0x0160)
    pack32(body, OPTIONAL + 108, 16)
    pack32(body, OPTIONAL + 112 + 8, RD_RVA)
    pack32(body, OPTIONAL + 116 + 8, 7 * 20)
    pack32(body, OPTIONAL + 112 + 16, RS_RVA)
    pack32(body, OPTIONAL + 116 + 16, resource_size)

    def section(off, name, virtual_size, virtual_address, raw_size, file_offset):
        body[off : off + 8] = name.ljust(8, b"\0")
        struct.pack_into("<IIII", body, off + 8, virtual_size, virtual_address, raw_size, file_offset)

    section(SECTION, b".rdata", 1024, RD_RVA, 1024, RD_FILE)
    section(SECTION + 40, b".rsrc", resource_size, RS_RVA, resource_raw, RS_FILE)
    # Six nominal OS imports, fixed non-executed ordinal thunk data.
    names = ("bcrypt.dll", "gdi32.dll", "kernel32.dll", "pdh.dll", "shell32.dll", "user32.dll")
    for index, name in enumerate(names):
        text = name.encode("ascii") + b"\0"
        n = 0x100 + index * 24
        original = 0x200 + index * 16
        first = 0x300 + index * 16
        struct.pack_into("<IIIII", body, RD_FILE + index * 20, RD_RVA + original, 0, 0, RD_RVA + n, RD_RVA + first)
        body[RD_FILE + n : RD_FILE + n + len(text)] = text
        for offset in (original, first):
            struct.pack_into("<QQ", body, RD_FILE + offset, 0x8000000000000001, 0)
    # Minimal exact numeric RT_MANIFEST tree: type24 -> name1 -> language.
    for off, ident, target in ((0, 24, 0x80000018), (24, 1, 0x80000030), (48, lang, 72)):
        struct.pack_into("<IIHHHH", body, RS_FILE + off, 0, 0, 0, 0, 0, 1)
        struct.pack_into("<II", body, RS_FILE + off + 16, ident, target)
    struct.pack_into("<IIII", body, RS_FILE + 72, RS_RVA + 88, len(assembly), 65001, 0)
    body[RS_FILE + 88 : RS_FILE + 88 + len(assembly)] = assembly
    return bytes(body)


def chunk(kind, raw):
    return struct.pack(">I", len(raw)) + kind + raw + struct.pack(">I", zlib.crc32(kind + raw) & 0xFFFFFFFF)


def scanlines(side, filter_type=0, opacity="normal"):
    previous = bytes(side * 4)
    rows = bytearray()
    for y in range(side):
        current = bytearray()
        for x in range(side):
            alpha = 0 if y in (0, side - 1) or x in (0, side - 1) else 255
            if opacity == "empty":
                alpha = 0
            elif opacity == "solid":
                alpha = 255
            current.extend(((x * 11) & 255, (y * 17) & 255, (x + y) & 255, alpha))
        rows.append(filter_type)
        for i, value in enumerate(current):
            left = current[i - 4] if i >= 4 else 0
            up = previous[i]
            upper_left = previous[i - 4] if i >= 4 else 0
            if filter_type == 4:
                estimate = left + up - upper_left
                candidates = [left, up, upper_left]
                prediction = min(candidates, key=lambda a: abs(estimate - a))
            elif filter_type == 3:
                prediction = (left + up) // 2
            elif filter_type == 2:
                prediction = up
            elif filter_type == 1:
                prediction = left
            else:
                prediction = 0
            rows.append((value - prediction) & 255)
        previous = bytes(current)
    return bytes(rows)


def png_from(side, compressed, header=None, extra=b""):
    if header is None:
        header = struct.pack(">IIBBBBB", side, side, 8, 6, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + extra + chunk(b"IDAT", compressed) + chunk(b"IEND", b"")


def make_png(side, filter_type=0, opacity="normal"):
    return png_from(side, zlib.compress(scanlines(side, filter_type, opacity)))


def payload(arch):
    rows = {
        f.MANIFEST: manifest(arch),
        f.GUI: make_pe(arch),
    }
    rows.update({name: make_png(side) for name, side in f.ASSETS.items()})
    rows.update({name: ("AUTHORED SYNTHETIC NOTICE ONLY: " + name + "\n").encode("ascii") for name in f.NOTICES})
    return rows


def pins(rows):
    return {path: f.pin(raw) for path, raw in rows.items()}


class PackageInputTests(unittest.TestCase):
    def assert_hold(self, reason, action):
        with self.assertRaises(f.PackageHold) as caught:
            action()
        self.assertEqual(str(caught.exception), reason)

    def changed(self, path, raw, arch="x64"):
        rows = payload(arch)
        rows[path] = raw
        return lambda: f.observe_fixture(rows, pins(rows), arch)

    def test_exact_x64_arm64_synthetic_structure(self):
        for arch in ("x64", "arm64"):
            rows = payload(arch)
            result = f.observe_fixture(rows, pins(rows), arch)
            self.assertEqual(result["state"], "SYNTHETIC_PROVIDER_FREE_STRUCTURE_PASS")
            self.assertEqual(result["architecture"], arch)
            self.assertEqual(result["payload_roles"], 16)
            self.assertEqual(result["notice_roles"], 11)
            self.assertEqual(result["payload_bytes"], sum(len(raw) for raw in rows.values()))
            self.assertTrue(result["pe32plus"])
            self.assertEqual(result["nominal_imports"], f.OS_IMPORTS)
            self.assertEqual(result["delay_imports"], 0)
            self.assertEqual(result["embedded_resource"]["language"], 1033)
            self.assertEqual(result["embedded_manifest_sha256"], f.sha(embedded(arch)))
            for role, side in f.ASSETS.items():
                logo = result["logos"][role]
                self.assertEqual((logo["width"], logo["height"], logo["rgba8"]), (side, side, True))
                self.assertEqual(logo["nontransparent_pixels"], (side - 2) ** 2)
            for name in ("package_ready", "actual_pack", "install", "sign", "submit", "provider", "mount", "device"):
                self.assertFalse(result[name])
            for name in (
                "notice_rights",
                "runtime_closure",
                "stock_makeappx",
                "native_package_schema",
                "signature",
                "store_identity",
                "store_certification",
                "complete_runtime_and_distribution_rights",
            ):
                self.assertEqual(result[name], "UNASSESSED")

    def test_exact_roster_no_hidden_or_provider_roles(self):
        base = payload("x64")
        for extra in (
            "bin/dokan2.dll",
            "bin/winfsp-x64.dll",
            "bin/flitzfs.exe",
            "bin/flitzfs_volume_app.pdb",
            "bin/FLITZFS_VOLUME_APP.EXE",
            "bin/../hidden.exe",
            "bin/flitzfs_volume_app.exe:extra",
            "AppxSignature.p7x",
            "notices/WinFsp-LICENSE.txt",
            "resources/unknown.png",
        ):
            rows = dict(base, **{extra: b"x"})
            self.assert_hold("payload-roster", lambda rows=rows: f.observe_fixture(rows, pins(rows), "x64"))
        for path in (f.MANIFEST, f.GUI, *f.ASSETS, *f.NOTICES):
            rows = dict(base)
            del rows[path]
            self.assert_hold("payload-roster", lambda rows=rows: f.observe_fixture(rows, pins(rows), "x64"))

    def test_exact_pin_extent_and_wrong_architecture(self):
        rows = payload("x64")
        expected = pins(rows)
        for field, value in (("bytes", True), ("bytes", 0), ("sha256", "0" * 64), ("sha256", "bad")):
            bad = copy.deepcopy(expected)
            bad[f.GUI][field] = value
            self.assert_hold("payload-identity", lambda bad=bad: f.observe_fixture(rows, bad, "x64"))
        altered = dict(rows)
        altered[f.GUI] += b"\0"
        self.assert_hold("payload-identity", lambda: f.observe_fixture(altered, expected, "x64"))
        empty = dict(rows)
        empty["notices/SOURCE.txt"] = b""
        self.assert_hold("payload-extent", lambda: f.observe_fixture(empty, pins(empty), "x64"))
        large = dict(rows)
        large["notices/SOURCE.txt"] = b"X" * 4097
        self.assert_hold("payload-extent", lambda: f.observe_fixture(large, pins(large), "x64"))
        for value in ("neutral", "x86", True, None):
            self.assert_hold("fixture-architecture", lambda value=value: f.observe_fixture(rows, expected, value))

    def test_closed_package_manifest_identity_privileges_and_visuals(self):
        raw = manifest("x64")
        for before, after in (
            (b"FlitzFS.StructuralFixture", b"Actual.Owner.Identity"),
            (b"CN=FlitzFSFixture", b"CN=RealOwner"),
            (b'Version="1.0.0.0"', b'Version="2.0.0.0"'),
            (b'ProcessorArchitecture="x64"', b'ProcessorArchitecture="arm64"'),
            (b'RuntimeBehavior="packagedClassicApp"', b'RuntimeBehavior="win32App"'),
            (b'TrustLevel="mediumIL"', b'TrustLevel="appContainer"'),
            (b'Executable="bin\\flitzfs_volume_app.exe"', b'Executable="bin\\other.exe"'),
            (b'Name="runFullTrust"', b'Name="allowElevation"'),
            (b"</Capabilities>", b'<rescap:Capability Name="runFullTrust"/></Capabilities>'),
            (b"</Dependencies>", b'<PackageDependency Name="Stock"/></Dependencies>'),
            (b"StoreLogo.png", b"Unknown.png"),
            (b"Square44x44Logo.png", b"wrong.png"),
            (b'BackgroundColor="transparent"', b'BackgroundColor="red"'),
            (b"Synthetic Fixture", b"Real Publisher"),
            (b"</Applications>", b"<Extension/></Applications>"),
        ):
            self.assert_hold("package-manifest", self.changed(f.MANIFEST, raw.replace(before, after, 1)))
        self.assert_hold("package-manifest", self.changed(f.MANIFEST, b"<!DOCTYPE Package>" + raw))

    def test_pe_header_architecture_hardening_and_overlap(self):
        raw = make_pe("x64")
        for offset, value, reason in (
            (0x3C, 0xFFFFFFFF, "pe-signature"),
            (OPTIONAL + 108, 15, "pe-optional"),
            (OPTIONAL + 32, 3000, "pe-geometry"),
            (OPTIONAL + 60, 64, "pe-geometry"),
            (SECTION + 40 + 20, RD_FILE, "pe-raw-overlap"),
            (SECTION + 40 + 12, RD_RVA, "pe-virtual-overlap"),
            (SECTION + 20, 1, "pe-section-file"),
        ):
            self.assert_hold(reason, self.changed(f.GUI, changed32(raw, offset, value)))
        for offset, value, reason in (
            (COFF, 0xAA64, "pe-coff"),
            (COFF + 2, 0, "pe-coff"),
            (COFF + 18, 0x2002, "pe-coff"),
            (OPTIONAL, 0x10B, "pe-optional"),
            (OPTIONAL + 68, 3, "pe-subsystem"),
            (OPTIONAL + 70, 0x0140, "pe-hardening"),
        ):
            self.assert_hold(reason, self.changed(f.GUI, changed16(raw, offset, value)))
        self.assert_hold("pe-overlay", self.changed(f.GUI, raw + b"x"))
        self.assert_hold("pe-dos", self.changed(f.GUI, b"ZZ" + raw[2:]))

    def test_nominal_imports_no_delay_provider_or_certificate(self):
        raw = make_pe("x64")
        delay = changed32(changed32(raw, OPTIONAL + 112 + 13 * 8, RD_RVA), OPTIONAL + 116 + 13 * 8, 32)
        self.assert_hold("pe-delay-directory", self.changed(f.GUI, delay))
        signed = changed32(changed32(raw, OPTIONAL + 112 + 4 * 8, RS_FILE), OPTIONAL + 116 + 4 * 8, 8)
        self.assert_hold("pe-certificate-directory", self.changed(f.GUI, signed))
        self.assert_hold("pe-import-role", self.changed(f.GUI, changed_bytes(raw, RD_FILE + 0x100, b"dokan2.dll\0")))
        self.assert_hold("pe-import-role", self.changed(f.GUI, changed_bytes(raw, RD_FILE + 0x118, b"bcrypt.dll\0")))
        self.assert_hold("pe-import-name", self.changed(f.GUI, changed32(raw, RD_FILE + 12, 0xFFFFFFFF)))
        self.assert_hold("pe-import-descriptor", self.changed(f.GUI, changed32(raw, RD_FILE + 4, 1)))
        self.assert_hold("pe-import-thunk", self.changed(f.GUI, changed32(raw, RD_FILE, 1)))
        self.assert_hold("pe-import-table", self.changed(f.GUI, changed32(raw, OPTIONAL + 116 + 8, 21)))
        self.assert_hold("pe-import-roster", self.changed(f.GUI, changed_bytes(raw, RD_FILE + 5 * 20, bytes(20))))

    def test_exact_single_numeric_manifest_resource_geometry(self):
        raw = make_pe("x64")
        self.assertEqual(f.PeView(make_pe("x64", lang=0), "x64").manifest_resource()[1], 0)
        for offset, value, reason in (
            (RS_FILE + 16, 25, "pe-resource-role"),
            (RS_FILE + 16, 0x80000018, "pe-resource-role"),
            (RS_FILE + 20, 0x80000019, "pe-resource-alignment"),
            (RS_FILE + 24 + 16, 2, "pe-resource-role"),
            (RS_FILE + 48 + 16, 1041, "pe-resource-role"),
            (RS_FILE + 48 + 20, 0x80000048, "pe-resource-role"),
            (RS_FILE + 72, RS_RVA, "pe-resource-alias"),
            (RS_FILE + 76, 65537, "pe-resource-data"),
            (RS_FILE + 80, 1200, "pe-resource-data"),
            (RS_FILE + 84, 1, "pe-resource-data"),
            (OPTIONAL + 116 + 16, 80, "pe-resource-extent"),
        ):
            self.assert_hold(reason, self.changed(f.GUI, changed32(raw, offset, value)))
        for offset in (RS_FILE + 14, RS_FILE + 24 + 14, RS_FILE + 48 + 14):
            self.assert_hold("pe-resource-roster", self.changed(f.GUI, changed16(raw, offset, 2)))

    def test_exact_actual_embedded_xml_not_external_substitution(self):
        raw = embedded("x64")
        for before, after in (
            (b'level="asInvoker"', b'level="requireAdministrator"'),
            (b'uiAccess="false"', b'uiAccess="true"'),
            (b'processorArchitecture="amd64"', b'processorArchitecture="arm64"'),
            (b'name="FlitzFS.StructuralFixture"', b'name="Foreign"'),
            (b'WindowsSettings">true', b'WindowsSettings">false'),
            (b"PerMonitorV2", b"Unaware"),
            (b"</assembly>", b"<dependency/></assembly>"),
            (b"</assembly>", b"<autoElevate>true</autoElevate></assembly>"),
            (b"</assembly>", b"<trustInfo/></assembly>"),
        ):
            self.assert_hold("embedded-manifest", self.changed(f.GUI, make_pe("x64", raw.replace(before, after, 1))))
        start = raw.index(b"<assemblyIdentity")
        stop = raw.index(b"/>", start) + 2
        self.assert_hold("embedded-manifest", self.changed(f.GUI, make_pe("x64", raw[:start] + raw[stop:])))

    def test_all_png_filters_and_transparent_perimeter(self):
        for side in (44, 50, 150):
            for filter_type in (0, 1, 2, 3, 4):
                result = f.png(make_png(side, filter_type), side)
                self.assertEqual(result["nontransparent_pixels"], (side - 2) ** 2)
                self.assertEqual(result["decoded_bytes"], side * (side * 4 + 1))

    def test_png_closed_chunks_crc_and_bounded_decode(self):
        side = 44
        raw = make_png(side)
        compressed = zlib.compress(scanlines(side))
        bad_crc = changed_bytes(raw, 29, bytes([raw[29] ^ 1]))
        self.assert_hold("png-crc", lambda: f.png(bad_crc, side))
        self.assert_hold("png-signature", lambda: f.png(b"Bad" + raw[3:], side))
        self.assert_hold("png-geometry", lambda: f.png(make_png(50), side))
        self.assert_hold(
            "png-chunk-role", lambda: f.png(png_from(side, compressed, extra=chunk(b"tEXt", b"data")), side)
        )
        self.assert_hold("png-end", lambda: f.png(raw + b"x", side))
        self.assert_hold("png-zlib", lambda: f.png(png_from(side, b"not zlib"), side))
        self.assert_hold("png-decoded-extent", lambda: f.png(png_from(side, compressed + b"x"), side))
        self.assert_hold(
            "png-decoded-extent", lambda: f.png(png_from(side, zlib.compress(scanlines(side) + b"x")), side)
        )
        self.assert_hold("png-decoded-extent", lambda: f.png(png_from(side, zlib.compress(scanlines(side)[:-1])), side))
        self.assert_hold("png-filter", lambda: f.png(make_png(side, 5), side))
        self.assert_hold("png-alpha", lambda: f.png(make_png(side, opacity="empty"), side))
        self.assert_hold("png-clear-perimeter", lambda: f.png(make_png(side, opacity="solid"), side))


if __name__ == "__main__":
    unittest.main()
