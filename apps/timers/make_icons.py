#!/usr/bin/env python3
"""Draws what timers are for and writes src/icons.c and src/icons.h. Needs Pillow."""
import math
from pathlib import Path
from PIL import Image, ImageDraw

SIZE, SCALE = 72, 6
NAMES = "timer pasta eggs pancakes oven rice meat vegetables bread cookies pizza tea coffee".split()


class Pen:
    def __init__(self):
        self.image = Image.new("L", (SIZE * SCALE, SIZE * SCALE), 0)
        self.draw = ImageDraw.Draw(self.image)

    @staticmethod
    def up(points):
        return [(x * SCALE, y * SCALE) for x, y in points]

    def dot(self, x, y, rx, ry=None, fill=255):
        ry = ry or rx
        self.draw.ellipse([(x - rx) * SCALE, (y - ry) * SCALE, (x + rx) * SCALE, (y + ry) * SCALE], fill=fill)

    def box(self, x0, y0, x1, y1, r=3, fill=255):
        self.draw.rounded_rectangle([x0 * SCALE, y0 * SCALE, x1 * SCALE, y1 * SCALE], r * SCALE, fill=fill)

    def line(self, *points, width=4, fill=255):
        self.draw.line(self.up(points), fill=fill, width=width * SCALE, joint="curve")
        for x, y in (points[0], points[-1]):
            self.dot(x, y, width / 2, fill=fill)

    def shape(self, *points, fill=255):
        self.draw.polygon(self.up(points), fill=fill)

    def wave(self, x, top, bottom, width=4, fill=255):
        self.line(*[(x + 3 * math.sin((y - top) / (bottom - top) * 2 * math.pi), y) for y in range(top, bottom + 1)],
                  width=width, fill=fill)


def timer(p):
    p.dot(36, 40, 24)
    p.dot(36, 40, 18, fill=0)
    p.box(29, 5, 43, 11)
    p.box(33, 9, 39, 17, 1)
    p.line((36, 40), (45, 30))


def pasta(p):       # A fork with spaghetti wound around it
    for x in (29, 36, 43):
        p.line((x, 6), (x, 20), width=3)
    p.line((29, 20), (36, 26), (43, 20), width=3)
    p.line((36, 24), (36, 66), width=5)
    p.dot(36, 44, 22, 15)
    for y in (38, 44, 50):
        p.line((18, y + 2), (36, y - 2), (54, y + 2), width=2, fill=0)


def eggs(p):        # Cut in half
    p.dot(36, 40, 21, 24)
    p.dot(36, 28, 17, 22)
    p.dot(36, 44, 11, fill=0)
    p.dot(36, 44, 8)


def pancakes(p):
    for y in (54, 44, 34):
        p.box(10, y - 4, 62, y + 4, 4)
    p.box(27, 19, 45, 28, 2)
    p.line((16, 63), (56, 63), width=3)


def oven(p):
    p.box(10, 8, 62, 64, 6)
    p.box(17, 28, 55, 56, 3, fill=0)
    p.box(22, 33, 50, 37, 2)
    for x in (20, 31, 42, 53):
        p.dot(x, 18, 3, fill=0)


def rice(p):        # A bowl, heaped
    p.dot(36, 34, 23, 17)
    p.box(8, 34, 64, 39, 2, fill=0)
    p.shape((9, 38), (63, 38), (52, 58), (20, 58))
    p.box(25, 57, 47, 63, 2)
    for x, y in ((27, 27), (36, 23), (45, 27), (32, 31), (41, 31)):
        p.line((x - 2, y), (x + 2, y - 1), width=2, fill=0)


def meat(p):        # A drumstick
    p.dot(43, 28, 20, 18)
    p.shape((26, 34), (38, 46), (22, 52), (20, 50))
    p.line((26, 46), (14, 58), width=7)
    p.dot(10, 57, 5)
    p.dot(15, 62, 5)


def vegetables(p):  # A carrot
    p.shape((18, 28), (44, 28), (34, 66), (28, 66))
    p.dot(31, 28, 13, 6)
    p.line((31, 22), (24, 8), width=5)
    p.line((31, 22), (36, 6), width=5)
    p.line((32, 22), (48, 13), width=5)
    p.line((20, 37), (29, 37), width=3, fill=0)
    p.line((33, 46), (39, 46), width=3, fill=0)


def bread(p):
    p.dot(22, 26, 14, 12)
    p.dot(50, 26, 14, 12)
    p.box(14, 18, 58, 62, 5)
    p.line((28, 30), (28, 48), width=3, fill=0)
    p.line((44, 30), (44, 48), width=3, fill=0)


def cookies(p):
    p.dot(36, 36, 27)
    p.dot(60, 14, 12, fill=0)
    for x, y in ((26, 24), (22, 42), (38, 38), (34, 54), (52, 46), (41, 22)):
        p.dot(x, y, 4, fill=0)


def pizza(p):       # A slice
    p.shape((12, 20), (60, 20), (36, 66))
    p.box(8, 9, 64, 19, 5)
    for x, y in ((28, 29), (44, 31), (36, 45)):
        p.dot(x, y, 5, fill=0)


def tea(p):         # A cup with the label of the bag hanging out
    p.dot(56, 38, 10)
    p.dot(56, 38, 5, fill=0)
    p.shape((10, 24), (56, 24), (50, 56), (16, 56))
    p.box(8, 60, 58, 65, 2)
    p.line((32, 24), (32, 36), width=2, fill=0)
    p.box(27, 36, 37, 47, 1, fill=0)
    p.wave(24, 6, 18, 3)
    p.wave(42, 6, 18, 3)


def coffee(p):      # To go
    p.box(16, 8, 56, 16, 3)
    p.shape((18, 20), (54, 20), (49, 66), (23, 66))
    p.shape((17.5, 32), (54.5, 32), (52.5, 50), (19.5, 50), fill=0)
    p.shape((20.5, 35), (51.5, 35), (50, 47), (22, 47))


def main():
    out = ["/* Made by make_icons.py */", '#include "icons.h"', ""]
    sheet = Image.new("L", (SIZE * len(NAMES), SIZE), 0)
    for i, name in enumerate(NAMES):
        pen = Pen()
        globals()[name](pen)
        image = pen.image.resize((SIZE, SIZE), Image.LANCZOS)
        sheet.paste(image, (i * SIZE, 0))
        data = image.tobytes()
        out.append(f"static const uint8_t {name}[] = {{")
        out += ["    " + ",".join(map(str, data[y:y + SIZE])) + "," for y in range(0, len(data), SIZE)]
        out.append("};")
    out += ["", f"#define ICON(map) {{.header = {{.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A8, .w = {SIZE}, "
            f".h = {SIZE}, .stride = {SIZE}}}, .data_size = sizeof(map), .data = map}}",
            "const lv_image_dsc_t KIND_ICONS[] = {", *[f"    ICON({n})," for n in NAMES], "};", ""]
    here = Path(__file__).parent / "src"
    (here / "icons.c").write_text("\n".join(out))
    (here / "icons.h").write_text('/* Made by make_icons.py */\n#pragma once\n\n#include "lvgl.h"\n\n#ifdef __cplusplus\n'
                                  'extern "C" {\n#endif\n/* In the order of timers::KINDS: ' + ", ".join(NAMES) +
                                  ' */\nextern const lv_image_dsc_t KIND_ICONS[];\n#ifdef __cplusplus\n}\n#endif\n')
    return sheet


if __name__ == "__main__":
    main()
