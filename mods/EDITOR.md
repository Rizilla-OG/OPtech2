# The in-game editor

OpenTech2 has a map entity editor built into the game. You can move, turn, add,
delete and change the entities of the map you're playing (monsters, items,
lights, triggers, doors and the rest), then play the level again with the
changes. Brushes (walls, floors, doors' shapes) aren't edited here: that stays
in your map editor (TrenchBroom, J.A.C.K., NetRadiant).

The editor works with every game: the stock game, mods, and re-release game
libraries such as q2arpg. It runs on the Vulkan and OpenGL 3 renderers
(`vid_renderer vk` or `gl3`).

> **Experimental.** Treat the editor as unsafe for now: only use it on maps and game folders you have
> backed up. Please report anything that goes wrong on GitHub
> (https://github.com/Rizilla-OG/OPtech2/issues) so it doesn't get lost.

## Opening it

Press **F8**, or type `editor` in the console. Single player pauses while the
editor is open; press F8 again to go back to the game.

| To | Do |
|---|---|
| Look around | hold the right mouse button and move the mouse |
| Fly | W A S D, Space up, C down, hold Shift to go faster |
| Pick an entity | click its box, or click it in the Entities list |
| Pick more than one | Ctrl+click boxes (Ctrl+click again takes one out); in the list, Ctrl+click or Shift+click a run |
| Pick every shown one | Ctrl+A (the kinds the Show checkboxes show) |
| Unpick | Esc, or click empty space |
| Move them | drag one of the arrows (red X, green Y, blue Z): every picked entity moves together |
| Turn them | drag the ring (changes each one's `angle`) |
| Move or turn freely | hold Ctrl while dragging (else grid steps and 15 degree steps) |
| Copy and move the copies | hold Shift when you start dragging an arrow |
| Nudge them one grid step | arrow keys (along the world axis nearest to where you look), Page Up / Page Down for up and down |
| Change the grid | `[` halves it, `]` doubles it (1 to 256, starts at 8), or the Grid box |
| Drop them to the floor | End, or Drop in the Entity window |
| Fly to them | F, Focus in the Entity window, or double-click in the Entities list |
| Link them | L (or Link), then click the entity they should trigger |
| Place a new entity | P (or Click to place), then click where it goes; Shift+click keeps placing |
| Undo, redo | Ctrl+Z, Ctrl+Y (or Ctrl+Shift+Z) |
| Copy them | Ctrl+D, or Copy in the Entity window (one grid step over, 16 at least) |
| Delete them | Delete, or Delete in the Entity window |
| Save | Ctrl+S, or Save |

Each entity has a box coloured by kind:

| Colour | Kind |
|---|---|
| red | monsters |
| green | items |
| blue | player starts |
| yellow | lights |
| cyan | triggers |
| purple | brush entities (doors, lifts) |
| grey | everything else |

The Show checkboxes hide kinds (triggers and brush entities start hidden), and
the Distance slider hides boxes far away. Picked entities are white and always
shown.

Lines show what triggers what (any `target`, `killtarget`, `pathtarget`,
`combattarget`, `deathtarget`, `healthtarget` or `itemtarget` pointing at a
`targetname`):

- yellow: from the picked entities to what they trigger;
- cyan: from whatever triggers the picked entities to them;
- grey: every shown entity's lines, when the **Links** checkbox is on.

### The Entities list

**Find** filters the list. It keeps entities whose class or key values
contain every word you type:

- `monster` finds every monster;
- `target=t1` finds what triggers `t1`;
- `monster spawnflags=256` finds monsters with that flag.

**Pick all found** selects them all, to move or delete together. Entities with
a `targetname` show it in brackets.

### Linking

Pick what should do the triggering (a button, a trigger, several monsters),
press **L**, then click what should be triggered (a door, a light). The
picked entities' `target` is set to its `targetname`; if it has none it gets
a free one (`t1`, `t2`, ...). One undo step takes it all back.

### Placing

Press **P** (or **Click to place** under New entity), then click in the
world. An entity of the class in the classname box goes where you clicked:
snapped to the grid where it fits, and dropped to the floor. Hold Shift while
clicking to place several; Esc stops.

### The Entity window

It lists the keys of the last picked entity (and says how many more are picked).

- Click a value to change it. The change shows at once. Each edit of a field is one undo step.
- **x** removes a key.
- **Add a key** adds a key (or changes it, if it exists).
- **New entity** places an entity of any class 128 units in front of the camera.

Brush entities (doors, lifts...) can't be copied or added, because their
shapes live in the map file. You can still change, move (an `origin` key
moves the whole brush model) and delete them.

## Box volumes

Normally a trigger's shape is a brush, made in the map editor and compiled.
A box volume replaces that with a plain box, so no compile is needed.

- Give the trigger a `mins` and a `maxs` key: the corners of a box around its
  `origin`, like `"-32 -32 0"` and `"32 32 64"`.
- Add any trigger in the editor (`trigger_multiple`, `trigger_hurt`,
  `trigger_push`...) and it gets a 64 unit box right away.
- With one box picked, each face has a square handle. Drag it to move that
  face (snaps to the grid; hold Ctrl for whole units).
- The box is saved in the edits file like any key, and bakes and exports with
  the map.

Every stock trigger works this way: `trigger_multiple`, `trigger_once`,
`trigger_push`, `trigger_hurt`, `trigger_gravity`, `trigger_monsterjump`,
`trigger_teleport` and the rest. A trigger with no brush and no box gets a
small 16 unit box and a warning in the developer console. New entities whose
class ends in `_zone` get a box too.

### Monster spawn zones

`misc_spawn_zone` is a box that spawns monsters. Each one appears with the
teleport flash, standing on the floor at a free spot in the box. Keys:

| Key | Does |
|---|---|
| `monsters` | classnames to pick from at random, separated by `;` (or commas or spaces; default `monster_soldier`) |
| `count` | how many of its monsters can be alive at once (default 3) |
| `total` | how many it spawns in all; 0 (default) never stops |
| `wait` | seconds between spawns (default 5) |
| `target` | fired once its total has spawned and all of them are dead |
| `targetname` | using it turns it on and off |
| spawnflag 1, Start off | it waits to be used before it spawns anything |

It does nothing in deathmatch. Single player pauses while the editor is open,
so close it (F8) to watch the zone fill.

### Lua zones

`trigger_lua` tells Lua scripts when a player walks into its box
(`zone_enter`) and out again (`zone_leave`). Scripts get the zone's name (its
`zone` key, or its targetname if it has none) and the player's number (see
SCRIPTING.md):

```lua
game.on("zone_enter", function(zone, player)
  if zone == "armory" then game.centerprint(player, "The armory") end
end)
```

Triggering it turns it on and off; spawnflag 1 (Start off) makes it start
off. It works with a brush shape too, not only a box.

## The TrenchBroom loop

Brushes stay in TrenchBroom (or any map editor). The game watches the
level's `.map` file. Every time you save it:

1. the map compiles in the background with ericw-tools;
2. the level reloads;
3. you're put back where you stood (with the editor still open if it was).

- **Where the .map goes:** `maps/<map>.map` or `mapsrc/<map>.map` in a game
  folder (your user folder is checked first). For a file anywhere else, type
  `editor_source <path to .map>`; it's remembered per map in
  `editor_sources.txt` in your user folder. `editor_source` alone shows which
  file is being watched.
- **Compiles:**
  - Saving runs a fast compile (qbsp, a quick vis, light), usually a second
    or two.
  - **Full compile** in the editor window (or `editor_compile full`) runs vis
    and light at release quality.
  - `editor_compile` runs a fast compile by hand.
  - The result goes to `maps/<map>.bsp` in your user folder, and the tools'
    output to `maps/compile/<map>.log` there.
  - Saving again during a compile queues another one for when it's done.
- **The tools:** the game looks for ericw-tools in an `ericw-tools` folder
  next to the game, in the source tree's `build/tools/ericw-tools` (get them
  with `python3 tools/get_ericw_tools.py`), or wherever `editor_tools` points.
  `editor_watch 0` stops watching (the commands still work).
- Your entity edits (`maps/<map>.edits`) keep loading on top of the
  compiled map.

## Live editing

Changes happen in the running level as you make them:

- drag a monster's arrow and the real monster moves;
- change a key and the entity respawns with the new value;
- Place, Copy, Delete, undo and redo all show at once.

Untick **Live** to change only the boxes, not the real entities (handy with
monsters awake nearby). Waiting changes go through when you tick it again. The
world's own keys (sky, fog, music) need a reload. Live changes only exist in
the running level until you save.

Live editing works on the machine running the level (single player, or the
host), with game libraries that support OpenTech2's `optech2_edit` extension.
The stock game and q2arpg both do. With other game libraries you still get the
boxes, Save and reload, just not live changes.

For coders: a game library supports it by exporting `OPtech2_GetExtension` and
answering `"optech2_edit"` with an `optech2_edit_ext_t`
(common/header/optech2_ext.h). That struct has functions to find the entity a
map entity spawned as (by its place in the level's entity text), spawn or
respawn one from key/value text, and remove one.

## Entity definitions (FGD files)

FGD files describe each entity class and its keys (the same format TrenchBroom uses). The editor
reads every `fgd/<name>.fgd` in the game folders in play. If two folders define a class, the higher
folder wins.

- The engine ships `fgd/optech2.fgd` for the stock game. `tools/gen_fgd.py` writes it from the game
  code's QUAKED comments and spawn field tables; run it again after changing either.
- A mod ships its own `fgd/<mod>.fgd`, and can `@include` shared files.

How each FGD key type is edited:

| FGD type | Editor widget |
|---|---|
| `choices` | dropdown |
| `flags` | named checkboxes |
| `color`, `color1`, `color255` | colour picker |
| `target_destination` | list of the map's targetnames |
| `integer`, `float` | number field |
| anything else, or a key no FGD mentions | plain text |

The classname box is a searchable list of the defined classes. Hover over a key for its help text.

## How changes are kept: edit files

The editor doesn't change the map file. It saves the changes to a list of
edits, `maps/<map>.edits`, in your game folder (on Linux
`~/.local/share/OpenTech2/baseq2/maps/`, or the mod's folder). When a map
loads, the server reads its edits file and applies it to the map's entities
before the game spawns anything. So:

- the original map is never touched, and deleting the `.edits` file undoes
  everything;
- an edits file can be shared on its own, small, next to a map someone else
  made;
- it works with any game library, because the game only sees the edited
  entity list.

**Save** writes the file. **Save and reload the level** writes it and starts
the map again, so you play the changed level; the editor stays open with its
camera where it was. A change you didn't save is only in the editor.

### The file

It looks like the entities in a map file. Each block is one edit:

```
// OpenTech2 editor changes to maps/base1.bsp, applied when it loads.
{
"edit" "change"
"entity" "9"
"was_classname" "misc_deadsoldier"
"was_origin" "-150 1424 -128"
"origin" "128 -250 40"
"angle" "90"
}
{
"edit" "delete"
"entity" "7"
"was_classname" "monster_infantry"
"was_origin" "-1824 1288 120"
}
{
"edit" "add"
"classname" "item_armor_shard"
"origin" "160 -300 40"
}
```

- `"edit"`: `change`, `delete` or `add`.
- `change` and `delete` say which entity they're for:
  - `"entity"`: its number in the map (the world is 0);
  - `"was_classname"`, `"was_origin"`: its class and origin in the map.

  The edit goes to that number if the class (and origin) still match. If the
  map was rebuilt and numbers moved, it goes to the entity of that class at
  that origin instead. If nothing matches, the edit is skipped with a message
  in the console.
- `change` sets every other key it has; a key written `"-name" ""` removes
  that key.
- `add` makes a new entity with its keys.

`//` starts a comment. You can write or change the file by hand.

## Making the changes part of the map

When you're happy with the changes, there are three ways to keep them:

**Bake into the map** (`editor_bake`) writes a copy of the map,
`maps/<map>.bsp`, to your game folder, with the changes in its entities. The
game loads this copy instead of the original. Everything else in the map
(lighting, BSPX data) is copied unchanged. The edits file is renamed
`<map>.edits.baked`, since its changes are now in the map. To go back to the
original map, delete the copied `.bsp`.

**Export entities** (`editor_export`) writes the whole edited entity list to
`maps/<map>.ent`. The engine loads a map's `.ent` file in place of the
entities in the map, so this works like a bake without copying the map. The
edits file is renamed `<map>.edits.baked` too.

**Export into the map's source** (`editor_export <path to the .map file>`)
puts the changes into your map's source file, for your map editor and
compiler. It writes `<name>_edited.map` next to the source; the source itself
is not changed.

How it matches entities: compilers keep entities in order, so each compiled
entity is found in the source by class, in order (func_group and similar are
skipped), and checked by its origin. Only the changed keys are written in, so
the source keeps its brushes and its other keys. Added entities go at the end.
The console says if a changed entity couldn't be found in the source.

## Console commands

All of these work with the editor open or closed, so scripts and tests can use
them.

| Command | Does |
|---|---|
| `editor` | opens or closes the editor (F8) |
| `editor_select <number or classname>` | picks an entity by its number, or the first of a class |
| `editor_set <key> <value>` | sets a key on the picked entity; `""` removes it |
| `editor_add <classname> [x y z]` | adds an entity there (else in front of the camera) and picks it |
| `editor_select_add <number or classname>` | picks one more, or every entity of a class |
| `editor_picked` | prints the picked entities (number, class, origin, target, targetname) |
| `editor_nudge <x> <y> <z>` | moves the picked entities |
| `editor_drop` | drops the picked point entities to the floor |
| `editor_copy` | copies the picked point entities one grid step over, and picks the copies |
| `editor_link <number>` | the picked entities trigger that one (`target` = its `targetname`) |
| `editor_grid [size]` | shows or sets the grid (1 to 256) |
| `editor_source [path]` | shows or sets the level's `.map` for the TrenchBroom loop |
| `editor_compile [full]` | compiles the level's `.map` now (fast, or at release quality) and reloads it |
| `editor_focus` | flies the camera to the picked entities (F) |
| `editor_camera <x> <y> <z> [pitch yaw]` | puts the editor camera there (scripts, screenshots) |
| `editor_delete` | deletes the picked entities |
| `editor_undo`, `editor_redo` | undo, redo |
| `editor_save` | writes `maps/<map>.edits` |
| `editor_reload` | saves and starts the map again |
| `editor_bake` | saves, then writes the changes into a copy of the map |
| `editor_export [source.map]` | writes `maps/<map>.ent`, or the changes into a copy of the source |

Example, in a config file:

```
editor_select misc_deadsoldier
editor_set origin "128 -320 24"
editor_set angle "90"
editor_add item_armor_shard 160 -300 40
editor_reload
```
