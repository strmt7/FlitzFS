#!/usr/bin/env python3
"""Capture the notices and exact source references for development CPU bundles."""

import hashlib
import json
from pathlib import Path
import re

from check_portable_cpu import require


# Former FlitzFS root AGPL text retained byte-exact in the historical grant archive.
# This development notice role does not grant rights to the combined package.
FLITZ_AGPL_SHA256 = "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef"
FLITZ_AGPL_CRLF_SHA256 = "6f1e622c82a380075843bb084a7ec3b1f1d12a4a02526d75e78b0924a860aa75"
# Canonical, unmodified LICENSE from the pinned Zstandard release (Git object 75800288cc243f164b9d130f125e2ffae28f8e39).
ZSTD_COMMIT = "916e8e70b33317d469a41ee837e47317807815c8"
ZSTD_LICENSE_SHA256 = "7055266497633c9025b777c78eb7235af13922117480ed5c674677adc381c9d8"
ZSTD_LICENSE_CRLF_SHA256 = "d3baadc2e1dd7a7e0b483633e6b39743c16a16f28d696baff507fcd451f3d4ad"
LZ4_LICENSE_SHA256 = "8b58c446121a109ccf32edc094bba3010a3d85e4ee3702950db55e4d3e87736c"
WINFSP_COMMIT = "ada6de157df4fa99f5a866b6ac7af66918d6d838"
WINFSP_LICENSE_SHA256 = "68ae2fa9d8e6110ebdc9a236beecf118e279f8a26530daf09c9e682c231f7879"
# Release-pinned, byte-exact compilations of upstream library component notices.
# These compiled notice files are maintained in this repository; upstream paths and
# immutable revisions are recorded inside. Never substitute them for the top-level grants.
COMPONENT_NOTICES = {
    "Zstandard-Component-Notices-1.txt": "1956bb3d347259f96bf95415e228a00c60e83c3310b6eabb54b0f17fe33310ff",
    "Zstandard-Component-Notices-2.txt": "c894d3cb6ed7d07161871a79d08b8d84ef6cf0418ba2b009ba2b756fc9485e64",
    "LZ4-Component-Notices.txt": "9191a9b1e408260bbac249c6e9285419930ae53f8c7f8d2f7e6ea1cc420a4f4e",
}
STATIC_NOTICE_NAMES = (
    "FlitzFS-LICENSE.txt", "BLAKE3-LICENSE-Apache2.txt", "BLAKE3-LICENSE-LLVM.txt",
    "BLAKE3-LICENSE-CC0.txt", "Unicode-LICENSE.txt", "Zstandard-LICENSE.txt", "LZ4-LICENSE.txt",
)
CPU_NOTICE_NAMES = STATIC_NOTICE_NAMES + tuple(COMPONENT_NOTICES) + ("SOURCE.txt",)
EXPLORER_NOTICE_NAMES = STATIC_NOTICE_NAMES + tuple(COMPONENT_NOTICES) + ("WinFsp-LICENSE.txt", "SOURCE.txt")


def capture_notices(root, source_commit, *, explorer=False):
    """Return ordered notice bytes and source records, without creating any output."""
    require(re.fullmatch(r"[0-9a-f]{40}", source_commit), "Expected full notice source commit")
    root = Path(root)
    blake3 = root / "third_party/blake3"
    provenance = json.loads((blake3 / "provenance.json").read_text(encoding="utf-8"))
    blake3_source = (provenance["repository"].removeprefix("https://github.com/"), provenance["commit"])
    inputs = [
        ("FlitzFS-LICENSE.txt", root / "LICENSES/AGPL-3.0.txt", "strmt7/FlitzFS", source_commit),
        ("BLAKE3-LICENSE-Apache2.txt", blake3 / "LICENSE_A2", *blake3_source),
        ("BLAKE3-LICENSE-LLVM.txt", blake3 / "LICENSE_A2LLVM", *blake3_source),
        ("BLAKE3-LICENSE-CC0.txt", blake3 / "LICENSE_CC0", *blake3_source),
        ("Unicode-LICENSE.txt", root / "third_party/unicode-license.txt", "unicode.org", "18.0.0"),
        ("Zstandard-LICENSE.txt", root / ".ci-deps/zstd/LICENSE", "meta/zstd", ZSTD_COMMIT),
        ("LZ4-LICENSE.txt", root / ".ci-deps/lz4/lib/LICENSE", "lz4/lz4", "36f36d0f3e59668936da3d2b3a48e85cd1613062"),
    ]
    inputs.extend((name, root / "third_party/codec-component-notices" / name,
                   "strmt7/FlitzFS", source_commit) for name in COMPONENT_NOTICES)
    if explorer:
        sdk = json.loads((root / "tools/winfsp-sdk-lock.json").read_text(encoding="utf-8"))
        require(sdk["repository"] == "winfsp/winfsp" and sdk["source_commit"] == WINFSP_COMMIT,
                "WinFsp SDK pin differs from the captured license")
        inputs.append(("WinFsp-LICENSE.txt", root / "third_party/winfsp-license.txt", "winfsp/winfsp", WINFSP_COMMIT))
    payloads, records = {}, []

    def remember(name, data, repository, revision):
        payloads[name] = data
        records.append(dict(file=name, bytes=len(data), sha256=hashlib.sha256(data).hexdigest(),
                            source_repository=repository, source_revision=revision))

    for name, path, repository, revision in inputs:
        require(path.is_file() and not path.is_symlink(), "Missing/linked dependency notice")
        with path.open("rb") as stream:
            data = stream.read(65537)
        require(0 < len(data) <= 65536, "Dependency notice byte cap")
        if name == "FlitzFS-LICENSE.txt":
            # Permit only the exact full CRLF checkout projection of the retained grant.
            if hashlib.sha256(data).hexdigest() == FLITZ_AGPL_CRLF_SHA256:
                data = data.replace(b"\r\n", b"\n")
            require(hashlib.sha256(data).hexdigest() == FLITZ_AGPL_SHA256,
                    "FlitzFS license differs from the retained AGPL grant bytes")
        if name == "Zstandard-LICENSE.txt":
            # A Windows checkout may use CRLF. Admit only the exact full-file projection,
            # then emit the original publisher bytes, never arbitrary whitespace normalization.
            if hashlib.sha256(data).hexdigest() == ZSTD_LICENSE_CRLF_SHA256:
                data = data.replace(b"\r\n", b"\n")
            require(hashlib.sha256(data).hexdigest() == ZSTD_LICENSE_SHA256,
                    "Zstandard license differs from pinned publisher bytes")
        if name == "LZ4-LICENSE.txt":
            require(hashlib.sha256(data).hexdigest() == LZ4_LICENSE_SHA256,
                    "LZ4 library license differs from pinned publisher bytes")
        if name in COMPONENT_NOTICES:
            require(hashlib.sha256(data).hexdigest() == COMPONENT_NOTICES[name],
                    "Component notice differs from pinned source inventory")
        if name == "WinFsp-LICENSE.txt":
            require(hashlib.sha256(data).hexdigest() == WINFSP_LICENSE_SHA256,
                    "WinFsp license differs from pinned publisher bytes")
        remember(name, data, repository, revision)
    profile = "ExplorerApp" if explorer else "VolumeApp"
    notice = (
        "EXPERIMENTAL DEVELOPMENT ARTIFACT; NOT A RELEASE\n"
        "FlitzFS development source revision: https://github.com/strmt7/FlitzFS/tree/" + source_commit + "\n"
        "Build: tools/ci/build_windows_native.ps1 -PortableCpu -" + profile + "\n"
        "The workflow and tools verify dependency pins; dependency notices are preserved beside this file.\n"
        "BLAKE3 source identity and licenses: third_party/blake3/provenance.json at the FlitzFS revision above.\n"
    )
    if explorer:
        notice += (
            "WinFsp - Windows File System Proxy, Copyright (C) Bill Zissimopoulos\n"
            "WinFsp development source revision: https://github.com/winfsp/winfsp/tree/" + WINFSP_COMMIT + "\n"
            "WinFsp-LICENSE.txt preserves the publisher license; standalone DLL redistribution and installer approval remain open.\n"
        )
    notice += "No installer, driver, HIP distribution or production filesystem qualification is included.\n"
    source_bytes = notice.encode("utf-8")
    require(len(source_bytes) <= 4096, "Source reference cap")
    remember("SOURCE.txt", source_bytes, "strmt7/FlitzFS", source_commit)
    return payloads, records
