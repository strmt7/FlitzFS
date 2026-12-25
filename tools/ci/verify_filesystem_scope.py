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
    # Unicode line/control and directional code points are rendered as
    # their UTF-8 bytes. Ordinary Greek and supplementary-plane text stays
    # unchanged. Python's independent scalar encoder supplies the oracle.
    controls = "".join(chr(value) for value in range(0x80, 0xA0)) + "\u2028\u2029"
    direction = "\u061c\u200e\u200f" + "".join(chr(value) for value in range(0x202a, 0x202f))
    direction += "".join(chr(value) for value in range(0x2066, 0x2070))
    def escaped_utf8(value):
        return "".join(f"\\x{byte:02X}" for byte in value.encode("utf-8")).encode("ascii")
    visible = "\u039a\u03b1\u03bb\u03b7\u03bc\u03ad\u03c1\u03b1\U0001f642"
    cases += (
        (["--max-mib", "bad" + controls],
         b"expected a nonnegative integer: bad" + escaped_utf8(controls)),
        (["bad" + direction, "1"],
         b"unknown option: bad" + escaped_utf8(direction)),
        ([visible + "\\x0A", "1"],
         b"unknown option: " + visible.encode("utf-8") + b"\\x5Cx0A"),
    )
    if sys.platform != "win32":
        # POSIX argv can contain arbitrary byte strings. Retain the valid
        # ASCII byte between malformed fragments; do not launder raw bytes.
        cases += (
            (["--max-mib", b"bad\xc0\xaf\xe0\x80\x80\xed\xa0\x80\xf4\x90\x80\x80\xe2(\xa1\xf0\x9f"],
             b"expected a nonnegative integer: bad\\xC0\\xAF\\xE0\\x80\\x80\\xED\\xA0\\x80"
             b"\\xF4\\x90\\x80\\x80\\xE2(\\xA1\\xF0\\x9F"),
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
