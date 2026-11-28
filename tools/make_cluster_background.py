#!/usr/bin/env python3
"""Draws the instrument cluster's background layer and describes its layout.

    python tools/make_cluster_background.py

Writes
  src/app/assets/background.png       1024x600 palette PNG (LTDC layer 1, Flash)
  src/app/assets/cluster_layout.h     palette slots and positions for the C code

The background holds everything that does not move, plus the parts that
change only colour. Those get palette entries of their own, and the
cluster screen animates them by rewriting palette entries at run time
(no RAM framebuffer needed, doc/display_layers.md):

  speed / rpm arcs   one palette entry per arc segment (fill = segment colour)
  warning lamps      two entries per lamp (core, anti-aliased edge)
  open door          two entries (drawn black = invisible when closed)

Numbers that change (speed digits, trip computer, clock, ...) are drawn by
LVGL in the RAM window (APP_UI_WINDOW_*); this script only leaves room for
them and writes their positions into cluster_layout.h.

Glyphs are rasterised by lv_font_conv (Node.js / npx, as tools/make_fonts.py):
text from Montserrat Medium (LVGL submodule, SIL OFL), lamp symbols from
Material Design Icons (@mdi/font, Apache 2.0, downloaded with npm into
build/font_cache on first use). Python 3 standard library only. Run it
again after changing the layout below; both outputs are committed.
"""
import json
import math
import os
import re
import struct
import subprocess
import sys
import tarfile
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import img2c  # noqa: E402  (median cut quantiser)

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEXT_TTF = os.path.join(ROOT, "src", "lib", "lvgl", "scripts", "generators", "built_in_font",
                        "Montserrat-Medium.ttf")
CACHE = os.path.join(ROOT, "build", "font_cache")
MDI_VERSION = "7.4.47"
OUT_PNG = os.path.join(ROOT, "src", "app", "assets", "background.png")
OUT_H = os.path.join(ROOT, "src", "app", "assets", "cluster_layout.h")

W, H = 1024, 600

# --- Layout (screen coordinates) ----------------------------------------------

# RAM window drawn by LVGL: everything below the car's roof.
WINDOW = (0, 216, 1024, 384)

# Angles: degrees clockwise from 12 o'clock.
SPEED = dict(cx=350, cy=360, r=300, width=10, a0=-135.0, a1=12.0, vmax=240, segs=60,
             major=20, minor=10, label_r=238, label=lambda v: str(v))
RPM = dict(cx=674, cy=360, r=300, width=10, a0=135.0, a1=-12.0, vmax=8000, segs=40,
           major=1000, minor=500, label_r=238, label=lambda v: str(v // 1000), redline=6500)

ICON_Y = 26
ICON_SIZE = 30
ICON_STEP = 46

# name, MDI code point, colour when lit
ICONS = (
    ("TURN_LEFT", 0xF0731, (40, 220, 70)),
    ("LOW_BEAM", 0xF0C4A, (40, 220, 70)),
    ("HIGH_BEAM", 0xF0C4C, (50, 120, 255)),
    ("FOG", 0xF0C4B, (40, 220, 70)),
    ("CRUISE", 0xF0D60, (40, 220, 70)),
    ("SEATBELT", 0xF0CC5, (235, 35, 30)),
    ("ABS", 0xF0C47, (255, 176, 0)),
    ("BRAKE", 0xF0D5F, (235, 35, 30)),
    ("AIRBAG", 0xF0BE9, (235, 35, 30)),
    ("ENGINE", 0xF01FB, (255, 176, 0)),
    ("GLOW_PLUG", 0xF1AAF, (255, 176, 0)),
    ("BATTERY", 0xF010C, (235, 35, 30)),
    ("OIL", 0xF03C7, (235, 35, 30)),
    ("TURN_RIGHT", 0xF0734, (40, 220, 70)),
)
MDI_FUEL = 0xF07CA
MDI_COOLANT = 0xF03C8

FUEL_GAUGE = dict(cx=55, cy=555, r=38, red_from=0.0, red_to=0.2)
COOLANT_GAUGE = dict(cx=969, cy=555, r=38, red_from=0.8, red_to=1.0, vmin=50, vmax=130)

CAR_X = 512  # top view, front at the top

# Positions of the values LVGL draws (screen coordinates; the C code subtracts the window origin).
VALUES = dict(
    SPEED=(265, 276), RPM=(759, 276),
    DOOR_TEXT=(512, 308),
    INST=(292, 378), AVG=(292, 418),          # right edge of the number, centre y
    RANGE=(400, 404), OIL=(467, 404), BATTERY=(560, 404),
    ODO=(794, 366), TRIP_A=(794, 396), TRIP_B=(794, 426),   # right edge
    GEAR=(512, 512),
    CLOCK=(245, 568), OUTSIDE=(706, 568),     # outside: left edge
    FUEL_TEXT=(55, 586), COOLANT_TEXT=(969, 586),
)

# --- Palette slots ---------------------------------------------------------------

STATIC_COLORS = 124
PAL_SPEED = 124
PAL_RPM = PAL_SPEED + SPEED["segs"]          # 184
PAL_ICONS = PAL_RPM + RPM["segs"]            # 224, two per lamp
PAL_DOOR = PAL_ICONS + 2 * len(ICONS)        # 252, two
assert PAL_DOOR + 2 <= 256

ARC_OFF = (62, 62, 68)
ARC_ON = (235, 38, 24)
ARC_REDLINE_OFF = (110, 18, 14)
ARC_RIM = (40, 40, 44)
ICON_OFF = (48, 48, 54)
DOOR_ON = (255, 190, 0)
EDGE = 0.45  # brightness of a lamp's anti-aliased edge relative to its core

WHITE = (240, 240, 244)
LABEL = (160, 160, 168)
LINE = (85, 85, 92)
TICK_MINOR = (150, 150, 158)


# --- Fonts ----------------------------------------------------------------------

class Font:
    """Glyphs rasterised by lv_font_conv at 8 bits per pixel."""

    def __init__(self, ttf, size, codepoints):
        os.makedirs(CACHE, exist_ok=True)
        tag = "%s_%d_%x" % (os.path.splitext(os.path.basename(ttf))[0], size,
                            zlib.crc32(",".join("%x" % c for c in sorted(codepoints)).encode()))
        out = os.path.join(CACHE, tag + ".c")
        if not os.path.isfile(out):
            rng = ",".join("0x%X" % c for c in sorted(codepoints))
            cmd = ["npx", "--yes", "lv_font_conv", "--font", ttf, "--size", str(size), "--bpp", "8",
                   "--range", rng, "--format", "lvgl", "--no-compress", "--lv-font-name", "f",
                   "-o", out]
            if subprocess.run(subprocess.list2cmdline(cmd), shell=True).returncode != 0:
                sys.exit("lv_font_conv failed")
        self.glyphs = self._parse(open(out, encoding="utf-8").read())

    @staticmethod
    def _parse(src):
        start = src.index("glyph_bitmap[] = {")
        body = src[start:src.index("};", start)]
        codes = [int(m, 16) for m in re.findall(r"/\* U\+([0-9A-F]+)", body)]
        data = bytes(int(v, 16) for v in re.findall(r"0x([0-9a-f]+)", re.sub(r"/\*.*?\*/", "", body)))
        dsc = re.findall(r"\{\.bitmap_index = (\d+), \.adv_w = (\d+), \.box_w = (\d+), "
                         r"\.box_h = (\d+), \.ofs_x = (-?\d+), \.ofs_y = (-?\d+)\}", src)[1:]
        glyphs = {}
        for code, (bi, adv, bw, bh, ox, oy) in zip(codes, dsc):
            bi, bw, bh = int(bi), int(bw), int(bh)
            glyphs[code] = dict(adv=int(adv) / 16.0, w=bw, h=bh, ox=int(ox), oy=int(oy),
                                bmp=data[bi:bi + bw * bh])
        return glyphs

    def width(self, text):
        return sum(self.glyphs[ord(c)]["adv"] for c in text)

    def cap(self, text):
        """Height of the inked part above the baseline (for vertical centring)."""
        return max(g["oy"] + g["h"] for g in (self.glyphs[ord(c)] for c in text))


def mdi_ttf():
    ttf = os.path.join(CACHE, "materialdesignicons-webfont.ttf")
    if os.path.isfile(ttf):
        return ttf
    os.makedirs(CACHE, exist_ok=True)
    pkg = "@mdi/font@" + MDI_VERSION
    if subprocess.run("npm pack " + pkg, shell=True, cwd=CACHE).returncode != 0:
        sys.exit("npm pack %s failed" % pkg)
    with tarfile.open(os.path.join(CACHE, "mdi-font-%s.tgz" % MDI_VERSION)) as tar:
        member = tar.getmember("package/fonts/materialdesignicons-webfont.ttf")
        with open(ttf, "wb") as f:
            f.write(tar.extractfile(member).read())
    return ttf


# --- Canvas -----------------------------------------------------------------------

def clamp01(v):
    return 0.0 if v < 0.0 else 1.0 if v > 1.0 else v


class Canvas:
    def __init__(self):
        self.r = [0] * (W * H)
        self.g = [0] * (W * H)
        self.b = [0] * (W * H)
        self.anim = bytearray(W * H)  # palette slot, 0 = static pixel

    def blend(self, x, y, color, a):
        if a <= 0.0 or not (0 <= x < W and 0 <= y < H):
            return
        i = y * W + x
        if a >= 1.0:
            self.r[i], self.g[i], self.b[i] = color
        else:
            self.r[i] += int((color[0] - self.r[i]) * a)
            self.g[i] += int((color[1] - self.g[i]) * a)
            self.b[i] += int((color[2] - self.b[i]) * a)

    def mark(self, x, y, slot):
        if 0 <= x < W and 0 <= y < H:
            self.anim[y * W + x] = slot

    # Coverage functions get the pixel centre; they return 0..1.
    def paint(self, box, coverage, color=None, slot_of=None):
        x0, y0, x1, y1 = (int(math.floor(box[0])) - 1, int(math.floor(box[1])) - 1,
                          int(math.ceil(box[2])) + 1, int(math.ceil(box[3])) + 1)
        for y in range(max(0, y0), min(H, y1)):
            for x in range(max(0, x0), min(W, x1)):
                c = coverage(x + 0.5, y + 0.5)
                if c <= 0.0:
                    continue
                if slot_of is not None:
                    slot_of(x, y, c)
                else:
                    self.blend(x, y, color, c)


def seg_dist(px, py, ax, ay, bx, by):
    vx, vy = bx - ax, by - ay
    t = ((px - ax) * vx + (py - ay) * vy) / (vx * vx + vy * vy or 1.0)
    t = clamp01(t)
    return math.hypot(px - ax - vx * t, py - ay - vy * t)


def line(cv, ax, ay, bx, by, width, color):
    hw = width / 2.0
    cv.paint((min(ax, bx) - hw, min(ay, by) - hw, max(ax, bx) + hw, max(ay, by) + hw),
             lambda x, y: clamp01(hw + 0.5 - seg_dist(x, y, ax, ay, bx, by)), color)


def polar(cx, cy, r, deg):
    a = math.radians(deg)
    return cx + r * math.sin(a), cy - r * math.cos(a)


def angle_of(cx, cy, x, y):
    return math.degrees(math.atan2(x - cx, cy - y))


def rrect_sdf(x, y, x0, y0, x1, y1, rad):
    cx, cy = (x0 + x1) / 2.0, (y0 + y1) / 2.0
    qx = abs(x - cx) - ((x1 - x0) / 2.0 - rad)
    qy = abs(y - cy) - ((y1 - y0) / 2.0 - rad)
    return math.hypot(max(qx, 0.0), max(qy, 0.0)) + min(max(qx, qy), 0.0) - rad


def fill_rrect(cv, x0, y0, x1, y1, rad, color):
    cv.paint((x0, y0, x1, y1), lambda x, y: clamp01(0.5 - rrect_sdf(x, y, x0, y0, x1, y1, rad)), color)


def stroke_rrect(cv, x0, y0, x1, y1, rad, width, color):
    cv.paint((x0 - width, y0 - width, x1 + width, y1 + width),
             lambda x, y: clamp01(width / 2.0 + 0.5 - abs(rrect_sdf(x, y, x0, y0, x1, y1, rad))), color)


def fill_poly(cv, pts, color):
    def inside(x, y):
        c = False
        j = len(pts) - 1
        for i in range(len(pts)):
            (xi, yi), (xj, yj) = pts[i], pts[j]
            if (yi > y) != (yj > y) and x < (xj - xi) * (y - yi) / (yj - yi) + xi:
                c = not c
            j = i
        return c

    def cover(x, y):
        n = 0
        for sy in (-0.375, -0.125, 0.125, 0.375):
            for sx in (-0.375, -0.125, 0.125, 0.375):
                n += inside(x + sx, y + sy)
        return n / 16.0

    xs = [p[0] for p in pts]
    ys = [p[1] for p in pts]
    cv.paint((min(xs), min(ys), max(xs), max(ys)), cover, color)


def arc_stroke(cv, cx, cy, r, width, a0, a1, color):
    lo, hi = min(a0, a1), max(a0, a1)

    def cover(x, y):
        a = angle_of(cx, cy, x, y)
        if a < lo or a > hi:
            return 0.0
        return clamp01(width / 2.0 + 0.5 - abs(math.hypot(x - cx, y - cy) - r))

    cv.paint((cx - r - width, cy - r - width, cx + r + width, cy + r + width), cover, color)


def glyph_mask(font, text, x, y, anchor="center"):
    """Yields (px, py, coverage) of `text`; y is the visual centre of the capitals/digits."""
    width = font.width(text)
    pen = x - width / 2.0 if anchor == "center" else x - width if anchor == "right" else x
    base = y + font.cap(text) / 2.0
    for ch in text:
        g = font.glyphs[ord(ch)]
        gx = int(round(pen)) + g["ox"]
        gy = int(round(base)) - g["oy"] - g["h"]
        for j in range(g["h"]):
            row = g["bmp"][j * g["w"]:(j + 1) * g["w"]]
            for i, v in enumerate(row):
                if v:
                    yield gx + i, gy + j, v / 255.0
        pen += g["adv"]


def text(cv, font, s, x, y, color, anchor="center"):
    for px, py, c in glyph_mask(font, s, x, y, anchor):
        cv.blend(px, py, color, c)


# --- Drawing ----------------------------------------------------------------------

def draw_dial(cv, d, slot0, font):
    cx, cy, r, w, a0, a1 = d["cx"], d["cy"], d["r"], d["width"], d["a0"], d["a1"]
    segs = d["segs"]

    def to_angle(v):
        return a0 + (a1 - a0) * v / d["vmax"]

    # Arc: one palette slot per segment; the soft radial edge is a static rim.
    def slot_of(x, y, c):
        t = (angle_of(cx, cy, x, y) - a0) / (a1 - a0)
        if t < 0.0 or t > 1.0:
            return
        if c >= 0.5:
            cv.mark(x, y, slot0 + min(int(t * segs), segs - 1))
        else:
            cv.blend(x, y, ARC_RIM, c * 2.0)

    cv.paint((cx - r - w, cy - r - w, cx + r + w, cy + r + w),
             lambda x, y: clamp01(w / 2.0 + 0.5 - abs(math.hypot(x - cx, y - cy) - r)), slot_of=slot_of)

    if "redline" in d:
        arc_stroke(cv, cx, cy, r + w / 2.0 + 5, 3, to_angle(d["redline"]), to_angle(d["vmax"]),
                   (200, 30, 26))

    outer = r - w / 2.0 - 7
    for v in range(0, d["vmax"] + 1, d["minor"]):
        major = v % d["major"] == 0
        a = to_angle(v)
        p0 = polar(cx, cy, outer, a)
        p1 = polar(cx, cy, outer - (20 if major else 10), a)
        line(cv, p0[0], p0[1], p1[0], p1[1], 3.5 if major else 2.0, WHITE if major else TICK_MINOR)
        if major:
            lx, ly = polar(cx, cy, d["label_r"], a)
            text(cv, font, d["label"](v), lx, ly, WHITE)


def draw_icons(cv, font):
    x0 = W / 2.0 - (len(ICONS) - 1) / 2.0 * ICON_STEP
    for k, (_, code, _) in enumerate(ICONS):
        for px, py, c in glyph_mask(font, chr(code), x0 + k * ICON_STEP, ICON_Y):
            if c >= 0.5:
                cv.mark(px, py, PAL_ICONS + 2 * k)
            elif c >= 0.12:
                cv.mark(px, py, PAL_ICONS + 2 * k + 1)


def draw_car(cv):
    x = CAR_X
    fill_rrect(cv, x - 48, 78, x + 48, 284, 30, (150, 152, 160))
    stroke_rrect(cv, x - 48, 78, x + 48, 284, 30, 1.5, (205, 207, 214))
    fill_poly(cv, [(x - 38, 126), (x + 38, 126), (x + 31, 160), (x - 31, 160)], (34, 42, 56))
    fill_rrect(cv, x - 30, 160, x + 30, 222, 6, (122, 124, 132))
    fill_poly(cv, [(x - 30, 222), (x + 30, 222), (x + 36, 246), (x - 36, 246)], (34, 42, 56))
    for sx in (-1, 1):
        fill_rrect(cv, x + sx * 31 - 11, 84, x + sx * 31 + 11, 93, 3, (232, 230, 200))
        fill_rrect(cv, x + sx * 31 - 11, 270, x + sx * 31 + 11, 277, 3, (205, 32, 28))
        fill_rrect(cv, x + sx * 55 - 8, 136, x + sx * 55 + 8, 145, 4, (130, 132, 140))
        for y in (162, 206, 246):
            line(cv, x + sx * 48, y, x + sx * 40, y, 1.5, (95, 97, 104))

    # Front left door, swung open: palette slot (black when closed).
    # Starts a little outside the body so the closed state leaves no mark on its outline.
    sin50, cos50 = math.sin(math.radians(50)), math.cos(math.radians(50))
    hx, hy = x - 48 - 7 * sin50, 162 + 7 * cos50
    ex, ey = hx - 40 * sin50, hy + 40 * cos50

    def door_slot(px, py, c):
        if c >= 0.5:
            cv.mark(px, py, PAL_DOOR)
        elif c >= 0.12:
            cv.mark(px, py, PAL_DOOR + 1)

    cv.paint((ex - 6, hy - 6, hx + 6, ey + 6),
             lambda px, py: clamp01(3.5 + 0.5 - seg_dist(px, py, hx, hy, ex, ey)), slot_of=door_slot)


def draw_panel(cv, f_label, f_small):
    for y in (348, 446):
        line(cv, 185, y, 592, y, 1.5, LINE)
    line(cv, 185, 398, 335, 398, 1.0, LINE)
    for xx in (340, 428, 506):
        line(cv, xx, 356, xx, 438, 1.5, LINE)
    line(cv, 606, 344, 606, 450, 1.5, (110, 110, 118))
    for y in (381, 411, 441):
        line(cv, 614, y, 796, y, 1.0, LINE)

    text(cv, f_label, "ANLIK", 192, 378, LABEL, "left")
    text(cv, f_label, "ORT.", 192, 418, LABEL, "left")
    text(cv, f_label, "MENZİL", 385, 366, LABEL)
    text(cv, f_label, "YAĞ", 467, 366, LABEL)
    text(cv, f_label, "AKÜ", 547, 366, LABEL)
    text(cv, f_label, "KM", 618, 366, LABEL, "left")
    text(cv, f_label, "TRIP A", 618, 396, LABEL, "left")
    text(cv, f_label, "TRIP B", 618, 426, LABEL, "left")

    stroke_rrect(cv, 470, 456, 554, 544, 10, 2.0, (225, 225, 230))
    text(cv, f_small, "VİTES", 512, 470, LABEL)
    text(cv, f_label, "DIŞ", 676, 568, LABEL, "left")


def draw_mini_gauge(cv, g, icon_font, icon):
    cx, cy, r = g["cx"], g["cy"], g["r"]
    arc_stroke(cv, cx, cy, r, 3, -60, 60, (150, 150, 158))
    arc_stroke(cv, cx, cy, r, 3.5, -60 + 120 * g["red_from"], -60 + 120 * g["red_to"], (215, 40, 30))
    for k in range(5):
        a = -60 + 30 * k
        p0 = polar(cx, cy, r - 2, a)
        p1 = polar(cx, cy, r - 9, a)
        line(cv, p0[0], p0[1], p1[0], p1[1], 2.0, (200, 200, 206))
    text(cv, icon_font, chr(icon), cx, cy + 13, (175, 175, 182))


# --- Output -----------------------------------------------------------------------

def palette_off():
    pal = {}
    for k in range(SPEED["segs"]):
        pal[PAL_SPEED + k] = ARC_OFF
    for k in range(RPM["segs"]):
        red = (k + 0.5) / RPM["segs"] * RPM["vmax"] >= RPM["redline"]
        pal[PAL_RPM + k] = ARC_REDLINE_OFF if red else ARC_OFF
    for k in range(len(ICONS)):
        pal[PAL_ICONS + 2 * k] = ICON_OFF
        pal[PAL_ICONS + 2 * k + 1] = tuple(int(v * EDGE) for v in ICON_OFF)
    pal[PAL_DOOR] = (0, 0, 0)
    pal[PAL_DOOR + 1] = (0, 0, 0)
    return pal


def write_png(path, indices, palette):
    raw = bytearray()
    for y in range(H):
        raw.append(0)
        raw += indices[y * W:(y + 1) * W]

    def chunk(ctype, body):
        return (struct.pack(">I", len(body)) + ctype + body +
                struct.pack(">I", zlib.crc32(ctype + body) & 0xFFFFFFFF))

    plte = b"".join(bytes(((c >> 16) & 255, (c >> 8) & 255, c & 255)) for c in palette)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 3, 0, 0, 0)))
        f.write(chunk(b"PLTE", plte))
        f.write(chunk(b"IDAT", zlib.compress(bytes(raw), 9)))
        f.write(chunk(b"IEND", b""))


def rgb(c):
    return "0x%02X%02X%02Xu" % c


def write_header(path):
    x0 = W / 2.0 - (len(ICONS) - 1) / 2.0 * ICON_STEP
    lines = [
        "/*",
        " * Instrument cluster layout. Generated by tools/make_cluster_background.py",
        " * together with background.png: change the script, not this file.",
        " *",
        " * Palette slots of the background layer that the cluster screen recolours",
        " * at run time, and screen positions of what LVGL draws in the UI window.",
        " */",
        "#ifndef APP_ASSETS_CLUSTER_LAYOUT_H",
        "#define APP_ASSETS_CLUSTER_LAYOUT_H",
        "",
        "/* UI window the layout was made for (must match APP_UI_WINDOW_* in app_config.h). */",
        "#define CLUSTER_WINDOW_X %d" % WINDOW[0],
        "#define CLUSTER_WINDOW_Y %d" % WINDOW[1],
        "#define CLUSTER_WINDOW_W %d" % WINDOW[2],
        "#define CLUSTER_WINDOW_H %d" % WINDOW[3],
        "",
        "/* Arc segments: segment k covers values [k, k + 1) * max / count. */",
        "#define CLUSTER_PAL_SPEED_FIRST %d" % PAL_SPEED,
        "#define CLUSTER_PAL_SPEED_COUNT %d" % SPEED["segs"],
        "#define CLUSTER_SPEED_MAX       %d" % SPEED["vmax"],
        "#define CLUSTER_PAL_RPM_FIRST   %d" % PAL_RPM,
        "#define CLUSTER_PAL_RPM_COUNT   %d" % RPM["segs"],
        "#define CLUSTER_RPM_MAX         %d" % RPM["vmax"],
        "#define CLUSTER_RPM_REDLINE     %d" % RPM["redline"],
        "#define CLUSTER_ARC_ON          %s" % rgb(ARC_ON),
        "#define CLUSTER_ARC_OFF         %s" % rgb(ARC_OFF),
        "#define CLUSTER_ARC_REDLINE_OFF %s" % rgb(ARC_REDLINE_OFF),
        "",
        "/* Warning lamps: slot FIRST + 2 * lamp = core, + 1 = anti-aliased edge. */",
        "#define CLUSTER_PAL_ICON_FIRST  %d" % PAL_ICONS,
        "#define CLUSTER_ICON_EDGE_PERCENT %d" % int(EDGE * 100),
        "#define CLUSTER_ICON_OFF        %s" % rgb(ICON_OFF),
        "typedef enum {",
    ]
    lines += ["    CLUSTER_ICON_%s," % name for name, _, _ in ICONS]
    lines += [
        "    CLUSTER_ICON_COUNT",
        "} cluster_icon_t;",
        "#define CLUSTER_ICON_COLORS { \\",
    ]
    lines += ["    %s, /* %s */ \\" % (rgb(col), name) for name, _, col in ICONS]
    lines += [
        "}",
        "",
        "/* Open door drawing: core, edge. Black (invisible) while the doors are closed. */",
        "#define CLUSTER_PAL_DOOR_FIRST  %d" % PAL_DOOR,
        "#define CLUSTER_DOOR_ON         %s" % rgb(DOOR_ON),
        "",
        "/* Mini gauges (needle pivot, radius; needle range -60 .. +60 degrees). */",
        "#define CLUSTER_FUEL_X          %d" % FUEL_GAUGE["cx"],
        "#define CLUSTER_FUEL_Y          %d" % FUEL_GAUGE["cy"],
        "#define CLUSTER_COOLANT_X       %d" % COOLANT_GAUGE["cx"],
        "#define CLUSTER_COOLANT_Y       %d" % COOLANT_GAUGE["cy"],
        "#define CLUSTER_MINI_GAUGE_R    %d" % FUEL_GAUGE["r"],
        "#define CLUSTER_COOLANT_MIN     %d" % COOLANT_GAUGE["vmin"],
        "#define CLUSTER_COOLANT_MAX     %d" % COOLANT_GAUGE["vmax"],
        "",
        "/* Values drawn by LVGL, screen coordinates (see the script for which edge). */",
    ]
    for name, (vx, vy) in VALUES.items():
        lines.append("#define CLUSTER_%s_X %d" % (name, vx))
        lines.append("#define CLUSTER_%s_Y %d" % (name, vy))
    lines += ["", "#endif /* APP_ASSETS_CLUSTER_LAYOUT_H */", ""]
    del x0
    with open(path, "w", encoding="ascii", newline="\n") as f:
        f.write("\n".join(lines))


def main():
    if not os.path.isfile(TEXT_TTF):
        sys.exit("font not found: %s (git submodule update --init)" % TEXT_TTF)
    labels = set(ord(c) for c in "0123456789ANLIKORT.MENZİLYAĞÜTRIPBVİTESDIŞkm/h×1000 d")
    f_tick = Font(TEXT_TTF, 22, set(ord(c) for c in "0123456789"))
    f_label = Font(TEXT_TTF, 15, labels)
    f_small = Font(TEXT_TTF, 13, labels)
    f_unit = Font(TEXT_TTF, 18, labels)
    mdi = mdi_ttf()
    f_icon = Font(mdi, ICON_SIZE, set(c for _, c, _ in ICONS))
    f_mini = Font(mdi, 18, {MDI_FUEL, MDI_COOLANT})

    cv = Canvas()
    print("dials ...")
    draw_dial(cv, SPEED, PAL_SPEED, f_tick)
    draw_dial(cv, RPM, PAL_RPM, f_tick)
    text(cv, f_unit, "km/h", VALUES["SPEED"][0], 330, LABEL)
    text(cv, f_unit, "×1000 d/d", VALUES["RPM"][0], 228, LABEL)
    print("lamps, car, panel ...")
    draw_icons(cv, f_icon)
    draw_car(cv)
    draw_panel(cv, f_label, f_small)
    draw_mini_gauge(cv, FUEL_GAUGE, f_mini, MDI_FUEL)
    draw_mini_gauge(cv, COOLANT_GAUGE, f_mini, MDI_COOLANT)

    print("palette ...")
    static_idx = [i for i in range(W * H) if cv.anim[i] == 0]
    colors = [(cv.r[i] << 16) | (cv.g[i] << 8) | cv.b[i] for i in static_idx]
    img2c.MAX_COLORS = STATIC_COLORS
    q, static_pal = img2c.quantize(colors)
    indices = bytearray(cv.anim)
    for i, v in zip(static_idx, q):
        indices[i] = v
    palette = list(static_pal) + [0] * (256 - len(static_pal))
    for slot, c in palette_off().items():
        palette[slot] = (c[0] << 16) | (c[1] << 8) | c[2]

    write_png(OUT_PNG, indices, palette)
    write_header(OUT_H)
    print("%s: %d static colours + %d animated slots" %
          (os.path.relpath(OUT_PNG, ROOT), len(static_pal), PAL_DOOR + 2 - PAL_SPEED))
    print(os.path.relpath(OUT_H, ROOT))


if __name__ == "__main__":
    main()
