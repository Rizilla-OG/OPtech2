#!/usr/bin/env python3
"""Re-release map entities in OpenTech2's stock game: target_healthbar (boss
health bars on the HUD), trigger_health_relay with a monster's healthtarget,
and the other re-release classes Quake II PSX and Call of the Machine maps
use (trigger_coop_relay, trigger_safe_fall, info_nav_lock).

Hidden single player on base1 with a map edits file: a frozen tank with a boss
bar and a relay for half its health. Screenshots of the bar at full health,
after a hit, and after the bar's delay; a Lua script counts the relays and
whether the other classes spawn.

Usage:
  rr_entities_check.py
Screenshots and log land in build/rr-entities-check/.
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
OUTPUT_DIR = REPO_DIR / "build" / "rr-entities-check"
DATA_DIR = Path(os.environ.get("OPTECH2_DATA_DIR", Path.home() / ".local/share/Steam/steamapps/common/Quake 2"))

CLIENT_SETTINGS = [
    "+set", "fixedtime", "16667", "+set", "vid_renderer", "soft", "+set", "r_vsync", "0",
    "+set", "cl_maxfps", "60", "+set", "s_initsound", "0",
    "+set", "r_mode", "-1", "+set", "r_customwidth", "1280", "+set", "r_customheight", "720", "+set", "cl_gun", "0",
]

EDITS = """
{ "edit" "add" "classname" "monster_tank" "origin" "0 -150 40" "angle" "315" "targetname" "boss1" "healthtarget" "halfway" }
{ "edit" "add" "classname" "target_healthbar" "origin" "0 -200 40" "targetname" "showbar" "target" "boss1"
  "message" "Test Tank" "delay" "1" }
{ "edit" "add" "classname" "trigger_always" "origin" "0 -220 40" "target" "showbar" }
{ "edit" "add" "classname" "trigger_health_relay" "origin" "0 -240 40" "targetname" "halfway" "speed" "0.5" }
{ "edit" "add" "classname" "info_nav_lock" "origin" "0 -260 40" "targetname" "lock1" "target" "nothing" }
"""

SCRIPT = """
game.command("hurt", function(p, amount)
  for _, n in ipairs(game.find("monster_tank")) do game.damage(n, tonumber(amount)) end
end)
game.command("count", function(p, label)
  print(string.format("RR-COUNT %s relays=%d locks=%d", label, #game.find("trigger_health_relay"),
    #game.find("info_nav_lock")))
end)
"""


def red_bar_pixels(path):
    """Bright red pixels in the top fifth of the screen (the boss bar)."""
    image = Image.open(path).convert("RGB")
    width, height = image.size
    pixels = image.load()
    count = 0
    for y in range(height // 5):
        for x in range(width // 4, width * 3 // 4):
            red, green, blue = pixels[x, y][:3]
            if red > 180 and green < 60 and blue < 60:
                count += 1
    return count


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
        "set g_monster_freeze 1", "map base1",
        'delay 4000 "god"', 'delay 4050 "notarget"', 'delay 4100 "teleport 175 -365 60 15 133 0"',
        'delay 4500 "count start"', 'delay 4600 "screenshot png"',
        'delay 4800 "hurt 100"', 'delay 5000 "count small-hit"',
        'delay 5100 "hurt 300"', 'delay 5300 "count half"', 'delay 5400 "screenshot png"',
        'delay 5500 "hurt 2000"', 'delay 7500 "screenshot png"', 'delay 7700 "quit"',
    ]

    with tempfile.TemporaryDirectory(prefix="optech2-rr-entities-") as home:
        game_dir = Path(home) / ".local" / "share" / "OpenTech2" / "baseq2"
        (game_dir / "maps").mkdir(parents=True)
        (game_dir / "scripts").mkdir()
        (game_dir / "maps" / "base1.edits").write_text(EDITS)
        (game_dir / "scripts" / "baseq2.lua").write_text(SCRIPT)
        (game_dir / "c.cfg").write_text("\n".join(script) + "\n")
        environment = dict(os.environ, HOME=home, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        log_path = OUTPUT_DIR / "client.log"
        with open(log_path, "w") as log_file:
            subprocess.run([str(CLIENT_BINARY), "-datadir", str(DATA_DIR), *CLIENT_SETTINGS, "+exec", "c.cfg"],
                           env=environment, stdout=log_file, stderr=subprocess.STDOUT, timeout=120, check=False)
        shots = sorted((game_dir / "scrnshot").glob("*.png")) if (game_dir / "scrnshot").exists() else []
        names = ["full", "hit", "gone"]
        for name, shot in zip(names, shots):
            shutil.copy(shot, OUTPUT_DIR / f"{name}.png")

    log = log_path.read_text(errors="replace").replace("\r", "\n")
    counts = {}
    for line in log.splitlines():
        if line.startswith("RR-COUNT "):
            parts = line.split()
            counts[parts[1]] = {key: int(value) for key, value in (part.split("=") for part in parts[2:])}
    print(f"      counts: {counts}")

    report(len(shots) == 3, f"{len(shots)} of 3 screenshots")
    report(counts.get("start", {}).get("relays") == 1 and counts.get("start", {}).get("locks") == 1,
           "trigger_health_relay and info_nav_lock spawn")
    report(counts.get("small-hit", {}).get("relays") == 1, "relay waits while the tank has over half its health")
    report(counts.get("half", {}).get("relays") == 0, "relay fires (and removes itself) under half health")
    if len(shots) == 3:
        full, hit, gone = (red_bar_pixels(OUTPUT_DIR / f"{name}.png") for name in names)
        print(f"      red bar pixels: full {full}, hit {hit}, gone {gone}")
        report(full > 200, "boss bar shown at full health")
        report(0 < hit < full * 0.75, "boss bar shorter after the hit")
        report(gone < 20, "boss bar gone after the tank died and the delay passed")
    errors = [line for line in log.splitlines() if "ERROR" in line or "doesn't have a spawn function" in line]
    report(not errors, "no errors" + (f": {errors[0][:90]}" if errors else ""))

    passed = all(results)
    print(f"\nRe-release entities check {'passed' if passed else 'FAILED'}. Screenshots in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
