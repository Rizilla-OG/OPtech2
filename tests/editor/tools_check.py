#!/usr/bin/env python3
"""Editor modder tools check for OpenTech2: picking more than one entity,
nudging, dropping to the floor, copying, linking (target / targetname),
the grid and undo, through the editor's console commands (no window needed).

Hidden single player on base1. editor_picked prints the picked entities as
"EDITOR-PICKED <number> <class> origin=... target=... targetname=..." lines,
with an "EDITOR-STEP <name>" line before each group.

Usage:
  tools_check.py
Log lands in build/editor-tools-check/.
"""

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO_DIR = Path(__file__).resolve().parent.parent.parent
CLIENT_BINARY = REPO_DIR / "build" / "release" / "OpenTech2"
OUTPUT_DIR = REPO_DIR / "build" / "editor-tools-check"
# the data set: run_all.py --data sets OPTECH2_DATA_DIR (classic by default)
DATA_DIR = Path(os.environ.get("OPTECH2_DATA_DIR", Path.home() / ".local/share/Steam/steamapps/common/Quake 2"))

CLIENT_SETTINGS = [
    "+set", "fixedtime", "16667", "+set", "vid_renderer", "soft", "+set", "r_vsync", "0",
    "+set", "cl_maxfps", "60", "+set", "s_initsound", "0",
]


def step(name):
    return [f"echo EDITOR-STEP {name}", "editor_picked"]


TOOL_COMMANDS = [
    # every small health picked at once
    "editor_select_add item_health_small", *step("all-healths"),
    # one health: up 64, then dropped back to the floor
    "editor_select item_health_small", *step("start"),
    "editor_grid 16", "editor_nudge 0 0 64", *step("raised"),
    "editor_drop", *step("dropped"),
    # a copy, one grid step over (16), picked in place of the original
    "editor_copy", *step("copied"),
    # the copy triggers the dead soldier
    "editor_select misc_deadsoldier", *step("soldier"),
    "editor_undo", "editor_redo", *step("after-redo"),
]


def picked_steps(log):
    """{step name: [(number, class, {key: value})]} from the log"""
    steps, current = {}, None
    for line in log.splitlines():
        if line.startswith("EDITOR-STEP "):
            current = line.split()[1]
            steps[current] = []
        elif line.startswith("EDITOR-PICKED ") and current:
            parts = line.split(" ", 3)
            keys = {}
            for chunk in parts[3].split('" '):
                if "=" in chunk:
                    key, value = chunk.split("=", 1)
                    keys[key.strip()] = value.strip().strip('"')
            steps[current].append((int(parts[1]), parts[2], keys))
    return steps


def origin_of(entry):
    return [float(value) for value in entry[2]["origin"].split()]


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

    with tempfile.TemporaryDirectory(prefix="optech2-editor-tools-") as home:
        game_dir = Path(home) / ".local" / "share" / "OpenTech2" / "baseq2"
        game_dir.mkdir(parents=True)
        (game_dir / "tools.cfg").write_text("\n".join(TOOL_COMMANDS) + "\n")
        (game_dir / "link.cfg").write_text("")
        (game_dir / "c.cfg").write_text("\n".join([
            "map base1", 'delay 5000 "exec tools.cfg"', 'delay 5200 "exec link.cfg"', 'delay 5400 "quit"']) + "\n")
        environment = dict(os.environ, HOME=home, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")

        # first run: find the soldier's number, then link to it in a second run
        log_path = OUTPUT_DIR / "tools.log"
        with open(log_path, "w") as log_file:
            subprocess.run([str(CLIENT_BINARY), "-datadir", str(DATA_DIR), *CLIENT_SETTINGS, "+exec", "c.cfg"],
                           env=environment, stdout=log_file, stderr=subprocess.STDOUT, timeout=120, check=False)
        log = log_path.read_text(errors="replace").replace("\r", "\n")
        steps = picked_steps(log)
        soldier = steps.get("soldier", [])

        if soldier:
            (game_dir / "link.cfg").write_text("\n".join([
                "editor_select item_health_small", "editor_select_add item_armor_shard",
                f"editor_link {soldier[0][0]}", *step("linked"),
                f"editor_select {soldier[0][0]}", *step("link-target"),
                "editor_undo", f"editor_select {soldier[0][0]}", *step("link-undone"),
            ]) + "\n")
            log_path = OUTPUT_DIR / "link.log"
            with open(log_path, "w") as log_file:
                subprocess.run([str(CLIENT_BINARY), "-datadir", str(DATA_DIR), *CLIENT_SETTINGS, "+exec", "c.cfg"],
                               env=environment, stdout=log_file, stderr=subprocess.STDOUT, timeout=120, check=False)
            link_log = log_path.read_text(errors="replace").replace("\r", "\n")
            steps.update({name: value for name, value in picked_steps(link_log).items()
                          if name.startswith("link")})
            log += link_log

    for name, entries in steps.items():
        print(f"      {name}: {[(number, keys.get('origin'), keys.get('target'), keys.get('targetname')) for number, _, keys in entries][:4]}")

    healths = steps.get("all-healths", [])
    report(len(healths) > 1 and all(entry[1] == "item_health_small" for entry in healths),
           f"select_add picked every small health ({len(healths)})")

    start, raised, dropped, copied = (steps.get(name, []) for name in ("start", "raised", "dropped", "copied"))
    if not (start and raised and dropped and copied):
        report(False, "every step printed its picked entity")
        print(f"\nEditor tools check FAILED. Logs in {OUTPUT_DIR}")
        return 1

    start_origin, raised_origin, dropped_origin = origin_of(start[0]), origin_of(raised[0]), origin_of(dropped[0])
    report(len(start) == 1, "editor_select picks just one")
    report(raised_origin[2] == start_origin[2] + 64 and raised_origin[:2] == start_origin[:2],
           f"nudge moved it up 64 ({start_origin} -> {raised_origin})")
    report(dropped_origin[2] < raised_origin[2] - 32 and dropped_origin[:2] == start_origin[:2],
           f"drop put it back on the floor ({dropped_origin})")
    copy_origin = origin_of(copied[0])
    report(len(copied) == 1 and copied[0][0] != dropped[0][0] and copy_origin[0] == dropped_origin[0] + 16,
           f"copy is a new entity one grid step over ({copy_origin})")
    after_redo = steps.get("after-redo", [])
    report(bool(after_redo) and after_redo[0][0] == steps["soldier"][0][0], "undo / redo keep the selection")

    linked, target, undone = (steps.get(name, []) for name in ("linked", "link-target", "link-undone"))
    name = target[0][2].get("targetname", "") if target else ""
    report(len(linked) >= 2 and name and all(entry[2].get("target") == name for entry in linked),
           f"link: {len(linked)} picked now target \"{name}\"")
    report(bool(undone) and not undone[0][2].get("targetname"), "undo takes the link back")

    errors = [line for line in log.splitlines() if "ERROR" in line]
    report(not errors, "no errors" + (f": {errors[0][:90]}" if errors else ""))

    passed = all(results)
    print(f"\nEditor tools check {'passed' if passed else 'FAILED'}. Logs in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
