# Gameplay scripts (Lua)

OpenTech2 runs gameplay scripts written in [Lua 5.4](https://www.lua.org/manual/5.4/).
Scripts need no compiler and no game library of their own, and scripts from
several mods can run at the same time.

For a complete example, see [survival](survival/README.md): a tougher start,
a Quad limit and a pickup bonus in one short script.

This is the first version of the scripting API. It will grow with the
data-driven definitions (items, weapons and monsters in text files).

## Where scripts go

Each mod folder runs one script, named after the folder, in lower case:

```
mymod/scripts/mymod.lua
```

Mod folders are stacked with `fs_mods` and `game` (see the README):

```
OpenTech2 +set fs_mods hires,mymod +set game othermod
```

Scripts run in the same order the folders are stacked, lowest first:
`baseq2`, then each `fs_mods` folder, then the `game` folder. A script can also
come from a pack file (`.pak`, `.pk3`) in its folder.

Scripts restart on every new level and after loading a save, so their
variables start fresh each time. Anything that must last goes in a
`game.state` table (see below).

## A first script

```lua
print("mymod loaded")

-- every player starts with extra shells
game.on("player_spawn", function(player)
    game.give(player, "Shells", 20)
    game.centerprint(player, "Welcome, " .. game.name(player))
end)

-- no armor shards on this server
game.on("item_pickup", function(player, item)
    if item == "Armor Shard" then
        return false
    end
end)

-- count what players actually take
game.on("item_taken", function(player, item)
    print(game.name(player) .. " took " .. item)
end)

-- tanks drop a health pack; players take half damage from lava and falls
game.on("monster_death", function(monster, player, x, y, z)
    if monster == "monster_tank" then
        game.spawn("item_health_large", x, y, z + 16)
    end
end)

game.on("player_damage", function(player, damage, attacker)
    if attacker == "worldspawn" then
        return damage // 2
    end
end)
```

## Keeping things: game.state

`game.state(name)` returns a table that lasts for the whole game: it survives
level changes and is kept in save games. Use your mod's name as `name`, so two
mods don't share a table by accident:

```lua
local state = game.state("mymod")

game.on("monster_death", function(monster, player, x, y, z)
    state.kills = (state.kills or 0) + 1   -- counts over the whole game
end)
```

It keeps numbers, strings, booleans and tables of them, up to 1 MB in total.
Functions and other values are not kept. A new game starts with empty tables.

## Events

Register a function with `game.on(event, function)`. An event can have many
functions, from any number of scripts; they run in the order they were added.

| Event | Arguments | Notes |
| --- | --- | --- |
| `level_start` | map name | After the level's entities spawned. Not after loading a save. |
| `player_spawn` | player | A player entered the level or respawned. |
| `item_pickup` | player, item's pickup name | Before the pickup. Return `false` to refuse it. Careful: this runs every frame the player touches the item, even if they can't take it (full ammo or health). Don't count pickups here; use `item_taken`. |
| `item_taken` | player, item's pickup name | After the player took an item: count pickups here. |
| `player_damage` | player, damage, attacker | Before a player takes damage. `attacker` is `"player"` or a classname (`"monster_tank"`, `"worldspawn"` for falls and lava). Return a number to change the damage. |
| `monster_damage` | monster's classname, damage, player, monster | Before a living monster takes damage. `player` is the attacker's number (`0` if it wasn't a player). `monster` is the monster's entity number. Return a number to change the damage. |
| `player_death` | player, attacker | A player died. |
| `monster_death` | monster's classname, player, x, y, z, monster | A monster died at x, y, z. Runs once (not again when the body is gibbed). `player` and `monster` as above. |
| `monster_spawn` | monster's classname, monster | A monster appeared while the level runs: from a script, `spawnentity` or a map's spawner (`target_spawner`). Not for the map's own monsters, which exist before scripts start: use `game.monsters()` to list those. |
| `zone_enter` | zone's name, player | A player went into a `trigger_lua` zone (its `zone` key, else its targetname). |
| `zone_leave` | zone's name, player | A player came out of a `trigger_lua` zone, died in it or left the game. |

## Functions

Every entity is a number. Players are 1 to `maxclients`; everything else
(monsters, items, doors) comes after them.

Numbers get reused: once a monster is removed or its body is gone, its number
can go to something new. So don't keep numbers for long; check with
`game.entity` before using an old one.

| Function | Does |
| --- | --- |
| `game.on(event, function)` | Runs the function on the event. |
| `game.time()` | Level time in seconds. |
| `game.map()` | Map name. |
| `game.cvar(name)` | A console variable's value, as a string (`""` if it doesn't exist). |
| `game.bprint(text)` | Prints to every player. |
| `game.cprint(player, text)` | Prints to one player's console. |
| `game.centerprint(player, text)` | Prints in the middle of one player's screen. |
| `game.achievement(player, id)` | The player earns an achievement (see ACHIEVEMENTS.md): a popup, and it's kept. |
| `game.name(player)` | The player's name. |
| `game.health(player)` | The player's health. |
| `game.set_health(player, n)` | Sets the health of a living player (1 to 10000). |
| `game.give(player, item, n)` | Adds `n` (default 1) of an item, by its pickup name: `"Shells"`, `"Health"`, `"Armor Shard"`. |
| `game.count(player, item)` | How many of an item the player has. |
| `game.weapon(player)` | The pickup name of the weapon in the player's hand (`""` if none). |
| `game.use(player, item)` | Uses an item the player has, like the `use` command: a weapon is switched to, a powerup activated. Returns `true` if it was used. |
| `game.position(player)` | Where the player's feet are: three numbers, `x, y, z`. |
| `game.yaw(player)` | Which way the player looks, in degrees (0 is +x, 90 is +y). |
| `game.state(name)` | A table that lasts across levels and in save games (see above). |
| `game.spawn(classname, x, y, z, keys)` | Spawns an item, monster or other entity there, e.g. a drop where a monster died. `keys` (optional) is a table of map keys for it, as a mapper would set them: `{model = "models/objects/barrels/tris.md2", mass = 50, size = "24 24 40"}`. Returns `true` if it spawned. |
| `game.after(seconds, function)` | Runs the function once, after that many seconds of level time. `0` means the next server frame. Up to 1024 can wait at once. They're forgotten when the level changes and aren't kept in save games. |
| `game.monsters()` | A list of the entity numbers of every living monster in the level. |
| `game.entity(number)` | A table about that entity, or `nil` if the number isn't in use. Its fields are listed below. |
| `game.damage(number, n)` | Hurts a player or monster by `n` (1 to 100000), the way lava does: armor, god mode and the damage events count, no knockback. |
| `game.remove(number)` | Takes a monster or item out of the level, without a death. Players can't be removed. |
| `game.find(classname)` | A list of the entity numbers of every entity of that class (`"misc_model"`, `"monster_tank"`, `"item_health"`). |
| `game.set_frame(number, frame)` | Sets an entity's animation frame. |
| `game.set_layer(number, frame, weight)` | A skeletal model's second animation: that frame mixed in at `weight` (0 to 1, `0` turns it off). See [ANIMATION.md](ANIMATION.md). |
| `game.command(name, function)` | Adds a console command (letters, digits and `_`, any case). When a player types it, the function gets the player's number and the rest of the line as one string. The game's own commands come first: a script can't replace `give` or `kill`. Up to 64. |

`game.entity` fields:

| Field | Holds |
| --- | --- |
| `classname` | its class, e.g. `"monster_tank"` |
| `health`, `max_health` | current and full health |
| `x`, `y`, `z` | position (its feet) |
| `yaw` | which way it faces, in degrees |
| `frame` | its animation frame |
| `player`, `monster` | `true` / `false` |
| `alive` | `true` / `false` |
| `enemy` | entity number of who it's after, `0` for nobody |
| `physics` | `true` for a physics object (a gib or debris with `g_physics 1`) |
| `speed` | units per second |
| `power_armor`, `power_armor_power` | monsters only: `"none"`, `"screen"` or `"shield"`, and the cells it has left |

`print(...)` writes to the server console. With `+set cheats 1`, the console
command `lua <code>` runs one line of Lua, handy for trying things out:

```
lua print(game.map(), game.health(1))
```

## The sandbox

Scripts can use Lua's `string`, `table`, `math`, `utf8` and `coroutine`
libraries and the basic functions. To keep players safe when they install a
mod, scripts can't touch files or the system:

- no `io`, `os`, `package` or `debug` libraries, no `require`, `dofile` or
  `loadfile`
- `load` takes Lua source only, never compiled bytecode
- a single call (a script loading, or one event function) is stopped after
  about 10 million instructions, so an endless loop can't freeze the game
- all scripts together can use up to 64 MB of memory

An error in a script is shown in the console (`script error in ...`) and the
game keeps running.
