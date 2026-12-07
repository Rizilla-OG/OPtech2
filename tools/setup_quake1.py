#!/usr/bin/env python3
"""
Sets up a "quake1" folder so OpenTech2 can play Quake 1's maps (cm_quake1maps).

It needs your own copy of Quake: the re-release (Steam or GOG) or the original.
Nothing of Quake's is in OpenTech2; this script only links or copies files from
your install into your OpenTech2 user folder:

  quake1/pak0.pak (and pak1.pak)       linked (copied on Windows or with --copy)
  quake1/music/                        the re-release's soundtrack, if it has one
  quake1/models/monsters/<name>/...    the monster models at the paths the game reads
  quake1/models/proj/<name>/...        their projectiles
  quake1/defs/quake1.items             Quake 1's items as Quake II items
  quake1/defs/quake1.monsters          the three monsters with other names
  quake1/models/entity.dat             the torch and flame models

Then start the game with:
  OpenTech2 +set game quake1 +set cm_quake1maps 1 +map start

Usage:
  python3 tools/setup_quake1.py                    find Quake and the user folder
  python3 tools/setup_quake1.py --quake <path>     Quake's folder (or its id1 folder)
  python3 tools/setup_quake1.py --dest <path>      the quake1 folder to make
  --copy    copy the paks and music instead of linking them
  --force   replace definition files that are already there (the old ones are kept as .bak)
"""

import argparse
import os
import shutil
import struct
import sys

# Quake II style model folder -> Quake 1 model name in progs/
MONSTER_MODELS = {
    "army": "soldier",
    "dog": "dog",
    "demon": "demon",
    "enforcer": "enforcer",
    "hknight": "hknight",
    "knight": "knight",
    "ogre": "ogre",
    "rotfish": "fish",
    "shalrath": "shalrath",
    "shambler": "shambler",
    "tarbaby": "tarbaby",
    "wizard": "wizard",
    "zombie": "zombie",
}

OTHER_MODELS = {
    "models/monsters/objects/laser/tris.mdl": "progs/laser.mdl",
    "models/proj/fireball/tris.mdl": "progs/lavaball.mdl",
    "models/proj/lightning/tris.mdl": "progs/bolt.mdl",
    "models/proj/pod/tris.mdl": "progs/v_spike.mdl",
    "models/proj/spit/tris.mdl": "progs/w_spike.mdl",
}

# classname, Quake II base, model, pickup sound, rotate
ITEMS = [
    ("item_shells", "ammo_shells", "progs/shellssmall.mdl", "weapons/lock4.wav", "0"),
    ("item_spikes", "ammo_bullets", "progs/nailssmall.mdl", "weapons/lock4.wav", "0"),
    ("item_rockets", "ammo_rockets", "progs/rocketssmall.mdl", "weapons/lock4.wav", "0"),
    ("item_cells", "ammo_cells", "progs/cellssmall.mdl", "weapons/lock4.wav", "0"),
    ("item_armor1", "item_armor_jacket", "progs/armor.mdl", "items/armor1.wav", "1"),
    ("item_armor2", "item_armor_combat", "progs/armor.mdl", "items/armor1.wav", "1"),
    ("item_armorInv", "item_armor_body", "progs/armor.mdl", "items/armor1.wav", "1"),
    ("item_artifact_super_damage", "item_quad", "progs/quaddama.mdl", "items/damage.wav", "1"),
    ("item_artifact_invulnerability", "item_invulnerability", "progs/invulner.mdl", "items/protect.wav", "1"),
    ("item_artifact_envirosuit", "item_enviro", "progs/suit.mdl", "items/suit.wav", "1"),
    ("item_artifact_invisibility", "item_invisibility", "progs/invisibl.mdl", "items/inv1.wav", "1"),
    ("weapon_supernailgun", "weapon_chaingun", "progs/g_nail2.mdl", "weapons/pkup.wav", "1"),
    ("weapon_lightning", "weapon_hyperblaster", "progs/g_light.mdl", "weapons/pkup.wav", "1"),
    ("item_key1", "key_blue_key", None, None, None),
    ("item_key2", "key_red_key", None, None, None),
]

MONSTERS_DEFS = """// Quake 1 monsters the game knows by other names (made by tools/setup_quake1.py).

{
"classname" "monster_demon1"
"base" "monster_demon"
}

{
"classname" "monster_hell_knight"
"base" "monster_hknight"
}

{
"classname" "monster_fish"
"base" "monster_flipper"
}
"""

ENTITY_DAT = """// Quake 1 torches and flames (made by tools/setup_quake1.py). Fields are separated by |; see the wiki's Quake 1 Maps page.
light_torch_small_walltorch|progs/flame.mdl|1|1|1||-10|-10|-20|10|10|20||0|0|0|0|0|0||0|0||Quake 1 wall torch|0|0|0|0|0|0|0|0|0|0||0
light_flame_large_yellow|progs/flame2.mdl|1|1|1||-10|-10|-40|10|10|40||0|0|0|0|0|0||0|0||Quake 1 large flame|0|0|0|0|0|0|0|0|0|0||0
light_flame_small_yellow|progs/flame2.mdl|1|1|1||-10|-10|-12|12|12|18||0|0|0|0|0|0||0|0||Quake 1 small flame|0|0|0|0|0|0|0|0|0|0||0
light_flame_small_white|progs/flame2.mdl|1|1|1||-10|-10|-12|12|12|18||0|0|0|0|0|0||0|0||Quake 1 small white flame|0|0|0|0|0|0|0|0|0|0||0
"""


def find_child(folder, name):
    """A file or folder in folder, any letter case (the original Quake has "Id1")."""
    if not os.path.isdir(folder):
        return None
    for entry in os.listdir(folder):
        if entry.lower() == name.lower():
            return os.path.join(folder, entry)
    return None


def find_id1(quake_path):
    """Quake's id1 folder with pak0.pak, preferring the re-release's."""
    candidates = [quake_path]
    rerelease = find_child(quake_path, "rerelease")
    if rerelease:
        candidates.insert(0, find_child(rerelease, "id1") or "")
    candidates.append(find_child(quake_path, "id1") or "")
    for folder in candidates:
        if folder and find_child(folder, "pak0.pak"):
            return folder
    return None


def guess_quake_folders():
    home = os.path.expanduser("~")
    steam_libraries = [
        os.path.join(home, ".local/share/Steam"),
        os.path.join(home, ".steam/steam"),
        os.path.join(home, ".var/app/com.valvesoftware.Steam/.local/share/Steam"),
        "C:/Program Files (x86)/Steam",
        "C:/Program Files/Steam",
    ]
    folders = [os.path.join(library, "steamapps/common/Quake") for library in steam_libraries]
    folders += [
        os.path.join(home, "GOG Games/Quake"),
        "C:/GOG Games/Quake",
        "C:/Program Files (x86)/GOG Galaxy/Games/Quake",
    ]
    return folders


def guess_user_folder():
    """OpenTech2's user folder, as the engine picks it."""
    home = os.path.expanduser("~")
    if sys.platform.startswith("win"):
        return os.path.join(home, "Documents", "OpenTech2")
    old_home = os.path.join(home, ".opentech2")
    if os.path.isdir(old_home):
        return old_home
    data_home = os.environ.get("XDG_DATA_HOME") or os.path.join(home, ".local/share")
    return os.path.join(data_home, "OpenTech2")


class Paks:
    """The files inside Quake's pak files, later paks winning."""

    def __init__(self, paths):
        self.files = {}
        for path in paths:
            with open(path, "rb") as pak:
                ident, offset, length = struct.unpack("<4sii", pak.read(12))
                if ident != b"PACK":
                    sys.exit(f"{path} is not a pak file")
                pak.seek(offset)
                directory = pak.read(length)
            for index in range(length // 64):
                name, file_offset, file_length = struct.unpack("<56sii", directory[index * 64:index * 64 + 64])
                name = name.split(b"\0")[0].decode("latin1").lower()
                self.files[name] = (path, file_offset, file_length)

    def has(self, name):
        return name.lower() in self.files

    def read(self, name):
        path, offset, length = self.files[name.lower()]
        with open(path, "rb") as pak:
            pak.seek(offset)
            return pak.read(length)


def link_or_copy(source, target, copy):
    if os.path.lexists(target):
        if os.path.islink(target) or os.path.isfile(target):
            os.remove(target)
        else:
            shutil.rmtree(target)
    if not copy:
        try:
            os.symlink(source, target, target_is_directory=os.path.isdir(source))
            return "linked"
        except OSError:
            pass  # Windows without the right to make links
    if os.path.isdir(source):
        shutil.copytree(source, target)
    else:
        shutil.copyfile(source, target)
    return "copied"


def write_file(path, data, force):
    """Writes path unless it's there already (with force: keeps the old one as .bak)."""
    if os.path.exists(path):
        if not force:
            print(f"  kept {path} (already there; --force replaces it)")
            return
        shutil.copyfile(path, path + ".bak")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    mode = "wb" if isinstance(data, bytes) else "w"
    with open(path, mode) as out:
        out.write(data)
    print(f"  wrote {path}")


def model_exists(paks, model):
    """True if the model is in the paks as .mdl, or as the re-release's .md5mesh."""
    stem = os.path.splitext(model)[0]
    return paks.has(model) or paks.has(stem + ".md5mesh")


def items_defs(paks):
    lines = ["// Quake 1's items as Quake II items (made by tools/setup_quake1.py).",
             "// The Super Nailgun is the Chaingun and nails are bullets; the Nailgun is the",
             "// ETF Rifle (the game does that one itself).", ""]
    for classname, base, model, sound, rotate in ITEMS:
        lines.append("{")
        lines.append(f'"classname" "{classname}"')
        lines.append(f'"base" "{base}"')
        if model and model_exists(paks, model):
            lines.append(f'"world_model" "{model}"')
            lines.append(f'"pickup_sound" "{sound}"')
            lines.append(f'"rotate" "{rotate}"')
        lines.append("}")
        lines.append("")
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description="Set up a quake1 folder for OpenTech2's Quake 1 maps.")
    parser.add_argument("--quake", help="Quake's folder, or its id1 folder")
    parser.add_argument("--dest", help="the quake1 folder to make (default: in OpenTech2's user folder)")
    parser.add_argument("--copy", action="store_true", help="copy the paks and music instead of linking them")
    parser.add_argument("--force", action="store_true", help="replace definition files already there")
    args = parser.parse_args()

    if args.quake:
        id1 = find_id1(os.path.expanduser(args.quake))
        if not id1:
            sys.exit(f"No pak0.pak found in {args.quake} (or its id1 or rerelease/id1 folder).")
    else:
        id1 = None
        for folder in guess_quake_folders():
            id1 = find_id1(folder)
            if id1:
                break
        if not id1:
            sys.exit("Couldn't find Quake. Point at it with --quake <folder>, for example\n"
                     "  --quake \"~/.local/share/Steam/steamapps/common/Quake\"")

    dest = os.path.expanduser(args.dest) if args.dest else os.path.join(guess_user_folder(), "quake1")
    print(f"Quake data: {id1}")
    print(f"Quake 1 folder: {dest}")
    os.makedirs(dest, exist_ok=True)

    pak_paths = []
    for name in ("pak0.pak", "pak1.pak"):
        source = find_child(id1, name)
        if source:
            pak_paths.append(source)
            how = link_or_copy(os.path.abspath(source), os.path.join(dest, name), args.copy)
            print(f"  {how} {name}")

    music = find_child(id1, "music")
    if music and os.path.isdir(music):
        how = link_or_copy(os.path.abspath(music), os.path.join(dest, "music"), args.copy)
        print(f"  {how} music/")

    paks = Paks(pak_paths)
    if not paks.has("maps/start.bsp"):
        print("  warning: no maps/start.bsp in the paks (the shareware Quake has only episode 1)")

    hd = 0
    for folder, model in MONSTER_MODELS.items():
        out = os.path.join(dest, "models", "monsters", folder)
        os.makedirs(out, exist_ok=True)
        if paks.has(f"progs/{model}.mdl"):
            with open(os.path.join(out, "tris.mdl"), "wb") as target:
                target.write(paks.read(f"progs/{model}.mdl"))
        # the re-release's HD model: mesh, animation and skin
        hd_files = {"tris.md5mesh": f"progs/{model}.md5mesh",
                    "tris.md5anim": f"progs/{model}.md5anim",
                    "tris_00_00.lmp": f"progs/{model}_00_00.lmp"}
        if all(paks.has(name) for name in hd_files.values()):
            for target_name, name in hd_files.items():
                with open(os.path.join(out, target_name), "wb") as target:
                    target.write(paks.read(name))
            hd += 1
    print(f"  wrote {len(MONSTER_MODELS)} monster models ({hd} with the re-release's HD model)")

    written = 0
    for target_name, model in OTHER_MODELS.items():
        if paks.has(model):
            path = os.path.join(dest, target_name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "wb") as target:
                target.write(paks.read(model))
            written += 1
    print(f"  wrote {written} projectile models")

    write_file(os.path.join(dest, "defs", "quake1.items"), items_defs(paks), args.force)
    write_file(os.path.join(dest, "defs", "quake1.monsters"), MONSTERS_DEFS, args.force)
    write_file(os.path.join(dest, "models", "entity.dat"), ENTITY_DAT, args.force)

    print("\nDone. Start the game with:")
    print("  OpenTech2 +set game quake1 +set cm_quake1maps 1 +map start")


if __name__ == "__main__":
    main()
