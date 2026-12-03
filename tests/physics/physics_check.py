#!/usr/bin/env python3
"""Rigid body physics check for OpenTech2 (M2): gibs and debris in the
engine's Jolt world.

On base1, the player in god mode and unseen, a script (scripts/baseq2.lua)
spawns a soldier 100 units in front of the player and blows it apart
(game.damage), then reports the rigid bodies (game.entity: physics, speed,
position) at each step:
  - the map's solid brushes are loaded into the physics world,
  - the soldier's gibs are rigid bodies that land on the floor and stop,
  - standing on the pile shoves the gibs aside (the player is a mover),
  - a rocket at the pile throws them around,
  - a save made with gibs lying around loads, and they're still bodies,
  - with g_physics 0 the gibs move the stock way (no bodies).

Usage:
  physics_check.py
Needs build/release/OpenTech2 and the game data. Runs with no window,
about half a minute.
"""

import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "maps"))
sys.dont_write_bytecode = True
import make_limits_map as map_tools  # noqa: E402

REPO_DIR = Path(__file__).resolve().parent.parent.parent
CLIENT_BINARY = REPO_DIR / "build" / "release" / "OpenTech2"
OUTPUT_DIR = REPO_DIR / "build" / "physics-check"
DATA_DIR = Path(os.environ.get("OPTECH2_DATA_DIR", Path.home() / ".local/share/Steam/steamapps/common/Quake 2"))
PLAYER_SPOT = (128, -320, 32)            # open room on base1, looking along yaw 135
PILE = (57, -249)                        # 100 units ahead

SCRIPT = f"""
local saved = {{}}

local function bodies()
    local list = {{}}
    for number = 1, 2048 do
        local entity = game.entity(number)
        -- only the soldier's: the map has debris of its own elsewhere, and its
        -- items are bodies too (g_physics_items; an adrenaline lies on the floor below)
        local item = entity and (entity.classname:match("^item_") or entity.classname:match("^weapon_") or
            entity.classname:match("^ammo_") or entity.classname:match("^key_"))
        if entity and entity.physics and not item and math.abs(entity.x - ({PILE[0]})) < 300 and
            math.abs(entity.y - ({PILE[1]})) < 300 then list[number] = entity end
    end
    return list
end

local spawned = 0
game.on("monster_spawn", function(classname, number) spawned = number end)

game.command("ot_gib", function(player)
    game.spawn("monster_soldier", {PILE[0]}, {PILE[1]}, 40)
    local number = spawned
    game.after(0.3, function()
        print(string.format("floor %.1f", game.entity(number).z))  -- where it stands
        game.damage(number, 1000)
    end)
end)

-- props: a crate (a misc_physics_prop with the barrel model) on the pile, an
-- exploding barrel 96 units to its left
local ours = {{}}

-- the entity of a class nearest a point: the one just spawned there
local function nearest(classname, x, y)
    local best, best_distance = nil, 1e9
    for _, number in ipairs(game.find(classname)) do
        local entity = game.entity(number)
        local distance = (entity.x - x) ^ 2 + (entity.y - y) ^ 2
        if distance < best_distance then best, best_distance = number, distance end
    end
    return best
end

game.command("ot_props", function(player)
    game.spawn("misc_physics_prop", {PILE[0]}, {PILE[1]}, 8,
        {{model = "models/objects/barrels/tris.md2", mass = 100, size = "32 32 40"}})
    ours[nearest("misc_physics_prop", {PILE[0]}, {PILE[1]})] = true
    game.spawn("misc_explobox", {PILE[0] - 68}, {PILE[1] - 68}, 8)
    ours[nearest("misc_explobox", {PILE[0] - 68}, {PILE[1] - 68})] = true
end)

-- a crate on the lift's middle (the train is 96 square around 0 0, 16 thick)
game.command("ot_crate", function(player)
    game.spawn("misc_physics_prop", 0, 0, 300, {{model = "models/objects/barrels/tris.md2", mass = 100, size = "32 32 32"}})
    ours[nearest("misc_physics_prop", 0, 0)] = true
end)

game.command("ot_where", function(player, label)
    for _, classname in ipairs({{"misc_physics_prop", "misc_explobox"}}) do
        for _, number in ipairs(game.find(classname)) do
            local entity = game.entity(number)
            -- only the two this script made (base1 has barrels of its own)
            if ours[number] then
                print(string.format("where %s %s %.1f %.1f %.1f %s", label, classname, entity.x, entity.y, entity.z,
                    tostring(entity.physics)))
            end
        end
    end
end)

-- count, fastest, lowest and highest, how far they went since the last report
game.command("ot_report", function(player, label)
    local count, fastest, low, high, farthest, moved = 0, 0, 99999, -99999, 0, 0
    for number, entity in pairs(bodies()) do
        count = count + 1
        fastest = math.max(fastest, entity.speed)
        low = math.min(low, entity.z)
        high = math.max(high, entity.z)
        local before = saved[number]
        if before then
            local distance = math.sqrt((entity.x - before.x) ^ 2 + (entity.y - before.y) ^ 2 + (entity.z - before.z) ^ 2)
            farthest = math.max(farthest, distance)
            if distance > 16 then moved = moved + 1 end
        end
        saved[number] = {{x = entity.x, y = entity.y, z = entity.z}}
    end
    print(string.format("report %s count %d fastest %.1f low %.1f high %.1f farthest %.1f moved %d",
        label, count, fastest, low, high, farthest, moved))
end)
"""


LIFT_MAP = "optech2_physlift"


def build_lift_map(work_dir):
    """a 512 square room with a 96 square train going 128 up and down from the floor (path_corners lower
    and upper, start on), the player at the side"""
    box = map_tools.box_brush
    size, height, wall = 256, 384, 32
    world = [
        box((-size - wall, -size - wall, -wall), (size + wall, size + wall, 0), map_tools.FLOOR_TEXTURE),
        box((-size - wall, -size - wall, height), (size + wall, size + wall, height + wall), map_tools.CEILING_TEXTURE),
        box((-size - wall, -size - wall, 0), (size + wall, -size, height), map_tools.WALL_TEXTURE),
        box((-size - wall, size, 0), (size + wall, size + wall, height), map_tools.WALL_TEXTURE),
        box((-size - wall, -size, 0), (-size, size, height), map_tools.WALL_TEXTURE),
        box((size, -size, 0), (size + wall, size, height), map_tools.WALL_TEXTURE),
    ]
    entities = [map_tools.entity({"classname": "worldspawn", "message": "OpenTech2 physics lift"}, world),
                map_tools.entity({"classname": "info_player_start", "origin": "-160 -160 24", "angle": "45"}),
                # a train's corners are where its mins go
                map_tools.entity({"classname": "func_train", "target": "lower", "speed": "64", "spawnflags": "1"},
                                 [box((-48, -48, 0), (48, 48, 16), map_tools.PILLAR_TEXTURE)]),
                map_tools.entity({"classname": "path_corner", "targetname": "lower", "target": "upper",
                                  "origin": "-48 -48 0"}),
                map_tools.entity({"classname": "path_corner", "targetname": "upper", "target": "lower",
                                  "origin": "-48 -48 128"})]
    for x in (-150, 150):
        entities.append(map_tools.entity({"classname": "light", "origin": f"{x} 0 300", "light": "400"}))
    map_path, bsp_path = work_dir / f"{LIFT_MAP}.map", work_dir / f"{LIFT_MAP}.bsp"
    map_path.write_text("\n".join(entities) + "\n")
    game_paths = ["-basedir", str(DATA_DIR / "baseq2"), "-gamedir", str(DATA_DIR / "baseq2")]
    for arguments in (["qbsp", "-qbism", "-subdivide", "240", *game_paths, str(map_path), str(bsp_path)],
                      ["vis", *game_paths, str(bsp_path)], ["light", *game_paths, str(bsp_path)]):
        result = subprocess.run([str(map_tools.DEFAULT_TOOLS_DIR / arguments[0]), *arguments[1:]], capture_output=True,
                                text=True, check=False)
        if result.returncode != 0:
            sys.exit(f"{arguments[0]} failed:\n{result.stdout}{result.stderr}")
    return bsp_path


def lift_script():
    # the train starts at the bottom; a crate on it rides up, then down again
    return [
        f"map {LIFT_MAP}", 'delay 2000 "god"', 'delay 2050 "notarget"',
        'delay 2100 "ot_crate"', 'delay 2600 "ot_where lift0"',
        'delay 3600 "ot_where lift1"', 'delay 4600 "ot_where lift2"', 'delay 5600 "ot_where lift3"',
        'delay 6600 "ot_where lift4"', 'delay 7600 "ot_where lift5"', 'delay 8000 quit',
    ]


def props_script():
    spot = " ".join(str(value) for value in PLAYER_SPOT)
    return [
        "map base1", 'delay 3000 "god"', 'delay 3050 "notarget"', f'delay 3100 "teleport {spot} 0 135 0"',
        'delay 3200 "give rocket launcher"', 'delay 3250 "give rockets"', 'delay 3300 "use rocket launcher"',
        'delay 3500 "ot_props"', 'delay 5000 "ot_where start"',
        # walk into the crate from 60 units before it
        f'delay 5100 "teleport {PILE[0] + 42} {PILE[1] - 42} 32 0 135 0"', 'delay 5300 "+forward"',
        'delay 5900 "-forward"', 'delay 6800 "ot_where walked"',
        # a rocket at the barrel (to the crate's left): it explodes and throws the crate
        f'delay 6900 "teleport {spot} 12 179 0"', 'delay 7100 "+attack"', 'delay 7200 "-attack"',
        'delay 9000 "ot_where blast"', 'delay 9100 "ot_report debris"', 'delay 9500 quit',
    ]


def session(name, physics, script=None, bsp=None):
    spot = " ".join(str(value) for value in PLAYER_SPOT)
    script = script or [
        "map base1", 'delay 3000 "god"', 'delay 3050 "notarget"', f'delay 3100 "teleport {spot} 0 135 0"',
        'delay 3200 "give rocket launcher"', 'delay 3250 "give rockets"', 'delay 3300 "use rocket launcher"',
        'delay 3500 "ot_gib"', 'delay 3900 "ot_report flying"', 'delay 7500 "ot_report settled"',
        # walk through the pile, from 50 units before it
        f'delay 7600 "teleport {PILE[0] + 35} {PILE[1] - 35} 32 0 135 0"', 'delay 7800 "+forward"',
        'delay 8300 "-forward"', 'delay 8800 "ot_report shoved"',
        # back, and a rocket into the floor at the pile
        f'delay 8700 "teleport {spot} 25 135 0"', 'delay 9000 "ot_report before_blast"',
        'delay 9100 "+attack"', 'delay 9200 "-attack"', 'delay 10500 "ot_report blast"',
        'delay 11000 "save physcheck"', 'delay 11500 "load physcheck"', 'delay 12500 "ot_report loaded"',
        'delay 13000 quit',
    ]
    with tempfile.TemporaryDirectory(prefix="opentech2-physics-") as home:
        game_dir = Path(home) / ".opentech2" / "baseq2"
        (game_dir / "scripts").mkdir(parents=True)
        (game_dir / "scripts" / "baseq2.lua").write_text(SCRIPT)
        (game_dir / "physics.cfg").write_text("\n".join(script) + "\n")
        if bsp:
            (game_dir / "maps").mkdir(parents=True, exist_ok=True)
            shutil.copy(bsp, game_dir / "maps")
        environment = dict(os.environ, HOME=home, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        try:
            result = subprocess.run(["stdbuf", "-oL", str(CLIENT_BINARY), "-datadir", str(DATA_DIR),
                                     "+set", "g_physics", "1" if physics else "0",
                                     "+set", "fixedtime", "16667", "+set", "vid_renderer", "soft", "+set", "r_vsync", "0",
                                     "+set", "cl_maxfps", "60", "+set", "s_initsound", "0", "+set", "skill", "1",
                                     "+exec", "physics.cfg"],
                                    env=environment, stdin=subprocess.DEVNULL, capture_output=True, text=True,
                                    timeout=90, check=False)
            log = result.stdout + result.stderr
        except subprocess.TimeoutExpired as timeout:
            log = (timeout.stdout or b"").decode(errors="replace") + "\nERROR: the game didn't quit\n"
    (OUTPUT_DIR / f"{name}.log").write_text(log)
    return log


def reports(log):
    found = {}
    for match in re.finditer(r"^report (\S+) count (\d+) fastest ([\d.]+) low (-?[\d.]+) high (-?[\d.]+) "
                             r"farthest ([\d.]+) moved (\d+)$", log, re.M):
        label = match.group(1)
        found[label] = dict(count=int(match.group(2)), fastest=float(match.group(3)), low=float(match.group(4)),
                            high=float(match.group(5)), farthest=float(match.group(6)), moved=int(match.group(7)))
    return found


def main():
    if OUTPUT_DIR.exists():
        shutil.rmtree(OUTPUT_DIR)
    OUTPUT_DIR.mkdir(parents=True)
    results = []

    def report(passed, text):
        results.append(passed)
        print(f"{'ok' if passed else 'FAIL':<6}{text}")

    log = session("physics", True)
    found = reports(log)
    empty = dict(count=0, fastest=0, low=0, high=0, farthest=0, moved=0)
    flying, settled = found.get("flying", empty), found.get("settled", empty)
    shoved, blast, loaded = found.get("shoved", empty), found.get("blast", empty), found.get("loaded", empty)
    floor_match = re.search(r"^floor (-?[\d.]+)$", log, re.M)
    floor = float(floor_match.group(1)) if floor_match else 0.0  # where the soldier stood

    triangles = re.search(r"Physics: (\d+) world triangles", log)
    report(triangles is not None and int(triangles.group(1)) > 1000,
           f"the map's brushes are in the physics world ({triangles.group(1) if triangles else 0} triangles)")
    report(flying["count"] >= 3 and flying["fastest"] > 50,
           f"the soldier's gibs are rigid bodies, flying ({flying['count']}, fastest {flying['fastest']:.0f} u/s)")
    report(settled["count"] >= 3 and settled["fastest"] < 5 and floor - 4 < settled["low"] and settled["high"] < floor + 24,
           f"they land and stop on the floor (fastest {settled['fastest']:.1f} u/s, z {settled['low']:.0f} to "
           f"{settled['high']:.0f}, floor {floor})")
    report(shoved["moved"] >= 1, f"standing on the pile shoves gibs aside ({shoved['moved']} moved, farthest "
                                 f"{shoved['farthest']:.0f} units)")
    report(blast["moved"] >= 2 and blast["farthest"] > 48,
           f"a rocket throws them around ({blast['moved']} moved, farthest {blast['farthest']:.0f} units)")
    report("Game saved" in log or "Saving game" in log or loaded["count"] >= 1,
           "a save with gibs lying around was made")
    report(loaded["count"] >= 1 and loaded["low"] > floor - 8,
           f"loaded, the gibs are still rigid bodies on the floor ({loaded['count']}, lowest z {loaded['low']:.0f})")

    props = session("props", True, props_script())
    where = {}
    for label, classname, x, y, z, physics in re.findall(r"^where (\S+) (\S+) (-?[\d.]+) (-?[\d.]+) (-?[\d.]+) (\S+)$",
                                                         props, re.M):
        where[(label, classname)] = (float(x), float(y), float(z), physics == "true")

    def distance(first, second):
        return sum((a - b) ** 2 for a, b in zip(first[:3], second[:3])) ** 0.5

    crate = [where.get((label, "misc_physics_prop")) for label in ("start", "walked", "blast")]
    barrel_start, barrel_after = where.get(("start", "misc_explobox")), where.get(("blast", "misc_explobox"))
    report(crate[0] is not None and crate[0][3] and barrel_start is not None and barrel_start[3],
           "the crate (misc_physics_prop) and the exploding barrel are rigid bodies")
    report(crate[0] is not None and abs(crate[0][2] - floor) < 4,
           f"the crate stands on the floor (z {crate[0][2] if crate[0] else '?'}, floor {floor})")
    report(crate[1] is not None and distance(crate[0], crate[1]) > 16,
           f"walking into the crate shoves it ({distance(crate[0], crate[1]) if crate[1] else 0:.0f} units)")
    report(barrel_start is not None and barrel_after is None,
           "a rocket at the exploding barrel blows it up")
    # (about 100 units from the barrel, the edge of its blast: a nudge there since blasts were calmed
    # (4 a point of damage, 600 at most), ~17 units on the classic data)
    report(crate[2] is not None and distance(crate[1], crate[2]) > 8,
           f"the barrel's blast throws the crate ({distance(crate[1], crate[2]) if crate[2] else 0:.0f} units)")
    debris = reports(props).get("debris", empty)
    report(debris["count"] >= 4, f"the barrel's debris are rigid bodies ({debris['count']})")

    lift = session("lift", True, lift_script(), build_lift_map(OUTPUT_DIR))
    heights = [float(z) for label, z in re.findall(r"^where (lift\d) misc_physics_prop \S+ \S+ (-?[\d.]+) true$", lift,
                                                    re.M)]
    report(len(heights) == 6 and max(heights) - min(heights) > 64,
           f"a crate on a moving train rides it up and down (heights {[round(z) for z in heights]})")
    props += lift

    stock = session("stock", False)
    stock_found = reports(stock)
    report(stock_found.get("flying", empty)["count"] == 0 and "report flying" in stock,
           "g_physics 0: the gibs aren't rigid bodies")

    errors = [line for line in (log + props + stock).splitlines()
              if "ERROR" in line or "crashed" in line or "script error" in line or "Jolt assert" in line]
    report(not errors, "no errors or crashes" + (f" ({errors[0].strip()})" if errors else ""))

    passed = all(results)
    print(f"\nPhysics check {'passed' if passed else 'FAILED'}. Logs in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
