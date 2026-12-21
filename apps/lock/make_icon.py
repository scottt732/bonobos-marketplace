#!/usr/bin/env python3
"""Draws icon.png: a combination lock's dial under its shackle. Needs Pillow: uv run --with pillow make_icon.py"""
import math
from pathlib import Path
from PIL import Image, ImageDraw

SIZE, SCALE = 112, 6
TOP, BOTTOM = (124, 134, 255), (72, 58, 196)


def up(*values):
    return [v * SCALE for v in values]


def main():
    side = SIZE * SCALE
    background = Image.new("RGBA", (side, side))
    for y in range(side):
        t = y / (side - 1)
        color = tuple(round(a + (b - a) * t) for a, b in zip(TOP, BOTTOM)) + (255,)
        ImageDraw.Draw(background).line([(0, y), (side, y)], fill=color)
    mask = Image.new("L", (side, side), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, side - 1, side - 1], 26 * SCALE, fill=255)
    icon = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    icon.paste(background, (0, 0), mask)

    draw = ImageDraw.Draw(icon)
    white = (255, 255, 255, 255)
    cx, cy, r = 56, 66, 30
    # The shackle: a half ring with legs that go behind the dial
    draw.arc(up(cx - 19, 14, cx + 19, 52), 180, 360, fill=white, width=8 * SCALE)
    for x in (cx - 19, cx + 11):
        draw.rectangle(up(x, 32, x + 8, cy), fill=white)
    # The dial, with ticks and a marker at the top
    draw.ellipse(up(cx - r, cy - r, cx + r, cy + r), fill=white)
    hole = BOTTOM + (255,)
    for n in range(40):
        a = 2 * math.pi * n / 40
        outer, inner = r - 3, r - (9 if n % 5 == 0 else 6)
        draw.line(up(cx + math.sin(a) * outer, cy - math.cos(a) * outer, cx + math.sin(a) * inner, cy - math.cos(a) * inner),
                  fill=hole, width=(2 if n % 5 == 0 else 1) * SCALE)
    draw.ellipse(up(cx - 9, cy - 9, cx + 9, cy + 9), fill=hole)
    draw.polygon(up(cx - 5, cy - r - 8, cx + 5, cy - r - 8, cx, cy - r - 1), fill=white)

    out = Path(__file__).parent / "icon.png"
    icon.resize((SIZE, SIZE), Image.LANCZOS).save(out)
    print(f"Wrote {out}")


if __name__ == "__main__":
    main()
