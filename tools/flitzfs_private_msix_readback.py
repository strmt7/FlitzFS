"""Original bounded private unsigned MSIX readback relation.

Consumes one externally pinned archive and independent exact prepack payload
pins. No file extraction, package writer, loader, OS trust, install, sign,
submission, provider or owner-data operation. This is a fixed fixture
profile, not a general ZIP/MSIX or hostile package certification claim.
"""

from __future__ import annotations

import base64
import hashlib
import re
import stat
import struct
import zlib

import flitzfs_private_msix_fixture as fixture
import store_manifest_eligibility as guard

MAX_PACKAGE = 32 * 1024**2
MAX_XML = 65536
BLOCK = 65536
MAP = "AppxBlockMap.xml"
TYPES = "[Content_Types].xml"
ROLES = fixture.PAYLOAD | {MAP, TYPES}
MAP_NS = "http://schemas.microsoft.com/appx/2010/blockmap"
OPC_NS = "http://schemas.openxmlformats.org/package/2006/content-types"
HASH_METHOD = "http://www.w3.org/2001/04/xmlenc#sha256"
MIME = {".exe": "application/x-msdownload", ".png": "image/png", ".txt": "text/plain", ".xml": "text/xml"}
SPECIAL_MIME = {
    fixture.MANIFEST: "application/vnd.ms-appx.manifest+xml",
    MAP: "application/vnd.ms-appx.blockmap+xml",
}
U32 = (1 << 32) - 1
U16 = (1 << 16) - 1


class ReadbackHold(ValueError):
    """Fixed narrow refusal, never raw archive bytes or a source path."""


def need(ok, reason):
    if not ok:
        raise ReadbackHold(reason)


def span(raw, offset, length, reason):
    need(
        type(offset) is int and type(length) is int and 0 <= offset <= len(raw) and 0 <= length <= len(raw) - offset,
        reason,
    )
    return raw[offset : offset + length]


def fields(raw, offset, fmt, reason):
    return struct.unpack(fmt, span(raw, offset, struct.calcsize(fmt), reason))


def checked_pin(raw, expected, limit):
    need(
        type(raw) is bytes
        and 0 < len(raw) <= limit
        and type(expected) is dict
        and set(expected) == {"bytes", "sha256"}
        and type(expected["bytes"]) is int
        and expected["bytes"] == len(raw)
        and type(expected["sha256"]) is str
        and re.fullmatch(r"[a-f0-9]{64}", expected["sha256"]) is not None
        and hashlib.sha256(raw).hexdigest() == expected["sha256"],
        "external-pin",
    )


def role_name(raw):
    try:
        name = raw.decode("ascii", "strict")
    except UnicodeError:
        raise ReadbackHold("archive-role-encoding") from None
    need(
        name in ROLES
        and not name.startswith("/")
        and "\\" not in name
        and all(part not in ("", ".", "..") for part in name.split("/")),
        "archive-role",
    )
    return name


def terminal(raw):
    eocd = len(raw) - 22
    sig, disk, disk_cd, disk_n, count, size, offset, comment = fields(raw, eocd, "<IHHHHIIH", "eocd")
    need(sig == 0x06054B50 and disk == disk_cd == 0 and comment == 0, "eocd-shape")
    locator = eocd - 20
    zip64 = locator >= 0 and span(raw, locator, 4, "zip64-locator") == b"PK\x06\x07"
    if zip64:
        lsig, ldisk, at, disks = fields(raw, locator, "<IIQI", "zip64-locator")
        need(lsig == 0x07064B50 and ldisk == 0 and disks == 1 and at + 56 == locator, "zip64-locator")
        zsig, extent, made, version, zdisk, zcd, zn, zcount, zsize, zoff = fields(
            raw,
            at,
            "<IQHHIIQQQQ",
            "zip64-eocd",
        )
        need(
            zsig == 0x06064B50
            and extent == 44
            and version == 45
            and made & 0xFF >= 45
            and zdisk == zcd == 0
            and zn == zcount
            and disk_n in (U16, zn)
            and count in (U16, zcount)
            and size in (U32, zsize)
            and offset in (U32, zoff),
            "zip64-eocd-shape",
        )
        count, size, offset, end = zcount, zsize, zoff, at
    else:
        need(disk_n == count and count != U16 and size != U32 and offset != U32, "zip32-eocd")
        end = eocd
    need(
        count == len(ROLES) == 18 and 0 < offset <= end and 0 < size <= end - offset and offset + size == end,
        "central-directory-geometry",
    )
    return offset, size, count, zip64


def zip64_extra(raw, requests):
    # Only the standard closed sentinel projection, in specification order.
    # No opaque alignment/timestamp/other extras are silently accepted.
    if not requests:
        need(raw == b"", "unexpected-zip-extra")
        return ()
    need(len(raw) >= 4, "zip64-extra")
    kind, length = fields(raw, 0, "<HH", "zip64-extra")
    fmt = "<" + "".join(requests)
    need(kind == 1 and length == struct.calcsize(fmt) and len(raw) == length + 4, "zip64-extra-shape")
    return fields(raw, 4, fmt, "zip64-extra")


def limits(expected):
    need(type(expected) is dict and set(expected) == fixture.PAYLOAD, "prepack-roles")
    caps = {
        fixture.MANIFEST: fixture.MAX_MANIFEST,
        fixture.GUI: fixture.MAX_PE,
        **dict.fromkeys(fixture.ASSETS, fixture.MAX_PNG),
        **dict.fromkeys(fixture.NOTICES, fixture.MAX_NOTICE),
    }
    caps["notices/SOURCE.txt"] = 4096
    total = 0
    for name in sorted(expected):
        q = expected[name]
        need(
            type(q) is dict
            and set(q) == {"bytes", "sha256"}
            and type(q["bytes"]) is int
            and 0 < q["bytes"] <= caps[name]
            and type(q["sha256"]) is str
            and re.fullmatch(r"[a-f0-9]{64}", q["sha256"]) is not None,
            "prepack-pin",
        )
        total += q["bytes"]
        need(total <= fixture.MAX_TOTAL, "prepack-total")
    return {**{name: q["bytes"] for name, q in expected.items()}, MAP: MAX_XML, TYPES: MAX_XML}


def central_rows(raw, offset, extent, count, expected):
    end = offset + extent
    at = offset
    rows = {}
    seen_offsets = set()
    for _ in range(count):
        (
            sig,
            made,
            version,
            flags,
            method,
            mtime,
            mdate,
            crc,
            compressed,
            plain,
            nlen,
            xlen,
            clen,
            disk,
            _internal,
            external,
            local,
        ) = fields(raw, at, "<I6H3I5H2I", "central-record")
        need(
            sig == 0x02014B50
            and version in (10, 20, 45)
            and made >> 8 in (0, 3, 10)
            and method in (0, 8)
            and not flags & ~(0x0808 | (0x0006 if method == 8 else 0))
            and 0 < nlen <= 260
            and clen == 0
            and not external & 0x10
            and (made >> 8 != 3 or stat.S_IFMT(external >> 16) in (0, stat.S_IFREG)),
            "central-role",
        )
        name = role_name(span(raw, at + 46, nlen, "central-name"))
        extra = span(raw, at + 46 + nlen, xlen, "central-extra")
        items = [plain, compressed, local, disk]
        codes = ("Q", "Q", "Q", "I")
        required = tuple(i for i, v in enumerate(items) if v == (U16 if i == 3 else U32))
        for i, value in zip(required, zip64_extra(extra, tuple(codes[i] for i in required)), strict=True):
            items[i] = value
        plain, compressed, local, disk = items
        need(
            name not in rows
            and local not in seen_offsets
            and disk == 0
            and 0 <= local < offset
            and 0 < compressed <= offset
            and 0 < plain <= expected[name]
            and (name in (MAP, TYPES) or plain == expected[name])
            and (method != 0 or plain == compressed)
            and (not required or version == 45),
            "central-extent",
        )
        rows[name] = {
            "version": version,
            "flags": flags,
            "method": method,
            "time": mtime,
            "date": mdate,
            "crc": crc,
            "compressed": compressed,
            "plain": plain,
            "offset": local,
            "size64": 0 in required or 1 in required,
        }
        seen_offsets.add(local)
        at += 46 + nlen + xlen
        need(at <= end, "central-tail")
    need(at == end and set(rows) == ROLES, "central-roster")
    return rows


def inflate_exact(body, extent):
    decoder = zlib.decompressobj(-15)
    try:
        raw = decoder.decompress(body, extent + 1)
    except zlib.error:
        raise ReadbackHold("deflate-stream") from None
    need(
        len(raw) == extent and decoder.eof and not decoder.unused_data and not decoder.unconsumed_tail,
        "deflate-exact-tail",
    )
    return raw


def local_payload(raw, rows, directory):
    ordered = sorted(rows, key=lambda p: rows[p]["offset"])
    need(rows[ordered[0]]["offset"] == 0, "local-start")
    out = {}
    for i, name in enumerate(ordered):
        row = rows[name]
        at = row["offset"]
        end = rows[ordered[i + 1]]["offset"] if i + 1 < len(ordered) else directory
        sig, version, flags, method, mtime, mdate, crc, compressed, plain, nlen, xlen = fields(
            raw,
            at,
            "<I5H3I2H",
            "local-record",
        )
        need(
            sig == 0x04034B50
            and (version, flags, method, mtime, mdate)
            == (row["version"], row["flags"], row["method"], row["time"], row["date"])
            and 0 < nlen <= 260
            and 30 + nlen + xlen <= 65536
            and role_name(span(raw, at + 30, nlen, "local-name")) == name,
            "local-identity",
        )
        extra = span(raw, at + 30 + nlen, xlen, "local-extra")
        items = [plain, compressed]
        required = tuple(i for i, v in enumerate(items) if v == U32)
        for k, v in zip(required, zip64_extra(extra, tuple("Q" for _ in required)), strict=True):
            items[k] = v
        plain, compressed = items
        descriptor = bool(flags & 0x0008)
        need(
            (crc in (0, row["crc"]) and plain in (0, row["plain"]) and compressed in (0, row["compressed"]))
            if descriptor
            else (crc, plain, compressed) == (row["crc"], row["plain"], row["compressed"]),
            "local-size-crc",
        )
        header = 30 + nlen + xlen
        data_at = at + header
        data_end = data_at + row["compressed"]
        need(data_at <= data_end <= end, "local-overlap")
        tail = span(raw, data_end, end - data_end, "local-tail")
        if descriptor:
            fmt = "<IQQ" if row["size64"] or required else "<III"
            data_descriptor = struct.pack(fmt, row["crc"], row["compressed"], row["plain"])
            need(tail in (data_descriptor, b"PK\x07\x08" + data_descriptor), "local-descriptor")
        else:
            need(tail == b"", "local-gap")
        packed = span(raw, data_at, row["compressed"], "local-body")
        body = packed if method == 0 else inflate_exact(packed, row["plain"])
        need(len(body) == row["plain"] and zlib.crc32(body) & U32 == row["crc"], "local-body-crc")
        out[name] = {"body": body, "packed": packed, "method": method, "lfh": header}
    return out


def xml(raw, reason):
    try:
        root, namespaces = guard.xml(raw)
    except guard.StoreHold:
        raise ReadbackHold(reason) from None
    return root, namespaces


def no_text(node):
    return (node.text is None or not node.text.strip()) and all(
        child.tail is None or not child.tail.strip() for child in node
    )


def tag(ns, name):
    return "{" + ns + "}" + name


def number(value, cap, allow_zero=False):
    need(type(value) is str and re.fullmatch(r"0|[1-9][0-9]{0,8}", value) is not None, "blockmap-number")
    n = int(value)
    need((0 if allow_zero else 1) <= n <= cap, "blockmap-number")
    return n


def blockmap(raw, files):
    root, namespaces = xml(raw, "blockmap-xml")
    need(
        root.tag == tag(MAP_NS, "BlockMap")
        and root.attrib == {"HashMethod": HASH_METHOD}
        and namespaces == [("", MAP_NS)]
        and no_text(root),
        "blockmap-root",
    )
    need(len(root) == len(fixture.PAYLOAD), "blockmap-roster")
    seen = set()
    blocks = 0
    for node in root:
        need(
            node.tag == tag(MAP_NS, "File") and set(node.attrib) == {"Name", "Size", "LfhSize"} and no_text(node),
            "blockmap-file",
        )
        label = node.attrib["Name"]
        need(type(label) is str and not ("/" in label and "\\" in label), "blockmap-name")
        name = label.replace("\\", "/")
        need(name in fixture.PAYLOAD and name not in seen, "blockmap-file-roster")
        seen.add(name)
        entry = files[name]
        body, packed = entry["body"], entry["packed"]
        need(
            number(node.attrib["Size"], fixture.MAX_TOTAL) == len(body)
            and number(node.attrib["LfhSize"], 65536) == entry["lfh"],
            "blockmap-file-identity",
        )
        expected = (len(body) + BLOCK - 1) // BLOCK
        need(len(node) == expected and expected > 0, "blockmap-count")
        at = 0
        decoder = zlib.decompressobj(-15) if entry["method"] == 8 else None
        for i, block in enumerate(node):
            need(
                block.tag == tag(MAP_NS, "Block")
                and not len(block)
                and no_text(block)
                and set(block.attrib) == ({"Hash", "Size"} if decoder is not None else {"Hash"}),
                "blockmap-block",
            )
            expected_raw = body[i * BLOCK : (i + 1) * BLOCK]
            try:
                want = base64.b64decode(block.attrib["Hash"], validate=True)
            except (ValueError, TypeError):
                raise ReadbackHold("blockmap-hash-encoding") from None
            need(
                len(want) == 32
                and base64.b64encode(want).decode("ascii") == block.attrib["Hash"]
                and want == hashlib.sha256(expected_raw).digest(),
                "blockmap-hash",
            )
            if decoder is None:
                end = at + len(expected_raw)
                need(end <= len(packed) and packed[at:end] == expected_raw, "blockmap-stored")
            else:
                end = at + number(block.attrib["Size"], len(packed))
                need(end <= len(packed), "blockmap-compressed-size")
                try:
                    segment = decoder.decompress(packed[at:end], len(expected_raw) + 1)
                except zlib.error:
                    raise ReadbackHold("blockmap-deflate") from None
                need(
                    segment == expected_raw
                    and not decoder.unconsumed_tail
                    and not decoder.unused_data
                    and decoder.eof == (i + 1 == expected),
                    "blockmap-deflate-boundary",
                )
            at = end
            blocks += 1
        need(at == len(packed), "blockmap-compressed-total")
    need(seen == fixture.PAYLOAD, "blockmap-roster")
    return blocks


def content_types(raw):
    root, namespaces = xml(raw, "content-types-xml")
    need(
        root.tag == tag(OPC_NS, "Types")
        and not root.attrib
        and namespaces == [("", OPC_NS)]
        and no_text(root)
        and 0 < len(root) <= 23,
        "content-types-root",
    )
    defaults, overrides = {}, {}
    for node in root:
        need(not len(node) and no_text(node), "content-type-leaf")
        if node.tag == tag(OPC_NS, "Default"):
            need(set(node.attrib) == {"Extension", "ContentType"}, "content-type-default")
            ext = "." + node.attrib["Extension"]
            need(
                ext in MIME and ext not in defaults and node.attrib["ContentType"] == MIME[ext], "content-type-default"
            )
            defaults[ext] = node.attrib["ContentType"]
        else:
            need(
                node.tag == tag(OPC_NS, "Override") and set(node.attrib) == {"PartName", "ContentType"},
                "content-type-override",
            )
            name = node.attrib["PartName"]
            need(
                name.startswith("/") and name[1:] in ROLES - {TYPES} and name[1:] not in overrides,
                "content-type-override",
            )
            role = name[1:]
            expected = SPECIAL_MIME.get(role, MIME.get("." + role.rsplit(".", 1)[-1]))
            need(node.attrib["ContentType"] == expected, "content-type-mime")
            overrides[role] = expected
    for role in ROLES - {TYPES}:
        ext = "." + role.rsplit(".", 1)[-1]
        expected = SPECIAL_MIME.get(role, MIME.get(ext))
        need(overrides.get(role, defaults.get(ext)) == expected, "content-type-coverage")
    return len(defaults), len(overrides)


def observe_msix(raw, expected_package, expected_payload, arch):
    need(arch == "x64", "fixture-architecture")
    checked_pin(raw, expected_package, MAX_PACKAGE)
    expected = limits(expected_payload)
    directory, extent, count, zip64 = terminal(raw)
    rows = central_rows(raw, directory, extent, count, expected)
    files = local_payload(raw, rows, directory)
    payload = {name: files[name]["body"] for name in fixture.PAYLOAD}
    for name, data in payload.items():
        checked_pin(data, expected_payload[name], expected[name])
    blocks = blockmap(files[MAP]["body"], files)
    defaults, overrides = content_types(files[TYPES]["body"])
    try:
        relation = fixture.observe_fixture(payload, expected_payload, "x64")
    except fixture.PackageHold:
        raise ReadbackHold("actual-payload-structure") from None
    need(relation["state"] == "SYNTHETIC_PROVIDER_FREE_STRUCTURE_PASS", "payload-state")
    return {
        "schema": "flitzfs-private-unsigned-msix-readback/1",
        "state": "PRIVATE_UNSIGNED_READBACK_RELATION",
        "packageBytes": len(raw),
        "packageSHA256": expected_package["sha256"],
        "zip64": zip64,
        "packageRoles": count,
        "payloadRoles": len(payload),
        "payloadBytes": relation["payload_bytes"],
        "blockMapBlocks": blocks,
        "contentTypeDefaults": defaults,
        "contentTypeOverrides": overrides,
        "storedRoles": sum(row["method"] == 0 for row in rows.values()),
        "deflatedRoles": sum(row["method"] == 8 for row in rows.values()),
        "actualPack": False,
        "signaturePresent": False,
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "storeCertification": "UNASSESSED",
        "stockMakeAppx": "UNASSESSED",
        "runtimeClosure": "UNASSESSED",
        "noticeRights": "UNASSESSED",
        "packageReady": False,
        "install": False,
        "sign": False,
        "submit": False,
        "provider": False,
        "mount": False,
        "device": False,
    }
