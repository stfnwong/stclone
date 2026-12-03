"""
GEN_TEXTURES
Writes the test textures in shader/tex/, using only the standard library.

    python3 tools/gen_textures.py

orient.png
    Quadrants red (top left), green (top right), blue (bottom left) and white
    (bottom right), as seen in an image viewer. A shader showing it with
    uv = fragCoord / iResolution.xy should look the same.

pixels8.png
    8x8 grey checkerboard with a red pixel top left, green top right and blue
    bottom left. Small enough that filter, wrap and vflip settings are obvious.

noise256.png
    256x256 RGBA noise for the "3D noise from a 2D texture" trick (e.g. iq's
    noise1() in iq_canyon.frag), which reads .yx at uv + vec2(37, 17) * z. That
    needs R(t) == G(t + (37, 17)) in texture coordinates. stclone flips images
    on load (v = 0 is the bottom row of the file), so in file rows, where y
    runs down, that is R(x, y) == G(x + 37, y - 17). B and A are independent.
"""

import os
import random
import struct
import zlib

OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "shader", "tex")
NOISE_SIZE = 256
NOISE_OFFSET = (37, 17)


def write_png(fname, width, height, rows):
    """rows is a list of height bytes objects, each width * 4 bytes of RGBA, top row first"""

    def chunk(tag, data):
        body = tag + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    raw = b"".join(b"\x00" + row for row in rows)   # filter type 0 on every row
    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)    # 8 bit RGBA

    with open(fname, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", header))
        f.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        f.write(chunk(b"IEND", b""))


def orient_rows(size=256):
    half = size // 2
    colors = {
        (0, 0): (255, 0, 0, 255),       # top left
        (1, 0): (0, 255, 0, 255),       # top right
        (0, 1): (0, 0, 255, 255),       # bottom left
        (1, 1): (255, 255, 255, 255),   # bottom right
    }
    rows = []
    for y in range(size):
        row = bytearray()
        for x in range(size):
            row.extend(colors[(x // half, y // half)])
        rows.append(bytes(row))
    return rows


def pixels_rows(size=8):
    corners = {
        (0, 0): (255, 0, 0, 255),               # top left
        (size - 1, 0): (0, 255, 0, 255),        # top right
        (0, size - 1): (0, 0, 255, 255),        # bottom left
    }
    rows = []
    for y in range(size):
        row = bytearray()
        for x in range(size):
            grey = 200 if (x + y) % 2 == 0 else 80
            row.extend(corners.get((x, y), (grey, grey, grey, 255)))
        rows.append(bytes(row))
    return rows


def noise_rows(size=NOISE_SIZE, offset=NOISE_OFFSET, seed=1234):
    rng = random.Random(seed)
    g = [[rng.randrange(256) for _ in range(size)] for _ in range(size)]
    ox, oy = offset

    rows = []
    for y in range(size):
        row = bytearray()
        for x in range(size):
            r = g[(y - oy) % size][(x + ox) % size]
            row.extend((r, g[y][x], rng.randrange(256), rng.randrange(256)))
        rows.append(bytes(row))
    return rows


if __name__ == "__main__":
    os.makedirs(OUT_DIR, exist_ok=True)

    for name, size, rows in (
        ("orient.png", 256, orient_rows()),
        ("pixels8.png", 8, pixels_rows()),
        ("noise256.png", NOISE_SIZE, noise_rows()),
    ):
        fname = os.path.normpath(os.path.join(OUT_DIR, name))
        write_png(fname, size, size, rows)
        print("wrote", fname)
