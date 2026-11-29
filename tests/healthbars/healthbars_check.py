#!/usr/bin/env python3
"""Monster health bar check for OpenTech2: the HUD draws a bar over monsters
from the game's health / max_health net fields (cl_healthbars).

Hidden single player on base1: a frozen supertank is spawned in front of
the player. Screenshots: full health at cl_healthbars 1 (no bar), at
cl_healthbars 2 (full bar), after a railgun hit at 1 (part bar), and at
0 (off). Bars are found by their colors in the screen's top half.

Usage:
  healthbars_check.py
Screenshots and log land in build/healthbars-check/; with run_all.py
--doc-shots the hit one goes to docs/screenshots/.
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
OUTPUT_DIR = REPO_DIR / "build" / "healthbars-check"
DOC_SHOTS_WANTED = os.environ.get("OPTECH2_DOC_SHOTS") == "1"
DOC_SHOT = REPO_DIR / "docs" / "screenshots" / "m2_health_bars.png"
# the data set: run_all.py --data sets OPTECH2_DATA_DIR (classic by default)
DATA_DIR = Path(os.environ.get("OPTECH2_DATA_DIR", Path.home() / ".local/share/Steam/steamapps/common/Quake 2"))

CLIENT_SETTINGS = [
    "+set", "fixedtime", "16667", "+set", "vid_renderer", "soft", "+set", "r_vsync", "0",
    "+set", "cl_maxfps", "60", "+set", "s_initsound", "0", "+set", "r_mode", "-1",
    "+set", "r_customwidth", "1280", "+set", "r_customheight", "720",
]
PLAYER_SPOT = "128 -320 32 0 135 0"     # open room on base1 (as netfields_check.py)
TARGET_SPOT = "-13 -179 64 0 315 0"     # 200 units in front of the player
SHOT_NAMES = ["full-mode1", "full-mode2", "hit-mode1", "hit-mode0"]


def is_green(pixel):
    red, green, blue = pixel[:3]
    return green > 150 and red < 120 and blue < 120


def is_trail(pixel):
    red, green, blue = pixel[:3]
    return red > 220 and green > 200 and blue > 150  # pale; the software renderer palettes it


def bar_pixels(path):
    """Green fill and pale damage trail pixels in the top half of the screen."""
    image = Image.open(path).convert("RGB")
    width, height = image.size
    pixels = image.load()
    green = trail = 0
    for y in range(height // 2):
        for x in range(width // 4, width * 3 // 4):
            if is_green(pixels[x, y]):
                green += 1
            elif is_trail(pixels[x, y]):
                trail += 1
    return green, trail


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

    script = [
        "set g_monster_freeze 1", "set cl_healthbars 1", "map base1",
        'delay 6000 "god"', 'delay 6050 "notarget"', f'delay 6100 "teleport {PLAYER_SPOT}"',
        f'delay 6300 "cmd spawnentity monster_supertank {TARGET_SPOT}"',
        'delay 6400 "give railgun"', 'delay 6450 "give slugs"', 'delay 6500 "use railgun"',
        'delay 7800 "screenshot png"',
        'delay 8000 "set cl_healthbars 2"', 'delay 8400 "screenshot png"',
        'delay 8600 "set cl_healthbars 1"', 'delay 8700 "+attack"', 'delay 8800 "-attack"',
        'delay 9000 "screenshot png"',
        'delay 9600 "set cl_healthbars 0"', 'delay 10000 "screenshot png"', 'delay 10500 "quit"',
    ]

    with tempfile.TemporaryDirectory(prefix="optech2-healthbars-") as home:
        game_dir = Path(home) / ".local" / "share" / "OpenTech2" / "baseq2"
        game_dir.mkdir(parents=True)
        (game_dir / "c.cfg").write_text("\n".join(script) + "\n")
        environment = dict(os.environ, HOME=home, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        log_path = OUTPUT_DIR / "client.log"
        with open(log_path, "w") as log_file:
            subprocess.run([str(CLIENT_BINARY), "-datadir", str(DATA_DIR), *CLIENT_SETTINGS, "+exec", "c.cfg"],
                           env=environment, stdout=log_file, stderr=subprocess.STDOUT, timeout=90, check=False)
        shots = sorted((game_dir / "scrnshot").glob("*.png")) if (game_dir / "scrnshot").exists() else []
        for name, shot in zip(SHOT_NAMES, shots):
            shutil.copy(shot, OUTPUT_DIR / f"{name}.png")

    report(len(shots) == len(SHOT_NAMES), f"{len(shots)} of {len(SHOT_NAMES)} screenshots")
    if len(shots) != len(SHOT_NAMES):
        print(f"\nHealth bar check FAILED. Log in {OUTPUT_DIR}")
        return 1

    counts = {name: bar_pixels(OUTPUT_DIR / f"{name}.png") for name in SHOT_NAMES}
    for name in SHOT_NAMES:
        print(f"      {name}: green {counts[name][0]}, trail {counts[name][1]}")
    baseline_green = min(counts["full-mode1"][0], counts["hit-mode0"][0])  # the scene's own green, no bar
    full_bar = counts["full-mode2"][0] - baseline_green
    hit_bar = counts["hit-mode1"][0] - baseline_green
    report(abs(counts["full-mode1"][0] - counts["hit-mode0"][0]) < 20, "no bar at full health (mode 1) or off (mode 0)")
    report(full_bar > 50, f"full bar at cl_healthbars 2 ({full_bar} px)")
    report(0 < hit_bar < full_bar, f"shorter bar after the hit ({hit_bar} of {full_bar} px)")
    report(counts["hit-mode1"][1] > counts["full-mode2"][1], "damage trail shown after the hit")

    log = log_path.read_text(errors="replace")
    errors = [line for line in log.splitlines() if "ERROR" in line]
    report(not errors, "no errors" + (f": {errors[0][:90]}" if errors else ""))

    if DOC_SHOTS_WANTED:
        DOC_SHOT.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy(OUTPUT_DIR / "hit-mode1.png", DOC_SHOT)

    passed = all(results)
    print(f"\nHealth bar check {'passed' if passed else 'FAILED'}. Screenshots in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
