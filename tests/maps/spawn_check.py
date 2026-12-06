#!/usr/bin/env python3
"""Spawn check for OpenTech2: does every stock map still load and spawn its
entities without new warnings?

Loads every map in the classic data (baseq2, xatrix, rogue) and the
re-release data (baseq2, Call of the Machine, Quake 64, the N64 and DM maps)
on the dedicated server with "developer 1", then reads the log of each map:
- the map loaded and the level spawned (the "Navigation:" line, printed
  after the entities spawn), with no fatal error and no crash
- "<classname> doesn't have a spawn function" and "'<key>' is not a field"
  warnings match the baseline (tests/maps/spawn_baseline.json): the stock
  maps' own (e.g. light "mangle", the dev maps in old/ and test/) and the
  ones our game doesn't do yet (Call of the Machine power armor, loop_count...)

A warning not in the baseline fails the check. A baseline warning that is
gone is reported (something got fixed): run with --update to write the new
baseline, and commit it.

Usage: spawn_check.py [--data classic|rerelease|both] [--update] [--jobs N]
       (exit 1 on failure; a data set that isn't installed is skipped)
Logs land in build/spawn-check/<data>/<game>/<map>.log.
"""

import argparse
import json
import os
import re
import struct
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

REPO_DIR = Path(__file__).resolve().parent.parent.parent
SERVER_BINARY = REPO_DIR / "build" / "release" / "OpenTech2-server"
OUTPUT_DIR = REPO_DIR / "build" / "spawn-check"
BASELINE_FILE = Path(__file__).resolve().parent / "spawn_baseline.json"
STEAM_DIR = Path.home() / ".local/share/Steam/steamapps/common/Quake 2"
# data set -> (data folder, games in it)
DATA_SETS = {
    "classic": (STEAM_DIR, ["baseq2", "xatrix", "rogue"]),
    "rerelease": (STEAM_DIR / "rerelease", ["baseq2"]),
}
FIRST_PORT = 29100  # one server port per map, away from the multiplayer checks' 279xx
MAP_TIMEOUT = 120

NO_SPAWN_FUNCTION = re.compile(r"^(\S+) doesn't have a spawn function")
NOT_A_FIELD = re.compile(r"^'([^']*)' is not a field")


def maps_in_game(game_folder):
    """Every maps/*.bsp in the game folder's paks and loose files, as map names (subfolders kept)."""
    names = set()
    for pak_path in sorted(game_folder.glob("*.pak")):
        with open(pak_path, "rb") as pak:
            _magic, directory_offset, directory_length = struct.unpack("<4sii", pak.read(12))
            pak.seek(directory_offset)
            for _ in range(directory_length // 64):
                file_name = struct.unpack("<56sii", pak.read(64))[0].split(b"\0")[0].decode(errors="replace")
                if file_name.startswith("maps/") and file_name.endswith(".bsp"):
                    names.add(file_name[len("maps/"):-len(".bsp")])
    loose_maps = game_folder / "maps"
    if loose_maps.is_dir():
        for bsp_path in loose_maps.rglob("*.bsp"):
            names.add(bsp_path.relative_to(loose_maps).as_posix()[:-len(".bsp")])
    return sorted(names)


def run_map(data_dir, game, map_name, port):
    """Loads the map on the dedicated server and quits; returns its log."""
    with tempfile.TemporaryDirectory(prefix="optech2-spawn-") as home:
        (Path(home) / ".local" / "share").mkdir(parents=True)  # the server won't create its user folder's parents
        arguments = [str(SERVER_BINARY), "-datadir", str(data_dir), "+set", "developer", "1",
                     "+set", "port", str(port)]
        if game != "baseq2":
            arguments += ["+set", "game", game]
        arguments += ["+map", map_name, "+quit"]
        environment = dict(os.environ, HOME=home)
        try:
            result = subprocess.run(arguments, env=environment, stdin=subprocess.DEVNULL, capture_output=True,
                                    text=True, errors="replace", timeout=MAP_TIMEOUT, check=False)
            log = result.stdout + result.stderr
            if result.returncode != 0:
                log += f"\nERROR: the server exited with code {result.returncode}\n"
        except subprocess.TimeoutExpired:
            log = "ERROR: the server didn't quit\n"
    return log


def read_log(log):
    """Returns (problem or None, sorted warning keys) for one map's log."""
    warnings = set()
    for line in log.splitlines():
        line = line.strip()
        match = NO_SPAWN_FUNCTION.match(line)
        if match:
            warnings.add("no spawn function: " + match.group(1))
        match = NOT_A_FIELD.match(line)
        if match:
            warnings.add("not a field: " + match.group(1))
    fatal = [line.strip() for line in log.splitlines()
             if "FATAL ERROR" in line or line.startswith(("Error:", "ERROR:"))]
    if fatal:
        return fatal[0], sorted(warnings)
    if "Navigation:" not in log:
        return "the level never finished spawning (no \"Navigation:\" line)", sorted(warnings)
    return None, sorted(warnings)


def check_data_set(data_name, jobs):
    """Runs every map of one data set; returns {"game:map": (problem, warnings)} or None when not installed."""
    data_dir, games = DATA_SETS[data_name]
    work = []
    for game in games:
        if (data_dir / game).is_dir():
            work += [(game, map_name) for map_name in maps_in_game(data_dir / game)]
    if not work:
        return None

    def run_one(index_and_job):
        index, (game, map_name) = index_and_job
        log = run_map(data_dir, game, map_name, FIRST_PORT + index)
        log_path = OUTPUT_DIR / data_name / game / f"{map_name}.log"
        log_path.parent.mkdir(parents=True, exist_ok=True)
        log_path.write_text(log)
        return f"{game}:{map_name}", read_log(log)

    with ThreadPoolExecutor(jobs) as pool:
        return dict(pool.map(run_one, enumerate(work)))


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--data", choices=["classic", "rerelease", "both"], default="both")
    parser.add_argument("--update", action="store_true", help="write the warnings found as the new baseline")
    parser.add_argument("--jobs", type=int, default=max(2, (os.cpu_count() or 4) // 2))
    options = parser.parse_args()
    if not SERVER_BINARY.exists():
        print(f"FAIL  no server binary at {SERVER_BINARY} (build first)")
        return 1

    baseline = json.loads(BASELINE_FILE.read_text()) if BASELINE_FILE.exists() else {}
    data_names = ["classic", "rerelease"] if options.data == "both" else [options.data]
    passed = True
    for data_name in data_names:
        results = check_data_set(data_name, options.jobs)
        if results is None:
            print(f"skip  {data_name}: no data in {DATA_SETS[data_name][0]}")
            continue
        known = baseline.get(data_name, {})
        problems = {name: problem for name, (problem, _) in results.items() if problem}
        new_warnings, gone_warnings = [], []
        for name, (_, warnings) in sorted(results.items()):
            known_here = set(known.get(name, []))
            new_warnings += [f"{name}: {warning}" for warning in warnings if warning not in known_here]
            gone_warnings += [f"{name}: {warning}" for warning in sorted(known_here - set(warnings))]
        # a baseline map that's no longer in the data: its warnings are gone too
        for name in sorted(set(known) - set(results)):
            gone_warnings += [f"{name}: {warning} (map not found)" for warning in known[name]]

        for name, problem in sorted(problems.items()):
            print(f"FAIL  {data_name} {name}: {problem}")
        print(f"{'FAIL' if problems else 'ok':<6}{data_name}: {len(results) - len(problems)} of {len(results)} maps "
              "loaded and spawned")
        if options.update and problems:
            print(f"FAIL  {data_name}: baseline not written (maps failed)")
        elif options.update:
            baseline[data_name] = {name: warnings for name, (_, warnings) in sorted(results.items()) if warnings}
            print(f"ok    {data_name}: baseline written ({len(new_warnings)} new, {len(gone_warnings)} gone)")
        else:
            for line in new_warnings:
                print(f"FAIL  {data_name} new warning: {line}")
            for line in gone_warnings:
                print(f"note  {data_name} warning gone (run with --update): {line}")
            print(f"{'FAIL' if new_warnings else 'ok':<6}{data_name}: no spawn warnings beyond the baseline "
                  f"({sum(len(w) for _, w in results.values())} known)")
        passed = passed and not problems and (options.update or not new_warnings)

    if options.update:
        BASELINE_FILE.write_text(json.dumps(baseline, indent=1, sort_keys=True) + "\n")
    print(f"\n{'Spawn check passed' if passed else 'Spawn check FAILED'}. Logs in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
