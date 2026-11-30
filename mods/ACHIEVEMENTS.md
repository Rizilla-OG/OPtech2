# Achievements

OpenTech2 keeps a list of achievements for each game and mod: what a player
can earn, and what they have earned. An achievement shows a popup at the top
of the screen when it's earned, and the **Achievements** page lists them
(the main menu in the re-release menu look, Options in the classic look, or
`menu achievements` from the console).

## Defining them

Each game or mod folder can have one file, named after the folder:

```
mymod/defs/mymod.achievements
```

Blocks of `"key" "value"` pairs, like the other definition files; `//` starts
a comment:

```
{
"id" "MYMOD_FIRST_BLOOD"
"name" "First Blood"
"description" "Win your first fight in the arena."
}
{
"id" "MYMOD_SECRET_ROOM"
"name" "Behind the Waterfall"
"description" "Find the room behind the waterfall."
"hidden" "1"
}
```

| Key | Meaning |
| --- | --- |
| `id` | What maps, scripts and the game call it by. Letters, digits and `_`. |
| `name` | Shown in the popup and on the page (UTF-8: any language). Default: the id. |
| `description` | What it's for, shown under the name. |
| `hidden` | `1`: the page shows `???` until it's earned. |

Files are read in the order the folders are stacked (`baseq2`, then each
`fs_mods` folder, then the `game` folder). A block whose `id` is already
defined changes only the keys it lists, so a mod can rename or hide the stock
achievements; a new `id` adds one. The file can be in a pack too.

The stock file (`baseq2/defs/baseq2.achievements`) names the thirteen the
re-release's maps give (`ACH_eou1` to `ACH_eou8` at the end of each unit,
`ACH_end`, `ACH_xatrix`, `ACH_rogue`, `ACH_mg2`, `ACH_n64` at the end of each
campaign) and OpenTech2's own **Ragdoll Physics** (`OT2_RAGDOLL_PHYSICS`:
knock a physics prop or barrel 512 units with one explosion; it only happens
on OpenTech2).

## Giving them

- **In a map:** a `target_achievement` with an `"achievement"` key, fired
  like any target (a trigger, a button, a monster's death). Every player in
  the game earns it. The re-release's maps already use it, and it works the
  same in re-release game libraries.
- **From a Lua script:** `game.achievement(player, "MYMOD_FIRST_BLOOD")`
  gives it to one player (see SCRIPTING.md).
- **From a game library:** send `svc_achievement` (33) followed by the id as a
  string, to one client or to everyone, as `target_achievement` does.
- **For testing:** `achievement_unlock <id>` (with `cheats 1` or
  `developer 1`).

An id that no file defines is earned all the same and shown by its id.

## Where they're kept

Each player's earned achievements are in `achievements.txt` in their user
game folder (for example `~/.local/share/OpenTech2/mymod/`), one line each:
the id and when it was earned. Every game and mod folder keeps its own.

| Command | Does |
| --- | --- |
| `achievements` | lists them in the console, earned ones ticked |
| `achievement_unlock <id>` | earns one (needs `cheats 1` or `developer 1`) |
| `achievement_reset [id]` | forgets one earned achievement, or all of them |
