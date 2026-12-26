"""Original deterministic private FlitzFS structural package logos.

Only inert PNG bytes, no filesystem, provider, external design material,
network, signing or package operation. This is not a Store listing asset.
"""

import struct
import zlib

SIZES = {
    "resources/brand/msix/StoreLogo.png": 50,
    "resources/brand/msix/Square44x44Logo.png": 44,
    "resources/brand/msix/Square150x150Logo.png": 150,
}
SIGNATURE = b"\x89PNG\r\n\x1a\n"


def chunk(kind, raw):
    return struct.pack(">I", len(raw)) + kind + raw + struct.pack(">I", zlib.crc32(kind + raw) & 0xFFFFFFFF)


def pixel(x, y, side):
    # Integer-normalized original square mark, no font or third-party art.
    # A dark clipped tile and orange geometric F are readable at all sizes.
    u = (2 * x + 1) * 512 // side
    v = (2 * y + 1) * 512 // side
    if not (64 <= u < 960 and 64 <= v < 960):
        return (0, 0, 0, 0)
    if min(u + v, u + 1024 - v, 1024 - u + v, 2048 - u - v) < 224:
        return (0, 0, 0, 0)
    if (
        (248 <= u < 408 and 208 <= v < 816)
        or (248 <= u < 792 and 208 <= v < 368)
        or (248 <= u < 660 and 432 <= v < 576)
    ):
        return (245, 142, 36, 255)
    return (28, 36, 44, 255)


def logo(side):
    if type(side) is not int or side not in (44, 50, 150):
        raise ValueError("fixed private logo size")
    scan = bytearray()
    for y in range(side):
        scan.append(0)
        for x in range(side):
            scan.extend(pixel(x, y, side))
    if len(scan) != side * (1 + side * 4):
        raise ValueError("fixed private logo geometry")
    ihdr = struct.pack(">IIBBBBB", side, side, 8, 6, 0, 0, 0)
    return SIGNATURE + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(bytes(scan), 9)) + chunk(b"IEND", b"")


def payload():
    return {path: logo(side) for path, side in SIZES.items()}
