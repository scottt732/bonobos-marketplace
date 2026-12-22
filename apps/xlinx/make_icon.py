"""Draws icon.png: the xlinx logo in white on its orange, shaped like the other apps' icons.

The logo is a copy of `packages/xlinx-ui/src/logo.svg` in the xlinx repo. Needs ImageMagick and Pillow:
uv run --with pillow make_icon.py
"""
import io
import subprocess
from pathlib import Path

from PIL import Image, ImageDraw

SIZE, SCALE, MARK = 112, 6, 66
TOP, BOTTOM = (255, 122, 66), (232, 58, 18)
HERE = Path(__file__).parent

side = SIZE * SCALE
icon = Image.new("RGBA", (side, side))
draw = ImageDraw.Draw(icon)
for y in range(side):
    t = y / (side - 1)
    draw.line([(0, y), (side, y)], fill=(*(round(a + (b - a) * t) for a, b in zip(TOP, BOTTOM)), 255))
shape = Image.new("L", (side, side), 0)
ImageDraw.Draw(shape).rounded_rectangle([0, 0, side - 1, side - 1], 26 * SCALE, fill=255)

mark = MARK * SCALE
drawn = subprocess.run(["magick", "-background", "none", "-density", "96", str(HERE / "logo.svg"), "-resize", f"{mark}x{mark}", "png:-"],
                       check=True, capture_output=True).stdout
logo = Image.open(io.BytesIO(drawn)).convert("RGBA").getchannel("A")
place = ((side - logo.width) // 2, (side - logo.height) // 2)
icon.paste((255, 255, 255, 255), (*place, place[0] + logo.width, place[1] + logo.height), logo)
icon.putalpha(shape)
icon.resize((SIZE, SIZE), Image.LANCZOS).save(HERE / "icon.png")
