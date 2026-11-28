#!/usr/bin/env python3
"""PNG -> display image converter (C source or raw binary).

Turns a PNG into the pixel format of an LTDC layer:

  l8      8-bit palette index + palette of up to 256 colours (1 byte/pixel)
  rgb565  16-bit direct colour (2 bytes/pixel)

The C output defines a `gfx_image_t` (src/lib/core/include/lib/gfx.h) whose pixel
array is placed in a named linker section. The binary output is, in order:
the palette (l8 only: 256 x uint32 little-endian, 0x00RRGGBB) and the pixels.

Uses only the Python standard library. Supported input: 8-bit greyscale,
RGB, RGBA or palette PNG, not interlaced. Transparent pixels are blended
onto black.

l8 conversion:
  - a palette PNG is taken over as it is (indices and palette unchanged);
  - an image with at most 256 colours keeps them exactly;
  - anything else is reduced with median cut, without dithering. For the
    best result on photos or gradients, quantise and dither in an image
    editor and save as an indexed PNG.

Examples:
  python tools/img2c.py background.png -o bg_image.c --name g_bg_image
  python tools/img2c.py background.png -o bg.c --name g_bg_image --format rgb565
  python tools/img2c.py background.png --binary bg.bin
"""
import argparse
import struct
import sys
import zlib
from collections import Counter

PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
MAX_COLORS = 256


# --- PNG reading -------------------------------------------------------------

def _unfilter(raw, width, height, bpp):
    """Undo the PNG row filters; returns the bytes of all rows, concatenated."""
    stride = width * bpp
    out = bytearray(stride * height)
    prev = bytearray(stride)
    pos = 0
    for y in range(height):
        ftype = raw[pos]
        row = bytearray(raw[pos + 1:pos + 1 + stride])
        pos += 1 + stride
        if ftype == 1:  # Sub
            for i in range(bpp, stride):
                row[i] = (row[i] + row[i - bpp]) & 0xFF
        elif ftype == 2:  # Up
            for i in range(stride):
                row[i] = (row[i] + prev[i]) & 0xFF
        elif ftype == 3:  # Average
            for i in range(stride):
                left = row[i - bpp] if i >= bpp else 0
                row[i] = (row[i] + ((left + prev[i]) >> 1)) & 0xFF
        elif ftype == 4:  # Paeth
            for i in range(stride):
                a = row[i - bpp] if i >= bpp else 0
                b = prev[i]
                c = prev[i - bpp] if i >= bpp else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pred = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                row[i] = (row[i] + pred) & 0xFF
        elif ftype != 0:
            raise ValueError(f"unknown PNG filter type {ftype}")
        out[y * stride:(y + 1) * stride] = row
        prev = row
    return bytes(out)


def read_png(path):
    """Returns (width, height, pixels, palette).

    palette is None: pixels is a list of 0xRRGGBB integers.
    palette is a list of 0xRRGGBB: pixels is a bytes object of indices.
    """
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != PNG_SIGNATURE:
        raise ValueError("not a PNG file")

    pos = 8
    ihdr = None
    plte = None
    trns = None
    idat = bytearray()
    while pos < len(data):
        length, ctype = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            ihdr = struct.unpack(">IIBBBBB", body)
        elif ctype == b"PLTE":
            plte = body
        elif ctype == b"tRNS":
            trns = body
        elif ctype == b"IDAT":
            idat += body
        elif ctype == b"IEND":
            break
    if ihdr is None:
        raise ValueError("PNG has no IHDR chunk")

    width, height, depth, ctype, _, _, interlace = ihdr
    if depth != 8:
        raise ValueError(f"bit depth {depth} is not supported (8 only)")
    if interlace != 0:
        raise ValueError("interlaced PNG is not supported")
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}.get(ctype)
    if channels is None:
        raise ValueError(f"PNG colour type {ctype} is not supported")

    raw = _unfilter(zlib.decompress(bytes(idat)), width, height, channels)

    if ctype == 3:  # palette
        if plte is None:
            raise ValueError("palette PNG without PLTE chunk")
        palette = []
        for i in range(len(plte) // 3):
            r, g, b = plte[3 * i:3 * i + 3]
            a = trns[i] if (trns is not None and i < len(trns)) else 255
            palette.append(((r * a // 255) << 16) | ((g * a // 255) << 8) | (b * a // 255))
        return width, height, raw, palette

    if ctype == 0:  # grey
        pixels = [(v << 16) | (v << 8) | v for v in raw]
    elif ctype == 4:  # grey + alpha
        pixels = [((v * a // 255) * 0x010101) for v, a in zip(raw[0::2], raw[1::2])]
    elif ctype == 2:  # RGB
        pixels = [(r << 16) | (g << 8) | b for r, g, b in zip(raw[0::3], raw[1::3], raw[2::3])]
    else:  # RGBA
        pixels = [((r * a // 255) << 16) | ((g * a // 255) << 8) | (b * a // 255)
                  for r, g, b, a in zip(raw[0::4], raw[1::4], raw[2::4], raw[3::4])]
    return width, height, pixels, None


# --- Colour reduction --------------------------------------------------------

class _Box:
    """A set of colours [(rgb, count), ...] that will share one palette entry."""

    def __init__(self, colors):
        self.colors = colors
        self.count = sum(n for _, n in colors)
        self.axis = 0
        self.spread = 0
        for shift in (16, 8, 0):
            values = [(c >> shift) & 0xFF for c, _ in colors]
            spread = max(values) - min(values)
            if spread > self.spread:
                self.spread = spread
                self.axis = shift

    def score(self):
        # Prefer splitting boxes that are both wide and well populated.
        return self.spread * (self.count ** 0.5)

    def split(self):
        shift = self.axis
        colors = sorted(self.colors, key=lambda cn: (cn[0] >> shift) & 0xFF)
        half = self.count / 2
        running = 0
        cut = 1
        for i, (_, n) in enumerate(colors):
            running += n
            if running >= half:
                cut = i + 1
                break
        cut = max(1, min(cut, len(colors) - 1))
        return _Box(colors[:cut]), _Box(colors[cut:])

    def mean(self):
        r = sum(((c >> 16) & 0xFF) * n for c, n in self.colors)
        g = sum(((c >> 8) & 0xFF) * n for c, n in self.colors)
        b = sum((c & 0xFF) * n for c, n in self.colors)
        half = self.count // 2
        return (((r + half) // self.count) << 16) | (((g + half) // self.count) << 8) | \
            ((b + half) // self.count)


def quantize(pixels):
    """Median cut. Returns (indices as bytes, palette as list of 0xRRGGBB)."""
    histogram = Counter(pixels)
    if len(histogram) <= MAX_COLORS:
        palette = sorted(histogram)
        lookup = {c: i for i, c in enumerate(palette)}
        return bytes(lookup[p] for p in pixels), palette

    boxes = [_Box(list(histogram.items()))]
    while len(boxes) < MAX_COLORS:
        candidates = [b for b in boxes if len(b.colors) > 1 and b.spread > 0]
        if not candidates:
            break
        victim = max(candidates, key=_Box.score)
        boxes.remove(victim)
        boxes.extend(victim.split())

    palette = []
    lookup = {}
    for i, box in enumerate(boxes):
        palette.append(box.mean())
        for c, _ in box.colors:
            lookup[c] = i
    return bytes(lookup[p] for p in pixels), palette


def to_rgb565(pixels):
    out = bytearray()
    for p in pixels:
        v = ((p >> 8) & 0xF800) | ((p >> 5) & 0x07E0) | ((p >> 3) & 0x001F)
        out += struct.pack("<H", v)
    return bytes(out)


# --- Output ------------------------------------------------------------------

def _c_array(values, fmt, per_line):
    lines = []
    for i in range(0, len(values), per_line):
        lines.append("    " + ", ".join(fmt % v for v in values[i:i + per_line]) + ",")
    return "\n".join(lines)


def write_c(path, name, section, source, width, height, fmt, pixel_bytes, palette):
    with open(path, "w", encoding="ascii", newline="\n") as f:
        f.write(f"/* Generated by tools/img2c.py from {source}. Do not edit. */\n")
        f.write('#include "lib/gfx.h"\n\n')
        # Placement only matters on the MCU; other compilers get a plain array.
        f.write("#if defined(__GNUC__) && defined(__arm__)\n")
        f.write(f'#define IMAGE_PLACEMENT __attribute__((section("{section}"), aligned(32)))\n')
        f.write("#else\n#define IMAGE_PLACEMENT\n#endif\n\n")
        attr = "IMAGE_PLACEMENT"
        if fmt == "l8":
            f.write(f"static const uint32_t s_palette[{len(palette)}] = {{\n")
            f.write(_c_array(palette, "0x%06Xu", 8))
            f.write("\n};\n\n")
            f.write(f"static const uint8_t s_pixels[{len(pixel_bytes)}] {attr} = {{\n")
            f.write(_c_array(pixel_bytes, "%d", 24))
            f.write("\n};\n\n")
        else:
            words = struct.unpack(f"<{len(pixel_bytes) // 2}H", pixel_bytes)
            f.write(f"static const uint16_t s_pixels[{len(words)}] {attr} = {{\n")
            f.write(_c_array(words, "0x%04X", 12))
            f.write("\n};\n\n")
        f.write(f"const gfx_image_t {name} = {{\n")
        f.write(f"    .format        = {'DISPLAY_PIXFMT_L8' if fmt == 'l8' else 'DISPLAY_PIXFMT_RGB565'},\n")
        f.write(f"    .width         = {width},\n")
        f.write(f"    .height        = {height},\n")
        f.write("    .pixels        = s_pixels,\n")
        if fmt == "l8":
            f.write("    .palette       = s_palette,\n")
            f.write(f"    .palette_count = {len(palette)},\n")
        else:
            f.write("    .palette       = 0,\n")
            f.write("    .palette_count = 0,\n")
        f.write("};\n")


def write_binary(path, fmt, pixel_bytes, palette):
    with open(path, "wb") as f:
        if fmt == "l8":
            padded = list(palette) + [0] * (MAX_COLORS - len(palette))
            f.write(struct.pack(f"<{MAX_COLORS}I", *padded))
        f.write(pixel_bytes)


def main():
    parser = argparse.ArgumentParser(description="Convert a PNG to an L8 or RGB565 display image.")
    parser.add_argument("input", help="input PNG file")
    parser.add_argument("-o", "--output", help="C source file to write")
    parser.add_argument("--binary", help="raw binary file to write")
    parser.add_argument("--format", choices=("l8", "rgb565"), default="l8")
    parser.add_argument("--name", default="g_image", help="name of the gfx_image_t object")
    parser.add_argument("--section", default=".bg_image", help="linker section of the pixel array")
    args = parser.parse_args()
    if not args.output and not args.binary:
        parser.error("nothing to do: give -o and/or --binary")

    try:
        width, height, pixels, palette = read_png(args.input)
    except (OSError, ValueError, zlib.error) as exc:
        sys.exit(f"img2c: {args.input}: {exc}")

    if args.format == "l8":
        if palette is None:
            pixel_bytes, palette = quantize(pixels)
        else:
            pixel_bytes = pixels
    else:
        if palette is not None:
            pixels = [palette[i] for i in pixels]
            palette = None
        pixel_bytes = to_rgb565(pixels)

    source = args.input.replace("\\", "/").split("/")[-1]
    if args.output:
        write_c(args.output, args.name, args.section, source, width, height, args.format,
                pixel_bytes, palette)
    if args.binary:
        write_binary(args.binary, args.format, pixel_bytes, palette)

    colors = f", {len(palette)} colours" if palette is not None else ""
    print(f"img2c: {source}: {width}x{height} {args.format}{colors}, {len(pixel_bytes)} bytes")


if __name__ == "__main__":
    main()
