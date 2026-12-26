"""Inert FlitzFS provider-free authored package-input fixture validator.

No file, loader, package builder, certificate, registry, subprocess, network,
driver, provider or owner-data operation. This fixed synthetic profile is not
a Store identity, native schema proof, shipping package or installation gate.
"""

from __future__ import annotations

import hashlib
import re
import struct
import zlib

import store_manifest_eligibility as guard

GUI = "bin/flitzfs_volume_app.exe"
MANIFEST = "AppxManifest.xml"
MAX_PE = 16 * 1024 * 1024
MAX_PNG = 1024 * 1024
MAX_TOTAL = 24 * 1024 * 1024
MAX_MANIFEST = 65536
MAX_NOTICE = 65536
SHA = re.compile(r"[0-9a-f]{64}")
ARCH = {"x64": (0x8664, "amd64"), "arm64": (0xAA64, "arm64")}
PROFILE_NAME = "FlitzFS.StructuralFixture"
PUBLISHER = "CN=FlitzFSFixture"
VERSION = "1.0.0.0"
APP = "FlitzFSPreview"
DISPLAY = "FlitzFS Structural Fixture"
PUBLISHER_DISPLAY = "Synthetic Fixture"
DESCRIPTION = "Provider-free synthetic structure only"
MIN_VERSION = "10.0.26100.0"
MAX_VERSION = "10.0.28000.0"
ASSET_PREFIX = "resources/brand/msix/"
ASSETS = {
    ASSET_PREFIX + "StoreLogo.png": 50,
    ASSET_PREFIX + "Square44x44Logo.png": 44,
    ASSET_PREFIX + "Square150x150Logo.png": 150,
}
NOTICES = tuple(
    "notices/" + name
    for name in (
        "FlitzFS-LICENSE.txt",
        "BLAKE3-LICENSE-Apache2.txt",
        "BLAKE3-LICENSE-LLVM.txt",
        "BLAKE3-LICENSE-CC0.txt",
        "Unicode-LICENSE.txt",
        "Zstandard-LICENSE.txt",
        "LZ4-LICENSE.txt",
        "Zstandard-Component-Notices-1.txt",
        "Zstandard-Component-Notices-2.txt",
        "LZ4-Component-Notices.txt",
        "SOURCE.txt",
    )
)
PAYLOAD = frozenset((MANIFEST, GUI, *ASSETS, *NOTICES))
# Exact prior provider-free x64 nominal OS-only roster. ARM64 here is a
# synthetic geometry control only, not an observed ARM64 runtime/import claim.
OS_IMPORTS = ("bcrypt.dll", "gdi32.dll", "kernel32.dll", "pdh.dll", "shell32.dll", "user32.dll")
PNG_SIG = b"\x89PNG\r\n\x1a\n"
COMPAT = "urn:schemas-microsoft-com:compatibility.v1"
DPI = "http://schemas.microsoft.com/SMI/2016/WindowsSettings"
LONG = DPI
WIN10_OS = "{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"


class PackageHold(ValueError):
    """Fixed typed refusal; never a source path or raw manifest."""


def need(ok, reason):
    if not ok:
        raise PackageHold(reason)


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def exact_int(value, low, high):
    return type(value) is int and low <= value <= high


def pin(raw):
    return {"bytes": len(raw), "sha256": sha(raw)}


def checked_pin(raw, expected, limit):
    need(type(raw) is bytes and 0 < len(raw) <= limit, "payload-extent")
    need(
        type(expected) is dict
        and set(expected) == {"bytes", "sha256"}
        and exact_int(expected["bytes"], 1, limit)
        and type(expected["sha256"]) is str
        and SHA.fullmatch(expected["sha256"]) is not None
        and pin(raw) == expected,
        "payload-identity",
    )


def fixture_profile(arch):
    need(type(arch) is str and arch in ARCH, "fixture-architecture")
    return {
        "name": PROFILE_NAME,
        "publisher": PUBLISHER,
        "version": VERSION,
        "arch": arch,
        "min_version": MIN_VERSION,
        "max_version": MAX_VERSION,
        "app_id": APP,
        "exe": GUI.replace("/", "\\"),
        "cli": None,
    }


def package_manifest(raw, arch):
    profile = fixture_profile(arch)
    try:
        result = guard.manifest(raw, profile)
        root, _ = guard.xml(raw)
        properties = root.find(guard.tag(guard.BASE, "Properties"))
        applications = root.find(guard.tag(guard.BASE, "Applications"))
        guard.need(properties is not None and applications is not None, "fixture roles")
        names = ("DisplayName", "PublisherDisplayName", "Description")
        values = (DISPLAY, PUBLISHER_DISPLAY, DESCRIPTION)
        guard.need(
            tuple(properties.find(guard.tag(guard.BASE, name)).text for name in names) == values,
            "synthetic property values",
        )
        visual = applications[0][0]
        guard.need(
            visual.attrib["DisplayName"] == DISPLAY
            and visual.attrib["Description"] == DESCRIPTION
            and visual.attrib["BackgroundColor"] == "transparent",
            "synthetic visual values",
        )
        return result
    except (guard.StoreHold, AttributeError, IndexError, KeyError, TypeError):
        raise PackageHold("package-manifest") from None


def embedded_manifest(raw, arch):
    fixture_profile(arch)
    try:
        result = guard.win32_manifest(raw, arch)
        root, _ = guard.xml(raw)
        identity, description, _trust, application, compatibility = guard.children(
            root,
            [
                guard.tag(guard.ASM1, "assemblyIdentity"),
                guard.tag(guard.ASM1, "description"),
                guard.tag(guard.ASM3, "trustInfo"),
                guard.tag(guard.ASM3, "application"),
                guard.tag(COMPAT, "compatibility"),
            ],
        )
        guard.leaf(
            identity,
            {
                "type": "win32",
                "name": PROFILE_NAME,
                "version": VERSION,
                "processorArchitecture": ARCH[arch][1],
            },
        )
        guard.text_leaf(description)
        guard.need(description.text == DESCRIPTION, "synthetic embedded description")
        guard.attrs(application, {})
        (settings,) = guard.children(application, [guard.tag(guard.ASM3, "windowsSettings")])
        guard.attrs(settings, {})
        dpi, long_path = guard.children(
            settings,
            [
                guard.tag(DPI, "dpiAwareness"),
                guard.tag(LONG, "longPathAware"),
            ],
        )
        guard.text_leaf(dpi)
        guard.text_leaf(long_path)
        guard.need(dpi.text == "PerMonitorV2" and long_path.text == "true", "synthetic window settings")
        guard.attrs(compatibility, {})
        (comp_app,) = guard.children(compatibility, [guard.tag(COMPAT, "application")])
        guard.attrs(comp_app, {})
        (supported,) = guard.children(comp_app, [guard.tag(COMPAT, "supportedOS")])
        guard.leaf(supported, {"Id": WIN10_OS})
        return result
    except (guard.StoreHold, AttributeError, IndexError, KeyError, TypeError):
        raise PackageHold("embedded-manifest") from None


def span(raw, offset, length, reason):
    need(
        type(offset) is int and type(length) is int and 0 <= offset <= len(raw) and 0 <= length <= len(raw) - offset,
        reason,
    )
    return raw[offset : offset + length]


def u16(raw, off, reason):
    return struct.unpack("<H", span(raw, off, 2, reason))[0]


def u32(raw, off, reason):
    return struct.unpack("<I", span(raw, off, 4, reason))[0]


def power2(value):
    return type(value) is int and value > 0 and value & (value - 1) == 0


def disjoint(ranges, reason):
    ordered = sorted(ranges)
    need(
        all(start < end for start, end in ordered)
        and all(left[1] <= right[0] for left, right in zip(ordered[:-1], ordered[1:], strict=True)),
        reason,
    )


class PeView:
    """Bounded PE32+ metadata only; no import/load/function execution."""

    def __init__(self, raw, arch):
        fixture_profile(arch)
        need(type(raw) is bytes and 512 <= len(raw) <= MAX_PE, "pe-extent")
        need(raw[:2] == b"MZ", "pe-dos")
        pe = u32(raw, 0x3C, "pe-dos")
        need(0x40 <= pe <= 65536 and span(raw, pe, 4, "pe-signature") == b"PE\0\0", "pe-signature")
        coff = pe + 4
        machine = u16(raw, coff, "pe-coff")
        number = u16(raw, coff + 2, "pe-coff")
        optional_size = u16(raw, coff + 16, "pe-coff")
        characteristics = u16(raw, coff + 18, "pe-coff")
        need(
            machine == ARCH[arch][0]
            and 1 <= number <= 32
            and optional_size == 240
            and characteristics & 0x0002
            and not characteristics & 0x2000,
            "pe-coff",
        )
        optional = coff + 20
        span(raw, optional, optional_size, "pe-optional")
        need(
            u16(raw, optional, "pe-optional") == 0x20B and u32(raw, optional + 108, "pe-optional") == 16, "pe-optional"
        )
        section_alignment = u32(raw, optional + 32, "pe-geometry")
        file_alignment = u32(raw, optional + 36, "pe-geometry")
        image_size = u32(raw, optional + 56, "pe-geometry")
        header_size = u32(raw, optional + 60, "pe-geometry")
        need(
            power2(section_alignment)
            and power2(file_alignment)
            and 512 <= file_alignment <= 65536
            and section_alignment >= max(file_alignment, 4096)
            and image_size >= section_alignment
            and image_size % section_alignment == 0
            and header_size >= optional + optional_size + number * 40
            and header_size <= len(raw)
            and header_size % file_alignment == 0,
            "pe-geometry",
        )
        subsystem = u16(raw, optional + 68, "pe-subsystem")
        dll_chars = u16(raw, optional + 70, "pe-hardening")
        need(subsystem == 2, "pe-subsystem")
        need(dll_chars & 0x0160 == 0x0160, "pe-hardening")
        self.raw = raw
        self.directories = tuple(
            (u32(raw, optional + 112 + index * 8, "pe-directory"), u32(raw, optional + 116 + index * 8, "pe-directory"))
            for index in range(16)
        )
        need(self.directories[4] == (0, 0), "pe-certificate-directory")
        need(self.directories[13] == (0, 0), "pe-delay-directory")
        need(all((rva == 0) == (size == 0) for rva, size in self.directories), "pe-directory-pair")
        self.sections = []
        raw_ranges = []
        virtual_ranges = []
        names = set()
        for index in range(number):
            off = optional + optional_size + index * 40
            label = span(raw, off, 8, "pe-section")
            name = label.split(b"\0", 1)[0]
            need(
                bool(name)
                and all(32 < ch < 127 for ch in name)
                and label == name.ljust(8, b"\0")
                and name.lower() not in names,
                "pe-section-name",
            )
            names.add(name.lower())
            vs = u32(raw, off + 8, "pe-section")
            va = u32(raw, off + 12, "pe-section")
            rs = u32(raw, off + 16, "pe-section")
            ra = u32(raw, off + 20, "pe-section")
            need(
                vs > 0
                and va >= section_alignment
                and va % section_alignment == 0
                and va < image_size
                and max(vs, rs) <= image_size - va,
                "pe-section-virtual",
            )
            virtual_ranges.append((va, va + max(vs, rs)))
            if rs:
                need(
                    ra >= header_size
                    and ra % file_alignment == 0
                    and rs % file_alignment == 0
                    and ra <= len(raw)
                    and rs <= len(raw) - ra,
                    "pe-section-file",
                )
                raw_ranges.append((ra, ra + rs))
            else:
                need(ra == 0, "pe-section-unbacked")
            self.sections.append((va, vs, ra, rs))
        disjoint(raw_ranges, "pe-raw-overlap")
        disjoint(virtual_ranges, "pe-virtual-overlap")
        need(bool(raw_ranges) and max(end for _, end in raw_ranges) == len(raw), "pe-overlay")
        # No claim about other nominal PE directories, loader symbol
        # resolution, arbitrary resource types, executable entry behavior or
        # full runtime closure; exactly the admitted manifest/import roles.
        self.arch = arch

    def mapped(self, rva, length, reason):
        need(
            type(rva) is int and type(length) is int and 0 < rva <= 0xFFFFFFFF and 0 < length <= 0x100000000 - rva,
            reason,
        )
        matches = []
        for va, vs, ra, rs in self.sections:
            if va <= rva:
                delta = rva - va
                if delta < min(vs, rs) and length <= min(vs, rs) - delta:
                    matches.append(ra + delta)
        need(len(matches) == 1, reason)
        return matches[0]

    def at(self, rva, length, reason):
        return span(self.raw, self.mapped(rva, length, reason), length, reason)

    def nominal_imports(self):
        rva, size = self.directories[1]
        need(20 <= size <= 65536 and size % 20 == 0, "pe-import-table")
        table = self.at(rva, size, "pe-import-table")
        names = []
        name_spans = []
        terminated = False
        for off in range(0, size, 20):
            row = table[off : off + 20]
            if row == bytes(20):
                need(table[off:] == bytes(size - off), "pe-import-terminator")
                terminated = True
                break
            original, stamp, forward, name_rva, first = struct.unpack("<IIIII", row)
            need(
                stamp == 0 and forward == 0 and len(names) < len(OS_IMPORTS) and original != first,
                "pe-import-descriptor",
            )
            self.at(original, 8, "pe-import-thunk")
            self.at(first, 8, "pe-import-thunk")
            # Refuse ambiguous/path-bearing names. The bounded nominal
            # roster is not proof of function imports or Windows binding.
            raw_name = bytearray()
            for index in range(128):
                ch = self.at(name_rva + index, 1, "pe-import-name")[0]
                if ch == 0:
                    break
                raw_name.append(ch)
            else:
                raise PackageHold("pe-import-name")
            try:
                name = raw_name.decode("ascii", "strict").lower()
            except UnicodeError:
                raise PackageHold("pe-import-name") from None
            need(
                re.fullmatch(r"[a-z0-9_.-]+\.dll", name) is not None and name in OS_IMPORTS and name not in names,
                "pe-import-role",
            )
            name_off = self.mapped(name_rva, len(raw_name) + 1, "pe-import-name")
            name_spans.append((name_off, name_off + len(raw_name) + 1))
            names.append(name)
        need(terminated and tuple(sorted(names)) == OS_IMPORTS, "pe-import-roster")
        start = self.mapped(rva, size, "pe-import-table")
        disjoint([(start, start + size), *name_spans], "pe-import-alias")
        return tuple(sorted(names))

    def manifest_resource(self):
        rva, size = self.directories[2]
        need(88 <= size <= 1024 * 1024, "pe-resource-extent")
        resource = self.at(rva, size, "pe-resource-extent")
        base = self.mapped(rva, size, "pe-resource-extent")
        metadata = []

        def directory(offset, wanted, child):
            need(offset % 4 == 0, "pe-resource-alignment")
            header = span(resource, offset, 16, "pe-resource-directory")
            characteristics, _stamp, major, minor, named, ids = struct.unpack("<IIHHHH", header)
            need(characteristics == 0 and major == 0 and minor == 0 and named == 0 and ids == 1, "pe-resource-roster")
            entry = span(resource, offset + 16, 8, "pe-resource-entry")
            ident, target = struct.unpack("<II", entry)
            need(not ident & 0x80000000 and ident in wanted and bool(target & 0x80000000) is child, "pe-resource-role")
            metadata.append((base + offset, base + offset + 24))
            return ident, target & 0x7FFFFFFF

        _, type_offset = directory(0, (24,), True)
        _, name_offset = directory(type_offset, (1,), True)
        language, data_offset = directory(name_offset, (0, 1033), False)
        need(data_offset % 4 == 0, "pe-resource-alignment")
        entry = span(resource, data_offset, 16, "pe-resource-data")
        data_rva, length, codepage, reserved = struct.unpack("<IIII", entry)
        need(
            0 < length <= MAX_MANIFEST
            and codepage in (0, 65001)
            and reserved == 0
            and rva <= data_rva
            and data_rva - rva <= size
            and length <= size - (data_rva - rva),
            "pe-resource-data",
        )
        metadata.append((base + data_offset, base + data_offset + 16))
        file_offset = self.mapped(data_rva, length, "pe-resource-data")
        need(file_offset == base + data_rva - rva, "pe-resource-identity")
        disjoint([*metadata, (file_offset, file_offset + length)], "pe-resource-alias")
        return self.at(data_rva, length, "pe-resource-data"), language


def paeth(a, b, c):
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    return a if pa <= pb and pa <= pc else b if pb <= pc else c


def png(raw, side):
    need(type(raw) is bytes and 45 <= len(raw) <= MAX_PNG and raw[:8] == PNG_SIG, "png-signature")
    need(type(side) is int and side in (44, 50, 150), "png-geometry")
    off = 8
    chunks = []
    compressed = bytearray()
    while off < len(raw):
        need(len(chunks) < 66, "png-chunk-count")
        length = struct.unpack(">I", span(raw, off, 4, "png-chunk"))[0]
        kind = span(raw, off + 4, 4, "png-chunk")
        need(length <= MAX_PNG and kind in (b"IHDR", b"IDAT", b"IEND"), "png-chunk-role")
        body = span(raw, off + 8, length, "png-chunk")
        crc = struct.unpack(">I", span(raw, off + 8 + length, 4, "png-chunk"))[0]
        need(zlib.crc32(kind + body) & 0xFFFFFFFF == crc, "png-crc")
        chunks.append(kind)
        off += 12 + length
        if kind == b"IHDR":
            need(chunks == [b"IHDR"] and length == 13, "png-header")
            width, height, depth, colour, compression, filtering, interlace = struct.unpack(">IIBBBBB", body)
            need(
                (width, height, depth, colour, compression, filtering, interlace) == (side, side, 8, 6, 0, 0, 0),
                "png-geometry",
            )
        elif kind == b"IDAT":
            need(
                chunks[0] == b"IHDR"
                and all(c == b"IDAT" for c in chunks[1:])
                and length > 0
                and len(compressed) <= MAX_PNG - length,
                "png-data",
            )
            compressed.extend(body)
        else:
            need(
                length == 0 and off == len(raw) and len(chunks) >= 3 and all(c == b"IDAT" for c in chunks[1:-1]),
                "png-end",
            )
            break
    need(chunks and chunks[-1] == b"IEND" and off == len(raw), "png-end")
    row_length = side * 4
    expected = side * (row_length + 1)
    try:
        d = zlib.decompressobj()
        decoded = d.decompress(bytes(compressed), expected + 1)
    except zlib.error:
        raise PackageHold("png-zlib") from None
    need(len(decoded) == expected and d.eof and not d.unused_data and not d.unconsumed_tail, "png-decoded-extent")
    prior = bytes(row_length)
    nontransparent = 0
    transparent = 0
    for y in range(side):
        encoded = decoded[y * (row_length + 1) : (y + 1) * (row_length + 1)]
        filter_type = encoded[0]
        need(filter_type in (0, 1, 2, 3, 4), "png-filter")
        row = bytearray(encoded[1:])
        for index in range(row_length):
            a = row[index - 4] if index >= 4 else 0
            b = prior[index]
            c = prior[index - 4] if index >= 4 else 0
            predictor = (0, a, b, (a + b) // 2, paeth(a, b, c))[filter_type]
            row[index] = (row[index] + predictor) & 255
        for x in range(side):
            alpha = row[x * 4 + 3]
            if x in (0, side - 1) or y in (0, side - 1):
                need(alpha == 0, "png-clear-perimeter")
            nontransparent += alpha != 0
            transparent += alpha == 0
        prior = bytes(row)
    need(nontransparent > 0 and transparent > 0, "png-alpha")
    return {
        "width": side,
        "height": side,
        "rgba8": True,
        "decoded_bytes": expected,
        "nontransparent_pixels": nontransparent,
    }


def observe_fixture(payload, expected, arch):
    fixture_profile(arch)
    need(
        type(payload) is dict
        and type(expected) is dict
        and set(payload) == PAYLOAD
        and set(expected) == PAYLOAD
        and len(PAYLOAD) == 16,
        "payload-roster",
    )
    limit = {
        MANIFEST: MAX_MANIFEST,
        GUI: MAX_PE,
        **dict.fromkeys(ASSETS, MAX_PNG),
        **dict.fromkeys(NOTICES, MAX_NOTICE),
    }
    limit["notices/SOURCE.txt"] = 4096
    total = 0
    for name in sorted(PAYLOAD):
        raw = payload[name]
        checked_pin(raw, expected[name], limit[name])
        need(total <= MAX_TOTAL - len(raw), "payload-total")
        total += len(raw)
    result = package_manifest(payload[MANIFEST], arch)
    pe = PeView(payload[GUI], arch)
    imports = pe.nominal_imports()
    resource, language = pe.manifest_resource()
    embedded = embedded_manifest(resource, arch)
    logos = {name: png(payload[name], side) for name, side in ASSETS.items()}
    return {
        "schema": "flitzfs-provider-free-msix-authored-input-fixture/1",
        "state": "SYNTHETIC_PROVIDER_FREE_STRUCTURE_PASS",
        "architecture": arch,
        "synthetic_identity": True,
        "payload_roles": len(PAYLOAD),
        "payload_bytes": total,
        "manifest": result,
        "embedded_manifest_sha256": embedded,
        "embedded_resource": {
            "type": 24,
            "name": 1,
            "language": language,
            "bytes": len(resource),
            "file_backed_unique": True,
        },
        "nominal_imports": imports,
        "delay_imports": 0,
        "pe32plus": True,
        "subsystem": 2,
        "aslr_flag": True,
        "nx_flag": True,
        "high_entropy_flag": True,
        "logos": logos,
        "notice_roles": len(NOTICES),
        "notice_rights": "UNASSESSED",
        "runtime_closure": "UNASSESSED",
        "stock_makeappx": "UNASSESSED",
        "native_package_schema": "UNASSESSED",
        "signature": "UNASSESSED",
        "store_identity": "UNASSESSED",
        "store_certification": "UNASSESSED",
        "complete_runtime_and_distribution_rights": "UNASSESSED",
        "package_ready": False,
        "actual_pack": False,
        "install": False,
        "sign": False,
        "submit": False,
        "provider": False,
        "mount": False,
        "device": False,
    }
