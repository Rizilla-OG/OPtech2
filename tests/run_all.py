#!/usr/bin/env python3
"""Runs every OpenTech2 check and prints one summary.

Each check is its own script under tests/ (see its docstring for what it
tests); this runs them, several at once (--jobs, 6 by default: a full --data both run went from 45 to 14 minutes), keeps each
one's output in build/run-all/<name>.log and exits 1 if any failed.

Running at once: every check plays in its own temporary home and writes its
own build/<name>-check folder, so most can share the machine. What they do
share is held by locks: one run of a script at a time (its classic and @rr
runs share a folder), the multiplayer checks' server ports, and the stock
re-release game the rr-* checks build. The checks that time real speed
(stress-map, network, sound) run alone. The longest checks start first,
by the times the last run saved (build/run-all-times.json). Test maps that a check
needs are built first when missing (needs ericw-tools, tools/get_ericw_tools.py;
without them those checks are skipped).

Kinds of check:
  hidden   hidden window, dummy sound: runs anywhere, also on CI
  window   opens a real GL3 window for a moment
  sound    plays through the real sound device (quietly)

Most checks start the game with "+set fixedtime 16667": every frame is one
60 Hz tick on the engine clock, so "delay" commands land on the same tick each
run and the check doesn't depend on how busy the machine is. Checks that time
real speed (stress-map, network, sound) or run a separate server beside the
client (multiplayer, packet-split, mod-stack) keep the real clock.

Data sets: OpenTech2 runs on the classic Quake II data or the re-release's.
--data picks which the checks use (classic by default, "both" runs each
check that can on both; a second run's results end in "@rr"). The folder
reaches the checks as OPTECH2_DATA_DIR. Checks that choose their own data
(the re-release game library checks, monster-attacks, cgame) run once. A
check made with data="classic" is skipped on the re-release data (none are
today).

Usage:
  run_all.py                 every check (classic data)
  run_all.py --data both     every check on both data sets
  run_all.py --data rerelease  on the re-release data
  run_all.py --headless      only hidden ones (CI, or while you play)
  run_all.py --quick         skip the slow ones (several minutes each)
  run_all.py --only lift pmove   only these (names as in the summary)
  run_all.py --list          list the checks
  run_all.py --jobs 1        one check at a time, as before
  run_all.py --doc-shots     also refresh the shots in docs/screenshots/
                             (without it checks keep their shots in build/)
Build first: cmake --workflow --preset default
"""

import argparse
import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

# optech2: the games the checks start never ask GitHub for updates (curl/update.c)
os.environ["OPTECH2_NO_UPDATE_CHECK"] = "1"

REPO_DIR = Path(__file__).resolve().parent.parent
OUTPUT_DIR = REPO_DIR / "build" / "run-all"
TIMES_FILE = REPO_DIR / "build" / "run-all-times.json"  # optech2: each run's seconds last time, longest first
CLIENT_BINARY = REPO_DIR / "build" / "release" / "OpenTech2"
MAPS_DIR = REPO_DIR / "build" / "maps"
TOOLS_DIR = REPO_DIR / "build" / "tools" / "ericw-tools"
STEAM_DIR = Path.home() / ".local/share/Steam/steamapps/common/Quake 2"
DATA_SETS = {"classic": STEAM_DIR, "rerelease": STEAM_DIR / "rerelease"}


class Check:
    def __init__(self, name, script, kind="hidden", slow=False, needs_map=None, arguments=(), data="any",
                 locks=(), alone=False):
        self.name = name
        # optech2: running at once: locks this check shares with others (one holder at a time), and
        # alone: it times real speed, so nothing else runs beside it
        self.locks = set(locks) | {"script:" + script}
        self.alone = alone
        # data: "any" runs on the data set asked for, "own" picks its own
        # (run once), "classic" only on the classic data (with the reason)
        self.data = data
        self.script = REPO_DIR / "tests" / script
        self.kind = kind
        self.slow = slow
        self.needs_map = needs_map  # (bsp name, builder script) or None
        self.arguments = list(arguments)


CHECKS = [
    Check("screenshots", "screenshots/screenshot_check.py", kind="window"),
    Check("screenshots-vk", "screenshots/screenshot_check.py", kind="window", arguments=("--renderer", "vk")),
    Check("cgame", "cgame/cgame_check.py", data="own"),
    Check("crash-report", "crash/crash_check.py", data="own"),
    Check("api-boundary", "render/api_boundary_check.py", data="own"),  # optech2 M3: no GL/Vulkan outside the renderers
    Check("data-menus", "menus/datamenu_check.py"),
    Check("cgame-entities", "cgame/entities_check.py", data="own"),
    Check("pmove", "pmove/pmove_check.py", slow=True),
    Check("lift", "pmove/lift_check.py", needs_map=("optech2_lift.bsp", "maps/make_lift_map.py")),
    Check("tickrate", "tickrate/tick_check.py"),
    Check("damage", "tickrate/damage_check.py"),
    Check("savegame", "savegame/save_check.py"),
    Check("multiplayer", "multiplayer/mp_check.py", locks=("ports",)),
    Check("coop", "multiplayer/coop_check.py", locks=("ports",)),
    Check("network", "multiplayer/net_check.py", slow=True, locks=("ports",), alone=True),
    Check("packet-split", "multiplayer/split_check.py", locks=("ports",)),
    Check("net-fields", "netfields/netfields_check.py"),
    Check("health-bars", "healthbars/healthbars_check.py"),
    Check("materials", "materials/materials_check.py"),
    Check("big-maps", "maps/big_map_check.py", data="own"),
    Check("spawns", "maps/spawn_check.py", data="own"),  # optech2: every stock map spawns with no new warnings
    Check("limits-map", "maps/limits_check.py", needs_map=("optech2_limits.bsp", "maps/make_limits_map.py")),
    Check("stress-map", "maps/stress_check.py", kind="window", slow=True, alone=True,
          needs_map=("optech2_stress.bsp", "maps/make_stress_map.py")),
    Check("textures", "maps/texture_check.py", kind="window", slow=True),
    Check("iqm-models", "models/iqm_check.py"),
    Check("sound", "sound/sound_check.py", kind="sound", alone=True),
    Check("test-mod", "mod/mod_check.py", kind="window", slow=True),
    Check("mod-stack", "mod/stack_check.py", locks=("ports",)),
    Check("scripts", "mod/script_check.py"),
    Check("item-defs", "mod/defs_check.py"),
    Check("weapon-defs", "mod/weapon_defs_check.py", slow=True),
    Check("monster-defs", "mod/monster_check.py"),
    Check("behavior-defs", "mod/behavior_check.py"),
    Check("anim-layers", "models/anim_layer_check.py"),
    Check("physics", "physics/physics_check.py"),
    Check("map-edits", "editor/edits_check.py"),
    Check("live-edit", "editor/live_check.py"),
    Check("editor-tools", "editor/tools_check.py"),
    Check("box-volumes", "editor/box_check.py"),
    Check("spawn-zone", "editor/spawn_zone_check.py"),
    Check("lua-zone", "editor/lua_zone_check.py"),
    Check("map-loop", "editor/map_loop_check.py"),
    Check("unicode-text", "text/unicode_check.py", data="own"),
    Check("achievements", "text/achievements_check.py"),
    Check("rr-entities", "game/rr_entities_check.py"),
    Check("clear-shot", "monsters/clear_shot_check.py", needs_map=("optech2_cover.bsp", "maps/make_cover_map.py")),
    Check("dodging", "monsters/dodge_check.py", needs_map=("optech2_ledge.bsp", "maps/make_ledge_map.py")),
    Check("monster-attacks", "monsters/attacks_check.py", needs_map=("optech2_cover.bsp", "maps/make_cover_map.py"), data="own"),
    Check("navigation", "nav/nav_check.py", needs_map=("optech2_nav.bsp", "maps/make_nav_map.py")),
    Check("monster-nav", "nav/monster_nav_check.py", needs_map=("optech2_nav.bsp", "maps/make_nav_map.py")),
    Check("ledge-drops", "nav/ledge_check.py", needs_map=("optech2_ledge.bsp", "maps/make_ledge_map.py")),
    Check("jumps", "nav/jump_check.py", needs_map=("optech2_jump.bsp", "maps/make_jump_map.py")),
    Check("leaps", "nav/leap_check.py", needs_map=("optech2_leap.bsp", "maps/make_leap_map.py")),
    Check("ladders", "nav/ladder_check.py", needs_map=("optech2_ladder.bsp", "maps/make_ladder_map.py")),
    Check("door-locks", "nav/door_lock_check.py"),
    Check("lifts", "nav/plat_check.py", needs_map=("optech2_plat.bsp", "maps/make_plat_map.py")),
    # re-release game library (API 2023) on base1; builds id's stock game first
    Check("rr-game", "rerelease/rr_game_check.py", data="own", locks=("rr-stock",)),
    Check("rr-saves", "rerelease/rr_save_check.py", data="own", locks=("rr-stock",)),
    Check("rr-prediction", "rerelease/rr_predict_check.py", data="own", locks=("rr-stock",)),
    Check("rr-hud", "rerelease/rr_hud_check.py", data="own", locks=("rr-stock",)),
    Check("rr-debugdraw", "rerelease/rr_debugdraw_check.py", data="own", locks=("rr-stock",)),
    Check("rr-paths", "rerelease/rr_path_check.py", data="own", locks=("rr-stock",)),
    Check("rr-models", "rerelease/rr_models_check.py", data="own", locks=("rr-stock",),
          needs_map=("optech2_limits.bsp", "maps/make_limits_map.py")),
    Check("rr-demos", "rerelease/rr_demo_check.py", data="own", locks=("rr-stock",)),
    Check("q2arpg", "rerelease/q2arpg_check.py", data="own", locks=("rr-stock",)),
    Check("rr-layout", "rerelease/layout_check.py",
          arguments=(str(REPO_DIR.parent / "research" / "rerelease-stock" / "rerelease"),
                     str(REPO_DIR / "build" / "rerelease-stock-game" / "_deps" / "fmt-src" / "include")), data="own",
          locks=("rr-stock",)),
]


def prepare_map(check):
    """Builds the test map a check needs; returns a reason to skip, or None."""
    if not check.needs_map:
        return None
    bsp_name, builder = check.needs_map
    if (MAPS_DIR / bsp_name).exists():
        return None
    if not any((TOOLS_DIR / name).exists() for name in ("qbsp", "qbsp.exe")):
        return f"needs {bsp_name}: ericw-tools missing (python3 tools/get_ericw_tools.py)"
    result = subprocess.run([sys.executable, str(REPO_DIR / "tests" / builder)], capture_output=True, text=True)
    (OUTPUT_DIR / f"{check.name}-map.log").write_text(result.stdout + result.stderr)
    return None if result.returncode == 0 else f"building {bsp_name} failed, see {check.name}-map.log"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--headless", action="store_true", help="only checks that need no window or sound device")
    parser.add_argument("--quick", action="store_true", help="skip the slow checks")
    parser.add_argument("--only", nargs="+", metavar="NAME", help="run only these checks")
    parser.add_argument("--list", action="store_true", help="list the checks and exit")
    parser.add_argument("--doc-shots", action="store_true",
                        help="refresh docs/screenshots/ from the checks' shots (off: they stay in build/)")
    parser.add_argument("--data", choices=("classic", "rerelease", "both"), default="classic",
                        help="game data the checks run on (default classic)")
    parser.add_argument("--jobs", type=int, default=6, metavar="N",
                        help="checks running at once (default 6; 1: one after another)")
    arguments = parser.parse_args()

    if arguments.list:
        for check in CHECKS:
            print(f"{check.name:<17}{check.kind:<8}{'slow' if check.slow else '':<6}tests/{check.script.relative_to(REPO_DIR / 'tests')}")
        return 0
    if arguments.only:
        unknown = set(arguments.only) - {check.name for check in CHECKS}
        if unknown:
            sys.exit(f"unknown check(s): {', '.join(sorted(unknown))}; see --list")
    if not CLIENT_BINARY.exists():
        sys.exit(f"Missing {CLIENT_BINARY}. Build first: cmake --workflow --preset default")

    if OUTPUT_DIR.exists():
        shutil.rmtree(OUTPUT_DIR)
    OUTPUT_DIR.mkdir(parents=True)

    data_sets = ["classic", "rerelease"] if arguments.data == "both" else [arguments.data]
    for data_name in data_sets:
        if not (DATA_SETS[data_name] / "baseq2").exists():
            sys.exit(f"no {data_name} data in {DATA_SETS[data_name]}")

    # each check once per data set it runs on: (check, data set, name in the summary)
    runs = []
    for check in CHECKS:
        if check.data == "own":
            runs.append((check, None, check.name))
            continue
        for data_name in data_sets:
            suffix = "@rr" if (data_name == "rerelease" and arguments.data == "both") else ""
            runs.append((check, data_name, check.name + suffix))

    rows = []
    started_all = time.monotonic()
    # optech2: decide skips and build the test maps first (one at a time), then run the rest at once
    pending = []
    for check, data_name, run_name in runs:
        if arguments.only and check.name not in arguments.only:
            continue
        skip = None
        if data_name == "rerelease" and check.data != "any":
            skip = "classic data only"
        elif arguments.headless and check.kind != "hidden":
            skip = f"needs a {check.kind} (--headless)"
        elif arguments.quick and check.slow and not arguments.only:
            skip = "slow (--quick)"
        else:
            skip = prepare_map(check)
        if skip:
            rows.append((run_name, "skip", 0.0, skip))
            print(f"{run_name:<17}skip   {skip}", flush=True)
            continue
        pending.append((check, data_name, run_name))

    # optech2: longest first (last run's times; unknown ones count as long), so the end isn't one slow check
    try:
        last_times = json.loads(TIMES_FILE.read_text())
    except (OSError, ValueError):
        last_times = {}
    order = {run[2]: index for index, run in enumerate(pending)}
    pending.sort(key=lambda run: (-last_times.get(run[2], 600), order[run[2]]))
    # checks that share a lock keep their listed order among themselves (rr-game builds what rr-layout reads)
    for lock in {lock for run in pending for lock in run[0].locks}:
        holders = [index for index, run in enumerate(pending) if lock in run[0].locks]
        in_list_order = sorted((pending[index] for index in holders), key=lambda run: order[run[2]])
        for index, run in zip(holders, in_list_order):
            pending[index] = run

    jobs = max(1, arguments.jobs)
    running = []  # (process, log file, run, started)
    times = dict(last_times)

    def start(run):
        check, data_name, run_name = run
        environment = dict(os.environ)
        if arguments.doc_shots:
            environment["OPTECH2_DOC_SHOTS"] = "1"
        if data_name:
            environment["OPTECH2_DATA_DIR"] = str(DATA_SETS[data_name])
        log_file = open(OUTPUT_DIR / f"{run_name}.log", "w")
        # optech2: at low priority, so the desktop (a call, a video) always comes first
        process = subprocess.Popen([sys.executable, str(check.script), *check.arguments], cwd=REPO_DIR,
                                   env=environment, stdout=log_file, stderr=subprocess.STDOUT,
                                   preexec_fn=lambda: os.nice(10))
        running.append((process, log_file, run, time.monotonic()))

    def can_start(run):
        if len(running) >= jobs:
            return False
        if running and (run[0].alone or any(other[2][0].alone for other in running)):
            return False
        held = {lock for other in running for lock in other[2][0].locks}
        return not (run[0].locks & held)

    while pending or running:
        # start what may start, in order; a lock waits for its earlier holders in the list
        waiting_locks = set()
        for run in list(pending):
            if not (run[0].locks & waiting_locks) and can_start(run):
                pending.remove(run)
                start(run)
            else:
                waiting_locks |= run[0].locks
            if running and any(other[2][0].alone for other in running):
                break
        time.sleep(0.2)

        for entry in list(running):
            process, log_file, (check, data_name, run_name), started = entry
            seconds = time.monotonic() - started
            if process.poll() is None:
                if seconds < 1800:
                    continue
                process.kill()
                process.wait()
                log_file.write("\nrun_all: timed out after 30 minutes\n")
                status = "FAIL"
            else:
                status = "ok" if process.returncode == 0 else "FAIL"
            log_file.close()
            running.remove(entry)
            times[run_name] = round(seconds, 1)
            log_path = OUTPUT_DIR / f"{run_name}.log"
            # the check's own last line is its verdict
            last_line = next((line for line in reversed(log_path.read_text(errors="replace").splitlines()) if line.strip()), "")
            rows.append((run_name, status, seconds, last_line))
            print(f"{run_name:<17}{status:<7}{seconds:5.0f} s  {last_line[:90]}", flush=True)

    TIMES_FILE.write_text(json.dumps(times, indent=1, sort_keys=True))

    failed = [row for row in rows if row[1] == "FAIL"]
    ran = [row for row in rows if row[1] != "skip"]
    print(f"\n{len(ran) - len(failed)} of {len(ran)} checks passed, {len(rows) - len(ran)} skipped, "
          f"{(time.monotonic() - started_all) / 60:.1f} min. Logs in {OUTPUT_DIR}")
    if failed:
        print("Failed: " + ", ".join(row[0] for row in failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
