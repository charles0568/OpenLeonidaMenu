#!/usr/bin/env python3
"""Make the pictures for the tests of the loader again: python3 base/tests/loader/make_pictures.py

The JPEG files need cjpeg of libjpeg-turbo.
"""

import struct
import subprocess
import zlib
from pathlib import Path

WIDTH = 32
HEIGHT = 25


def chunk(name, data):
    return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))


def guess(kind, left, up, corner):
    if kind == 4:
        to = {side: abs(left + up - corner - side) for side in (corner, up, left)}
        return left if to[left] <= min(to[up], to[corner]) else up if to[up] <= to[corner] else corner
    return [0, left, up, (left + up) // 2][kind]


def filtered(row, above, size, kind):
    """The rows take turns with the five kinds of filters."""
    out = bytearray([kind])
    for i, byte in enumerate(row):
        left, corner = (row[i - size], above[i - size]) if i >= size else (0, 0)
        out.append((byte - guess(kind, left, above[i], corner)) & 255)
    return bytes(out)


def png(kind, size, pixel, extra=b"", strategy=zlib.Z_DEFAULT_STRATEGY):
    data = b""
    above = bytes(WIDTH * size)
    for y in range(HEIGHT):
        row = b"".join(bytes(pixel(x, y)) for x in range(WIDTH))
        data += filtered(row, above, size, y % 5)
        above = row
    packer = zlib.compressobj(9, zlib.DEFLATED, 15, 9, strategy)
    packed = packer.compress(data) + packer.flush()
    half = len(packed) // 2
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", WIDTH, HEIGHT, 8, kind, 0, 0, 0))
        + chunk(b"tEXt", b"Comment\0a chunk that does not matter")
        + extra
        + chunk(b"IDAT", packed[:half])
        + chunk(b"IDAT", packed[half:])
        + chunk(b"IEND", b"")
    )


def jpeg(*options):
    """Colours that change slowly, so that little is lost."""
    pixels = b"".join(bytes((x * 7, y * 9, 128)) for y in range(HEIGHT) for x in range(WIDTH))
    picture = f"P6 {WIDTH} {HEIGHT} 255\n".encode() + pixels
    command = ["cjpeg", "-quality", "95", *options]
    return subprocess.run(command, input=picture, capture_output=True, check=True).stdout


def main():
    folder = Path(__file__).parent
    colors = chunk(b"PLTE", bytes([255, 0, 0, 0, 255, 0, 0, 0, 255])) + chunk(b"tRNS", bytes([255, 128]))
    pictures = {
        "rgb.png": png(2, 3, lambda x, y: (x * 8, y * 10, x * y % 256)),
        "rgba.png": png(6, 4, lambda x, y: (x * 8, y * 10, x * y % 256, 255 - x), strategy=zlib.Z_FIXED),
        "palette.png": png(3, 1, lambda x, y: ((x + y) % 3,), colors),
        "plain.jpg": jpeg("-baseline", "-sample", "2x2", "-restart", "1B"),
        "progressive.jpg": jpeg("-progressive", "-sample", "2x1"),
        "grey.jpg": jpeg("-grayscale", "-optimize"),
        "rgb.jpg": jpeg("-rgb"),
    }
    for name, data in pictures.items():
        (folder / name).write_bytes(data)


if __name__ == "__main__":
    main()
