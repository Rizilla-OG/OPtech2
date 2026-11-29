#!/usr/bin/env python3
"""Behaviour definitions and Lua API check for OpenTech2 (M2).

A mod folder defines, in defs/modb.items and defs/modb.monsters:
  - weapon_fastgun: the Machinegun with "fire_rate" "200",
  - monster_soldier_fast: a soldier with "speed_percent" "200",
  - monster_soldier_calm: a soldier with "aggression" "0",
  - monster_soldier_tough / _stoic: 5000 health soldiers, the second with
    "pain_delay" "30",
plus a few mistakes. Its script, scripts/modb.lua, adds console commands
(game.command) the test types: ot_spawn spawns a monster in front of the
player and samples its animation frames every server frame for two seconds
(monster_spawn, game.after, game.entity); ot_clear removes every monster
(game.monsters, game.remove); ot_ammo prints the Bullets left; ot_hurt
damages the monster ten times, half a second apart (game.damage).

On base1, the player in god mode:
  - the fast soldier changes animation frame twice as often as a stock one,
  - the Fastgun uses twice the Bullets of the Machinegun in three seconds,
  - seen, a stock soldier shoots the player and the calm one never does,
  - hurt ten times in five seconds, the stoic soldier flinches once, the
    tough one (stock 3 s wait) more often,
  - monster_damage and monster_death carry the monster's entity number,
  - the mistakes are reported.

Usage:
  behavior_check.py
Needs build/release/OpenTech2 and the game data. Runs with no window, about
a minute.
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
OUTPUT_DIR = REPO_DIR / "build" / "behavior-check"
# the data set: run_all.py --data sets OPTECH2_DATA_DIR (classic by default)
DATA_DIR = Path(os.environ.get("OPTECH2_DATA_DIR", Path.home() / ".local/share/Steam/steamapps/common/Quake 2"))
PLAYER_SPOT = "128 -320 32 0 135 0"     # open room on base1 (as in monster_check.py)
TARGET = (-13, -179, 40)                 # 200 units in front of the player

ITEMS = """
{
"classname" "weapon_fastgun"
"base" "weapon_machinegun"
"pickup_name" "Fastgun"
"fire_rate" "200"
}
// mistakes
{
"classname" "weapon_machinegun"
"fire_rate" "1000"
}
"""

MONSTERS = """
{
"classname" "monster_soldier_fast"
"base" "monster_soldier"
"speed_percent" "200"
}
{
"classname" "monster_soldier_calm"
"base" "monster_soldier"
"aggression" "0"
}
{
"classname" "monster_soldier_tough"
"base" "monster_soldier"
"health" "5000"
}
{
"classname" "monster_soldier_stoic"
"base" "monster_soldier"
"health" "5000"
"pain_delay" "30"
}
// mistakes
{
"classname" "monster_soldier_slow"
"base" "monster_soldier"
"speed_percent" "5"
"pain_delay" "forever"
}
"""

SCRIPT = f"""
local watched = 0

game.on("monster_spawn", function(classname, number)
    print("monster_spawn", classname, number)
    watched = number
end)

game.on("monster_damage", function(classname, damage, player, number)
    if number ~= watched then print("monster_damage numbered wrong", number, watched) end
end)

game.on("monster_death", function(classname, player, x, y, z, number)
    print("monster_death", classname, number == watched)
end)

game.command("ot_spawn", function(player, classname)
    game.spawn(classname, {TARGET[0]}, {TARGET[1]}, {TARGET[2]})
    local number, changes, last, frames = watched, 0, -1, 0
    local function sample()
        local entity = game.entity(number)
        if not entity then return end
        if last >= 0 and entity.frame ~= last then changes = changes + 1 end
        last = entity.frame
        frames = frames + 1
        if frames < 120 then game.after(0, sample)
        else print("frame changes", entity.classname, changes) end
    end
    game.after(0.5, sample)  -- once it stands
end)

game.command("ot_clear", function(player)
    local before = #game.monsters()
    for _, number in ipairs(game.monsters()) do game.remove(number) end
    print("cleared", before, #game.monsters())
end)

game.command("ot_ammo", function(player)
    print("ammo", game.weapon(player), game.count(player, "Bullets"))
end)

game.command("ot_hurt", function(player)
    local number, hits, pains, in_pain = watched, 0, 0, false
    local function hurt()
        local entity = game.entity(number)
        if not entity then return end
        game.damage(number, 10)
        hits = hits + 1
        if hits < 10 then game.after(0.5, hurt) end
    end
    local function watch(left)
        local entity = game.entity(number)
        if not entity then return end
        local now = entity.frame >= 50 and entity.frame <= 96  -- the soldier's pain frames
        if now and not in_pain then pains = pains + 1 end
        in_pain = now
        if left > 0 then game.after(0, function() watch(left - 1) end)
        else print("pains", entity.classname, pains, entity.health) end
    end
    hurt()
    watch(360)
end)
"""


def session(name):
    target = f"{TARGET[0]} {TARGET[1]} {TARGET[2]}"
    script = [
        "set g_damagelog 1", "map base1",
        'delay 3000 "god"', 'delay 3050 "notarget"', f'delay 3100 "teleport {PLAYER_SPOT}"',
        'delay 3200 "give machinegun"', 'delay 3220 "give fastgun"', 'delay 3250 "give bullets"',
        'delay 3300 "use machinegun"',
        # animation pace
        'delay 3500 "ot_spawn monster_soldier_fast"', 'delay 6500 "ot_clear"',
        'delay 7000 "ot_spawn monster_soldier"', 'delay 10000 "ot_clear"',
        # fire rate: 3 s of each gun at the floor
        'delay 10200 "ot_ammo"', 'delay 10300 "+attack"', 'delay 13300 "-attack"', 'delay 14000 "ot_ammo"',
        'delay 14100 "use fastgun"', 'delay 14800 "ot_ammo"', 'delay 14900 "+attack"', 'delay 17900 "-attack"',
        'delay 18600 "ot_ammo"',
        # pain
        'delay 19000 "ot_spawn monster_soldier_tough"', 'delay 19800 "ot_hurt"', 'delay 26500 "ot_clear"',
        'delay 27000 "ot_spawn monster_soldier_stoic"', 'delay 27800 "ot_hurt"', 'delay 34500 "ot_clear"',
        # aggression: seen for 6 s each
        'delay 35000 "ot_spawn monster_soldier_calm"', 'delay 35100 "notarget"', 'delay 41000 "notarget"',
        'delay 41100 "ot_clear"', 'delay 41300 "echo calm done"',
        'delay 41500 "ot_spawn monster_soldier"', 'delay 41600 "notarget"', 'delay 47500 "notarget"',
        'delay 47600 "ot_clear"',
        'delay 48500 quit',
    ]
    with tempfile.TemporaryDirectory(prefix="opentech2-behavior-") as home:
        user_dir = Path(home) / ".opentech2"
        (user_dir / "baseq2").mkdir(parents=True)
        (user_dir / "modb" / "defs").mkdir(parents=True)
        (user_dir / "modb" / "scripts").mkdir(parents=True)
        (user_dir / "modb" / "defs" / "modb.items").write_text(ITEMS)
        (user_dir / "modb" / "defs" / "modb.monsters").write_text(MONSTERS)
        (user_dir / "modb" / "scripts" / "modb.lua").write_text(SCRIPT)
        (user_dir / "baseq2" / "behavior.cfg").write_text("\n".join(script) + "\n")
        environment = dict(os.environ, HOME=home, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        try:
            result = subprocess.run(["stdbuf", "-oL", str(CLIENT_BINARY), "-datadir", str(DATA_DIR),
                                     "+set", "fs_mods", "modb",
                                     "+set", "fixedtime", "16667", "+set", "vid_renderer", "soft", "+set", "r_vsync", "0",
                                     "+set", "cl_maxfps", "60", "+set", "s_initsound", "0", "+set", "g_classic_balance", "1",
                                     "+set", "skill", "1", "+exec", "behavior.cfg"],
                                    env=environment, stdin=subprocess.DEVNULL, capture_output=True, text=True,
                                    timeout=150, check=False)
            log = result.stdout + result.stderr
        except subprocess.TimeoutExpired as timeout:
            log = (timeout.stdout or b"").decode(errors="replace") + "\nERROR: the game didn't quit\n"
    (OUTPUT_DIR / f"{name}.log").write_text(log)
    return log


def main():
    if OUTPUT_DIR.exists():
        shutil.rmtree(OUTPUT_DIR)
    OUTPUT_DIR.mkdir(parents=True)
    results = []

    def report(passed, text):
        results.append(passed)
        print(f"{'ok' if passed else 'FAIL':<6}{text}")

    log = session("behavior")

    changes = dict(re.findall(r"^frame changes\s+(\S+)\s+(\d+)$", log, re.M))
    fast, stock = int(changes.get("monster_soldier_fast", 0)), int(changes.get("monster_soldier", 0))
    report(stock >= 15 and 1.7 <= fast / max(stock, 1) <= 2.3,
           f"\"speed_percent\" 200: {fast} frame changes in 2 s, a stock soldier {stock}")

    ammo = [(gun, int(count)) for gun, count in re.findall(r"^ammo\s+(\S+)\s+(\d+)$", log, re.M)]
    if len(ammo) == 4:
        machinegun, fastgun = ammo[0][1] - ammo[1][1], ammo[2][1] - ammo[3][1]
    else:
        machinegun = fastgun = 0
    report(machinegun >= 25 and 1.7 <= fastgun / max(machinegun, 1) <= 2.3,
           f"\"fire_rate\" 200: the Fastgun used {fastgun} Bullets in 3 s, the Machinegun {machinegun}")

    pains = {name: (int(count), int(health)) for name, count, health in
             re.findall(r"^pains\s+(\S+)\s+(\d+)\s+(-?\d+)$", log, re.M)}
    tough, stoic = pains.get("monster_soldier_tough", (0, 0)), pains.get("monster_soldier_stoic", (0, 0))
    report(stoic[0] == 1 and tough[0] >= 2,
           f"\"pain_delay\" 30: hurt 10 times in 5 s, flinched {stoic[0]} time(s); stock wait {tough[0]}")
    report(tough[1] == 4900 and stoic[1] == 4900, f"game.damage: 10 x 10 damage, health {tough[1]} and {stoic[1]} of 5000")

    calm_part, _, stock_part = log.partition("calm done")
    calm_shots = len(re.findall(r"attacker monster_soldier_calm target player", calm_part))
    stock_shots = len(re.findall(r"attacker monster_soldier target player", stock_part))
    report(calm_shots == 0 and stock_shots >= 1,
           f"\"aggression\" 0: the calm soldier hit the player {calm_shots} times in 6 s, a stock one {stock_shots}")

    spawns = re.findall(r"^monster_spawn\s+(\S+)\s+(\d+)$", log, re.M)
    report(len(spawns) == 6 and all(int(number) > 1 for _, number in spawns),
           f"monster_spawn: {len(spawns)} spawns heard, with entity numbers")
    cleared = re.findall(r"^cleared\s+(\d+)\s+(\d+)$", log, re.M)
    report(len(cleared) == 6 and all(before != "0" and after == "0" for before, after in cleared),
           f"game.monsters / game.remove: {cleared}")
    report("numbered wrong" not in log, "monster_damage carries the monster's entity number")
    report(re.search(r"\"fire_rate\" needs a percent from 10 to 400, not \"1000\"", log) is not None and
           "\"speed_percent\" can't be 5" in log and "\"pain_delay\" needs seconds from 0 to 60, not \"forever\"" in log,
           "mistakes are reported")

    errors = [line for line in log.splitlines() if "ERROR" in line or "crashed" in line or "script error" in line]
    report(not errors, "no errors or crashes" + (f" ({errors[0].strip()})" if errors else ""))

    passed = all(results)
    print(f"\nBehaviour check {'passed' if passed else 'FAILED'}. Logs in {OUTPUT_DIR}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
