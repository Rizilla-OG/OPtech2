#!/usr/bin/env python3
"""Map edit file check for OpenTech2: the editor's changes to a map
(maps/<map>.edits, common/edits.c) spawn when the map loads, and editor_bake
and editor_export write them into the user's copy of the map / an entity file.

Hidden single player on base1, editor console commands (no window needed):
a dead soldier is moved and turned, the first small health deleted, an armor
shard added; the edits file is saved and the level reloaded. A Lua script
counts what spawned: before, after the reload, after editor_bake (in the same
run, and in a fresh one from the baked .bsp) and from editor_export's .ent.

Usage:
  edits_check.py
Log and files land in build/edits-check/.
"""

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO_DIR = Path(__file__).resolve().parent.parent.parent
CLIENT_BINARY = REPO_DIR / "build" / "release" / "OpenTech2"
OUTPUT_DIR = REPO_DIR / "build" / "edits-check"
# the data set: run_all.py --data sets OPTECH2_DATA_DIR (classic by default)
DATA_DIR = Path(os.environ.get("OPTECH2_DATA_DIR", Path.home() / ".local/share/Steam/steamapps/common/Quake 2"))

CLIENT_SETTINGS = [
    "+set", "fixedtime", "16667", "+set", "vid_renderer", "soft", "+set", "r_vsync", "0",
    "+set", "cl_maxfps", "60", "+set", "s_initsound", "0",
]
DEAD_SPOT = "128 -320 24"     # open room on base1 (as healthbars_check.py)
SHARD_SPOT = "192 -300 40"  # 64 units from the player at DEAD_SPOT: a loose item's touch box follows its model

# counts what spawned: a dead soldier at DEAD_SPOT, small healths, a shard at SHARD_SPOT
COUNT_SCRIPT = """
local function near(n, x, y)
  local e = game.entity(n)
  -- 16: a placed item settles as a rigid body (g_physics_items), so it can shift a little
  return e and math.abs(e.x - x) < 16 and math.abs(e.y - y) < 16
end
game.command("edits_count", function(player, label)
  local dead, shard = 0, 0
  for _, n in ipairs(game.find("misc_deadsoldier")) do if near(n, 128, -320) then dead = dead + 1 end end
  for _, n in ipairs(game.find("item_armor_shard")) do if near(n, 192, -300) then shard = shard + 1 end end
  print(string.format("EDITS-COUNT %s dead=%d health=%d shard=%d", label or "?", dead,
    #game.find("item_health_small"), shard))
end)
"""

EDIT_COMMANDS = [
    "editor_select misc_deadsoldier", f'editor_set origin "{DEAD_SPOT}"', 'editor_set angle "90"',
    "editor_select item_health_small", "editor_delete",
    f"editor_add item_armor_shard {SHARD_SPOT}", "editor_save",
]


def run_client(home, game_dir, script, log_name):
    (game_dir / "c.cfg").write_text("\n".join(script) + "\n")
    environment = dict(os.environ, HOME=home, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    log_path = OUTPUT_DIR / log_name
    with open(log_path, "w") as log_file:
        subprocess.run([str(CLIENT_BINARY), "-datadir", str(DATA_DIR), *CLIENT_SETTINGS, "+exec", "c.cfg"],
                       env=environment, stdout=log_file, stderr=subprocess.STDOUT, timeout=120, check=False)
    log = log_path.read_text(errors="replace").replace("\r", "\n")
    counts = {}
    for line in log.splitlines():
        if line.startswith("EDITS-COUNT "):
            parts = line.split()
            counts[parts[1]] = {key: int(value) for key, value in (part.split("=") for part in parts[2:])}
    return log, counts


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

    with tempfile.TemporaryDirectory(prefix="optech2-edits-") as home:
        game_dir = Path(home) / ".local" / "share" / "OpenTech2" / "baseq2"
        maps_dir = game_dir / "maps"
        (game_dir / "scripts").mkdir(parents=True)
        (game_dir / "scripts" / "baseq2.lua").write_text(COUNT_SCRIPT)
        (game_dir / "edits.cfg").write_text("\n".join(EDIT_COMMANDS) + "\n")

        # edit, save, reload, bake
        log1, counts = run_client(home, game_dir, [
            "map base1", 'delay 5000 "edits_count before"', 'delay 5100 "exec edits.cfg"',
            'delay 5300 "editor_reload"', 'delay 10000 "edits_count edited"', 'delay 10100 "editor_bake"',
            'delay 15000 "edits_count baked"', 'delay 15100 "quit"'], "edit-bake.log")
        baked_files = sorted(path.name for path in maps_dir.iterdir()) if maps_dir.exists() else []
        if (maps_dir / "base1.edits.baked").exists():
            shutil.copy(maps_dir / "base1.edits.baked", OUTPUT_DIR / "base1.edits")

        # the baked map in a fresh run
        log2, fresh = run_client(home, game_dir, [
            "map base1", 'delay 5000 "edits_count fresh"', 'delay 5100 "quit"'], "fresh.log")
        counts.update(fresh)

        # back to the edits file, exported as an entity file
        (maps_dir / "base1.bsp").unlink(missing_ok=True)
        if (maps_dir / "base1.edits.baked").exists():
            (maps_dir / "base1.edits.baked").rename(maps_dir / "base1.edits")
        log3, exported = run_client(home, game_dir, [
            "map base1", 'delay 5000 "editor_export"', 'delay 10000 "edits_count exported"',
            'delay 10100 "quit"'], "export.log")
        counts.update(exported)
        ent_written = (maps_dir / "base1.ent").exists()

    for label, values in counts.items():
        print(f"      {label}: {values}")

    before, edited = counts.get("before"), counts.get("edited")
    report(before is not None and edited is not None, "counted before and after the edits")
    if before is None or edited is None:
        print(f"\nEdits check FAILED. Logs in {OUTPUT_DIR}")
        return 1
    report(before["dead"] == 0 and edited["dead"] == 1, "moved dead soldier spawns at its new place")
    report(edited["health"] == before["health"] - 1, f"deleted health gone ({before['health']} -> {edited['health']})")
    report(before["shard"] == 0 and edited["shard"] == 1, "added armor shard spawns")
    report("edits applied" in log1 and "skipped" not in log1.split("Baked the edits")[0],
           "the server applied the edits file, none skipped")
    report("base1.bsp" in baked_files and "base1.edits.baked" in baked_files and "base1.edits" not in baked_files,
           f"editor_bake wrote maps/base1.bsp, edits file set aside ({', '.join(baked_files)})")
    for label in ("baked", "fresh", "exported"):
        report(counts.get(label) == edited, f"{label}: the same as the edits ({counts.get(label)})")
    report(ent_written, "editor_export wrote maps/base1.ent")
    errors = [line for log in (log1, log2, log3) for line in log.splitlines() if "ERROR" in line]
    report(not errors, "no errors" + (f": {errors[0][:90]}" if errors else ""))

    passed = all(results)
    print(f"\nEdits check {'passed' if passed else 'FAILED'}. Logs in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
