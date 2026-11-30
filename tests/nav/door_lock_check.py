#!/usr/bin/env python3
"""Door lock check for OpenTech2: monster navigation avoids a door locked for
navigation (the re-release's rule: a func_door with a targetname starts
locked; an info_nav_lock fired at it toggles that).

A small map is made and compiled: two rooms joined by one doorway, closed by
a func_door "d1" (a targetname, so locked), and an info_nav_lock "unlock"
aimed at it. Hidden single player, editor and nav commands:
  - nav_path from the first room to the second finds no way through;
  - a trigger_once box around the player (added live) fires "unlock";
  - nav_path then goes through the doorway.

Usage:
  door_lock_check.py
Needs ericw-tools (python3 tools/get_ericw_tools.py); skips without them.
Logs land in build/door-lock-check/.
"""

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "maps"))
import make_limits_map as limits_map  # noqa: E402  (shared .map writing helpers)

REPO_DIR = Path(__file__).resolve().parent.parent.parent
CLIENT_BINARY = REPO_DIR / "build" / "release" / "OpenTech2"
TOOLS_DIR = REPO_DIR / "build" / "tools" / "ericw-tools"
OUTPUT_DIR = REPO_DIR / "build" / "door-lock-check"
DATA_DIR = Path(os.environ.get("OPTECH2_DATA_DIR", Path.home() / ".local/share/Steam/steamapps/common/Quake 2"))
MAP_NAME = "optech2_doorlock"
START = (-256, 0, 25)
GOAL = (256, 0, 25)

CLIENT_SETTINGS = [
    "+set", "fixedtime", "16667", "+set", "vid_renderer", "soft", "+set", "r_vsync", "0",
    "+set", "cl_maxfps", "60", "+set", "s_initsound", "0", "+set", "g_monster_freeze", "1",
]


def map_text():
    box, wall, height, size = limits_map.box_brush, 32, 192, 384
    floor, ceiling, walls = limits_map.FLOOR_TEXTURE, limits_map.CEILING_TEXTURE, limits_map.WALL_TEXTURE
    brushes = [
        box((-size - wall, -size - wall, -wall), (size + wall, size + wall, 0), floor),
        box((-size - wall, -size - wall, height), (size + wall, size + wall, height + wall), ceiling),
        box((-size - wall, -size - wall, 0), (size + wall, -size, height), walls),
        box((-size - wall, size, 0), (size + wall, size + wall, height), walls),
        box((-size - wall, -size, 0), (-size, size, height), walls),
        box((size, -size, 0), (size + wall, size, height), walls),
        # the wall between the rooms, with a doorway 128 wide and 128 high
        box((-16, -size, 0), (16, -64, height), walls),
        box((-16, 64, 0), (16, size, height), walls),
        box((-16, -64, 128), (16, 64, height), walls),
    ]
    door = [box((-8, -64, 0), (8, 64, 128), limits_map.MARKER_TEXTURE)]
    entity = limits_map.entity
    entities = [
        entity({"classname": "worldspawn", "message": "OpenTech2 door lock test"}, brushes),
        entity({"classname": "info_player_start", "origin": f"{START[0]} {START[1]} {START[2]}", "angle": "0"}),
        entity({"classname": "light", "origin": "-192 0 160", "light": "600"}),
        entity({"classname": "light", "origin": "192 0 160", "light": "600"}),
        entity({"classname": "func_door", "targetname": "d1", "angle": "-1", "speed": "100"}, door),
        entity({"classname": "info_nav_lock", "targetname": "unlock", "target": "d1", "origin": "-64 128 16"}),
    ]
    return "\n".join(entities) + "\n"


def main():
    if not CLIENT_BINARY.exists():
        sys.exit(f"Missing {CLIENT_BINARY}. Build first: cmake --workflow --preset default")
    if not any((TOOLS_DIR / name).exists() for name in ("qbsp", "qbsp.exe")):
        print(f"skip: no ericw-tools in {TOOLS_DIR} (python3 tools/get_ericw_tools.py)")
        return 0
    if OUTPUT_DIR.exists():
        shutil.rmtree(OUTPUT_DIR)
    OUTPUT_DIR.mkdir(parents=True)
    results = []

    def report(passed, text):
        results.append(passed)
        print(f"{'ok' if passed else 'FAIL':<6}{text}")

    with tempfile.TemporaryDirectory(prefix="optech2-doorlock-") as home:
        game_dir = Path(home) / ".local" / "share" / "OpenTech2" / "baseq2"
        maps_dir = game_dir / "maps"
        maps_dir.mkdir(parents=True)
        map_path = maps_dir / f"{MAP_NAME}.map"
        map_path.write_text(map_text())
        game_paths = ["-basedir", str(DATA_DIR / "baseq2"), "-gamedir", str(DATA_DIR / "baseq2")]
        bsp_path = maps_dir / f"{MAP_NAME}.bsp"
        for tool in (["qbsp", "-qbism", "-subdivide", "240", *game_paths, str(map_path), str(bsp_path)],
                     ["light", *game_paths, str(bsp_path)]):
            subprocess.run([str(TOOLS_DIR / tool[0]), *tool[1:]], capture_output=True, check=True)

        path = f"{START[0]} {START[1]} {START[2]} {GOAL[0]} {GOAL[1]} {GOAL[2]}"
        (game_dir / "unlock.cfg").write_text("\n".join([
            f"editor_add trigger_once {START[0]} {START[1]} {START[2]}", "editor_set target unlock"]) + "\n")
        (game_dir / "c.cfg").write_text("\n".join([
            f"map {MAP_NAME}", 'delay 3000 "echo PATH locked"', f'delay 3100 "nav_path {path}"',
            'delay 3200 "exec unlock.cfg"', 'delay 3800 "echo PATH unlocked"', f'delay 3900 "nav_path {path}"',
            'delay 4100 "quit"']) + "\n")
        environment = dict(os.environ, HOME=home, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        log_path = OUTPUT_DIR / "doorlock.log"
        with open(log_path, "w") as log_file:
            subprocess.run([str(CLIENT_BINARY), "-datadir", str(DATA_DIR), *CLIENT_SETTINGS, "+exec", "c.cfg"],
                           env=environment, stdout=log_file, stderr=subprocess.STDOUT, timeout=120, check=False)
        log = log_path.read_text(errors="replace").replace("\r", "\n")

    results_by_label, label = {}, None
    for line in log.splitlines():
        if line.startswith("PATH "):
            label = line.split()[1]
        elif line.startswith("nav_path ") and label:
            results_by_label[label] = line.strip()
            label = None
    for key, value in results_by_label.items():
        print(f"      {key}: {value}")

    locked, unlocked = results_by_label.get("locked", ""), results_by_label.get("unlocked", "")
    report(bool(locked) and not locked.startswith("nav_path found"),
           "while the door is locked, no path goes through it")
    report(unlocked.startswith("nav_path found"), "after info_nav_lock unlocks it, the path goes through the doorway")
    errors = [line for line in log.splitlines() if "ERROR" in line]
    report(not errors, "no errors" + (f": {errors[0][:90]}" if errors else ""))

    passed = all(results)
    print(f"\nDoor lock check {'passed' if passed else 'FAILED'}. Logs in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
