"""Convert the host harness's little-endian RGB565 frames to PNG."""

import argparse
import struct
from pathlib import Path

from PIL import Image


PREVIEWS = {
    "menu": "menu",
    "bands": "bands",
    "scroll": "bands-scrolled",
    "settings": "settings",
    "display": "display",
    "hybrid": "survey",
    "portrait-bands": "portrait-bands",
    "ops-bands": "night-ops-bands",
    "portrait-fpv": "portrait-fpv",
}


def convert(frame):
    width, height = 480, 320
    if len(frame) != width * height * 2:
        raise ValueError("Expected a 480 × 320 RGB565 frame")
    rgb = bytearray()
    for (pixel,) in struct.iter_unpack("<H", frame):
        red = (pixel >> 11) & 31
        green = (pixel >> 5) & 63
        blue = pixel & 31
        rgb.extend((red * 255 // 31, green * 255 // 63, blue * 255 // 31))
    return Image.frombytes("RGB", (width, height), bytes(rgb))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("frames", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)

    for source, target in PREVIEWS.items():
        image = convert((args.frames / f"{source}.raw").read_bytes())
        if source == "ops-bands" or source.startswith("portrait-"):
            image = image.transpose(Image.Transpose.ROTATE_270)
        image.save(args.output / f"{target}.png")


if __name__ == "__main__":
    main()
