#!/usr/bin/env python3
"""Re-release model slot 255 check for OpenTech2: in a re-release game, model
index 255 means "the player's model", so no real model may take that slot.
Loads the limits map (320 brush models, build/maps/optech2_limits.bsp) with
id's stock re-release game library (built by rr_game_check.py) and checks:
  - slot 255 stays empty while the brush models go past it,
  - every brush model still gets a slot (the highest is one further up).

Usage:
  rr_models_check.py [<quake2-rerelease-dll>/rerelease]

Hidden software renderer, temporary HOME.
"""

import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

CHECK_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(CHECK_DIR))
import rr_game_check  # noqa: E402  (builds the stock game library)

REPO_DIR = CHECK_DIR.parent.parent
CLIENT_BINARY = REPO_DIR / "build" / "release" / "OpenTech2"
MAP_FILE = REPO_DIR / "build" / "maps" / "optech2_limits.bsp"
OUTPUT_DIR = REPO_DIR / "build" / "rr-models-check"
BRUSH_MODELS = 320  # make_limits_map.py's func_wall pillars
MOD_NAME = "rrstock"

SCRIPT = """map optech2_limits
delay 4000 "cl_configcounts"
delay 4500 "quit"
"""


def main():
    source_dir = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else rr_game_check.DEFAULT_SOURCE
    if not MAP_FILE.exists():
        sys.exit(f"no {MAP_FILE} (tests/maps/make_limits_map.py makes it)")
    game_library = rr_game_check.build_game(source_dir)

    if OUTPUT_DIR.exists():
        shutil.rmtree(OUTPUT_DIR)
    OUTPUT_DIR.mkdir(parents=True)
    results = []

    def report(passed, text):
        results.append(passed)
        print(f"{'ok' if passed else 'FAIL':<6}{text}")

    log_path = OUTPUT_DIR / "client.log"
    with tempfile.TemporaryDirectory(prefix="optech2-rr-models-") as home:
        mod_dir = Path(home) / ".opentech2" / MOD_NAME
        (mod_dir / "maps").mkdir(parents=True)
        shutil.copy(game_library, mod_dir / "game_x64.so")
        shutil.copy(MAP_FILE, mod_dir / "maps" / MAP_FILE.name)
        (mod_dir / "c.cfg").write_text(SCRIPT)
        environment = dict(os.environ, HOME=home, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        with open(log_path, "w") as log_file:
            subprocess.run(["stdbuf", "-oL", str(CLIENT_BINARY), "-datadir", str(rr_game_check.RERELEASE_DATA_DIR),
                            "+set", "game", MOD_NAME, "+set", "fixedtime", "16667",
                            "+set", "vid_renderer", "soft", "+set", "s_initsound", "0", "+exec", "c.cfg"],
                           env=environment, stdout=log_file, stderr=subprocess.STDOUT, timeout=90, check=False)

    log = log_path.read_text(errors="replace")
    counts = re.search(r"configcounts models (\d+) loaded (\d+) highest (\d+)", log)
    slot = re.search(r'configcounts model255 "([^"]*)"', log)
    report("re-release game library (game API 2023)" in log, "server loaded the re-release game library")
    report(bool(slot) and slot.group(1) == "", f"model slot 255 stays empty ({slot.group(1) if slot else 'no answer'!r})")
    highest = int(counts.group(3)) if counts else 0
    report(highest > BRUSH_MODELS + 1, f"the brush models go past it (highest slot {highest})")
    report(bool(counts) and counts.group(1) == counts.group(2), "every model loaded"
           + (f" ({counts.group(2)} of {counts.group(1)})" if counts else ""))

    passed = all(results)
    print(f"Re-release model slots check {'passed' if passed else 'FAILED'}. Log in {OUTPUT_DIR}")
    sys.exit(0 if passed else 1)


if __name__ == "__main__":
    main()
