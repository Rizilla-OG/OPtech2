#!/usr/bin/env python3
"""Spawn zone check for OpenTech2: misc_spawn_zone, a box volume placed in the
in-game editor, spawns monsters in its box, never more alive at once than its
"count", and stops at its "total".

Hidden single player on base1, monsters frozen. Two zones are added with the
editor's console commands in the start room: soldiers (count 2, no total,
every half second) and gunners (count 5, total 1). A Lua command counts the
soldiers and gunners inside each box a few seconds later, then again after
editor_save and a reload (the zones come from maps/base1.edits).

Usage:
  spawn_zone_check.py
Logs land in build/spawn-zone-check/.
"""

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO_DIR = Path(__file__).resolve().parent.parent.parent
CLIENT_BINARY = REPO_DIR / "build" / "release" / "OpenTech2"
OUTPUT_DIR = REPO_DIR / "build" / "spawn-zone-check"
# the data set: run_all.py --data sets OPTECH2_DATA_DIR (classic by default)
DATA_DIR = Path(os.environ.get("OPTECH2_DATA_DIR", Path.home() / ".local/share/Steam/steamapps/common/Quake 2"))

CLIENT_SETTINGS = [
    "+set", "fixedtime", "16667", "+set", "vid_renderer", "soft", "+set", "r_vsync", "0",
    "+set", "cl_maxfps", "60", "+set", "s_initsound", "0", "+set", "g_monster_freeze", "1",
]
ZONE = (128, -320, 24)       # the start room on base1 (as box_check / edits_check)
HALF = 128                   # zones reach this far on x and y

COUNT_SCRIPT = f"""
local function inside(n)
  local e = game.entity(n)
  return e and e.alive and math.abs(e.x - {ZONE[0]}) <= {HALF + 8} and math.abs(e.y - ({ZONE[1]})) <= {HALF + 8}
end
local function count(classname)
  local found = 0
  for _, n in ipairs(game.find(classname)) do if inside(n) then found = found + 1 end end
  return found
end
game.command("zone_count", function(player, label)
  print(string.format("ZONE-COUNT %s soldiers=%d gunners=%d", label or "?", count("monster_soldier"),
    count("monster_gunner")))
end)
"""

ZONE_COMMANDS = [
    f"editor_add misc_spawn_zone {ZONE[0]} {ZONE[1]} {ZONE[2]}", 'editor_set monsters "monster_soldier"',
    'editor_set count "2"', 'editor_set wait "0.5"',
    f'editor_set mins "-{HALF} -{HALF} -24"', f'editor_set maxs "{HALF} {HALF} 96"',
    f"editor_add misc_spawn_zone {ZONE[0]} {ZONE[1]} {ZONE[2]}", 'editor_set monsters "monster_gunner"',
    'editor_set count "5"', 'editor_set total "1"', 'editor_set wait "0.5"',
    f'editor_set mins "-{HALF} -{HALF} -24"', f'editor_set maxs "{HALF} {HALF} 96"',
    "editor_save",
]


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

    with tempfile.TemporaryDirectory(prefix="optech2-zone-") as home:
        game_dir = Path(home) / ".local" / "share" / "OpenTech2" / "baseq2"
        (game_dir / "scripts").mkdir(parents=True)
        (game_dir / "scripts" / "baseq2.lua").write_text(COUNT_SCRIPT)
        (game_dir / "zones.cfg").write_text("\n".join(ZONE_COMMANDS) + "\n")
        (game_dir / "c.cfg").write_text("\n".join([
            "map base1", 'delay 3000 "zone_count before"', 'delay 3100 "exec zones.cfg"',
            'delay 9000 "zone_count live"', 'delay 9100 "map base1"', 'delay 16000 "zone_count reloaded"',
            'delay 16100 "quit"']) + "\n")
        environment = dict(os.environ, HOME=home, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        log_path = OUTPUT_DIR / "zone.log"
        with open(log_path, "w") as log_file:
            subprocess.run([str(CLIENT_BINARY), "-datadir", str(DATA_DIR), *CLIENT_SETTINGS, "+exec", "c.cfg"],
                           env=environment, stdout=log_file, stderr=subprocess.STDOUT, timeout=120, check=False)
        log = log_path.read_text(errors="replace").replace("\r", "\n")
        edits_file = game_dir / "maps" / "base1.edits"
        if edits_file.exists():
            shutil.copy(edits_file, OUTPUT_DIR / "base1.edits")

    counts = {}
    for line in log.splitlines():
        at = line.find("ZONE-COUNT ")
        if at >= 0:
            parts = line[at:].split()
            counts[parts[1]] = {key: int(value) for key, value in (part.split("=") for part in parts[2:])}
    for label, values in counts.items():
        print(f"      {label}: {values}")

    before, live, reloaded = counts.get("before", {}), counts.get("live", {}), counts.get("reloaded", {})
    report(bool(before) and bool(live) and bool(reloaded), "counted before, live and after the reload")
    base_soldiers, base_gunners = before.get("soldiers", 0), before.get("gunners", 0)
    for label, values in (("live", live), ("reloaded", reloaded)):
        report(values.get("soldiers", 0) - base_soldiers == 2,
               f"{label}: the soldier zone keeps 2 alive ({values.get('soldiers')} with {base_soldiers} of the map's)")
        report(values.get("gunners", 0) - base_gunners == 1,
               f"{label}: the gunner zone stops at its total of 1 ({values.get('gunners')})")
    report("isn't a monster" not in log, "every zone classname spawned a monster")
    errors = [line for line in log.splitlines() if "ERROR" in line]
    report(not errors, "no errors" + (f": {errors[0][:90]}" if errors else ""))

    passed = all(results)
    print(f"\nSpawn zone check {'passed' if passed else 'FAILED'}. Logs in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
