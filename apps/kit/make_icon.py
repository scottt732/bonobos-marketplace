#!/usr/bin/env python3
"""Draws icon.png: a few controls. Needs Pillow: uv run --with pillow make_icon.py"""
from pathlib import Path
from PIL import Image, ImageDraw

SIZE, SCALE = 112, 6
TOP, BOTTOM = (255, 150, 92), (226, 66, 120)
WHITE, CLEAR = (255, 255, 255, 255), (255, 255, 255, 110)


def up(*values):
    return [v * SCALE for v in values]


def main():
    side = SIZE * SCALE
    icon = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    background = Image.new("RGBA", (side, side))
    for y in range(side):
        t = y / (side - 1)
        color = tuple(round(a + (b - a) * t) for a, b in zip(TOP, BOTTOM)) + (255,)
        ImageDraw.Draw(background).line([(0, y), (side, y)], fill=color)
    mask = Image.new("L", (side, side), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, side - 1, side - 1], 26 * SCALE, fill=255)
    icon.paste(background, (0, 0), mask)

    glass = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    draw = ImageDraw.Draw(glass)
    # A switch
    draw.rounded_rectangle(up(24, 22, 66, 46), 12 * SCALE, fill=WHITE)
    draw.ellipse(up(45, 25, 63, 43), fill=tuple(round((a + b) / 2) for a, b in zip(TOP, BOTTOM)) + (255,))
    draw.ellipse(up(74, 25, 88, 39), fill=CLEAR)
    # A slider
    draw.rounded_rectangle(up(24, 58, 88, 65), 3.5 * SCALE, fill=CLEAR)
    draw.rounded_rectangle(up(24, 58, 60, 65), 3.5 * SCALE, fill=WHITE)
    draw.ellipse(up(52, 53, 69, 70), fill=WHITE)
    # Two buttons
    draw.rounded_rectangle(up(24, 78, 62, 92), 7 * SCALE, fill=WHITE)
    draw.rounded_rectangle(up(68, 78, 88, 92), 7 * SCALE, fill=CLEAR)
    icon.alpha_composite(glass)

    out = Path(__file__).parent / "icon.png"
    icon.resize((SIZE, SIZE), Image.LANCZOS).save(out)
    print(f"Wrote {out}")


if __name__ == "__main__":
    main()
