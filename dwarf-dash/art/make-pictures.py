#!/usr/bin/env python3
"""Makes every picture in assets/ from dwarf.svg.   pip install cairosvg pillow

big.pal is the picture for the map's place on the driver display: 256 colours of 4 bytes (blue, green, red, alpha), then
640 x 370 points of one byte. The gauges cover the sides, so the dwarf stands in the middle 464 points."""
import io
import os

import cairosvg
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ASSETS = os.path.join(HERE, "..", "assets")
GROUND = (0x16, 0x20, 0x2B)

big = Image.open(io.BytesIO(cairosvg.svg2png(url=os.path.join(HERE, "dwarf.svg"), output_width=1480))).convert("RGB")
for name, side in (("dwarf", 200), ("dwarf_big", 600), ("app_pane", 84), ("icon", 84), ("mini", 80), ("tile_icon", 176)):
    big.resize((side, side), Image.LANCZOS).save(os.path.join(ASSETS, name + ".png"))
place = Image.new("RGB", (640, 370), GROUND)
place.paste(big.resize((370, 370), Image.LANCZOS), (135, 0))
p = place.quantize(256, dither=Image.Dither.NONE)
rgb = p.getpalette() + [0] * 768
with open(os.path.join(ASSETS, "big.pal"), "wb") as f:
    for i in range(256):
        f.write(bytes((rgb[3 * i + 2], rgb[3 * i + 1], rgb[3 * i], 255)))
    f.write(p.tobytes())
