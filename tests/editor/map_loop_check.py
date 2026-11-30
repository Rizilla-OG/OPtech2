#!/usr/bin/env python3
"""TrenchBroom loop check for OpenTech2: the game watches the .map file of the
level being played; saving it compiles it in the background (ericw-tools) and
the level loads again, with the player back where they stood; editor_compile full
does a release-quality compile.

A small room map is written to the user's maps folder and compiled once. The
game (hidden, single player) loads it, the player is moved, and then the .map
is saved again from outside with a large health added. A Lua command prints
the player's spot and how many large healths there are: before, and after
the loop has compiled and reloaded the level.

Usage:
  map_loop_check.py
Needs ericw-tools in build/tools/ericw-tools (tools/get_ericw_tools.py); skips
without them. Logs land in build/map-loop-check/.
"""

import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "maps"))
import make_limits_map as limits_map  # noqa: E402  (shared .map writing helpers)

REPO_DIR = Path(__file__).resolve().parent.parent.parent
CLIENT_BINARY = REPO_DIR / "build" / "release" / "OpenTech2"
TOOLS_DIR = REPO_DIR / "build" / "tools" / "ericw-tools"
OUTPUT_DIR = REPO_DIR / "build" / "map-loop-check"
# the data set: run_all.py --data sets OPTECH2_DATA_DIR (classic by default)
DATA_DIR = Path(os.environ.get("OPTECH2_DATA_DIR", Path.home() / ".local/share/Steam/steamapps/common/Quake 2"))
MAP_NAME = "optech2_loop"
MOVED_TO = (192, 192, 25)

# the real clock: the compile runs in real time, and the .map is saved while the game plays
CLIENT_SETTINGS = [
    "+set", "vid_renderer", "soft", "+set", "r_vsync", "0",
    "+set", "cl_maxfps", "60", "+set", "s_initsound", "0",
]

WHERE_SCRIPT = """
game.command("loop_where", function(player, label)
  local e = game.entity(1)
  print(string.format("LOOP-WHERE %s %.0f %.0f %.0f healths=%d", label or "?", e.x, e.y, e.z,
    #game.find("item_health_large")))
end)
"""


def map_text(with_health):
    size, height, wall = 384, 256, 32
    box = limits_map.box_brush
    brushes = [
        box((-size - wall, -size - wall, -wall), (size + wall, size + wall, 0), limits_map.FLOOR_TEXTURE),
        box((-size - wall, -size - wall, height), (size + wall, size + wall, height + wall), limits_map.CEILING_TEXTURE),
        box((-size - wall, -size - wall, 0), (size + wall, -size, height), limits_map.WALL_TEXTURE),
        box((-size - wall, size, 0), (size + wall, size + wall, height), limits_map.WALL_TEXTURE),
        box((-size - wall, -size, 0), (-size, size, height), limits_map.WALL_TEXTURE),
        box((size, -size, 0), (size + wall, size, height), limits_map.WALL_TEXTURE),
    ]
    entity = limits_map.entity
    entities = [
        entity({"classname": "worldspawn", "message": "OpenTech2 TrenchBroom loop test"}, brushes),
        entity({"classname": "info_player_start", "origin": "0 -256 25", "angle": "90"}),
        entity({"classname": "light", "origin": "0 0 200", "light": "800"}),
    ]
    if with_health:
        entities.append(entity({"classname": "item_health_large", "origin": "-128 0 16"}))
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

    with tempfile.TemporaryDirectory(prefix="optech2-loop-") as home:
        game_dir = Path(home) / ".local" / "share" / "OpenTech2" / "baseq2"
        maps_dir = game_dir / "maps"
        (game_dir / "scripts").mkdir(parents=True)
        maps_dir.mkdir(parents=True)
        (game_dir / "scripts" / "baseq2.lua").write_text(WHERE_SCRIPT)
        map_path = maps_dir / f"{MAP_NAME}.map"
        map_path.write_text(map_text(False))

        # the first compile, by hand
        game_paths = ["-basedir", str(DATA_DIR / "baseq2"), "-gamedir", str(DATA_DIR / "baseq2")]
        for tool in (["qbsp", "-qbism", "-subdivide", "240", *game_paths, str(map_path), str(maps_dir / f"{MAP_NAME}.bsp")],
                     ["light", *game_paths, str(maps_dir / f"{MAP_NAME}.bsp")]):
            subprocess.run([str(TOOLS_DIR / tool[0]), *tool[1:]], capture_output=True, check=True)

        (game_dir / "c.cfg").write_text("\n".join([
            f"map {MAP_NAME}", 'delay 3000 "loop_where before"',
            f'delay 3200 "teleport {MOVED_TO[0]} {MOVED_TO[1]} {MOVED_TO[2]} 0 0 0"',
            'delay 4000 "loop_where moved"', 'delay 20000 "loop_where after"',
            'delay 20200 "editor_compile full"', 'delay 32000 "loop_where full"', 'delay 32200 "quit"']) + "\n")
        environment = dict(os.environ, HOME=home, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        log_path = OUTPUT_DIR / "loop.log"
        with open(log_path, "w") as log_file:
            # line-buffered output: the check reads the log while the game runs
            game = subprocess.Popen(["stdbuf", "-oL", str(CLIENT_BINARY), "-datadir", str(DATA_DIR), *CLIENT_SETTINGS, "+exec", "c.cfg"],
                                    env=environment, stdout=log_file, stderr=subprocess.STDOUT)
            # once the player has moved, the .map is saved again "in TrenchBroom"
            deadline = time.monotonic() + 60
            while time.monotonic() < deadline and "LOOP-WHERE moved" not in log_path.read_text(errors="replace"):
                time.sleep(0.2)
            time.sleep(1.5)  # a new modification time, whatever the file system's resolution
            map_path.write_text(map_text(True))
            try:
                game.wait(timeout=120)
            except subprocess.TimeoutExpired:
                game.kill()
        log = log_path.read_text(errors="replace").replace("\r", "\n")
        compile_log = maps_dir / "compile" / f"{MAP_NAME}.log"
        if compile_log.exists():
            shutil.copy(compile_log, OUTPUT_DIR / "compile.log")

    where = {}
    for line in log.splitlines():
        at = line.find("LOOP-WHERE ")
        if at >= 0:
            parts = line[at:].split()
            where[parts[1]] = ([float(value) for value in parts[2:5]], int(parts[5].split("=")[1]))
    for label, values in where.items():
        print(f"      {label}: {values}")
    loop_lines = [line for line in log.splitlines() if "TrenchBroom loop:" in line]
    for line in loop_lines:
        print(f"      {line.strip()[:110]}")

    before, moved, after = where.get("before"), where.get("moved"), where.get("after")
    report(bool(before and moved and after), "the player's spot read before, after the move and after the reload")
    report(any("watching" in line for line in loop_lines) or "fast compile of" in log, "the loop found the level's .map")
    report(any("compile done" in line for line in loop_lines), "saving the .map ran a fast compile")
    report(any("full compile done" in line for line in loop_lines) and where.get("full", ([], 0))[1] == 1,
           "editor_compile full compiled and reloaded it too")
    if before and after:
        report(before[1] == 0 and after[1] == 1, f"the reloaded level has the health added in the .map ({after[1]})")
    if moved and after:
        report(abs(after[0][0] - moved[0][0]) < 8 and abs(after[0][1] - moved[0][1]) < 8,
               f"the player is back where they stood ({after[0]})")
    errors = [line for line in log.splitlines() if "ERROR" in line or "failed (exit" in line]
    report(not errors, "no errors" + (f": {errors[0][:90]}" if errors else ""))

    passed = all(results)
    print(f"\nTrenchBroom loop check {'passed' if passed else 'FAILED'}. Logs in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
