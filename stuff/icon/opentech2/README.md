# OpenTech2 brand assets

The OpenTech2 icon and logo. The old Quake II icon files (`stuff/icon/Quake2.*`,
`src/client/vid/icon/q2icon64.h`) are kept but no longer used.

| Path | What it is |
|---|---|
| `svg/opentech2-mark.svg` | the icon, full detail; 48 px and up |
| `svg/opentech2-mark-small.svg` | a simpler icon (no dashed hex or moon, thicker ring); 16-32 px |
| `svg/opentech2-mark-mono-{white,black}.svg` | the icon in one color |
| `svg/opentech2-logo-horizontal-for-{dark,light}-bg.svg` | the main logo: icon, OPENTECH2, the ENGINE rule |
| `svg/opentech2-logo-horizontal-mono-{white,black}.svg` | the logo in one color |
| `svg/opentech2-logo-stacked-for-{dark,light}-bg.svg` | icon above the name, for square spaces and splash screens |
| `png/icon/opentech2-icon-<size>.png` | the icon as PNG: 16, 24, 32, 48, 64, 128, 256, 512, 1024 |
| `png/logo/*.png` | PNG copies of every logo |
| `windows/opentech2.ico` | the Windows icon (16-256), used by `src/backends/windows/icon.rc` |
| `macos/opentech2.icns` | the macOS app icon (16-1024), put in the app bundle by the macOS CI build |
| `linux/opentech2.desktop` | a desktop entry for Linux menus |
| `tools/make_pack.py` | the script that made all of these |
| `preview.png` | every asset on one sheet |

The window icon (64x64 RGBA) is `src/client/vid/icon/opentech2_icon64.h`.

All logo text is outlines, so no font is needed to use the SVGs.

## Colors

| | Hex | Used for |
|---|---|---|
| Accent | `#FF6A1A` | the lit side of the sphere, the moon, the diamond |
| Heritage green | `#7A9A3C` | the orbit ring, the "2", rules (a nod to Quake II) |
| Deep green | `#4D6B1F` | the "2" and rules on light backgrounds |
| Hex fill | `#1D2616` | the icon's background |
| Hex stroke | `#4A5F2D` | the icon's outline, thin rules |
| Shadow | `#0C100A` | the sphere's dark side, dark backgrounds |
| Text | `#E8E6E1` on dark, `#14171C` on light | the name |

The name is set in Orbitron ExtraBold (800), letter spacing 0.04 em; "ENGINE" in Orbitron SemiBold
(600), letter spacing 0.7 em. Orbitron is under the SIL Open Font License; ship its `OFL.txt` with it if
the font itself is ever shipped.

## Linux desktop entry

There's no install target yet. To add OpenTech2 to your menu by hand:

```sh
for size in 16 24 32 48 64 128 256 512; do
	install -Dm644 png/icon/opentech2-icon-$size.png ~/.local/share/icons/hicolor/${size}x${size}/apps/opentech2.png
done
install -Dm644 svg/opentech2-mark.svg ~/.local/share/icons/hicolor/scalable/apps/opentech2.svg
install -Dm644 linux/opentech2.desktop ~/.local/share/applications/opentech2.desktop
```

Then point `Exec=` in the installed `opentech2.desktop` at your `OpenTech2` (a full path, unless it's in
your `PATH`).

## Making them again

`tools/make_pack.py` needs Python 3 with `fonttools` and `Pillow`, `rsvg-convert` (librsvg) and the
Orbitron variable font (`Orbitron[wght].ttf`, google/fonts, `ofl/orbitron/`):

```sh
python3 tools/make_pack.py path/to/Orbitron[wght].ttf out/opentech2-brand
```

Colors and shapes are constants at the top of the script and in its `mark_*` functions.
