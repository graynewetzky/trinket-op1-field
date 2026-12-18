"""Draws thumbs/trinket.png, the catalog picture: 300 x 240 (5:4), RGBA on a transparent ground: a dusty sampler pad
with hanging chimes over a tambourine, a woodblock and a cowbell, and TRINKET in blocks. Needs only Python 3, and is
deterministic.
   python3 -I scripts/make_icon.py thumbs/trinket.png"""
import math
import struct
import sys
import zlib

W, H, SS = 300, 240, 4                                  # drawn SS times as large, then averaged down
INK, EDGE = (0x24, 0x1F, 0x1A), (0x48, 0x40, 0x36)
CREAM, SHADE = (0xE9, 0xDF, 0xC6), (0xD3, 0xC6, 0xA6)
BRASS, BRASS_LIGHT = (0xB8, 0x8F, 0x3C), (0xE2, 0xC2, 0x74)
WOOD, WOOD_LIGHT = (0x8A, 0x55, 0x2E), (0xB0, 0x76, 0x44)
SKIN, STEEL, STEEL_LIGHT = (0xF2, 0xE8, 0xD0), (0x5E, 0x5A, 0x52), (0x8E, 0x88, 0x7C)
RUST = (0xB5, 0x4A, 0x2A)
GLYPHS = {"T": ["11111", "00100", "00100", "00100", "00100", "00100", "00100"],
          "R": ["11110", "10001", "10001", "11110", "10100", "10010", "10001"],
          "I": ["11111", "00100", "00100", "00100", "00100", "00100", "11111"],
          "N": ["10001", "11001", "10101", "10011", "10001", "10001", "10001"],
          "K": ["10001", "10010", "10100", "11000", "10100", "10010", "10001"],
          "E": ["11111", "10000", "10000", "11110", "10000", "10000", "11111"]}


class Picture:
    def __init__(self):
        self.p = [[None] * (W * SS) for _ in range(H * SS)]

    def fill(self, x0, y0, x1, y1, inside, colour):
        for py in range(max(0, int(y0 * SS)), min(H * SS, math.ceil(y1 * SS))):
            for px in range(max(0, int(x0 * SS)), min(W * SS, math.ceil(x1 * SS))):
                if inside((px + 0.5) / SS, (py + 0.5) / SS):
                    self.p[py][px] = colour

    def box(self, x, y, w, h, colour, r=0.0):
        def inside(cx, cy):
            dx, dy = max(x + r - cx, cx - (x + w - r), 0), max(y + r - cy, cy - (y + h - r), 0)
            return dx * dx + dy * dy <= r * r if r else x <= cx < x + w and y <= cy < y + h
        self.fill(x, y, x + w, y + h, inside, colour)

    def shape(self, points, colour):
        """A polygon."""
        n = len(points)
        def inside(x, y):
            odd = False
            for i in range(n):
                (xa, ya), (xb, yb) = points[i], points[(i + 1) % n]
                if (ya > y) != (yb > y) and x < (xb - xa) * (y - ya) / (yb - ya) + xa:
                    odd = not odd
            return odd
        xs, ys = [q[0] for q in points], [q[1] for q in points]
        self.fill(min(xs), min(ys), max(xs), max(ys), inside, colour)

    def png(self):
        rows = []
        for y in range(H):
            row = bytearray([0])
            for x in range(W):
                got = [c for sy in range(SS) for c in self.p[y * SS + sy][x * SS:(x + 1) * SS] if c is not None]
                if got:
                    row += bytes(int(round(sum(c[i] for c in got) / len(got))) for i in range(3))
                    row.append(int(round(255 * len(got) / (SS * SS))))
                else:
                    row += b"\0\0\0\0"
            rows.append(bytes(row))

        def chunk(tag, data):
            return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
        return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0)) +
                chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) + chunk(b"IEND", b""))


def disc(p, cx, cy, r, colour):
    p.box(cx - r, cy - r, 2 * r, 2 * r, colour, r)


def main(path):
    p = Picture()
    p.box(6, 6, 288, 228, INK, 18)                      # the pad: outline, edge, dusty face, lower strip
    p.box(10, 10, 280, 220, EDGE, 15)
    p.box(15, 15, 270, 210, CREAM, 11)
    p.box(15, 178, 270, 47, SHADE, 11)
    p.box(15, 178, 270, 10, SHADE)
    p.box(15, 176, 270, 3, INK)
    p.box(48, 22, 204, 12, INK, 4)                      # the chimes' bar, and nine rods on strings
    p.box(51, 25, 198, 6, WOOD_LIGHT, 2)
    for i in range(9):
        x = 66 + i * 21
        top, length = 42, 58 - 3.5 * i
        p.box(x - 0.75, 32, 1.5, top - 32, INK)
        p.box(x - 5, top, 10, length, INK, 2.5)
        p.box(x - 3, top + 2, 6, length - 4, BRASS, 1.5)
        p.box(x - 2, top + 3, 1.6, length - 6, BRASS_LIGHT)
    cx, cy, r = 76, 140, 33                             # the tambourine: frame, head, jingles round the frame
    disc(p, cx, cy, r + 3, INK)
    disc(p, cx, cy, r, WOOD)
    disc(p, cx, cy, r - 8, INK)
    disc(p, cx, cy, r - 10, SKIN)
    for k in range(5):
        a = math.radians(90 + 72 * k)
        jx, jy = cx + math.cos(a) * (r - 4), cy - math.sin(a) * (r - 4)
        disc(p, jx, jy, 7, INK)
        disc(p, jx, jy, 5, BRASS)
        disc(p, jx - 1.2, jy - 1.2, 2, BRASS_LIGHT)
    p.box(121, 126, 58, 40, INK, 7)                     # the woodblock: body, grain, slot
    p.box(124, 129, 52, 34, WOOD, 5)
    p.box(124, 129, 52, 9, WOOD_LIGHT, 5)
    p.box(124, 134, 52, 4, WOOD_LIGHT)
    p.box(130, 147, 40, 6, INK, 3)
    p.box(214, 98, 24, 14, INK, 7)                      # the cowbell: handle, body, mouth, a rust patch
    p.box(219, 103, 14, 9, CREAM)
    p.shape([(209, 110), (243, 110), (256, 170), (196, 170)], INK)
    p.shape([(212, 113), (240, 113), (252, 166), (200, 166)], STEEL)
    p.shape([(214, 115), (220, 115), (209, 164), (203, 164)], STEEL_LIGHT)
    p.box(198, 162, 56, 8, INK, 3)
    p.shape([(234, 140), (243, 138), (247, 156), (236, 158)], RUST)
    cell, gap = 4.6, 5.0                                # TRINKET, in blocks
    x = 150 - (7 * 5 * cell + 6 * gap) / 2
    for letter in "TRINKET":
        for r_, row in enumerate(GLYPHS[letter]):
            for c, on in enumerate(row):
                if on == "1":
                    p.box(x + c * cell, 186 + r_ * cell, cell, cell, INK)
        x += 5 * cell + gap
    with open(path, "wb") as f:
        f.write(p.png())


main(sys.argv[1])
