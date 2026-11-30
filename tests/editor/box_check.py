#!/usr/bin/env python3
"""Box volume check for OpenTech2: a trigger with no brushes, its box in the
"mins" and "maxs" keys around its origin (placed in the in-game editor, no
compile), works in the game.

Hidden single player on base1. The first run finds where the player starts. The
second adds a trigger_hurt box around it with the editor's console commands:
live, the player takes damage at once; after editor_save and a reload (the box
comes from maps/base1.edits) the player takes damage again. A Lua command
prints the player's health.

Usage:
  box_check.py
Logs land in build/box-check/.
"""

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO_DIR = Path(__file__).resolve().parent.parent.parent
CLIENT_BINARY = REPO_DIR / "build" / "release" / "OpenTech2"
OUTPUT_DIR = REPO_DIR / "build" / "box-check"
# the data set: run_all.py --data sets OPTECH2_DATA_DIR (classic by default)
DATA_DIR = Path(os.environ.get("OPTECH2_DATA_DIR", Path.home() / ".local/share/Steam/steamapps/common/Quake 2"))

CLIENT_SETTINGS = [
    "+set", "fixedtime", "16667", "+set", "vid_renderer", "soft", "+set", "r_vsync", "0",
    "+set", "cl_maxfps", "60", "+set", "s_initsound", "0",
]

HEALTH_SCRIPT = """
game.command("box_health", function(player, label)
  local e = game.entity(1)
  print(string.format("BOX-HEALTH %s %d %.0f %.0f %.0f", label or "?", e and e.health or -1, e and e.x or 0, e and e.y or 0, e and e.z or 0))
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


def healths(log):
    found = {}
    for line in log.splitlines():
        if line.startswith("BOX-HEALTH "):
            parts = line.split()
            found[parts[1]] = int(parts[2])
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

    with tempfile.TemporaryDirectory(prefix="optech2-box-") as home:
        game_dir = Path(home) / ".local" / "share" / "OpenTech2" / "baseq2"
        (game_dir / "scripts").mkdir(parents=True)
        (game_dir / "scripts" / "baseq2.lua").write_text(HEALTH_SCRIPT)

        log1 = run_client(home, game_dir, [
            "map base1", 'delay 3000 "box_health start"', 'delay 3200 "quit"'], "find.log")
        start = next((line.split() for line in log1.splitlines() if line.startswith("BOX-HEALTH start ")), [])
        origin = " ".join(start[3:6]) if len(start) >= 6 else ""
        report(bool(origin), f"found where the player starts ({origin})")
        if not origin:
            print(f"\nBox check FAILED. Logs in {OUTPUT_DIR}")
            return 1

        (game_dir / "box.cfg").write_text("\n".join([
            f"editor_add trigger_hurt {origin}", 'editor_set dmg "5"', 'editor_set mins "-48 -48 -64"',
            'editor_set maxs "48 48 64"', "editor_picked", "editor_save"]) + "\n")
        log2 = run_client(home, game_dir, [
            "map base1", 'delay 3000 "box_health before"', 'delay 3100 "exec box.cfg"',
            'delay 5000 "box_health live"', 'delay 5100 "map base1"', 'delay 8000 "box_health reloaded"',
            'delay 8100 "quit"'], "box.log")
        edits_file = game_dir / "maps" / "base1.edits"
        edits_text = edits_file.read_text() if edits_file.exists() else ""
        if edits_file.exists():
            shutil.copy(edits_file, OUTPUT_DIR / "base1.edits")

    found = healths(log2)
    print(f"      health: {found}")
    report(found.get("before") == 100, "full health before the box")
    report(0 <= found.get("live", 100) < 100, f"the box hurts at once, live ({found.get('live')})")
    report('"mins" "-48 -48 -64"' in edits_text and '"maxs" "48 48 64"' in edits_text,
           "the edits file keeps the box keys")
    report(0 <= found.get("reloaded", 100) < 100, f"the box hurts after a reload from the edits file ({found.get('reloaded')})")
    report("has no brushes and no box" not in log2, "the game took the box (no missing-shape warning)")
    errors = [line for log in (log1, log2) for line in log.splitlines() if "ERROR" in line]
    report(not errors, "no errors" + (f": {errors[0][:90]}" if errors else ""))

    passed = all(results)
    print(f"\nBox check {'passed' if passed else 'FAILED'}. Logs in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
