#!/usr/bin/env python3
"""Draws icon.png: a page with a dial over its corner. Needs Pillow: uv run --with pillow make_icon.py"""
import math
from pathlib import Path
from PIL import Image, ImageDraw

SIZE, SCALE = 112, 6
TOP, BOTTOM = (44, 190, 176), (14, 96, 132)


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

    # On its own layer, so that the gap around the dial shows the background
    layer = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    draw = ImageDraw.Draw(layer)
    white, hole = (255, 255, 255, 255), BOTTOM + (255,)
    # The page, with a bar at its top
    draw.rounded_rectangle(up(18, 24, 88, 78), 9 * SCALE, fill=white)
    for x in (27, 36, 45):
        draw.ellipse(up(x - 3, 31, x + 3, 37), fill=hole)
    draw.rectangle(up(18, 43, 88, 46), fill=hole)
    # The dial, with a mark
    cx, cy, r = 74, 72, 21
    draw.ellipse(up(cx - r - 5, cy - r - 5, cx + r + 5, cy + r + 5), fill=(0, 0, 0, 0))
    draw.ellipse(up(cx - r, cy - r, cx + r, cy + r), fill=white)
    a = math.radians(40)
    x, y = cx + math.sin(a) * 12, cy - math.cos(a) * 12
    draw.ellipse(up(x - 4, y - 4, x + 4, y + 4), fill=hole)

    icon = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    icon.paste(Image.alpha_composite(background, layer), (0, 0), mask)
    out = Path(__file__).parent / "icon.png"
    icon.resize((SIZE, SIZE), Image.LANCZOS).save(out)
    print(f"Wrote {out}")


if __name__ == "__main__":
    main()
