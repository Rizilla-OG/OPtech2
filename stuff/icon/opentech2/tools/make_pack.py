#!/usr/bin/env python3
"""Build the Opentech2 brand asset pack."""
import os, subprocess, sys, io
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from PIL import Image

FONT = sys.argv[1]
OUT = sys.argv[2]

ACCENT = "#FF6A1A"
GREEN = "#7A9A3C"
GREEN_DEEP = "#4D6B1F"
HEX_FILL = "#1D2616"
HEX_STROKE = "#4A5F2D"
SHADOW = "#0C100A"
TEXT_LIGHT = "#E8E6E1"
TEXT_DARK = "#14171C"
MUTED = "#9AA1AB"
MUTED_DARK = "#4A515C"

for d in ["svg", "png/icon", "png/logo", "windows", "macos", "linux", "src"]:
    os.makedirs(os.path.join(OUT, d), exist_ok=True)

# ---------- font → paths ----------
vf = TTFont(FONT)
font = instancer.instantiateVariableFont(vf, {"wght": 800})
font_semibold = instancer.instantiateVariableFont(TTFont(FONT), {"wght": 600})


def text_paths(f, text, size, tracking_em, x, baseline, fill):
    upm = f["head"].unitsPerEm
    gs = f.getGlyphSet()
    cmap = f.getBestCmap()
    hmtx = f["hmtx"]
    s = size / upm
    cx = x
    parts = []
    n = len(text)
    for i, ch in enumerate(text):
        gname = cmap[ord(ch)]
        pen = SVGPathPen(gs)
        tpen = TransformPen(pen, (s, 0, 0, -s, cx, baseline))
        gs[gname].draw(tpen)
        d = pen.getCommands()
        if d:
            parts.append(f'<path d="{d}" fill="{fill}"/>')
        cx += hmtx[gname][0] * s
        if i < n - 1:
            cx += tracking_em * size
    return "\n".join(parts), cx - x


def cap_height(f, size):
    return f["OS/2"].sCapHeight * size / f["head"].unitsPerEm


# ---------- marks ----------
def mark_full(clip_id="m"):
    return f'''<defs><clipPath id="{clip_id}"><circle cx="50" cy="50" r="22"/></clipPath></defs>
<polygon points="50,4 90,27 90,73 50,96 10,73 10,27" fill="{HEX_FILL}" stroke="{HEX_STROKE}" stroke-width="2"/>
<polygon points="50,12 83,31 83,69 50,88 17,69 17,31" fill="none" stroke="{GREEN}" stroke-width="1" stroke-dasharray="3 4" opacity="0.7"/>
<g transform="rotate(-20 50 50)"><path d="M15,50 A35,10 0 0,1 85,50" fill="none" stroke="{GREEN}" stroke-width="2.5"/></g>
<circle cx="50" cy="50" r="22" fill="{ACCENT}"/>
<circle cx="59" cy="42" r="21" fill="{SHADOW}" clip-path="url(#{clip_id})"/>
<g transform="rotate(-20 50 50)"><path d="M15,50 A35,10 0 0,0 85,50" fill="none" stroke="{GREEN}" stroke-width="2.5"/><circle cx="25" cy="57" r="3.2" fill="{ACCENT}"/></g>'''


def mark_small(clip_id="s"):
    return f'''<defs><clipPath id="{clip_id}"><circle cx="50" cy="50" r="22"/></clipPath></defs>
<polygon points="50,4 90,27 90,73 50,96 10,73 10,27" fill="{HEX_FILL}" stroke="{HEX_STROKE}" stroke-width="3"/>
<g transform="rotate(-20 50 50)"><path d="M13,50 A37,11 0 0,1 87,50" fill="none" stroke="{GREEN}" stroke-width="6.5"/></g>
<circle cx="50" cy="50" r="22" fill="{ACCENT}"/>
<circle cx="59" cy="42" r="21" fill="{SHADOW}" clip-path="url(#{clip_id})"/>
<g transform="rotate(-20 50 50)"><path d="M13,50 A37,11 0 0,0 87,50" fill="none" stroke="{GREEN}" stroke-width="6.5"/></g>'''


def mark_mono(color, mid="mm"):
    # true one-colour: crescent is cut out with a mask, so the background shows through
    return f'''<defs><mask id="{mid}"><rect width="100" height="100" fill="#fff"/><circle cx="59" cy="42" r="21" fill="#000"/></mask>
<mask id="{mid}r"><rect width="100" height="100" fill="#fff"/><circle cx="50" cy="50" r="25" fill="#000"/></mask></defs>
<polygon points="50,6 88,28 88,72 50,94 12,72 12,28" fill="none" stroke="{color}" stroke-width="5"/>
<g mask="url(#{mid}r)"><g transform="rotate(-20 50 50)"><path d="M15,50 A35,10 0 0,1 85,50" fill="none" stroke="{color}" stroke-width="3.5"/></g></g>
<circle cx="50" cy="50" r="22" fill="{color}" mask="url(#{mid})"/>
<g transform="rotate(-20 50 50)"><path d="M15,50 A35,10 0 0,0 85,50" fill="none" stroke="{color}" stroke-width="3.5"/></g>'''


def svg_doc(w, h, body, title):
    return (f'<?xml version="1.0" encoding="UTF-8"?>\n'
            f'<svg xmlns="http://www.w3.org/2000/svg" width="{w:.0f}" height="{h:.0f}" viewBox="0 0 {w:.2f} {h:.2f}">\n'
            f'<title>{title}</title>\n{body}\n</svg>\n')


def place_mark(inner, x, y, size):
    return f'<g transform="translate({x:.2f} {y:.2f}) scale({size/100:.4f})">\n{inner}\n</g>'


def write(path, content):
    with open(os.path.join(OUT, path), "w") as fh:
        fh.write(content)


write("svg/opentech2-mark.svg", svg_doc(100, 100, mark_full(), "Opentech2 mark"))
write("svg/opentech2-mark-small.svg", svg_doc(100, 100, mark_small(), "Opentech2 mark (16-32 px)"))
write("svg/opentech2-mark-mono-white.svg", svg_doc(100, 100, mark_mono("#FFFFFF"), "Opentech2 mark, one colour"))
write("svg/opentech2-mark-mono-black.svg", svg_doc(100, 100, mark_mono("#000000"), "Opentech2 mark, one colour"))


# ---------- horizontal lockup ----------
def horizontal(variant):
    light_bg = variant == "light"
    mono = variant.startswith("mono")
    txt = TEXT_DARK if light_bg else TEXT_LIGHT
    two = GREEN_DEEP if light_bg else GREEN
    muted = MUTED_DARK if light_bg else MUTED
    line = GREEN_DEEP if light_bg else GREEN
    rule = "#9AA88F" if light_bg else HEX_STROKE
    acc = ACCENT
    if mono:
        c = "#FFFFFF" if variant == "mono-white" else "#000000"
        txt = two = muted = line = rule = acc = c

    M = 136
    gap = 36
    x0 = M + gap
    WS, ES = 80, 16
    c_w = cap_height(font, WS)
    c_e = cap_height(font_semibold, ES)
    row_gap = 22
    block = c_w + row_gap + c_e
    top = (M - block) / 2
    base_w = top + c_w
    base_e = base_w + row_gap + c_e

    p1, w1 = text_paths(font, "OPENTECH", WS, 0.04, x0, base_w, txt)
    p2, w2 = text_paths(font, "2", WS, 0.0, x0 + w1 + 0.04 * WS, base_w, two)
    word_w = w1 + 0.04 * WS + w2
    right = x0 + word_w

    mid_e = base_e - c_e / 2
    parts = [p1, p2]
    parts.append(f'<rect x="{x0:.2f}" y="{mid_e-1:.2f}" width="48" height="2" fill="{line}"/>')
    pe, we = text_paths(font_semibold, "ENGINE", ES, 0.7, x0 + 48 + 14, base_e, muted)
    parts.append(pe)
    dia = 8 * 1.4142
    rule_x = x0 + 48 + 14 + we + 14
    rule_end = right - dia - 14
    if rule_end > rule_x:
        parts.append(f'<rect x="{rule_x:.2f}" y="{mid_e-0.5:.2f}" width="{rule_end-rule_x:.2f}" height="1" fill="{rule}"/>')
    parts.append(f'<rect x="{right-dia/2-4:.2f}" y="{mid_e-4:.2f}" width="8" height="8" fill="{acc}" transform="rotate(45 {right-dia/2:.2f} {mid_e:.2f})"/>')

    mk = mark_mono("#FFFFFF" if variant == "mono-white" else "#000000", "hm") if mono else mark_full("h" + variant)
    body = place_mark(mk, 0, 0, M) + "\n" + "\n".join(parts)
    return svg_doc(right + 2, M, body, "Opentech2 Engine logo")


for v in ["dark", "light", "mono-white", "mono-black"]:
    name = {"dark": "for-dark-bg", "light": "for-light-bg", "mono-white": "mono-white", "mono-black": "mono-black"}[v]
    write(f"svg/opentech2-logo-horizontal-{name}.svg", horizontal(v))


# ---------- stacked lockup ----------
def stacked(light_bg):
    txt = TEXT_DARK if light_bg else TEXT_LIGHT
    two = GREEN_DEEP if light_bg else GREEN
    WS = 40
    p1, w1 = text_paths(font, "OPENTECH", WS, 0.04, 0, 0, txt)
    _, w2 = text_paths(font, "2", WS, 0, 0, 0, two)
    word_w = w1 + 0.04 * WS + w2
    M = 132
    W = max(word_w, M)
    c_w = cap_height(font, WS)
    gap = 18
    base = M + gap + c_w
    tx = (W - word_w) / 2
    p1, _ = text_paths(font, "OPENTECH", WS, 0.04, tx, base, txt)
    p2, _ = text_paths(font, "2", WS, 0, tx + w1 + 0.04 * WS, base, two)
    body = place_mark(mark_full("st" + str(light_bg)), (W - M) / 2, 0, M) + "\n" + p1 + "\n" + p2
    return svg_doc(W, base + 2, body, "Opentech2 logo, stacked")


write("svg/opentech2-logo-stacked-for-dark-bg.svg", stacked(False))
write("svg/opentech2-logo-stacked-for-light-bg.svg", stacked(True))


# ---------- rasterise ----------
def rsvg(src, dst, w=None, h=None):
    cmd = ["rsvg-convert", "-f", "png", "-o", dst]
    if w: cmd += ["-w", str(w)]
    if h: cmd += ["-h", str(h)]
    cmd.append(src)
    subprocess.run(cmd, check=True)


icon_sizes = [16, 24, 32, 48, 64, 128, 256, 512, 1024]
for s in icon_sizes:
    src = "svg/opentech2-mark-small.svg" if s <= 32 else "svg/opentech2-mark.svg"
    rsvg(os.path.join(OUT, src), os.path.join(OUT, f"png/icon/opentech2-icon-{s}.png"), s, s)

for f in sorted(os.listdir(os.path.join(OUT, "svg"))):
    if f.startswith("opentech2-logo"):
        h = 272 if "horizontal" in f else 400
        rsvg(os.path.join(OUT, "svg", f), os.path.join(OUT, "png/logo", f.replace(".svg", ".png")), h=h)

# ---------- .ico ----------
ico_sizes = [16, 24, 32, 48, 64, 128, 256]
imgs = [Image.open(os.path.join(OUT, f"png/icon/opentech2-icon-{s}.png")).convert("RGBA") for s in ico_sizes]
imgs[-1].save(os.path.join(OUT, "windows/opentech2.ico"), format="ICO",
              sizes=[(s, s) for s in ico_sizes], append_images=imgs[:-1])

# ---------- .icns ----------
icns_sizes = [16, 32, 64, 128, 256, 512, 1024]
ic = [Image.open(os.path.join(OUT, f"png/icon/opentech2-icon-{s}.png")).convert("RGBA") for s in icns_sizes]
ic[-1].save(os.path.join(OUT, "macos/opentech2.icns"), format="ICNS", append_images=ic[:-1])

# ---------- C header (64x64 RGBA) ----------
im = Image.open(os.path.join(OUT, "png/icon/opentech2-icon-64.png")).convert("RGBA")
data = im.tobytes()
lines = []
for i in range(0, len(data), 64):
    lines.append('\t"' + "".join(f"\\x{b:02x}" for b in data[i:i+64]) + '"')
hdr = f'''/*
 * Opentech2 window icon: 64x64, RGBA, 8 bits per channel, row-major,
 * top row first, non-premultiplied alpha. Byte order per pixel: R, G, B, A.
 *
 * Generated from svg/opentech2-mark.svg. Regenerate rather than hand-edit.
 *
 * SDL2 example:
 *   SDL_Surface *s = SDL_CreateRGBSurfaceFrom((void *)opentech2_icon64.pixel_data,
 *       opentech2_icon64.width, opentech2_icon64.height, 32,
 *       opentech2_icon64.width * opentech2_icon64.bytes_per_pixel,
 *   #if SDL_BYTEORDER == SDL_BIG_ENDIAN
 *       0xff000000, 0x00ff0000, 0x0000ff00, 0x000000ff);
 *   #else
 *       0x000000ff, 0x0000ff00, 0x00ff0000, 0xff000000);
 *   #endif
 *   SDL_SetWindowIcon(window, s);
 *   SDL_FreeSurface(s);
 */

#ifndef OPENTECH2_ICON64_H
#define OPENTECH2_ICON64_H

static const struct {{
	unsigned int width;
	unsigned int height;
	unsigned int bytes_per_pixel;
	unsigned char pixel_data[64 * 64 * 4 + 1];
}} opentech2_icon64 = {{
	64, 64, 4,
{chr(10).join(lines)}
}};

#endif /* OPENTECH2_ICON64_H */
'''
write("src/opentech2_icon64.h", hdr)

# ---------- linux .desktop ----------
write("linux/opentech2.desktop", """[Desktop Entry]
Type=Application
Name=Opentech2
Comment=Opentech2 Engine
Exec=opentech2
Icon=opentech2
Terminal=false
Categories=Game;ActionGame;
""")

print("done")
