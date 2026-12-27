"""Original closed provider-free private MSIX prepack relation.

Only byte relations; no filesystem, package maker, build, execution, owner
data, install, sign, distribution or external authority decision.
"""

from __future__ import annotations

import hashlib
import json
import re

import flitzfs_private_msix_assets as assets
import flitzfs_private_msix_fixture as fixture

SCHEMA = "flitzfs-private-msix-prepack-input/1"
SOURCE = "notices/SOURCE.txt"
NOTICES = frozenset(fixture.NOTICES) - {SOURCE}
CAP = 65536
REPO = "strmt7/FlitzFS"
SHA = re.compile(r"[0-9a-f]{64}")
OID = re.compile(r"[0-9a-f]{40}")
BLAKE = ("BLAKE3-team/BLAKE3", "3d2992d47ca48a023da9f20dd458d1dadc3ab895")
ZSTD = ("meta/zstd", "916e8e70b33317d469a41ee837e47317807815c8")
LZ4 = ("lz4/lz4", "36f36d0f3e59668936da3d2b3a48e85cd1613062")
NOTICE_SOURCE = {
    "notices/FlitzFS-LICENSE.txt": (REPO, None, "LICENSES/AGPL-3.0.txt"),
    "notices/BLAKE3-LICENSE-Apache2.txt": (*BLAKE, "LICENSE_A2"),
    "notices/BLAKE3-LICENSE-LLVM.txt": (*BLAKE, "LICENSE_A2LLVM"),
    "notices/BLAKE3-LICENSE-CC0.txt": (*BLAKE, "LICENSE_CC0"),
    "notices/Unicode-LICENSE.txt": ("unicode.org", "18.0.0", "third_party/unicode-license.txt"),
    "notices/Zstandard-LICENSE.txt": (*ZSTD, "LICENSE"),
    "notices/LZ4-LICENSE.txt": (*LZ4, "lib/LICENSE"),
    "notices/Zstandard-Component-Notices-1.txt": (
        REPO,
        None,
        "third_party/codec-component-notices/Zstandard-Component-Notices-1.txt",
    ),
    "notices/Zstandard-Component-Notices-2.txt": (
        REPO,
        None,
        "third_party/codec-component-notices/Zstandard-Component-Notices-2.txt",
    ),
    "notices/LZ4-Component-Notices.txt": (REPO, None, "third_party/codec-component-notices/LZ4-Component-Notices.txt"),
}
# Retained historical AGPL grant, current tracked exact LF bodies and publisher grants from
# the maintained volume-app notice policy. No synthetic replacement in real
# profile. Extent/publisher provenance authority is separately preadmitted.
NOTICE_SHA = {
    "notices/FlitzFS-LICENSE.txt": "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef",
    "notices/BLAKE3-LICENSE-Apache2.txt": "00fcc7a934ddbc9ece2a7cc063ac788e284b703b1d705ccbba72d462aa97921e",
    "notices/BLAKE3-LICENSE-LLVM.txt": "a5695f57ea0c221e0e8b7d784ff774c35e88c3d3270353646a925880bb3492cc",
    "notices/BLAKE3-LICENSE-CC0.txt": "a2010f343487d3f7618affe54f789f5487602331c0a8d03f49e9a7c547cf0499",
    "notices/Unicode-LICENSE.txt": "e7a93b009565cfce55919a381437ac4db883e9da2126fa28b91d12732bc53d96",
    "notices/Zstandard-LICENSE.txt": "7055266497633c9025b777c78eb7235af13922117480ed5c674677adc381c9d8",
    "notices/LZ4-LICENSE.txt": "8b58c446121a109ccf32edc094bba3010a3d85e4ee3702950db55e4d3e87736c",
    "notices/Zstandard-Component-Notices-1.txt": "1956bb3d347259f96bf95415e228a00c60e83c3310b6eabb54b0f17fe33310ff",
    "notices/Zstandard-Component-Notices-2.txt": "c894d3cb6ed7d07161871a79d08b8d84ef6cf0418ba2b009ba2b756fc9485e64",
    "notices/LZ4-Component-Notices.txt": "9191a9b1e408260bbac249c6e9285419930ae53f8c7f8d2f7e6ea1cc420a4f4e",
}
HASH_FIELDS = (
    "sourceCensusSHA256",
    "configureReceiptSHA256",
    "buildReceiptSHA256",
    "toolStockReceiptSHA256",
    "rightsReceiptSHA256",
    "peSHA256",
    "embeddedManifestSHA256",
    "noticeSourceReceiptSHA256",
)
FIXED = {
    "schema": SCHEMA,
    "repository": REPO,
    "objectFormat": "sha1",
    "architecture": "x64",
    "configuration": "Release",
    "generator": "Visual Studio 18 2026",
    "target": "flitzfs_volume_app",
    "profile": "PRIVATE_PROVIDER_FREE_RAW_ONLY",
    "actualBuildAuthority": "EXTERNAL_PRECONDITION",
}


class PrepackHold(ValueError):
    """Fixed refusal; never a source/path or raw receipt."""


def need(ok, reason):
    if not ok:
        raise PrepackHold(reason)


def strong(value):
    return type(value) is str and SHA.fullmatch(value) is not None and value != "0" * 64


def oid(value):
    return type(value) is str and OID.fullmatch(value) is not None and value != "0" * 40


def canonical(obj):
    return json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def pairs(rows):
    obj = {}
    for key, value in rows:
        need(type(key) is str and key not in obj, "receipt-duplicate")
        obj[key] = value
    return obj


def number(_):
    raise PrepackHold("receipt-number")


def pinned_json(raw, pin):
    need(type(raw) is bytes and 0 < len(raw) <= CAP, "receipt-extent")
    need(
        type(pin) is dict
        and set(pin) == {"bytes", "sha256"}
        and type(pin["bytes"]) is int
        and strong(pin["sha256"])
        and fixture.pin(raw) == pin,
        "receipt-pin",
    )
    try:
        value = json.loads(raw.decode("ascii"), object_pairs_hook=pairs, parse_float=number, parse_constant=number)
    except (UnicodeError, ValueError, RecursionError) as error:
        if isinstance(error, PrepackHold):
            raise
        raise PrepackHold("receipt-json") from None
    need(type(value) is dict and canonical(value) == raw, "receipt-canonical")
    return value


def input_receipt(raw, pin):
    obj = pinned_json(raw, pin)
    need(set(obj) == set(FIXED) | set(HASH_FIELDS) | {"head", "tree", "kind"}, "input-shape")
    need(
        all(type(obj[k]) is type(v) and obj[k] == v for k, v in FIXED.items())
        and obj["kind"] in ("AUTHORED_SYNTHETIC", "EXTERNAL_ACTUAL_BUILD")
        and type(obj["kind"]) is str
        and oid(obj["head"])
        and oid(obj["tree"])
        and all(strong(obj[k]) for k in HASH_FIELDS),
        "input-identity",
    )
    return obj


def notice_receipt(raw, pin, envelope, bodies):
    obj = pinned_json(raw, pin)
    need(
        set(obj) == {"schema", "kind", "head", "rows"}
        and obj["schema"] == "flitzfs-private-msix-notice-source/1"
        and obj["kind"] == envelope["kind"]
        and obj["head"] == envelope["head"]
        and type(obj["rows"]) is list
        and len(obj["rows"]) == len(NOTICES) == 10
        and set(NOTICE_SOURCE) == set(NOTICE_SHA) == NOTICES,
        "notice-receipt",
    )
    need(type(bodies) is dict and set(bodies) == NOTICES, "notice-roster")
    for role, row in zip(sorted(NOTICES), obj["rows"], strict=True):
        repository, revision, path = NOTICE_SOURCE[role]
        revision = envelope["head"] if revision is None else revision
        need(
            type(row) is dict
            and set(row) == {"role", "repository", "revision", "path", "bytes", "sha256"}
            and row["role"] == role
            and row["repository"] == repository
            and row["revision"] == revision
            and row["path"] == path
            and type(row["bytes"]) is int
            and 0 < row["bytes"] <= fixture.MAX_NOTICE
            and strong(row["sha256"]),
            "notice-source",
        )
        body = bodies[role]
        need(type(body) is bytes and len(body) == row["bytes"] and fixture.sha(body) == row["sha256"], "notice-body")
        if envelope["kind"] == "EXTERNAL_ACTUAL_BUILD":
            need(row["sha256"] == NOTICE_SHA[role], "notice-current-exact")
    return obj


def source_notice(envelope):
    text = [
        "PRIVATE UNSIGNED STRUCTURAL TEST FIXTURE; NOT A RELEASE",
        "Source: https://github.com/strmt7/FlitzFS/tree/" + envelope["head"],
        "Native SHA-1 tree: " + envelope["tree"],
        "Architecture: x64; maintained flitzfs_volume_app; Release",
        "Profile: provider-free raw-only CPU; no Zstandard or LZ4 runtime claim.",
        "No mounted drive, driver, signing, install, Store approval or distribution.",
        "Authority: external receipts; this byte relation does not approve their origin.",
        "Input kind: " + envelope["kind"],
    ]
    text += [key + ": " + envelope[key] for key in HASH_FIELDS]
    raw = ("\n".join(text) + "\n").encode("ascii")
    need(0 < len(raw) <= 4096, "source-notice")
    return raw


def prepare(envelope_raw, envelope_pin, notices_raw, notices_pin, manifest, executable, notices, expected_payload):
    envelope = input_receipt(envelope_raw, envelope_pin)
    need(
        envelope["noticeSourceReceiptSHA256"] == notices_pin.get("sha256") if type(notices_pin) is dict else False,
        "notice-receipt-join",
    )
    notice_receipt(notices_raw, notices_pin, envelope, notices)
    need(
        type(executable) is bytes
        and 0 < len(executable) <= fixture.MAX_PE
        and fixture.sha(executable) == envelope["peSHA256"],
        "pe-join",
    )
    if envelope["kind"] == "EXTERNAL_ACTUAL_BUILD":
        need(
            type(manifest) is bytes
            and fixture.pin(manifest)
            == {
                "bytes": 1731,
                "sha256": "0e6a8d9571595360aad4c7e89f9a39657ee0b6923a6e411869fdd43437dc1882",
            },
            "manifest-current-exact",
        )
    payload = {
        fixture.MANIFEST: manifest,
        fixture.GUI: executable,
        **assets.payload(),
        **notices,
        SOURCE: source_notice(envelope),
    }
    try:
        relation = fixture.observe_fixture(payload, expected_payload, "x64")
    except fixture.PackageHold:
        raise PrepackHold("payload-structure") from None
    need(
        relation["state"] == "SYNTHETIC_PROVIDER_FREE_STRUCTURE_PASS"
        and relation["embedded_manifest_sha256"] == envelope["embeddedManifestSHA256"],
        "embedded-join",
    )
    receipt = {
        "schema": "flitzfs-private-msix-prepack-relation/1",
        "state": "AUTHORED_SYNTHETIC_PREPACK_RELATION"
        if envelope["kind"] == "AUTHORED_SYNTHETIC"
        else "EXTERNAL_BUILD_PREPACK_RELATION",
        "head": envelope["head"],
        "tree": envelope["tree"],
        "sourceReceiptSHA256": envelope_pin["sha256"],
        "noticeSourceReceiptSHA256": notices_pin["sha256"],
        "payloadRoles": relation["payload_roles"],
        "payloadBytes": relation["payload_bytes"],
        "payloadPinSHA256": hashlib.sha256(canonical(expected_payload)).hexdigest(),
        "embeddedManifestSHA256": relation["embedded_manifest_sha256"],
        "noticeRights": "UNASSESSED",
        "stockMakeAppx": "UNASSESSED",
        "runtimeClosure": "UNASSESSED",
        "actualBuildAuthority": "EXTERNAL_PRECONDITION",
        "actualPack": False,
        "packageReady": False,
        "install": False,
        "sign": False,
        "submit": False,
        "provider": False,
        "mount": False,
        "device": False,
    }
    return payload, receipt
