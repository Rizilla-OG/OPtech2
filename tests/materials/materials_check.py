#!/usr/bin/env python3
"""Surface material check for OpenTech2: defs/<folder>.materials files
(src/common/materials.c) give textures their material.

Hidden single player on base1, the player looking straight down at the
floor (texture e1u1/metal3_5):
  1. the shipped baseq2.materials: 16 materials; on the re-release data the
     floor's material comes from its .mat file (clank), on the classic data
     it has none,
  2. a mod in fs_mods maps "e1u1/metal*" to a new material with its own
     footsteps and changes an existing one: the floor gets the mod's
     material over the .mat file's, the listing shows both,
  3. a broken block (no name, an unknown key, a name too long) is reported
     with its line and skipped, and the rest of the file still loads.

Usage:
  materials_check.py
Logs land in build/materials-check/.
"""

import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO_DIR = Path(__file__).resolve().parent.parent.parent
CLIENT_BINARY = REPO_DIR / "build" / "release" / "OpenTech2"
OUTPUT_DIR = REPO_DIR / "build" / "materials-check"
# the data set: run_all.py --data sets OPTECH2_DATA_DIR (classic by default)
DATA_DIR = Path(os.environ.get("OPTECH2_DATA_DIR", Path.home() / ".local/share/Steam/steamapps/common/Quake 2"))
RERELEASE_DATA = (DATA_DIR / "Q2Game.kpf").exists()

CLIENT_SETTINGS = [
    "+set", "fixedtime", "16667", "+set", "vid_renderer", "soft", "+set", "r_vsync", "0",
    "+set", "s_initsound", "0",
]
LOOK_DOWN = "128 -320 32 90 135 0"  # base1's first room, facing the floor

MOD_MATERIALS = """// test mod: a new material for base1's floor, and a changed one
{
"name" "testmetal"
"footsteps" "testmod/steps/metal"
"textures" "e1u1/metal*"
}
{
"name" "wood"
"footsteps" "testmod/steps/wood"
}
{
"footsteps" "nobody/steps"
}
{
"name" "boot"
"colour" "red"
}
{
"name" "averyveryverylongname"
}
{
"name" "lastone"
}
"""


def run(home, extra_settings, log_name):
    game_dir = Path(home) / ".local" / "share" / "OpenTech2" / "baseq2"
    game_dir.mkdir(parents=True, exist_ok=True)
    (game_dir / "c.cfg").write_text("\n".join([
        "map base1", f'delay 4000 "teleport {LOOK_DOWN}"', 'delay 4500 "materials"', 'delay 4600 "material"',
        'delay 5000 "quit"']) + "\n")
    environment = dict(os.environ, HOME=home, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    log_path = OUTPUT_DIR / log_name
    with open(log_path, "w") as log_file:
        subprocess.run([str(CLIENT_BINARY), "-datadir", str(DATA_DIR), *CLIENT_SETTINGS, *extra_settings,
                        "+exec", "c.cfg"], env=environment, stdout=log_file, stderr=subprocess.STDOUT,
                       timeout=60, check=False)
    return log_path.read_text(errors="replace").replace("\r", "\n")


def floor_line(log):
    match = re.search(r"^texture (\S+), material (\S+), footsteps (\S+)", log, re.MULTILINE)
    return match.groups() if match else None


def listed(log, name):
    match = re.search(rf"^\s+{name}\s+footsteps (\S+)\s+(\d+) patterns\s+\((\S+)\)", log, re.MULTILINE)
    return match.groups() if match else None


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

    with tempfile.TemporaryDirectory(prefix="optech2-materials-") as home:
        stock = run(home, [], "stock.log")
        count = re.search(r"^(\d+) materials, (\d+) texture patterns", stock, re.MULTILINE)
        report(bool(count) and count.group(1) == "16", f"shipped materials loaded ({count.group(1) if count else 'none'})")
        floor = floor_line(stock)
        wanted = "clank" if RERELEASE_DATA else "(none)"
        report(bool(floor) and floor[0] == "e1u1/metal3_5" and floor[1] == wanted,
               f"base1 floor: {floor[0] + ' is ' + floor[1] if floor else 'not found'} (wanted {wanted})")

        mod_defs = Path(home) / ".local" / "share" / "OpenTech2" / "testmat" / "defs"
        mod_defs.mkdir(parents=True)
        (mod_defs / "testmat.materials").write_text(MOD_MATERIALS)
        modded = run(home, ["+set", "fs_mods", "testmat"], "mod.log")
        floor = floor_line(modded)
        report(bool(floor) and floor[1] == "testmetal" and floor[2] == "testmod/steps/metal",
               f"the mod's pattern wins: {floor[1] + ', footsteps ' + floor[2] if floor else 'not found'}")
        wood = listed(modded, "wood")
        report(bool(wood) and wood[0] == "testmod/steps/wood" and "testmat" in wood[2],
               f"the mod changes an existing material ({wood[0] if wood else 'not listed'})")
        report(bool(listed(modded, "lastone")), "blocks after the broken ones still load")
        warnings = [line for line in modded.splitlines() if "testmat.materials, block at line" in line]
        report(any('no "name"' in line for line in warnings), "a block without a name is reported")
        report(any('unknown key "colour"' in line for line in warnings), "an unknown key is reported")
        report(any("longer than 15 letters" in line for line in warnings), "a name that's too long is reported")
        report(not listed(modded, "averyveryverylongname"), "the too-long name is skipped")

        for name, log in (("stock", stock), ("mod", modded)):
            errors = [line for line in log.splitlines() if "ERROR" in line or "FATAL" in line]
            report(not errors, f"no errors ({name})" + (f": {errors[0][:80]}" if errors else ""))

    passed = all(results)
    print(f"\nMaterials check {'passed' if passed else 'FAILED'}. Logs in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
