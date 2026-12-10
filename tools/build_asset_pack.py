#!/usr/bin/env python3
"""Build the HoloCubic aquarium's TF card textures from the source PNGs."""

import argparse
import struct
from pathlib import Path

from PIL import Image, ImageDraw, ImageOps


WATER_SIDE = 120
SPRITE_BUDGET = 24 * 1024

# Two front reefs traced in coordinates on the 120×120 backdrop.
REEF_OUTLINES = (
    (
        (39, 109), (42, 103), (43, 96), (46, 91), (55, 88), (59, 88),
        (61, 86), (64, 86), (66, 83), (68, 81), (69, 79), (71, 77),
        (72, 73), (74, 72), (77, 70), (80, 71), (84, 70), (87, 73),
        (90, 74), (93, 74), (96, 73), (98, 75), (100, 76), (103, 76),
        (106, 80), (110, 82), (115, 80), (117, 81), (119, 84),
        (119, 115), (115, 115), (113, 114), (104, 115), (101, 113),
        (92, 114), (87, 113), (83, 113), (80, 112), (76, 114),
        (68, 113), (66, 111), (61, 111), (56, 110), (51, 111), (45, 110),
    ),
    (
        (3, 112), (7, 108), (10, 106), (13, 103), (17, 102), (21, 100),
        (26, 99), (28, 100), (31, 101), (32, 104), (35, 106), (37, 107),
        (39, 110), (39, 112), (36, 114), (32, 114), (28, 113),
        (24, 114), (17, 114), (11, 114), (6, 113),
    ),
)

# Name, row, column, and maximum stored dimensions for each sprite.
SPRITES = (
    ("fish_00", 0, 0, (26, 13)),
    ("fish_01", 0, 1, (37, 23)),
    ("fish_02", 0, 2, (36, 34)),
    ("fish_06", 0, 3, (32, 20)),
    ("fish_05", 1, 0, (45, 25)),
    ("fish_12", 1, 1, (36, 28)),
    ("habitat_02", 1, 2, (19, 29)),
    ("habitat_04", 1, 3, (26, 32)),
    ("habitat_00", 2, 0, (22, 44)),
    ("habitat_01", 2, 1, (24, 33)),
    ("habitat_03", 2, 2, (24, 29)),
    ("fish_10", 2, 3, (34, 22)),
)


def rgb565(red, green, blue):
    red5 = (red * 31 + 127) // 255
    green6 = (green * 63 + 127) // 255
    blue5 = (blue * 31 + 127) // 255
    return (red5 << 11) | (green6 << 5) | blue5


def make_backdrop(path):
    with Image.open(path) as source:
        reef = ImageOps.fit(source.convert("RGB"), (WATER_SIDE, WATER_SIDE),
                            Image.Resampling.LANCZOS)
    return b"".join(struct.pack("<H", rgb565(*pixel)) for pixel in reef.getdata())


def make_reef_mask():
    mask = Image.new("L", (WATER_SIDE, WATER_SIDE))
    draw = ImageDraw.Draw(mask)
    for outline in REEF_OUTLINES:
        draw.polygon(outline, fill=255)
    stride = WATER_SIDE // 8
    bits = bytearray(stride * WATER_SIDE)
    for y in range(WATER_SIDE):
        for x in range(WATER_SIDE):
            if mask.getpixel((x, y)):
                bits[y * stride + x // 8] |= 1 << (x % 8)
    return bits


def make_sprite(atlas, row, column, maximum):
    width, height = atlas.size
    tile = atlas.crop((column * width // 4, row * height // 3,
                       (column + 1) * width // 4, (row + 1) * height // 3))
    alpha = tile.getchannel("A")
    bounds = alpha.point(lambda value: 255 if value >= 128 else 0).getbbox()
    if bounds is None:
        raise ValueError(f"Empty sprite at row {row + 1}, column {column + 1}")
    left, top, right, bottom = bounds
    tile.putalpha(alpha.point(lambda value: value if value >= 12 else 0))
    tile = tile.crop((max(0, left - 3), max(0, top - 3), min(tile.width, right + 3),
                      min(tile.height, bottom + 3)))
    tile.thumbnail(maximum, Image.Resampling.LANCZOS)
    header = struct.pack("<4sHH", b"R5A1", tile.width, tile.height)
    pixels = b"".join(struct.pack("<HB", rgb565(red, green, blue), alpha)
                      for red, green, blue, alpha in tile.getdata())
    return header + pixels


def main():
    project = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=project / "assets/source")
    parser.add_argument("--output", type=Path, default=project / "sd-card/aquarium/realistic")
    args = parser.parse_args()

    with Image.open(args.source / "sprites.png") as source:
        if "A" not in source.getbands():
            raise ValueError("sprites.png must be an RGBA image")
        atlas = source.convert("RGBA")
    sprites = {f"{name}.r565a": make_sprite(atlas, row, column, maximum)
               for name, row, column, maximum in SPRITES}
    sprite_bytes = sum(len(sprite) - 8 for sprite in sprites.values())
    if sprite_bytes > SPRITE_BUDGET:
        raise ValueError(f"Sprite data exceeds the {SPRITE_BUDGET}-byte firmware budget")

    files = {"water.rgb565": make_backdrop(args.source / "reef.png"),
             "rock.mask": make_reef_mask(), **sprites}
    args.output.mkdir(parents=True, exist_ok=True)
    for filename, data in files.items():
        (args.output / filename).write_bytes(data)
    print(f"Wrote {len(files)} files to {args.output} ({sprite_bytes:,} sprite bytes)")


if __name__ == "__main__":
    main()
