#!/usr/bin/env python3
"""Draws the placeholder background image used until the real gauge artwork
exists (Todo.md, Faz 13): a dark gradient with two dial rings and tick marks.
The dials lie inside the UI window (APP_UI_WINDOW_* in src/app/app_config.h).

  python tools/make_demo_background.py src/app/assets/background.png

Standard library only. The image is 1024x600 RGB.
"""
import math
import struct
import sys
import zlib

WIDTH, HEIGHT = 1024, 600
DIALS = ((262, 300), (762, 300))   # centres
RING_RADIUS = 150
RING_WIDTH = 5
TICK_INNER = 126
TICK_COUNT = 12


def _mix(a, b, t):
    return tuple(int(round(x + (y - x) * t)) for x, y in zip(a, b))


def _coverage(distance, half_width):
    """1 inside a line of the given half width, fading to 0 over one pixel."""
    return max(0.0, min(1.0, half_width + 0.5 - abs(distance)))


def pixel(x, y):
    # Vertical gradient, slightly lighter in the middle. Quantised to few
    # levels so that the image has no more than 256 colours in total.
    t = 1.0 - abs(y - HEIGHT / 2) / (HEIGHT / 2)
    level = int(t * 15) / 15
    color = _mix((6, 8, 14), (22, 30, 48), level)

    for cx, cy in DIALS:
        dx, dy = x - cx, y - cy
        r = math.hypot(dx, dy)
        if r > RING_RADIUS + RING_WIDTH:
            continue
        ring = _coverage(r - RING_RADIUS, RING_WIDTH / 2)
        if ring > 0:
            color = _mix(color, (90, 130, 190), int(ring * 3) / 3)
        elif TICK_INNER <= r < RING_RADIUS - RING_WIDTH:
            angle = math.atan2(dy, dx)
            step = 2 * math.pi / TICK_COUNT
            nearest = round(angle / step) * step
            across = r * math.sin(angle - nearest)
            tick = _coverage(across, 2.0)
            if tick > 0:
                color = _mix(color, (200, 210, 225), int(tick * 3) / 3)
    return color


def write_png(path, rows):
    def chunk(ctype, body):
        return struct.pack(">I", len(body)) + ctype + body + \
            struct.pack(">I", zlib.crc32(ctype + body) & 0xFFFFFFFF)

    raw = b"".join(b"\x00" + row for row in rows)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", WIDTH, HEIGHT, 8, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        f.write(chunk(b"IEND", b""))


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    rows = []
    for y in range(HEIGHT):
        row = bytearray()
        for x in range(WIDTH):
            row += bytes(pixel(x, y))
        rows.append(bytes(row))
    write_png(sys.argv[1], rows)
    print(f"wrote {sys.argv[1]} ({WIDTH}x{HEIGHT})")


if __name__ == "__main__":
    main()
