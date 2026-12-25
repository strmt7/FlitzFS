"""Exact private build-script supplier variants; never change historical tracked source.

A source comparison is not an archived binary replay. This only rebinds the
two named historical build recipes to the selected current safe CPU libraries.
"""
from __future__ import annotations

import hashlib
import json
from pathlib import Path
import stat
import sys

LZ4_OLD = "aa4647fad575d01a874aaaadcdbe8e6a40e072f5"
LZ4_CURRENT = "36f36d0f3e59668936da3d2b3a48e85cd1613062"
ZSTD_RETIREMENT_OLD = "f8745da6ff1ad1e7bab384bd1f9d742439278e99"
ZSTD_CURRENT = "916e8e70b33317d469a41ee837e47317807815c8"
EXPLORER = "9340058d684446b522114b3ff133350e9b8a3b3c"
EXPLORER_TREE = "c5e809ece35ab264a718c724d9ca8e01cc7625f5"
RETIREMENT = "d1e66f6132d0a5672378bebbe9880e19af105f75"
ORIGINAL = "tools/ci/build_windows_native.ps1"
VARIANT = "tools/ci/.flitzfs-safe-lz4-build.ps1"

PINS = {
    "explorer": {
        "commit": EXPLORER,
        "original": (7927, "dc8efe2e3035f5f622a95ada7fed523389a2921707df223172c83fd30fd4968a",
                     "91eb540ec207960060ec7b494024e53e69aa599e"),
        "supplier_variant": (7927, "70c4508c1a730d844dd8bcd962dca5d5ee150be8eb01398c4250d49a52c04681",
                             "99201b313f904685146c55c8c9712b14d21ccc62"),
        "edits": ((LZ4_OLD, LZ4_CURRENT),),
    },
    "retirement": {
        "commit": RETIREMENT,
        "original": (4624, "81c8cd3a45f175e04a255817e91d8a3a1e08add58d02e391ff9b552d27055333",
                     "1ba865d5a7fb0830621b2ae01ddf37869a556985"),
        "supplier_variant": (4624, "c347f81626814aabef42dacc1a8fe2154a2eee57123ac25784321d051df57afd",
                             "1a14105cdab59f9dcafd593ee66861e474a0116c"),
        "edits": ((LZ4_OLD, LZ4_CURRENT), (ZSTD_RETIREMENT_OLD, ZSTD_CURRENT)),
    },
}


def identity(data):
    return (len(data), hashlib.sha256(data).hexdigest(),
            hashlib.sha1(b"blob " + str(len(data)).encode("ascii") + b"\0" + data,
                         usedforsecurity=False).hexdigest())


def supplier_variant(data: bytes, role: str) -> bytes:
    if role not in PINS or type(data) is not bytes:
        raise ValueError("fixed historical source role required")
    spec = PINS[role]
    if identity(data) != spec["original"]:
        raise ValueError("historical build source differs")
    for old, new in spec["edits"]:
        old, new = old.encode("ascii"), new.encode("ascii")
        if data.count(old) != 1 or new in data:
            raise ValueError("historical supplier pin anchor differs")
        data = data.replace(old, new)
    if identity(data) != spec["supplier_variant"]:
        raise ValueError("historical supplier variant differs")
    return data


def supplier_contract(role: str) -> dict:
    spec = PINS[role]
    return {
        "historical_commit": spec["commit"],
        "original": list(spec["original"]),
        "supplier_variant": list(spec["supplier_variant"]),
        "lz4": LZ4_CURRENT,
        "zstd": ZSTD_CURRENT,
        "historical_tracked_source_modified": False,
        "archived_binary_replayed": False,
    }


def verify_selected_suppliers(root: Path) -> None:
    from retirement_reference import git, same_git_root
    for name, commit in (("lz4", LZ4_CURRENT), ("zstd", ZSTD_CURRENT)):
        path = root / ".ci-deps" / name
        info = path.lstat()
        if (not stat.S_ISDIR(info.st_mode) or getattr(info, "st_file_attributes", 0) & 0x400 or
                path.resolve(strict=True) != path or
                not same_git_root(git(path, "rev-parse", "--show-toplevel").decode().strip(), path) or
                git(path, "rev-parse", "HEAD").decode().strip() != commit or
                git(path, "status", "--porcelain", "--untracked-files=no") or
                git(path, "ls-files", "--others")):
            raise ValueError("historical selected supplier source differs")


def stage_explorer(root: Path, *, verify: bool = False) -> dict:
    # The existing source-custody helpers accept only the Git object or its
    # exact whole CRLF checkout representation. Import lazily because the
    # retirement generator imports the pure supplier transformation above.
    from retirement_reference import canonical_source, git, same_git_root, new_file, read_regular

    root = root.absolute()
    for path in (root, root / "tools", root / "tools/ci", root / ".ci-deps", root / ".ci-deps/lz4", root / ".ci-deps/zstd"):
        info = path.lstat()
        if (not stat.S_ISDIR(info.st_mode) or getattr(info, "st_file_attributes", 0) & 0x400 or
                path.resolve(strict=True) != path):
            raise ValueError("ordinary exact historical directories required")
    if (not same_git_root(git(root, "rev-parse", "--show-toplevel").decode().strip(), root) or
            git(root, "rev-parse", "HEAD").decode().strip() != EXPLORER or
            git(root, "rev-parse", "HEAD^{tree}").decode().strip() != EXPLORER_TREE or
            git(root, "status", "--porcelain", "--untracked-files=no")):
        raise ValueError("historical Explorer tracked source differs")
    verify_selected_suppliers(root)
    data, record = canonical_source(root, ORIGINAL, PINS["explorer"]["original"][2])
    expected = supplier_variant(data, "explorer")
    target = root / VARIANT
    if not verify:
        new_file(target, expected)
    if read_regular(target) != expected or canonical_source(root, ORIGINAL, PINS["explorer"]["original"][2]) != (data, record):
        raise ValueError("historical Explorer variant/source changed")
    return dict(supplier_contract("explorer"), source_representation=record, generated_path=VARIANT)


if __name__ == "__main__":
    if len(sys.argv) not in (2, 3) or (len(sys.argv) == 3 and sys.argv[2] != "--verify"):
        raise ValueError("explicit historical Explorer checkout required")
    print(json.dumps(stage_explorer(Path(sys.argv[1]), verify=len(sys.argv) == 3), sort_keys=True))
