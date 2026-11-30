#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""يولّد أيقونة KCTest الأصلية (72x72 PNG) بدون أي اعتماديات خارجية."""
import struct
import zlib

W = H = 72
px = [[(11, 19, 34, 255) for _ in range(W)] for _ in range(H)]


def setp(x, y, c):
    if 0 <= x < W and 0 <= y < H:
        px[y][x] = c


def rect(x0, y0, x1, y1, c):
    for y in range(y0, y1):
        for x in range(x0, x1):
            setp(x, y, c)


def disc(cx, cy, r, c):
    for y in range(cy - r, cy + r + 1):
        for x in range(cx - r, cx + r + 1):
            if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                setp(x, y, c)


def line(x0, y0, x1, y1, c, thick=2):
    dx, dy = x1 - x0, y1 - y0
    n = max(abs(dx), abs(dy), 1)
    for i in range(n + 1):
        x = round(x0 + dx * i / n)
        y = round(y0 + dy * i / n)
        for ox in range(-thick // 2 + 1, thick // 2 + 1):
            for oy in range(-thick // 2 + 1, thick // 2 + 1):
                setp(x + ox, y + oy, c)


rect(3, 3, 69, 69, (20, 34, 58, 255))
rect(5, 5, 67, 67, (13, 24, 43, 255))
disc(36, 36, 31, (255, 207, 105, 255))
disc(36, 36, 27, (25, 52, 86, 255))
# درع بسيط
for y in range(20, 54):
    half = 15 - max(0, y - 44)
    for x in range(36 - half, 36 + half + 1):
        setp(x, y, (37, 78, 122, 255))
line(31, 26, 31, 47, (238, 246, 255, 255), 4)
line(41, 26, 41, 47, (238, 246, 255, 255), 4)
line(31, 36, 43, 25, (238, 246, 255, 255), 4)
line(31, 36, 43, 48, (238, 246, 255, 255), 4)

raw = b''.join(b'\x00' + bytes(v for p in row for v in p) for row in px)


def chunk(tag, data):
    return (struct.pack('>I', len(data)) + tag + data +
            struct.pack('>I', zlib.crc32(tag + data) & 0xffffffff))


png = (b'\x89PNG\r\n\x1a\n' +
       chunk(b'IHDR', struct.pack('>IIBBBBB', W, H, 8, 6, 0, 0, 0)) +
       chunk(b'IDAT', zlib.compress(raw, 9)) +
       chunk(b'IEND', b''))

with open('/data/data/com.foxdebug.acode/cache/opencode/KCTest/assets/icon.png', 'wb') as f:
    f.write(png)
print('icon written')
