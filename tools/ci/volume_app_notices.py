#!/usr/bin/env python3
"""Capture the notices and exact source references for development CPU bundles."""

import hashlib
import json
from pathlib import Path
import re

from check_portable_cpu import require


LZ4_LICENSE_SHA256 = "8b58c446121a109ccf32edc094bba3010a3d85e4ee3702950db55e4d3e87736c"
WINFSP_COMMIT = "ada6de157df4fa99f5a866b6ac7af66918d6d838"
WINFSP_LICENSE_SHA256 = "68ae2fa9d8e6110ebdc9a236beecf118e279f8a26530daf09c9e682c231f7879"
STATIC_NOTICE_NAMES = (
    "FlitzFS-LICENSE.txt", "BLAKE3-LICENSE-Apache2.txt", "BLAKE3-LICENSE-LLVM.txt",
    "BLAKE3-LICENSE-CC0.txt", "Unicode-LICENSE.txt", "Zstandard-LICENSE.txt", "LZ4-LICENSE.txt",
)
CPU_NOTICE_NAMES = STATIC_NOTICE_NAMES + ("SOURCE.txt",)
EXPLORER_NOTICE_NAMES = STATIC_NOTICE_NAMES + ("WinFsp-LICENSE.txt", "SOURCE.txt")


def capture_notices(root, source_commit, *, explorer=False):
    """Return ordered notice bytes and source records, without creating any output."""
    require(re.fullmatch(r"[0-9a-f]{40}", source_commit), "Expected full notice source commit")
    root = Path(root)
    blake3 = root / "third_party/blake3"
    provenance = json.loads((blake3 / "provenance.json").read_text(encoding="utf-8"))
    blake3_source = (provenance["repository"].removeprefix("https://github.com/"), provenance["commit"])
    inputs = [
        ("FlitzFS-LICENSE.txt", root / "LICENSE", "strmt7/FlitzFS", source_commit),
        ("BLAKE3-LICENSE-Apache2.txt", blake3 / "LICENSE_A2", *blake3_source),
        ("BLAKE3-LICENSE-LLVM.txt", blake3 / "LICENSE_A2LLVM", *blake3_source),
        ("BLAKE3-LICENSE-CC0.txt", blake3 / "LICENSE_CC0", *blake3_source),
        ("Unicode-LICENSE.txt", root / "third_party/unicode-license.txt", "unicode.org", "18.0.0"),
        ("Zstandard-LICENSE.txt", root / ".ci-deps/zstd/LICENSE", "meta/zstd", "916e8e70b33317d469a41ee837e47317807815c8"),
        ("LZ4-LICENSE.txt", root / ".ci-deps/lz4/lib/LICENSE", "lz4/lz4", "aa4647fad575d01a874aaaadcdbe8e6a40e072f5"),
    ]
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
        if name == "LZ4-LICENSE.txt":
            require(hashlib.sha256(data).hexdigest() == LZ4_LICENSE_SHA256,
                    "LZ4 library license differs from pinned publisher bytes")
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
