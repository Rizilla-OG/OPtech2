#!/usr/bin/env python3
"""Lines OpenTech2 added on top of Yamagi Quake II Remaster, for the wiki's Home
page ("By the numbers"). Counts git diff lines (whitespace-only changes left out, so the 2026-12-01
tree-wide formatting doesn't count) from the last upstream commit
(511b7b0e2) to a revision (default HEAD), split into our code, the adapted
re-release client game, tests and tools, docs, and bundled libraries.

Usage:
  code_stats.py [revision]
"""

import subprocess
import sys
from pathlib import Path

REPO_DIR = Path(__file__).resolve().parent.parent
UPSTREAM = "511b7b0e2"  # Yamagi Quake II Remaster, the commit we forked from
BUNDLED = ["src/common/physics/jolt", "src/common/nav/recast", "src/game/lua", "src/client/editor/imgui",
           "src/client/refresh/vk/fsr3"]


def added_removed(revision, paths):
    output = subprocess.run(["git", "diff", "--numstat", "-w", "--ignore-blank-lines", UPSTREAM, revision, "--", *paths], cwd=REPO_DIR,
                            capture_output=True, text=True, check=True).stdout
    added = removed = files = 0
    for line in output.splitlines():
        parts = line.split("\t")
        if len(parts) == 3 and parts[0] != "-":
            added += int(parts[0])
            removed += int(parts[1])
            files += 1
    return added, removed, files


def main():
    revision = sys.argv[1] if len(sys.argv) > 1 else "HEAD"
    excluded = [f":!{path}" for path in BUNDLED] + [":!src/game/rerelease", ":!src/client/vid/icon"]
    rows = [
        ("Our C/C++ engine and game code", ["src/*.c", "src/*.h", "src/*.cpp", *excluded]),
        ("Re-release client game code, brought in and adapted", ["src/game/rerelease"]),
        ("Tests and tools", ["tests", "tools"]),
        ("Docs in the repo (CHANGES, mods/*.md, README)", ["*.md", *excluded]),
        ("Bundled libraries (Jolt, Recast/Detour, Lua, Dear ImGui, AMD FidelityFX SDK)", BUNDLED),
        ("Everything", ["."]),
    ]
    date = subprocess.run(["git", "log", "-1", "--format=%ad", "--date=short", revision], cwd=REPO_DIR,
                          capture_output=True, text=True, check=True).stdout.strip()
    print(f"As of {date} ({revision}), since Yamagi Quake II Remaster {UPSTREAM}:\n")
    print("| What | Lines added | Lines removed | Files |")
    print("|---|---|---|---|")
    for label, paths in rows:
        added, removed, files = added_removed(revision, paths)
        print(f"| {label} | {added:,} | {removed:,} | {files:,} |")


if __name__ == "__main__":
    main()
