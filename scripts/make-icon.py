#!/usr/bin/env python3
# Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
"""Generates the VIER app icon (PNG + multi-size ICO).

Design: dark rounded square, a teal play triangle fused with a film strip,
and an amber timeline bar with a playhead. Run from the repo root:

    py scripts/make-icon.py      (Windows)
    python3 scripts/make-icon.py (any platform with Pillow)
"""
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
ASSETS = ROOT / "assets"
SIZE = 1024


def rounded_rect(draw, box, radius, fill):
    draw.rounded_rectangle(box, radius=radius, fill=fill)


def build(size=SIZE):
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    s = size / 1024.0
    def sc(v):
        return int(round(v * s))

    # Background: dark rounded square with a subtle vertical gradient.
    bg = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    grad = ImageDraw.Draw(bg)
    for y in range(size):
        t = y / max(1, size - 1)
        r = int(30 + 12 * t)
        g = int(32 + 14 * t)
        b = int(40 + 18 * t)
        grad.line([(0, y), (size, y)], fill=(r, g, b, 255))
    mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(mask).rounded_rectangle([sc(48), sc(48), size - sc(48), size - sc(48)], radius=sc(180), fill=255)
    img.paste(bg, (0, 0), mask)

    # Film strip band across the lower half.
    strip = [sc(150), sc(560), size - sc(150), sc(840)]
    rounded_rect(d, strip, sc(48), (18, 20, 26, 255))
    for i in range(6):
        x = sc(190) + i * sc(115)
        rounded_rect(d, [x, sc(600), x + sc(60), sc(660)], sc(14), (90, 98, 112, 255))
        rounded_rect(d, [x, sc(740), x + sc(60), sc(800)], sc(14), (90, 98, 112, 255))

    # Amber timeline bar + playhead.
    rounded_rect(d, [sc(210), sc(690), size - sc(210), sc(716)], sc(13), (232, 168, 64, 255))
    rounded_rect(d, [sc(560), sc(646), sc(588), sc(760)], sc(10), (255, 214, 130, 255))
    d.polygon([(sc(548), sc(618)), (sc(600), sc(618)), (sc(574), sc(648))], fill=(255, 214, 130, 255))

    # Teal play triangle, rounded by drawing a polygon with a soft outline.
    tri = [(sc(360), sc(210)), (sc(360), sc(510)), (sc(610), sc(360))]
    d.polygon(tri, fill=(64, 196, 190, 255))
    d.line(tri + [tri[0]], fill=(64, 196, 190, 255), width=sc(46), joint="curve")
    return img


def main():
    ASSETS.mkdir(parents=True, exist_ok=True)
    icon = build()
    png = ASSETS / "vier-icon.png"
    icon.save(png)
    ico = ASSETS / "vier.ico"
    icon.save(ico, sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
    print(f"wrote {png} and {ico}")


if __name__ == "__main__":
    main()
