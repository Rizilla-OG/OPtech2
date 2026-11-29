#!/usr/bin/env python3
"""Makes the startup splash picture (stuff/pics/opentech2_splash.png): the
horizontal logo on a dark panel with a faint grid and green corner brackets.
Needs Pillow and rsvg-convert. Run from the repository root:

  python3 stuff/icon/opentech2/tools/make_splash.py
"""

import subprocess
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw

BRAND_DIR = Path(__file__).resolve().parent.parent
LOGO_SVG = BRAND_DIR / "svg" / "opentech2-logo-horizontal-for-dark-bg.svg"
OUTPUT = BRAND_DIR.parent.parent / "pics" / "opentech2_splash.png"

WIDTH, HEIGHT = 2048, 448            # the panel, pixels
LOGO_WIDTH = 1500                    # the logo inside it
PANEL_FILL = (24, 29, 21, 255)       # a little lighter than the screen behind it
GRID_LINE = (34, 40, 30, 255)        # faint horizontal rules
EDGE = (40, 48, 34, 255)             # thin panel outline
BRACKET = (122, 154, 60, 255)        # heritage green, #7A9A3C
BRACKET_LENGTH, BRACKET_WIDTH, BRACKET_INSET = 56, 5, 28
CORNER_RADIUS = 18


def render_logo():
    with tempfile.TemporaryDirectory() as folder:
        png = Path(folder) / "logo.png"
        subprocess.run(["rsvg-convert", "-f", "png", "-w", str(LOGO_WIDTH), "-o", str(png), str(LOGO_SVG)], check=True)
        return Image.open(png).convert("RGBA")


def main():
    panel = Image.new("RGBA", (WIDTH, HEIGHT), (0, 0, 0, 0))
    draw = ImageDraw.Draw(panel)
    draw.rounded_rectangle([0, 0, WIDTH - 1, HEIGHT - 1], CORNER_RADIUS, fill=PANEL_FILL, outline=EDGE, width=2)

    for y in range(HEIGHT // 8, HEIGHT, HEIGHT // 8):  # faint rules across the panel
        draw.line([(4, y), (WIDTH - 5, y)], fill=GRID_LINE, width=2)

    # green corner brackets, each an L pointing out of its corner
    for x_side, y_side in ((0, 0), (1, 0), (0, 1), (1, 1)):
        x = BRACKET_INSET if x_side == 0 else WIDTH - 1 - BRACKET_INSET
        y = BRACKET_INSET if y_side == 0 else HEIGHT - 1 - BRACKET_INSET
        x_reach = BRACKET_LENGTH if x_side == 0 else -BRACKET_LENGTH
        y_reach = BRACKET_LENGTH if y_side == 0 else -BRACKET_LENGTH
        draw.line([(x, y), (x + x_reach, y)], fill=BRACKET, width=BRACKET_WIDTH)
        draw.line([(x, y), (x, y + y_reach)], fill=BRACKET, width=BRACKET_WIDTH)

    logo = render_logo()
    panel.alpha_composite(logo, ((WIDTH - logo.width) // 2, (HEIGHT - logo.height) // 2))

    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    panel.save(OUTPUT)
    print(f"wrote {OUTPUT} ({WIDTH}x{HEIGHT})")


if __name__ == "__main__":
    main()
