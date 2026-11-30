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

@baseclass base(EditorFlags, Targetname, Angle) = Monster [
    target(target_destination) : "Target" : : "Path corner to walk to, or fired when it first sees a player."
    combattarget(target_destination) : "Combat target" : : "Point it runs to when it starts fighting."
    deathtarget(target_destination) : "Death target" : : "Fired when it dies."
    killtarget(target_destination) : "Kill target"
    item(string) : "Item it drops" : : "An item classname, dropped when it dies."
    health_multiplier(float) : "Health multiplier" : 1
]

@baseclass base(EditorFlags, Targetname, Angle) = Item [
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
            match = re.search(r"QUAKED\s+(\S+)\s+\(([^)]*)\)\s*(.*)", line)
            if not match:
                continue
            name, color, rest = match.group(1), match.group(2), match.group(3).strip()
            size = None
            if rest.startswith("?"):
                rest = rest[1:]
            else:
                sizes = re.match(r"\(([^)]*)\)\s*\(([^)]*)\)\s*(.*)", rest)
                if sizes:
                    size = (sizes.group(1), sizes.group(2))
                    rest = sizes.group(3)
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
    return " ".join(text)[:300]


def main():
    field_types = read_field_types()
    blocks = parse_blocks()
    out = [HEADER]

    for name in sorted(blocks):
        _, color, size, flags, body = blocks[name]
        solid = size is None
        if name == "worldspawn":
            bases = []
        elif name.startswith("monster_"):
            bases = ["Monster"]
        elif name.split("_")[0] in ("item", "weapon", "ammo", "key"):
            bases = ["Item"]
        elif solid:
            bases = ["EditorFlags", "Targetname", "Targets"]
        else:
            bases = ["EditorFlags", "Targetname", "Targets", "Angle"]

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
