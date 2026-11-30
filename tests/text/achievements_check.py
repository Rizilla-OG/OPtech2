#!/usr/bin/env python3
"""Achievements check for OpenTech2: definitions from defs/<folder>.achievements
(a mod's changes on top of the stock ones), unlocking from every source, the
saved list per game folder, and the OpenTech2-only Ragdoll Physics.

Hidden single player on base1 (classic data, software renderer, temporary
HOME), in a mod folder "achmod" whose defs/achmod.achievements renames one stock
achievement and adds a hidden one of its own:
  - achievement_unlock (developer 1) earns ACH_eou1 once (a second time does
    nothing), shown under the mod's name for it;
  - a Lua script's game.achievement earns the mod's hidden one;
  - a map's target_achievement (fired by a trigger_multiple box volume around
    the player, both added live with the editor's commands) earns ACH_end;
  - a rocket next to a light misc_physics_prop knocks it 256 units: Ragdoll
    Physics;
  - achievements.txt in the mod's user folder holds the four, and
    achievement_reset forgets one.

Usage:
  achievements_check.py
Logs land in build/achievements-check/.
"""

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO_DIR = Path(__file__).resolve().parent.parent.parent
CLIENT_BINARY = REPO_DIR / "build" / "release" / "OpenTech2"
OUTPUT_DIR = REPO_DIR / "build" / "achievements-check"
# the data set: run_all.py --data sets OPTECH2_DATA_DIR (classic by default)
DATA_DIR = Path(os.environ.get("OPTECH2_DATA_DIR", Path.home() / ".local/share/Steam/steamapps/common/Quake 2"))
MOD = "achmod"

CLIENT_SETTINGS = [
    "+set", "fixedtime", "16667", "+set", "vid_renderer", "soft", "+set", "r_vsync", "0",
    "+set", "cl_maxfps", "60", "+set", "s_initsound", "0", "+set", "developer", "1", "+set", "cheats", "1",
    "+set", "game", MOD,
]

MOD_DEFS = """// the mod renames a stock one and adds a secret of its own
{
"id" "ACH_eou1"
"name" "Boots on the Ground"
}
{
"id" "ACHMOD_SECRET"
"name" "Found It"
"description" "The mod's own secret."
"hidden" "1"
}
"""

SCRIPT = 'game.command("secret", function(player) game.achievement(player, "ACHMOD_SECRET") end)\n'

EDITS = [
    # the map's target_achievement, fired by a box trigger around where the player stands
    "editor_add target_achievement 0 0 0", 'editor_set targetname achtest', 'editor_set achievement ACH_end',
    "editor_add trigger_multiple 128 -320 24", 'editor_set target achtest',
    # a light prop ahead of the player, for the rocket
    "editor_add misc_physics_prop 57 -249 8", 'editor_set model "models/objects/barrels/tris.md2"',
    'editor_set mass 5',
]

COMMANDS = [
    "map base1",
    'delay 2500 "achievement_unlock ACH_eou1"',
    'delay 2600 "achievement_unlock ACH_eou1"',
    'delay 2700 "secret"',
    'delay 2800 "exec edits.cfg"',
    'delay 3000 "give rocket launcher"',
    'delay 3050 "give rockets"',
    'delay 3100 "use rocket launcher"',
    'delay 3900 "teleport 128 -320 32 30 135 0"',
    'delay 4100 "+attack"',
    'delay 4200 "-attack"',
    'delay 9500 "echo LIST-START"',
    'delay 9600 "achievements"',
    'delay 9700 "achievement_reset ACH_end"',
    'delay 9800 "quit"',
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

    with tempfile.TemporaryDirectory(prefix="optech2-achievements-") as home:
        mod_dir = Path(home) / ".local" / "share" / "OpenTech2" / MOD
        (mod_dir / "defs").mkdir(parents=True)
        (mod_dir / "scripts").mkdir(parents=True)
        (mod_dir / "defs" / f"{MOD}.achievements").write_text(MOD_DEFS)
        (mod_dir / "scripts" / f"{MOD}.lua").write_text(SCRIPT)
        (mod_dir / "edits.cfg").write_text("\n".join(EDITS) + "\n")
        (mod_dir / "c.cfg").write_text("\n".join(COMMANDS) + "\n")
        environment = dict(os.environ, HOME=home, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        log_path = OUTPUT_DIR / "achievements.log"
        with open(log_path, "w") as log_file:
            subprocess.run(["stdbuf", "-oL", str(CLIENT_BINARY), "-datadir", str(DATA_DIR), *CLIENT_SETTINGS,
                            "+exec", "c.cfg"], env=environment, stdout=log_file, stderr=subprocess.STDOUT,
                           timeout=120, check=False)
        log = log_path.read_text(encoding="utf-8", errors="replace").replace("\r", "\n")
        saved_path = mod_dir / "achievements.txt"
        saved = saved_path.read_text() if saved_path.exists() else ""
        if saved_path.exists():
            shutil.copy(saved_path, OUTPUT_DIR / "achievements.txt")
        base_saved = (Path(home) / ".local" / "share" / "OpenTech2" / "baseq2" / "achievements.txt").exists()

    unlocked = [line.split("Achievement unlocked: ", 1)[1].strip() for line in log.splitlines()
                if "Achievement unlocked: " in line]
    listing = log.split("LIST-START", 1)[1] if "LIST-START" in log else ""
    print(f"      unlocked: {unlocked}")

    report(unlocked.count("Boots on the Ground") == 1,
           "achievement_unlock earns ACH_eou1 once, under the mod's name for it")
    report("Found It" in unlocked, "a Lua script's game.achievement earns the mod's own achievement")
    report("The Makron Falls" in unlocked, "a map's target_achievement (a box trigger fired it) earns ACH_end")
    report("Ragdoll Physics" in unlocked, "a rocket knocking a prop 256 units earns the OpenTech2-only Ragdoll Physics")
    report("[x] ACHMOD_SECRET" in listing and "[ ] OT2_RAGDOLL_PHYSICS" not in listing,
           "the achievements list shows what's earned")
    report(all(id_ in saved for id_ in ("ACH_eou1", "ACHMOD_SECRET", "OT2_RAGDOLL_PHYSICS")) and "ACH_end" not in saved,
           "achievements.txt in the mod's folder keeps them; achievement_reset forgot ACH_end")
    report(not base_saved, "nothing was saved for baseq2 (each game folder keeps its own)")
    errors = [line for line in log.splitlines() if "ERROR" in line or "Signal:" in line or "expected '{'" in line]
    report(not errors, "no errors" + (f": {errors[0][:90]}" if errors else ""))

    passed = all(results)
    print(f"\nAchievements check {'passed' if passed else 'FAILED'}. Logs in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
