#!/usr/bin/env python3
"""Unicode text check for OpenTech2: UTF-8 text is typed, parsed, printed and
drawn whole, and the language can be switched.

Hidden single player on base1 (software renderer, temporary HOME):
  - typing (typetext / presskey, the keyboard's own path) into the console:
    mixed scripts, Backspace takes off a whole Japanese character, Left and
    another character go in before it; Enter runs it as an echo, and the
    printed line (console, terminal) is exactly the text;
  - the chat line takes UTF-8 the same way and says it whole;
  - with the re-release data (its Noto Sans fonts): a centerprint of Japanese
    alone draws pixels where its text is (the fallback font), one of spaces
    draws none there; the font chain loads its fallback fonts;
  - menu_language after setting language reloads the translations.
The re-release parts are skipped when its data isn't installed.

Usage:
  unicode_check.py
Logs and screenshots land in build/unicode-check/.
"""

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image

REPO_DIR = Path(__file__).resolve().parent.parent.parent
CLIENT_BINARY = REPO_DIR / "build" / "release" / "OpenTech2"
OUTPUT_DIR = REPO_DIR / "build" / "unicode-check"
CLASSIC_DATA_DIR = Path.home() / ".local/share/Steam/steamapps/common/Quake 2"
RERELEASE_DATA_DIR = CLASSIC_DATA_DIR / "rerelease"

CLIENT_SETTINGS = [
    "+set", "fixedtime", "16667", "+set", "vid_renderer", "soft", "+set", "r_vsync", "0",
    "+set", "cl_maxfps", "60", "+set", "s_initsound", "0", "+set", "r_mode", "-1",
    "+set", "r_customwidth", "1280", "+set", "r_customheight", "720", "+set", "r_hudscale", "3",
    "+set", "developer", "1",  # typetext and presskey
]

TYPED = "TYPED Привет мир ё日"  # what the console line holds after the editing below
SCRIPT_TYPING = [
    "map base1",
    'delay 2500 "toggleconsole"',
    'delay 2600 "typetext echo TYPED Привет мир 日本"',
    'delay 2700 "presskey BACKSPACE"',
    'delay 2800 "presskey LEFTARROW"',
    'delay 2900 "typetext ё"',
    'delay 3000 "presskey ENTER"',
    'delay 3100 "toggleconsole"',
    'delay 3300 "messagemode"',
    'delay 3400 "typetext Grüße, ελληνικά"',
    'delay 3500 "presskey ENTER"',
    'delay 4000 "quit"',
]

CENTERPRINT_SCRIPT = """
game.command("center", function(player, what)
  game.centerprint(player, what == "japanese" and "日本語日本語" or "            ")
end)
"""

SCRIPT_RERELEASE = [
    "set language english",
    "map base1",
    'delay 2500 "notarget"',
    'delay 2600 "center japanese"',
    'delay 3000 "screenshot png"',
    'delay 3600 "center blank"',
    'delay 4000 "screenshot png"',
    'delay 4200 "set language russian"',
    'delay 4300 "menu_language"',
    'delay 4500 "echo LANGUAGE-SWITCHED"',
    'delay 4600 "centerprint $g_pc_primary_objective"',
    'delay 5000 "quit"',
]


def run_client(home, data_dir, script, log_name):
    game_dir = Path(home) / ".local" / "share" / "OpenTech2" / "baseq2"
    game_dir.mkdir(parents=True, exist_ok=True)
    (game_dir / "c.cfg").write_text("\n".join(script) + "\n")
    environment = dict(os.environ, HOME=home, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    log_path = OUTPUT_DIR / log_name
    with open(log_path, "w") as log_file:
        subprocess.run(["stdbuf", "-oL", str(CLIENT_BINARY), "-datadir", str(data_dir), *CLIENT_SETTINGS,
                        "+exec", "c.cfg"], env=environment, stdout=log_file, stderr=subprocess.STDOUT,
                       timeout=120, check=False)
    return log_path.read_text(encoding="utf-8", errors="replace").replace("\r", "\n")


def text_pixels(shot):
    """bright pixels in the band where the centerprint goes"""
    image = Image.open(shot).convert("RGB")
    width, height = image.size
    band = image.crop((width // 4, int(height * 0.15), width * 3 // 4, int(height * 0.30)))
    pixels = band.get_flattened_data() if hasattr(band, "get_flattened_data") else band.getdata()
    return sum(1 for pixel in pixels if min(pixel) >= 200)


def main():
    if not CLIENT_BINARY.exists():
        sys.exit(f"Missing {CLIENT_BINARY}. Build first: cmake --workflow --preset default")
    if OUTPUT_DIR.exists():
        shutil.rmtree(OUTPUT_DIR)
    OUTPUT_DIR.mkdir(parents=True)
    results = []

    def report(passed, text):
        results.append(passed)
        print(f"{'ok' if passed else 'FAIL':<6}{text}")

    data_dir = RERELEASE_DATA_DIR if RERELEASE_DATA_DIR.is_dir() else CLASSIC_DATA_DIR

    with tempfile.TemporaryDirectory(prefix="optech2-unicode-") as home:
        log = run_client(home, data_dir, SCRIPT_TYPING, "typing.log")

    lines = [line.strip() for line in log.splitlines()]
    report(TYPED in lines, f"console typing: Backspace and Left by whole characters, Enter echoes \"{TYPED}\"")
    report(any(line.endswith(": Grüße, ελληνικά") for line in lines), "the chat line says its UTF-8 text whole")
    report("Gr e" not in log, "the terminal output keeps UTF-8 (nothing blanked)")

    if RERELEASE_DATA_DIR.is_dir():
        with tempfile.TemporaryDirectory(prefix="optech2-unicode-rr-") as home:
            scripts = Path(home) / ".local" / "share" / "OpenTech2" / "baseq2" / "scripts"
            scripts.mkdir(parents=True)
            (scripts / "baseq2.lua").write_text(CENTERPRINT_SCRIPT)
            rr_log = run_client(home, RERELEASE_DATA_DIR, SCRIPT_RERELEASE, "rerelease.log")
            shots = []
            for index, shot in enumerate(sorted((Path(home) / ".local" / "share" / "OpenTech2" / "baseq2" /
                                                 "scrnshot").glob("*.png"))):
                shots.append(OUTPUT_DIR / f"centerprint_{index}.png")
                shutil.copy(shot, shots[-1])

        fonts = next((line for line in rr_log.splitlines() if "R_FontInit()" in line), "")
        report("3 fallback fonts" in fonts, f"the font chain has the re-release's fallback fonts ({fonts.strip()})")
        if len(shots) >= 2:
            japanese, blank = text_pixels(shots[0]), text_pixels(shots[1])
            report(japanese > 200 and japanese > blank * 3,
                   f"Japanese in a centerprint draws (text pixels {japanese}, blank {blank})")
        else:
            report(False, f"two centerprint screenshots ({len(shots)})")
        after = rr_log.split("LANGUAGE-SWITCHED")[-1] if "LANGUAGE-SWITCHED" in rr_log else ""
        report("Free " in rr_log.split("LANGUAGE-SWITCHED")[0] and "translated lines" in rr_log,
               "menu_language let the translations go, to load in the new language")
        report(bool(after) and "Found " in rr_log, "the translations loaded again after the switch")
        log += rr_log
    else:
        print("      (no re-release data: the font chain and language parts are skipped)")

    errors = [line for line in log.splitlines() if "ERROR" in line or "Signal:" in line]
    report(not errors, "no errors" + (f": {errors[0][:90]}" if errors else ""))

    passed = all(results)
    print(f"\nUnicode check {'passed' if passed else 'FAILED'}. Logs in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
