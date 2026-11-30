#!/usr/bin/env python3
"""Lua zone check for OpenTech2: trigger_lua, a box volume placed in the
in-game editor, sends Lua scripts "zone_enter" when a player goes in and
"zone_leave" when they come out.

Hidden single player on base1. A trigger_lua box named "hall" is added around
where the player starts (live, with the editor's console commands): the
script hears zone_enter. The player teleports away: zone_leave. Then
editor_save and a reload (the zone comes from maps/base1.edits): zone_enter
again.

Usage:
  lua_zone_check.py
Logs land in build/lua-zone-check/.
"""

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO_DIR = Path(__file__).resolve().parent.parent.parent
CLIENT_BINARY = REPO_DIR / "build" / "release" / "OpenTech2"
OUTPUT_DIR = REPO_DIR / "build" / "lua-zone-check"
# the data set: run_all.py --data sets OPTECH2_DATA_DIR (classic by default)
DATA_DIR = Path(os.environ.get("OPTECH2_DATA_DIR", Path.home() / ".local/share/Steam/steamapps/common/Quake 2"))

CLIENT_SETTINGS = [
    "+set", "fixedtime", "16667", "+set", "vid_renderer", "soft", "+set", "r_vsync", "0",
    "+set", "cl_maxfps", "60", "+set", "s_initsound", "0", "+set", "g_monster_freeze", "1",
]

EVENT_SCRIPT = """
game.on("zone_enter", function(zone, player) print("ZONE-EVENT enter " .. zone .. " " .. player) end)
game.on("zone_leave", function(zone, player) print("ZONE-EVENT leave " .. zone .. " " .. player) end)
game.command("where", function(player)
  local e = game.entity(1)
  print(string.format("ZONE-WHERE %.0f %.0f %.0f", e.x, e.y, e.z))
end)
"""


def run_client(home, game_dir, script, log_name):
    (game_dir / "c.cfg").write_text("\n".join(script) + "\n")
    environment = dict(os.environ, HOME=home, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    log_path = OUTPUT_DIR / log_name
    with open(log_path, "w") as log_file:
        subprocess.run([str(CLIENT_BINARY), "-datadir", str(DATA_DIR), *CLIENT_SETTINGS, "+exec", "c.cfg"],
                       env=environment, stdout=log_file, stderr=subprocess.STDOUT, timeout=120, check=False)
    return log_path.read_text(errors="replace").replace("\r", "\n")


def events(log):
    found = []
    for line in log.splitlines():
        at = line.find("ZONE-EVENT ")
        if at >= 0:
            found.append(" ".join(line[at:].split()[1:3]))
        elif "ZONE-MARK " in line:
            found.append(line[line.find("ZONE-MARK "):].split()[1])
    return found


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

    with tempfile.TemporaryDirectory(prefix="optech2-luazone-") as home:
        game_dir = Path(home) / ".local" / "share" / "OpenTech2" / "baseq2"
        (game_dir / "scripts").mkdir(parents=True)
        (game_dir / "scripts" / "baseq2.lua").write_text(EVENT_SCRIPT)

        log1 = run_client(home, game_dir, ["map base1", 'delay 3000 "where"', 'delay 3100 "quit"'], "find.log")
        where = next((line.split()[1:4] for line in log1.splitlines() if line.startswith("ZONE-WHERE ")), [])
        report(len(where) == 3, f"found where the player starts ({' '.join(where)})")
        if len(where) != 3:
            print(f"\nLua zone check FAILED. Logs in {OUTPUT_DIR}")
            return 1

        (game_dir / "zone.cfg").write_text("\n".join([
            f"editor_add trigger_lua {' '.join(where)}", 'editor_set zone "hall"', 'editor_set mins "-64 -64 -48"',
            'editor_set maxs "64 64 64"', "editor_save"]) + "\n")
        log2 = run_client(home, game_dir, [
            "map base1", 'delay 3000 "echo ZONE-MARK start"', 'delay 3100 "exec zone.cfg"',
            'delay 4500 "echo ZONE-MARK teleport"', 'delay 4600 "teleport -1768 1536 128"',
            'delay 6000 "echo ZONE-MARK reload"', 'delay 6100 "map base1"', 'delay 10000 "echo ZONE-MARK end"',
            'delay 10100 "quit"'], "zone.log")

    seen = events(log2)
    print(f"      events: {seen}")

    def between(start, end):
        if start not in seen or end not in seen:
            return []
        return seen[seen.index(start) + 1:seen.index(end)]

    report(between("start", "teleport") == ["enter hall"], "zone_enter \"hall\" when the zone appears around the player")
    report(between("teleport", "reload") == ["leave hall"], "zone_leave when the player teleports out")
    report(between("reload", "end") == ["enter hall"], "zone_enter again after a reload from the edits file")
    errors = [line for log in (log1, log2) for line in log.splitlines() if "ERROR" in line or "error" in line.lower()
              and "lua" in line.lower()]
    report(not errors, "no errors" + (f": {errors[0][:90]}" if errors else ""))

    passed = all(results)
    print(f"\nLua zone check {'passed' if passed else 'FAILED'}. Logs in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
