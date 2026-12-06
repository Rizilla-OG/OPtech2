#!/usr/bin/env python3
"""Writes stuff/fgd/optech2.fgd, the entity definitions OpenTech2 ships for
its stock game (the in-game editor reads them; TrenchBroom can too).

Made from the game code itself, so it lists what our game library really
spawns and reads:
  - every class with a QUAKED comment (id's entity notes, in src/game):
    its colour, size (or ? for brush entities), spawnflag names, help text,
    the "keys" its notes mention and numbered sound lists;
  - key types from the spawn field tables (savegame/tables/entfields.h and
    stfields.h: int, float, vector, string);
  - a few hand-written bases below (skill flags, names and targets, monster
    keys, the world's sky / fog / music keys).
Run it again after adding or changing a QUAKED comment.

Usage:
  gen_fgd.py
"""

import re
from pathlib import Path

REPO_DIR = Path(__file__).resolve().parent.parent
GAME_DIR = REPO_DIR / "src" / "game"
OUTPUT = REPO_DIR / "stuff" / "fgd" / "optech2.fgd"
FIELD_TABLES = [GAME_DIR / "savegame" / "tables" / "entfields.h", GAME_DIR / "savegame" / "tables" / "stfields.h"]
# the re-release game copy and bots aren't our stock game library
SKIP_DIRS = {"rerelease", "bot"}

HEADER = """// OpenTech2 entity definitions for the stock game (baseq2).
// Written by tools/gen_fgd.py from the game code's QUAKED notes and spawn field
// tables; edit those and run it again rather than editing this file.
// Mods ship their own fgd/<name>.fgd; a class there replaces the one here.

@baseclass = EditorFlags [
    spawnflags(flags) = [
        256 : "Not in Easy" : 0
        512 : "Not in Normal" : 0
        1024 : "Not in Hard" : 0
        2048 : "Not in Deathmatch" : 0
        4096 : "Not in Coop" : 0
        16384 : "Coop only" : 0
    ]
]

@baseclass = Targetname [
    targetname(target_source) : "Name" : : "Other entities fire this one by this name."
]

@baseclass = Targets [
    target(target_destination) : "Target" : : "Fired when this one is used or triggered."
    killtarget(target_destination) : "Kill target" : : "Removed from the level when this one fires."
    delay(float) : "Delay" : : "Seconds before the targets fire."
    message(string) : "Message" : : "Printed on the screen when this one fires."
]

@baseclass = Angle [
    angle(integer) : "Facing (yaw)" : 0 : "Degrees; -1 points up, -2 down."
]

// Keys the map compiler (ericw-tools' qbsp and light) reads; the game ignores them.
// Written here from ericw-tools' documentation, in our own words.
@baseclass = CompilerWorld [
    _sunlight(float) : "Sunlight brightness" : : "Light from the sky: brightness of the sun (light)."
    _sunlight_color(color255) : "Sunlight colour" : : "Colour of the sunlight (light)."
    _sunlight_mangle(vector) : "Sun direction" : : "Pitch, yaw and roll the sunlight comes from (light)."
    _sunlight_penumbra(float) : "Sun softness" : : "Degrees the sun's shadows blur over (light)."
    _sunlight_dirt(choices) : "Dirt on sunlight" : : "Ambient occlusion on the sunlight (light)." = [
        -1 : "Off"
        1 : "On"
    ]
    _sunlight2(float) : "Sky dome brightness" : : "Light from the whole sky, not one direction (light)."
    _sunlight2_color(color255) : "Sky dome colour" : : "Colour of the sky dome light (light)."
    _sunlight3(float) : "Lower sky dome brightness" : : "Sky light from below (light)."
    _minlight(float) : "Minimum light" : : "No spot of the world is darker than this (light)."
    _minlight_color(color255) : "Minimum light colour" : : "Colour of the minimum light (light)."
    _minlight_dirt(choices) : "Dirt on minimum light" : : "Ambient occlusion on the minimum light (light)." = [
        -1 : "Off"
        1 : "On"
    ]
    _dirt(choices) : "Dirt (ambient occlusion)" : : "Darken corners and creases, for every light (light)." = [
        -1 : "Off"
        1 : "On"
    ]
    _dirtscale(float) : "Dirt strength" : : "How dark the dirt makes corners (light)."
    _dirtgain(float) : "Dirt gain" : : "Exponent that shapes the dirt (light)."
    _dirtdepth(float) : "Dirt depth" : : "How far, in units, dirt looks for nearby surfaces (light)."
    _range(float) : "Light range scale" : : "Scales how far every light reaches (light)."
    _dist(float) : "Light distance scale" : : "Scales the falloff distance of every light (light)."
    _gamma(float) : "Lightmap gamma" : : "Brightens or darkens the whole lightmap (light)."
    _anglescale(float) : "Angle scale" : : "How much a surface's angle to a light dims it, 0 to 1 (light)."
    _bounce(choices) : "Bounce light" : : "Light bounces off surfaces once (light)." = [
        0 : "Off"
        1 : "On"
    ]
    _bouncescale(float) : "Bounce strength" : : "Brightness of bounced light (light)."
    _bouncecolorscale(float) : "Bounce colour" : : "How much a surface's colour tints its bounced light, 0 to 1 (light)."
    _lightmap_scale(integer) : "Lightmap scale" : : "Lightmap texels per 16 units; smaller is sharper (qbsp)."
    _phong(choices) : "Smooth shading" : : "Smooth light across brush edges for the whole world (light)." = [
        0 : "Off"
        1 : "On"
    ]
    _phong_angle(float) : "Smoothing angle" : : "Edges sharper than this stay hard (light)."
]

@baseclass = CompilerLight [
    light(integer) : "Brightness" : 300 : "How bright the light is."
    _color(color255) : "Colour"
    style(integer) : "Light style" : 0 : "Flicker or pulse pattern; 0 is steady. Switchable lights get their own."
    _cone(float) : "Spotlight cone" : 10 : "For a spotlight (aimed with target or mangle): the cone's angle in degrees."
    _softangle(float) : "Spotlight soft edge" : : "Inner angle where the spotlight starts to fade (light)."
    mangle(vector) : "Spotlight direction" : : "Pitch, yaw, roll for a spotlight with no target (light)."
    wait(float) : "Falloff scale" : 1 : "Bigger fades faster (light)."
    delay(choices) : "Falloff" : 0 : "How the light fades with distance (light)." = [
        0 : "Linear"
        1 : "Inverse distance"
        2 : "Inverse square"
        3 : "None (fills the range evenly)"
        4 : "Local minimum light"
        5 : "Inverse square, offset"
    ]
    _falloff(float) : "Falloff distance" : : "Units until the light reaches zero, for linear lights (light)."
    _deviance(float) : "Area light size" : : "Spreads the light over a sphere this big, for soft shadows (light)."
    _samples(integer) : "Area light samples" : : "How many points the sphere is split into (light)."
    _dirt(choices) : "Dirt" : : "Ambient occlusion for this light (light)." = [
        -1 : "Off"
        0 : "As the world"
        1 : "On"
    ]
    _anglescale(float) : "Angle scale" : : "How much a surface's angle dims this light, 0 to 1 (light)."
    _bounce(float) : "Bounce scale" : : "How much of this light bounces (light)."
    _sun(choices) : "Is a sun" : : "Make this light the sun, aimed by target or mangle (light)." = [
        0 : "No"
        1 : "Yes"
    ]
    _nostaticlight(choices) : "Not baked" : : "Leave this light out of the lightmap (light)." = [
        0 : "Baked"
        1 : "Not baked"
    ]
]

@baseclass = CompilerBrush [
    _minlight(float) : "Minimum light" : : "This entity's surfaces are never darker than this (light)."
    _minlight_color(color255) : "Minimum light colour" : : "(light)"
    _shadow(choices) : "Casts shadows" : : "Whether this brush entity blocks light (light)." = [
        0 : "No"
        1 : "Yes"
    ]
    _shadowself(choices) : "Shadows itself" : : "Blocks light on its own surfaces only (light)." = [
        0 : "No"
        1 : "Yes"
    ]
    _phong(choices) : "Smooth shading" : : "Smooth light across this entity's edges (light)." = [
        0 : "Off"
        1 : "On"
    ]
    _phong_angle(float) : "Smoothing angle" : : "(light)"
    _lmscale(integer) : "Lightmap scale" : : "Lightmap texels per 16 units for this entity (qbsp)."
    _dirt(choices) : "Dirt" : : "Ambient occlusion on this entity (light)." = [
        -1 : "Off"
        1 : "On"
    ]
]

// Keys the re-release added that most point entities take.
@baseclass = Rendering [
    alpha(float) : "See-through" : : "0 to 1; 1 is solid."
    scale(float) : "Model scale" : : "One number, or x y z."
    rgba(string) : "Tint" : : "Red green blue alpha, 0 to 255 each."
    fade_start_dist(float) : "Fade start" : : "Distance where the model starts to fade out."
    fade_end_dist(float) : "Fade end" : : "Distance where it's gone."
    effects(integer) : "Effects" : : "Effect flags (EF_*) to add."
]

@baseclass = ShadowLight [
    shadowlightradius(float) : "Shadow light radius" : : "Makes this a real-time shadow-casting light of this radius."
    shadowlightintensity(float) : "Shadow light brightness"
    shadowlightresolution(integer) : "Shadow map size"
    shadowlightstyle(integer) : "Shadow light style"
    shadowlightconeangle(float) : "Shadow light cone" : : "Degrees, for a spotlight."
    shadowlightstartfadedistance(float) : "Shadow light fade start"
    shadowlightendfadedistance(float) : "Shadow light fade end"
    shadowlightstyletarget(target_destination) : "Shadow light style from" : : "Takes its style from this entity."
]

// Movers: replace their sounds; "" or 0 silences one.
@baseclass = MoverSounds [
    noise_start(string) : "Start sound"
    noise_middle(string) : "Moving sound"
    noise_end(string) : "Stop sound"
]

@baseclass base(EditorFlags, Targetname, Angle, Rendering) = Monster [
    target(target_destination) : "Target" : : "Path corner to walk to, or fired when it first sees a player."
    combattarget(target_destination) : "Combat target" : : "Point it runs to when it starts fighting."
    deathtarget(target_destination) : "Death target" : : "Fired when it dies."
    killtarget(target_destination) : "Kill target"
    item(string) : "Item it drops" : : "An item classname, dropped when it dies."
    health_multiplier(float) : "Health multiplier" : 1
    healthtarget(target_destination) : "Health target" : : "Fired each time it's hurt; point it at a trigger_health_relay."
    itemtarget(target_destination) : "Item target" : : "Fired when the item it drops is picked up."
    power_armor_type(choices) : "Power armor" : : "Replaces the armor it normally has." =
    [
        0 : "None"
        1 : "Power screen"
        2 : "Power shield"
    ]
    power_armor_power(integer) : "Power armor cells"
    reinforcements(string) : "Reinforcements" : : "Medic commander and carrier: what they summon, classname and strength separated by ; (monster_soldier_ss 2;monster_stalker 1)."
    monster_slots(integer) : "Summon slots" : : "Medic commander and carrier: how much strength they may summon (up to twice on hard)."
]

@baseclass base(EditorFlags, Targetname, Angle, Rendering) = Item [
    target(target_destination) : "Target" : : "Fired when it's picked up."
]
"""

WORLD_KEYS = """    message(string) : "Level name" : : "Shown when a player enters."
    sky(string) : "Sky" : : "Sky name, from env/ (unit1_, space1, ...)."
    skyaxis(vector) : "Sky axis" : : "Axis the sky turns around."
    skyrotate(float) : "Sky rotation" : : "Degrees a second."
    skyautorotate(integer) : "Sky turns by itself" : 1
    sounds(integer) : "Music track" : : "CD track number."
    music(string) : "Music" : : "A music file, in place of the track number."
    gravity(integer) : "Gravity" : 800
    nextmap(string) : "Next map" : : "Map to go to after this one (deathmatch)."
    start_items(string) : "Starting items" : : "Items given at the start: name and amount, separated by ;"
    instantitems(integer) : "Instant item use" : 0
    loop_count(integer) : "Music loop count"
    hub_map(integer) : "Hub map" : 0
    no_grapple(integer) : "No CTF grapple" : 0
    fog_color(color) : "Fog colour"
    fog_density(float) : "Fog density" : : "0 to 1."
    fog_sky_factor(float) : "Fog on the sky" : : "0 to 1."
    heightfog_density(float) : "Height fog density"
    heightfog_falloff(float) : "Height fog falloff"
    heightfog_start_color(color) : "Height fog start colour"
    heightfog_end_color(color) : "Height fog end colour"
    heightfog_start_dist(float) : "Height fog start height"
    heightfog_end_dist(float) : "Height fog end height"
"""

TARGET_KEYS = {"target", "killtarget", "deathtarget", "combattarget", "pathtarget", "team"}
COLOR_KEYS = {"_color", "color", "fog_color"}
FIELD_TYPES = {"F_INT": "integer", "F_FLOAT": "float", "F_VECTOR": "vector", "F_SCALE": "float"}


def read_field_types():
    types = {}
    for table in FIELD_TABLES:
        for name, kind in re.findall(r'\{"([A-Za-z_0-9]+)",\s*[A-Z]+\([^)]*\),\s*(F_[A-Z]+)', table.read_text()):
            types.setdefault(name.lower(), FIELD_TYPES.get(kind, "string"))
    return types


def quote(text):
    return '"' + text.replace('"', "'").strip() + '"'


def parse_blocks():
    """Every QUAKED comment: (name, colour, size or None, flag names, body lines)."""
    blocks = {}
    for path in sorted(GAME_DIR.rglob("*.c")):
        if SKIP_DIRS & set(path.relative_to(GAME_DIR).parts):
            continue
        lines = path.read_text(errors="replace").splitlines()
        for index, line in enumerate(lines):
            match = re.search(r"QUAKED\s+(\S+)\s+(.*)", line)
            if not match:
                continue
            name, rest = match.group(1), match.group(2).strip()
            # leading groups: (colour) (mins) (maxs), or (colour) ?, or (mins) (maxs) with no colour
            groups = []
            while rest.startswith("("):
                close = rest.find(")")
                if close < 0:
                    break
                groups.append(rest[1:close])
                rest = rest[close + 1:].strip()
            size = None
            if rest.startswith("?"):
                rest = rest[1:]
                color = groups[0] if groups else "0.5 0.5 0.5"
            elif len(groups) >= 3:
                color, size = groups[0], (groups[1], groups[2])
            elif len(groups) == 2:
                color, size = "0.5 0.5 0.5", (groups[0], groups[1])
            else:
                continue
            flags = rest.split()
            body = []
            for follow in lines[index + 1:]:
                if "*/" in follow:
                    break
                body.append(re.sub(r"^\s*\*?\s?", "", follow).rstrip())
            blocks.setdefault(name, (name, color, size, flags, body))
    return blocks


def color_255(text):
    numbers = [float(value) for value in text.replace(",", " ").split()[:3]]
    if len(numbers) != 3:
        return "128 128 128"
    return " ".join(str(int(round(min(max(value, 0), 1) * 255))) for value in numbers)


def keys_from_body(body, field_types):
    """("key", help) pairs and numbered sound lists from the notes."""
    keys, order = {}, []
    current = None
    for line in body:
        match = re.match(r'"([A-Za-z_0-9]+)"\s*:?\s*(.*)', line.strip())
        if match:
            current = match.group(1).lower()
            if current not in keys:
                keys[current] = {"help": match.group(2).strip(), "choices": []}
                order.append(current)
            continue
        bare = re.match(r"(sounds)\s*$", line.strip())
        if bare:
            current = "sounds"
            if current not in keys:
                keys[current] = {"help": "", "choices": []}
                order.append(current)
            continue
        choice = re.match(r"(-?\d+)\)\s*(.*)", line.strip())
        if choice and current in keys:
            label = choice.group(2).strip() or "(none)"
            keys[current]["choices"].append((choice.group(1), label))
            continue
        if not line.strip():
            current = None
        elif current in keys and line.startswith((" ", "\t")) and not keys[current]["choices"]:
            # the key's help going on over an indented line
            keys[current]["help"] = (keys[current]["help"] + " " + line.strip()).strip()
    return [(key, keys[key]) for key in order]


def description(body, flags):
    """The notes' opening paragraph, before any key, flag or list lines."""
    text = []
    flag_names = {flag.lower() for flag in flags}
    for line in body:
        stripped = line.strip()
        if stripped.lower().startswith("optech2:"):
            stripped = stripped[len("optech2:"):].strip()
        if not stripped:
            if text:
                break
            continue
        first_word = re.split(r"[\s:-]", stripped, maxsplit=1)[0].lower()
        if (stripped.startswith('"') or first_word in flag_names or re.match(r"[A-Z_]{3,}\s", stripped)
                or re.match(r"-?\d+[).=]?\s", stripped)):
            break
        text.append(stripped)
    joined = " ".join(text)[:300]
    return joined[:1].upper() + joined[1:]


def main():
    field_types = read_field_types()
    blocks = parse_blocks()
    out = [HEADER]

    for name in sorted(blocks):
        _, color, size, flags, body = blocks[name]
        solid = size is None
        if name == "worldspawn":
            bases = ["CompilerWorld"]
        elif name == "light" or name.startswith("light_spot"):
            bases = ["EditorFlags", "Targetname", "Targets", "Angle", "CompilerLight", "ShadowLight"]
        elif name.startswith("monster_"):
            bases = ["Monster"]
        elif name.split("_")[0] in ("item", "weapon", "ammo", "key"):
            bases = ["Item"]
        elif solid and name in ("func_door", "func_door_rotating", "func_door_secret", "func_plat", "func_plat2",
                                "func_train", "func_button", "func_water", "func_rotating"):
            bases = ["EditorFlags", "Targetname", "Targets", "CompilerBrush", "MoverSounds"]
        elif solid:
            bases = ["EditorFlags", "Targetname", "Targets", "CompilerBrush"]
        else:
            bases = ["EditorFlags", "Targetname", "Targets", "Angle", "Rendering"]

        head = "@SolidClass" if solid else "@PointClass"
        if bases:
            head += f" base({', '.join(bases)})"
        if not solid:
            head += f" size({size[0].strip()}, {size[1].strip()})"
        head += f" color({color_255(color)}) = {name}"
        text = description(body, flags)
        if text:
            head += f" : {quote(text)}"
        out.append(head + "\n[")

        if name == "worldspawn":
            out.append(WORLD_KEYS.rstrip("\n"))

        # spawnflags: one bit per name in the QUAKED line ("x" and "-" hold a place)
        flag_lines = []
        for bit, flag in enumerate(flags):
            if flag.lower() in ("x", "-", "?") or not re.match(r"^[A-Za-z_0-9-]+$", flag):
                continue
            label = flag.replace("_", " ").lower()
            label = label[0].upper() + label[1:]
            note = ""
            for line in body:
                hit = re.match(rf"{re.escape(flag)}\s*[-:]?\s+(.*)", line.strip(), re.IGNORECASE)
                if hit:
                    note = hit.group(1).strip()
                    break
            entry = f"        {1 << bit} : {quote(label)} : 0"
            if note:
                entry += f" : {quote(note)}"
            flag_lines.append(entry)
        if flag_lines:
            out.append("    spawnflags(flags) = [\n" + "\n".join(flag_lines) + "\n    ]")

        for key, info in keys_from_body(body, field_types):
            if name == "worldspawn" or key in ("spawnflags", "targetname"):
                continue
            if info["choices"]:
                kind = "choices"
            elif key in TARGET_KEYS:
                kind = "target_destination"
            elif key in COLOR_KEYS:
                kind = "color"
            elif key in ("angle", "sounds", "style", "count", "dmg", "health", "mass"):
                kind = "integer"
            else:
                kind = field_types.get(key, "string")
            line = f"    {key}({kind}) : {quote(key)}"
            if info["help"]:
                line += f" : : {quote(info['help'])}"
            if info["choices"]:
                line += " = [\n" + "\n".join(f"        {value} : {quote(label)}" for value, label in info["choices"]) + "\n    ]"
            out.append(line)

        out.append("]\n")

    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_text("\n".join(out))
    print(f"Wrote {OUTPUT.relative_to(REPO_DIR)}: {len(blocks)} classes")


if __name__ == "__main__":
    main()
