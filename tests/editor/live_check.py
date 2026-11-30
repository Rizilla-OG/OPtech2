#!/usr/bin/env python3
"""Live editing check for OpenTech2: the in-game editor's changes reach the
running level through the game library (optech2_edit), with no reload.

Hidden single player on base1, editor console commands: a dead soldier is
moved twice, an armor shard added, then three undos; after a save and a load
it is moved and deleted. A Lua script reports what the level holds after each
step (counts, and the soldier's / shard's place).

Usage:
  live_check.py
Log lands in build/live-check/.
"""

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO_DIR = Path(__file__).resolve().parent.parent.parent
CLIENT_BINARY = REPO_DIR / "build" / "release" / "OpenTech2"
OUTPUT_DIR = REPO_DIR / "build" / "live-check"
DATA_DIR = Path(os.environ.get("OPTECH2_DATA_DIR", Path.home() / ".local/share/Steam/steamapps/common/Quake 2"))

CLIENT_SETTINGS = [
    "+set", "fixedtime", "16667", "+set", "vid_renderer", "soft", "+set", "r_vsync", "0",
    "+set", "cl_maxfps", "60", "+set", "s_initsound", "0",
]

SCRIPT = """
game.command("where", function(p, label)
  local s = "LIVE " .. label
  for _, c in ipairs({"misc_deadsoldier", "item_armor_shard"}) do
    local list = game.find(c)
    local at = "-"
    for _, n in ipairs(list) do
      local e = game.entity(n)
      if e and math.abs(e.x - 128) < 2 then at = string.format("%.0f", e.y) end
      if e and math.abs(e.x) < 2 and math.abs(e.y + 150) < 2 then at = "added" end
    end
    s = s .. " " .. c .. "=" .. #list .. ":" .. at
  end
  print(s)
end)
"""

STEPS = [
    ("move", ["editor_select misc_deadsoldier", 'editor_set origin "128 -320 24"']),
    ("move2", ["editor_select misc_deadsoldier", 'editor_set origin "128 -330 24"']),
]


def run(home, game_dir, script):
    (game_dir / "c.cfg").write_text("\n".join(script) + "\n")
    environment = dict(os.environ, HOME=home, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    log_path = OUTPUT_DIR / "client.log"
    with open(log_path, "a") as log_file:
        subprocess.run([str(CLIENT_BINARY), "-datadir", str(DATA_DIR), *CLIENT_SETTINGS, "+exec", "c.cfg"],
                       env=environment, stdout=log_file, stderr=subprocess.STDOUT, timeout=120, check=False)
    return log_path.read_text(errors="replace").replace("\r", "\n")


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

    with tempfile.TemporaryDirectory(prefix="optech2-live-") as home:
        game_dir = Path(home) / ".local" / "share" / "OpenTech2" / "baseq2"
        (game_dir / "scripts").mkdir(parents=True)
        (game_dir / "scripts" / "baseq2.lua").write_text(SCRIPT)
        for name, commands in STEPS:
            (game_dir / f"{name}.cfg").write_text("\n".join(commands) + "\n")
        log = run(home, game_dir, [
            "set g_monster_freeze 1", "map base1",
            'delay 4000 "where start"', 'delay 4100 "exec move.cfg"', 'delay 4300 "where moved"',
            'delay 4400 "editor_add item_armor_shard 0 -150 64"', 'delay 4600 "where added"',
            'delay 4700 "exec move2.cfg"', 'delay 4900 "where moved2"',
            'delay 5000 "editor_undo"', 'delay 5200 "where undo1"',
            'delay 5300 "editor_undo"', 'delay 5500 "where undo2"',
            'delay 5600 "editor_undo"', 'delay 5800 "where undo3"',
            'delay 5900 "save livecheck"', 'delay 6500 "load livecheck"', 'delay 9000 "where loaded"',
            'delay 9100 "exec move2.cfg"', 'delay 9300 "where loaded-moved"',
            'delay 9400 "editor_delete"', 'delay 9600 "where deleted"', 'delay 9700 "quit"'])

    states = {}
    for line in log.splitlines():
        if line.startswith("LIVE "):
            parts = line.split()
            states[parts[1]] = dict(part.split("=") for part in parts[2:])
    for label, state in states.items():
        print(f"      {label}: {state}")

    def state(label, classname):
        return states.get(label, {}).get(classname, "?")

    soldiers = state("start", "misc_deadsoldier").split(":")[0]
    shards = state("start", "item_armor_shard").split(":")[0]
    report(soldiers.isdigit(), f"counted the level ({soldiers} dead soldiers, {shards} shards)")
    if not soldiers.isdigit():
        print(f"\nLive editing check FAILED. Log in {OUTPUT_DIR}")
        return 1
    more = str(int(shards) + 1)
    report(state("moved", "misc_deadsoldier") == f"{soldiers}:-320", "a move moves the real entity, no copy")
    report(state("added", "item_armor_shard") == f"{more}:added", "an added item spawns at once")
    report(state("moved2", "misc_deadsoldier") == f"{soldiers}:-330", "a second move replaces the moved one")
    report(state("undo1", "misc_deadsoldier") == f"{soldiers}:-320", "undo moves it back")
    report(state("undo2", "item_armor_shard") == f"{shards}:-", "undo removes the added item")
    report(state("undo3", "misc_deadsoldier") == f"{soldiers}:-", "undo puts it back where the map has it")
    report(state("loaded-moved", "misc_deadsoldier") == f"{soldiers}:-330",
           "after loading a save, a move replaces the entity (no copy)")
    report(state("deleted", "misc_deadsoldier") == f"{int(soldiers) - 1}:-", "delete removes it from the level")
    errors = [line for line in log.splitlines() if "ERROR" in line]
    report(not errors, "no errors" + (f": {errors[0][:90]}" if errors else ""))

    passed = all(results)
    print(f"\nLive editing check {'passed' if passed else 'FAILED'}. Log in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
