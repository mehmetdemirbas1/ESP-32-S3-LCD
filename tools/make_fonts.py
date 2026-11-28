#!/usr/bin/env python3
"""Generates the LVGL fonts of the UI (src/lib/core/ui_core/fonts/*.c).

Only the glyphs the UI needs are included, to keep Flash use low:

  ui_font_small   14 px  ASCII + Turkish letters + degree sign
  ui_font_text    22 px  ASCII + Turkish letters + degree sign
  ui_font_digits  48 px  digits,  - . :  and N R (gear)
  ui_font_value   26 px  digits and what values need:  space % , - . : C degree
  ui_font_big     96 px  digits and  - .  (speed, engine speed)

Source: Montserrat Medium from the LVGL submodule (SIL Open Font License).
Needs Node.js; npx asks before downloading the converter (lv_font_conv)
the first time.

  python tools/make_fonts.py

The generated files are committed: run this only when a size or a glyph
range changes.
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TTF = os.path.join(ROOT, "src", "lib", "lvgl", "scripts", "generators", "built_in_font",
                   "Montserrat-Medium.ttf")
OUT_DIR = os.path.join(ROOT, "src", "lib", "core", "ui_core", "fonts")

# ASCII, degree sign, then the Turkish letters outside ASCII: C-cedilla, O/U-umlaut,
# G-breve, dotted I / dotless i, S-cedilla (upper and lower case).
TEXT_RANGE = ("0x20-0x7E,0xB0,0xC7,0xD6,0xDC,0xE7,0xF6,0xFC,"
              "0x11E,0x11F,0x130,0x131,0x15E,0x15F")
DIGIT_RANGE = "0x20,0x2D,0x2E,0x30-0x3A,0x4E,0x52"
VALUE_RANGE = "0x20,0x25,0x2C-0x2E,0x30-0x3A,0x43,0xB0"
BIG_RANGE = "0x20,0x2D,0x2E,0x30-0x39"

FONTS = (
    # name, size in px, bits per pixel, glyph range
    ("ui_font_small", 14, 4, TEXT_RANGE),
    ("ui_font_text", 22, 4, TEXT_RANGE),
    ("ui_font_digits", 48, 4, DIGIT_RANGE),
    ("ui_font_value", 26, 4, VALUE_RANGE),
    ("ui_font_big", 96, 4, BIG_RANGE),
)


def main():
    if not os.path.isfile(TTF):
        sys.exit(f"font source not found: {TTF}\n(run: git submodule update --init)")
    os.makedirs(OUT_DIR, exist_ok=True)
    for name, size, bpp, glyphs in FONTS:
        out = os.path.join(OUT_DIR, name + ".c")
        cmd = ["npx", "lv_font_conv", "--font", TTF, "--size", str(size),
               "--bpp", str(bpp), "--range", glyphs, "--format", "lvgl", "--no-compress",
               "--lv-font-name", name, "-o", out]
        print(f"{name}: {size} px, {bpp} bpp")
        # shell=True: npx is a .cmd wrapper on Windows.
        result = subprocess.run(subprocess.list2cmdline(cmd), shell=True)
        if result.returncode != 0:
            sys.exit(f"lv_font_conv failed for {name}")
        print(f"  {os.path.getsize(out) // 1024} KB of C source")


if __name__ == "__main__":
    main()
