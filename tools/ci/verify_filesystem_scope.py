#!/usr/bin/env python3
"""Guard filesystem product scope and single-line CLI failure presentation."""
from pathlib import Path
import subprocess
import sys
import tempfile
root=Path(__file__).resolve().parents[2]
for directory in ("src","include"):
    for path in (root/directory).rglob("*"):
        if path.suffix not in (".cpp",".hpp",".h",".hip"):
            continue
        data=path.read_text(encoding="utf-8")
        for token in ("FlzipReader","open_flzip","flzip_reader.hpp","flzip-list",
                      "flzip-verify","flzip-probe","SUZP","SUZF"):
            if token in data:
                raise RuntimeError("Archive product route present: "+str(path.relative_to(root)))
cmake=(root/"CMakeLists.txt").read_text(encoding="utf-8")
for token in ("flzip_reader.cpp","FLITZFS_WITH_ZLIB","FLITZFS_REQUIRE_ZLIB",
              "archive_index.cpp","test_flzip_cli"):
    if token in cmake:
        raise RuntimeError("Archive dependency restored in filesystem build: "+token)
if len(sys.argv)==2:
    binary=str(Path(sys.argv[1]).resolve(strict=True))
    result=subprocess.run([binary,"--help"],capture_output=True,text=True,timeout=5)
    if result.returncode!=0 or "flzip" in result.stdout.lower():
        raise RuntimeError("Filesystem help advertises archive support")
    for command in ("flzip-list","flzip-verify","flzip-probe"):
        result=subprocess.run([binary,command,"nonexistent-input.flzip"],
                              capture_output=True,text=True,timeout=5)
        if result.returncode!=2 or result.stderr:
            raise RuntimeError("Removed archive command was handled: "+command)
    # Invalid arguments are rejected before any input open or output creation.
    # Run only in a newly owned empty directory; inspect actual binary stderr.
    line_end = b"\r\n" if sys.platform == "win32" else b"\n"
    cases = (
        (["--max-mib", "bad\nname\x1b\x7f"],
         b"expected a nonnegative integer: bad\\x0Aname\\x1B\\x7F"),
        (["bad\r\t\\x0A", "1"],
         b"unknown option: bad\\x0D\\x09\\x5Cx0A"),
        (["--max-mib", "not-a-number"],
         b"expected a nonnegative integer: not-a-number"),
        (["C:\\ordinary-\u03a9", "1"],
         "unknown option: C:\\ordinary-\u03a9".encode("utf-8")),
    )
    with tempfile.TemporaryDirectory(prefix="flitzfs-cli-diagnostic-") as work:
        for arguments, expected in cases:
            result = subprocess.run(
                [binary, "pack", "absent-input", "new-output.flfs", *arguments],
                cwd=work, capture_output=True, timeout=5,
            )
            if (result.returncode != 1 or result.stdout != b"" or
                    result.stderr != b"ERROR: " + expected + line_end or
                    any(Path(work).iterdir())):
                raise RuntimeError("CLI diagnostic or no-output refusal differed")
print("PASS: filesystem product has no archive reader, CLI route or archive serialization dependency")
