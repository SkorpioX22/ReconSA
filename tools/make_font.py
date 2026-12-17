"""Regenerate the bitmap header from the bundled JetBrains Mono font."""

import argparse
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    font_file = Path(__file__).with_name("JetBrainsMono-Medium.ttf")
    font = ImageFont.truetype(str(font_file), 16)

    with args.output.open("w", encoding="ascii", newline="\n") as output:
        print("// JetBrains Mono Medium, SIL OFL 1.1. See JetBrains-OFL.txt.", file=output)
        print("static const uint16_t glyph[95][20] = {", file=output)
        for code in range(32, 127):
            image = Image.new("L", (10, 20))
            ImageDraw.Draw(image).text((0, 15), chr(code), font=font, fill=255, anchor="ls")
            rows = [
                sum((image.getpixel((x, y)) >= 85) << x for x in range(10))
                for y in range(20)
            ]
            print("  {" + ",".join(map(str, rows)) + "},", file=output)
        print("};", file=output)


if __name__ == "__main__":
    main()
