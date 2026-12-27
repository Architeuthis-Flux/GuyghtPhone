#!/usr/bin/env python3
"""Claude's: a hidden X screen's picture as a PNG, for looking at an app that was tried there.

    Xvfb :7 -screen 0 135x160x24 -fbdir /tmp/x7 &        the screen keeps its picture in /tmp/x7/Xvfb_screen0
    python3 xshot.py /tmp/x7/Xvfb_screen0 out.png [4]    that picture, each pixel 4 by 4

The file is an X window dump: a header of 32-bit numbers, the colour table, then four bytes a pixel."""
import struct, sys, zlib


def read(path):
    blob = open(path, "rb").read()
    head = struct.unpack(">25I", blob[:100])
    size, width, height, order, bits, line, colours = head[0], head[4], head[5], head[7], head[11], head[12], head[19]
    assert bits == 32, bits
    at = size + colours * 12
    rows = []
    for y in range(height):
        row = blob[at + y * line: at + y * line + width * 4]
        rows.append([(row[x * 4 + 2], row[x * 4 + 1], row[x * 4]) if order == 0 else (row[x * 4 + 1], row[x * 4 + 2], row[x * 4 + 3]) for x in range(width)])
    return width, height, rows


def png(width, height, rows, k):
    raw = b"".join(b"\0" + b"".join(bytes(p) * k for p in row) for row in rows for _ in range(k))
    chunk = lambda name, body: struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width * k, height * k, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b"")


if __name__ == "__main__":
    w, h, rows = read(sys.argv[1])
    lit = sum(1 for row in rows for p in row if max(p) >= 120)
    light = sum(r * r + g * g + b * b for row in rows for r, g, b in row) * 1000 // (3 * 255 * 255 * w * h)
    open(sys.argv[2], "wb").write(png(w, h, rows, int(sys.argv[3]) if len(sys.argv) > 3 else 4))
    print("%d x %d, %d pixels that show, light %d thousandths of a white screen" % (w, h, lit, light))
