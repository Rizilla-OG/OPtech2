#!/usr/bin/env python3
"""Animation layer check for OpenTech2 (M2): a skeletal model's second
animation, blended in by the renderer.

Uses the IQM test model (make_iqm_test.py: a bar that bends at its "tip"
joint; frames 0-9 "bend" from straight to 90 degrees, frame 10 "idle",
straight) in a room with four copies, left to right:
  A frame 10 (straight), B frame 10 with the layer, C frame 9 (bent),
  D frame 10 (straight).
A script (game.find, game.set_layer, game.command) sets B's layer to frame 9
at weight 0, 1 and 0.5 and the test takes a screenshot of each. B and C
are mirror images around the middle of the view, so B is compared with C
flipped (A and D, both straight, give the baseline difference):
  - weight 0: B is straight, so it differs from C,
  - weight 1: B is bent like C,
  - weight 0.5: B is in between.
It runs twice: with models/optech2/iqmtest.anim naming the "tip" joint (the
layer moves that joint and the ones below it) and without the file (the
layer blends the whole body). Both bend B the same way on this model.

Usage:
  anim_layer_check.py                    hidden software renderer
  anim_layer_check.py --renderer gl3     real GL3 window

Needs ericw-tools (python3 tools/get_ericw_tools.py). Uses a temporary HOME.
Logs and screenshots land in build/anim-layer-check/.
"""

import argparse
import re
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

CHECK_DIR = Path(__file__).resolve().parent
REPO_DIR = CHECK_DIR.parent.parent
sys.path.insert(0, str(CHECK_DIR))
sys.path.insert(0, str(REPO_DIR / "tests" / "maps"))
sys.dont_write_bytecode = True

import iqm_check  # noqa: E402  (the room and the pixel comparison)
import make_iqm_test  # noqa: E402
import make_limits_map as map_tools  # noqa: E402

CLIENT_BINARY = REPO_DIR / "build" / "release" / "OpenTech2"
OUTPUT_DIR = REPO_DIR / "build" / "anim-layer-check"
DOC_SHOT_DIR = REPO_DIR / "docs" / "screenshots"
DOC_SHOTS_WANTED = os.environ.get("OPTECH2_DOC_SHOTS") == "1"
MAP_NAME = iqm_check.MAP_NAME
COPIES = [(-150, 10), (-50, 10), (50, 9), (150, 10)]  # A, B (layered), C, D
WEIGHTS = ["0", "1", "0.5"]

SCRIPT = """
game.command("ot_layer", function(player, weight)
    local models = game.find("misc_model")
    -- the second one in the map, B
    game.set_layer(models[2], 9, tonumber(weight))
    print("layer set", #models, weight)
end)

-- A plays frames 0 to 9, ten a second, then stays on 10 (its .anim events
-- fire on 3 and 5)
game.command("ot_play", function(player)
    local a = game.find("misc_model")[1]
    print("playing", a)
    for frame = 0, 10 do
        game.after(frame * 0.1, function() game.set_frame(a, frame) end)
    end
end)
"""

# the .anim of the joint run: the layer joint, frame events, and a mistake
ANIM_FILE = """{
"layer_joint" "tip"
"event" "3 sound misc/menu1.wav"
"event" "5 footstep"
"event" "9 sound misc/menu2.wav"
"event" "4 dance"
}
"""


def session(name, anim_text, tools, renderer, data_dir):
    with tempfile.TemporaryDirectory(prefix="optech2-anim-") as home:
        game_dir = Path(home) / ".opentech2" / "baseq2"
        (game_dir / "maps").mkdir(parents=True)
        (game_dir / "scripts").mkdir(parents=True)
        make_iqm_test.write_iqm(game_dir / make_iqm_test.MODEL_PATH)
        make_iqm_test.write_skin(game_dir / make_iqm_test.SKIN_PATH)
        if anim_text is not None:
            (game_dir / make_iqm_test.MODEL_PATH).with_suffix(".anim").write_text(anim_text)
        (game_dir / "scripts" / "baseq2.lua").write_text(SCRIPT)
        iqm_check.MODEL_COPIES[:] = COPIES
        shutil.copy(iqm_check.build_map(OUTPUT_DIR, data_dir, tools), game_dir / "maps")

        script = [f"map {MAP_NAME}", 'delay 5000 "notarget"', f'delay 5200 "teleport {iqm_check.CAMERA}"']
        at = 5600
        for weight in WEIGHTS:
            script += [f'delay {at} "ot_layer {weight}"', f'delay {at + 600} "screenshot png"', f'delay {at + 700} "netfields all"']
            at += 1200
        script += [f'delay {at} "ot_play"']
        at += 2000
        script += [f'delay {at} "quit"']
        (game_dir / "anim.cfg").write_text("\n".join(script) + "\n")
        environment = dict(os.environ, HOME=home, SDL_AUDIODRIVER="dummy")
        if renderer == "soft":
            environment["SDL_VIDEODRIVER"] = "dummy"
        settings = ["+set", "fixedtime", "16667", "+set", "vid_renderer", renderer, "+set", "vid_fullscreen", "0",
                    "+set", "r_mode", "4", "+set", "r_vsync", "0", "+set", "cl_maxfps", "60", "+set", "s_initsound", "0",
                    "+set", "cl_gun", "0", "+set", "crosshair", "0", "+set", "developer", "1",
                    "+set", "cl_showanimevents", "1"]
        log_path = OUTPUT_DIR / f"{name}.log"
        with open(log_path, "w") as log_file:
            subprocess.run([str(CLIENT_BINARY), "-datadir", str(data_dir), *settings, "+exec", "anim.cfg"],
                           env=environment, stdout=log_file, stderr=subprocess.STDOUT, timeout=60, check=False)
        shots = sorted((game_dir / "scrnshot").glob("*.png")) if (game_dir / "scrnshot").exists() else []
        kept = []
        for weight, shot in zip(WEIGHTS, shots):
            path = OUTPUT_DIR / f"{name}_weight_{weight}.png"
            shutil.copy(shot, path)
            kept.append(path)
    return log_path.read_text(errors="replace"), kept


def bar_heights(path):
    """how high each of the four bars reaches (its red and blue skin), in pixels above the screen's
    middle row, left to right: a bent bar reaches less high (its foot is in the same place)"""
    from PIL import Image
    image = Image.open(path).convert("RGB")
    width, height = image.size
    pixels = image.load()
    heights = []
    for index in range(4):
        rows = [y for y in range(height * 3 // 4)
                if any((pixels[x, y][2] > 150 and pixels[x, y][0] < 110) or
                       (pixels[x, y][0] > 150 and pixels[x, y][1] < 90 and pixels[x, y][2] < 90)
                       for x in range(width * index // 4, width * (index + 1) // 4))]
        heights.append(height // 2 - min(rows) if rows else 0)
    return heights


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--datadir", type=Path, default=map_tools.DEFAULT_DATA_DIR, help="folder holding the stock baseq2/")
    parser.add_argument("--tools", type=Path, default=map_tools.DEFAULT_TOOLS_DIR, help="ericw-tools folder")
    parser.add_argument("--renderer", default="soft", choices=["soft", "gl3", "gl4", "gl1"])
    arguments = parser.parse_args()

    if OUTPUT_DIR.exists():
        shutil.rmtree(OUTPUT_DIR)
    OUTPUT_DIR.mkdir(parents=True)
    results = []

    def report(passed, text):
        results.append(passed)
        print(f"{'ok' if passed else 'FAIL':<6}{text}")

    for name, anim_text in (("joint", ANIM_FILE), ("whole", None)):
        log, shots = session(name, anim_text, arguments.tools, arguments.renderer, arguments.datadir)
        label = "the \"tip\" joint (iqmtest.anim)" if anim_text else "the whole body (no .anim file)"
        report(len(shots) == 3 and len(re.findall(r"^layer set\s+4\s", log, re.M)) == 3, f"{label}: three shots, the layer set on B each time")
        if len(shots) != 3:
            continue
        (off, full, half) = [bar_heights(shot) for shot in shots]
        straight, bent = off[0], off[2]
        report(abs(off[1] - straight) <= 2 and straight - bent > 6,
               f"{label}: weight 0, B straight (top {off[1]} px; straight {straight}, bent {bent})")
        report(abs(full[1] - full[2]) <= 3, f"{label}: weight 1, B bent like C ({full[1]} px, C {full[2]})")
        report(full[1] + 3 < half[1] < off[1] - 1, f"{label}: weight 0.5, B in between ({half[1]} px)")
        report(off[0] == full[0] == half[0] and off[2] == full[2] == half[2],
               f"{label}: the other copies don't move (A {off[0]}/{full[0]}/{half[0]}, C {off[2]}/{full[2]}/{half[2]})")
        errors = [line for line in log.splitlines() if "iqmtest" in line and ("rror" in line or "unknown key" in line)
                  or "script error" in line]
        report(not errors, f"{label}: no errors" + (f" ({errors[0].strip()})" if errors else ""))
        if anim_text:
            playing = re.search(r"^playing\s+(\d+)", log, re.M)
            a = playing.group(1) if playing else "?"
            events = re.findall(r"^anim event: entity (\d+) frame (\d+): (.*)$", log, re.M)
            a_events = [(frame, text) for entity, frame, text in events if entity == a]
            report(a_events == [("3", "3 sound misc/menu1.wav"), ("5", "5 footstep"), ("9", "9 sound misc/menu2.wav")],
                   f"frame events: A playing frames 0-10 fired frames 3, 5 and 9 once each ({a_events})")
            nines = [entity for entity, frame, _ in events if frame == "9" and entity != a]
            report(nines == [str(int(a) + 1)] if a.isdigit() else False,
                   f"frame 9 also fired once for B's layer turning on, not for C standing on frame 9 ({nines})")
            report("event \"4 dance\": the kinds are" in log, "a broken event is reported")
        if anim_text and arguments.renderer != "soft" and DOC_SHOTS_WANTED:
            DOC_SHOT_DIR.mkdir(parents=True, exist_ok=True)
            shutil.copy(shots[2], DOC_SHOT_DIR / "m2_anim_layer_half.png")

    passed = all(results)
    print(f"\nAnimation layer check {'passed' if passed else 'FAILED'}. Logs and screenshots in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
