#!/usr/bin/env python3
"""Net fields check for OpenTech2: the game library's own entity fields
(optech2_netfields extension; our game sends monsters' health and
max_health) reach the client, change when they change, and survive a demo.

Session 1, hidden single player on base1: a frozen supertank (1500 health)
is spawned in front of the player, who records a demo, shoots it once with
the railgun and prints the client's view of the fields (netfields all)
before and after. Session 2 plays that demo back and prints them again.

Usage:
  netfields_check.py
Logs land in build/netfields-check/.
"""

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

CHECK_DIR = Path(__file__).resolve().parent
REPO_DIR = CHECK_DIR.parent.parent
CLIENT_BINARY = REPO_DIR / "build" / "release" / "OpenTech2"
OUTPUT_DIR = REPO_DIR / "build" / "netfields-check"
# the data set: run_all.py --data sets OPTECH2_DATA_DIR (classic by default)
DEFAULT_DATA_DIR = Path(os.environ.get("OPTECH2_DATA_DIR", Path.home() / ".local/share/Steam/steamapps/common/Quake 2"))

CLIENT_SETTINGS = [
    "+set", "fixedtime", "16667", "+set", "vid_renderer", "soft", "+set", "r_vsync", "0",
    "+set", "cl_maxfps", "60", "+set", "s_initsound", "0",
]
PLAYER_SPOT = "128 -320 32 0 135 0"     # open room on base1 (as damage_check.py)
TARGET_SPOT = "-13 -179 64 0 315 0"     # 200 units in front of the player
SUPERTANK_HEALTH = 1500

FIELD_LINE = re.compile(r"netfield entity (\d+) health (-?\d+) max_health (-?\d+)")


def run(script, data_dir, home, log_path):
    game_dir = Path(home) / ".local" / "share" / "OpenTech2" / "baseq2"
    game_dir.mkdir(parents=True, exist_ok=True)
    (game_dir / "c.cfg").write_text("\n".join(script) + "\n")
    environment = dict(os.environ, HOME=home, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    with open(log_path, "w") as log_file:
        subprocess.run([str(CLIENT_BINARY), "-datadir", str(data_dir), *CLIENT_SETTINGS, "+exec", "c.cfg"],
                       env=environment, stdout=log_file, stderr=subprocess.STDOUT, timeout=90, check=False)
    return log_path.read_text(errors="replace")


def supertank_health(log_text):
    """Health values printed for entities whose max_health is the supertank's."""
    return [int(health) for _, health, max_health in FIELD_LINE.findall(log_text)
            if int(max_health) == SUPERTANK_HEALTH]


def bad_lines(log_text):
    return [line.strip() for line in log_text.splitlines()
            if "ERROR" in line or "Illegible" in line or "net field" in line and "bad" in line]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--datadir", type=Path, default=DEFAULT_DATA_DIR, help="folder holding the stock baseq2/")
    arguments = parser.parse_args()

    if not CLIENT_BINARY.exists():
        sys.exit(f"Missing {CLIENT_BINARY}. Build first: cmake --workflow --preset default")
    if OUTPUT_DIR.exists():
        shutil.rmtree(OUTPUT_DIR)
    OUTPUT_DIR.mkdir(parents=True)
    results = []

    def report(passed, text):
        results.append(passed)
        print(f"{'ok' if passed else 'FAIL':<6}{text}")

    with tempfile.TemporaryDirectory(prefix="optech2-netfields-") as home:
        live = run([
            "set g_monster_freeze 1", "map base1",
            'delay 6000 "god"', 'delay 6050 "notarget"', f'delay 6100 "teleport {PLAYER_SPOT}"',
            f'delay 6300 "cmd spawnentity monster_supertank {TARGET_SPOT}"',
            'delay 6400 "give railgun"', 'delay 6450 "give slugs"', 'delay 6500 "use railgun"',
            'delay 7000 "record netf"',
            'delay 8200 "netfields"', 'delay 8300 "netfields all"',
            'delay 8500 "+attack"', 'delay 8600 "-attack"',
            'delay 9800 "netfields all"', 'delay 10000 "stop"',
            'delay 10200 "give flare gun"', 'delay 10250 "give flares"', 'delay 10300 "use flare gun"',
            'delay 12000 "+attack"', 'delay 12100 "-attack"', 'delay 13000 "netfields all"', 'delay 13200 "quit"',
        ], arguments.datadir, home, OUTPUT_DIR / "live.log")

        listed = re.findall(r"^\s*\d+ (health|max_health)\s+int16", live, re.MULTILINE)
        report(listed[:2] == ["health", "max_health"] and "light" in re.findall(r"^\s*\d+ (light)\s+int32", live, re.MULTILINE), f"client got the field list ({', '.join(listed) or 'none'})")

        health = supertank_health(live)
        report(bool(health) and health[0] == SUPERTANK_HEALTH,
               f"supertank's health reached the client ({health[0] if health else 'none'})")
        report(len(health) >= 2 and 0 < health[-1] < SUPERTANK_HEALTH,
               f"health went down after the shot ({health[-1] if health else 'none'})")
        lights = [int(value) for value in re.findall(r"netfield entity \d+ .*light (-?\d+)", live) if int(value)]
        report(bool(lights) and (lights[-1] >> 24) * 8 == 320,
               f"a fired flare carries its light field ({hex(lights[-1]) if lights else 'none'})")
        report(not bad_lines(live), "no errors" + (f": {bad_lines(live)[0][:90]}" if bad_lines(live) else ""))

        demo = run(["demomap netf.dm2"] + [f'delay {1000 + 500 * step} "netfields all"' for step in range(30)]
                   + ['delay 16500 "quit"'], arguments.datadir, home, OUTPUT_DIR / "demo.log")
        replayed = supertank_health(demo)
        report(SUPERTANK_HEALTH in replayed and any(value < SUPERTANK_HEALTH for value in replayed),
               f"demo replays the fields ({sorted(set(replayed)) or 'none'})")
        report(not bad_lines(demo), "demo plays without errors" + (f": {bad_lines(demo)[0][:90]}" if bad_lines(demo) else ""))

    passed = all(results)
    print(f"\nNet fields check {'passed' if passed else 'FAILED'}. Logs in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
