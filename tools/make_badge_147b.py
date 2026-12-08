#!/usr/bin/env python3
"""Turn a picture into a Badge Mode file (.ddb) for the Waveshare ESP32-S3-LCD-1.47B.

The firmware draws a 240 x 320 screen and the glass shows its middle 172 columns, so the badge is
a 240 x 320 file whose visible part is the 172 x 320 strip in the middle. The picture is fitted
inside that strip; the rest of the strip is filled with a darkened, blurred copy of the same
picture (use --plain for a solid black background instead).
Also writes a preview PNG of what the glass will show.

Usage:   python make_badge_147b.py picture.png [out.ddb] [--plain]
Needs Pillow (pip install pillow).
"""
import struct
import sys
from pathlib import Path

from PIL import Image, ImageEnhance, ImageFilter, ImageOps

W, H = 240, 320   # UI size the firmware draws (SCREEN_WIDTH x SCREEN_HEIGHT)
VISIBLE = 172     # columns the glass shows (LCD_147B_PANEL_W)


def build(path, plain=False):
    left = (W - VISIBLE) // 2
    with Image.open(path) as im:
        im = ImageOps.exif_transpose(im).convert("RGBA")
        flat = Image.new("RGBA", im.size, (0, 0, 0, 255))
        flat.alpha_composite(im)
        if plain:
            strip = Image.new("RGB", (VISIBLE, H), (0, 0, 0))
        else:
            strip = ImageOps.fit(flat.convert("RGB"), (VISIBLE, H), Image.Resampling.LANCZOS)
            strip = strip.filter(ImageFilter.GaussianBlur(14))
            strip = ImageEnhance.Brightness(strip).enhance(0.45)
        art = im.copy()
        art.thumbnail((VISIBLE, VISIBLE), Image.Resampling.LANCZOS)
        strip = strip.convert("RGBA")
        strip.alpha_composite(art, ((VISIBLE - art.width) // 2, (H - art.height) // 2))
    strip = strip.convert("RGB")
    canvas = Image.new("RGB", (W, H), (0, 0, 0))
    canvas.paste(strip, (left, 0))
    data = bytearray(b"DDB1" + struct.pack("<HH", W, H))
    raw = canvas.tobytes()
    for i in range(0, len(raw), 3):
        r, g, b = raw[i], raw[i + 1], raw[i + 2]
        data += struct.pack(">H", ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3))
    return bytes(data), strip


def main(argv):
    plain = "--plain" in argv
    args = [a for a in argv[1:] if a != "--plain"]
    if len(args) not in (1, 2):
        print(__doc__)
        return 2
    src = Path(args[0])
    out = Path(args[1]) if len(args) == 2 else src.with_suffix(".ddb")
    data, glass = build(src, plain)
    assert len(data) == 8 + W * H * 2
    out.write_bytes(data)
    preview = out.with_name(out.stem + "-preview.png")
    glass.save(preview)
    print("Wrote %s (%d bytes) and %s" % (out, len(data), preview))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
