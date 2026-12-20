"""Convert the host harness's little-endian RGB565 frames to PNG."""

import argparse
import struct
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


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
    "dji": "dji",
    "dji-portrait": "portrait-dji",
    "detectors": "detectors",
    "wifi": "wifi",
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


def cover(landscape, portrait):
    """Frame the untouched LCD renders so their pixels stay easy to read."""
    image = Image.new("RGB", (920, 580), "#101922")
    draw = ImageDraw.Draw(image)
    font = Path(__file__).resolve().parents[1] / "tools/JetBrainsMono-Medium.ttf"
    title = ImageFont.truetype(str(font), 34)
    caption = ImageFont.truetype(str(font), 15)
    draw.text((40, 31), "ReconSA 2.3", font=title, fill="#eef7fc")
    draw.text((42, 83), "DJI RECON / LANDSCAPE", font=caption, fill="#69d5e8")
    draw.text((558, 41), "PORTRAIT", font=caption, fill="#69d5e8")
    draw.rectangle((39, 110, 520, 431), outline="#3b576a")
    draw.rectangle((557, 67, 878, 548), outline="#3b576a")
    image.paste(landscape, (40, 111))
    image.paste(portrait, (558, 68))
    draw.text((42, 460), "Same instrument. Two orientations.", font=caption, fill="#eef7fc")
    draw.text((42, 495), "Host renders with synthetic sweeps", font=caption, fill="#9bb3c4")
    return image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("frames", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)

    for source, target in PREVIEWS.items():
        image = convert((args.frames / f"{source}.raw").read_bytes())
        if source in {"ops-bands", "dji-portrait"} or source.startswith("portrait-"):
            image = image.transpose(Image.Transpose.ROTATE_270)
        image.save(args.output / f"{target}.png")

    with Image.open(args.output / "dji.png") as landscape, Image.open(args.output / "portrait-dji.png") as portrait:
        cover(landscape, portrait).save(args.output / "reconsa-2.3-cover.png")


if __name__ == "__main__":
    main()
