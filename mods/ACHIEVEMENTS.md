# Achievements

Each game and mod has its own list of achievements: what a player can earn,
and what they have already earned.

- When a player earns one, a popup shows at the top of the screen.
- The **Achievements** page lists them all. Find it in the main menu (re-release
  menu look), under Options (classic look), or type `menu achievements` in the
  console.

## Defining them

Each game or mod folder can have one file, named after the folder:

```
mymod/defs/mymod.achievements
```

The file is a list of blocks, one per achievement. Each block holds
`"key" "value"` pairs, like the other definition files. `//` starts a comment:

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

Files are read in the order the folders are stacked: `baseq2`, then each
`fs_mods` folder, then the `game` folder. The file can also be inside a pak.

- A block with a **new** `id` adds an achievement.
- A block with an `id` that already exists changes only the keys it lists. That
  is how a mod renames or hides a stock achievement.

The stock file, `baseq2/defs/baseq2.achievements`, has:

- the thirteen the re-release's maps give: `ACH_eou1` to `ACH_eou8` (end of each
  unit) and `ACH_end`, `ACH_xatrix`, `ACH_rogue`, `ACH_mg2`, `ACH_n64` (end of each
  campaign);
- OpenTech2's own **Ragdoll Physics** (`OT2_RAGDOLL_PHYSICS`): knock a physics
  prop or barrel 256 units with one explosion. Only possible on OpenTech2.

## Giving them

- **In a map:** a `target_achievement` with an `"achievement"` key, fired
  like any target (a trigger, a button, a monster's death). Every player in
  the game earns it. The re-release's maps already use it, and it works the
  same in re-release game libraries.
- **From a Lua script:** `game.achievement(player, "MYMOD_FIRST_BLOOD")`
  gives it to one player (see SCRIPTING.md).
- **From a game library (C/C++):** send the `svc_achievement` message (number 33)
  followed by the id as a string, to one client or to everyone. This is what
  `target_achievement` does.
- **For testing:** `achievement_unlock <id>` (with `cheats 1` or
  `developer 1`).

An id that no file defines still works: it is earned and shown by its id.

## Where they're kept

Earned achievements are saved in `achievements.txt` in the player's user game
folder (for example `~/.local/share/OpenTech2/mymod/`). Each line is an id and
when it was earned. Every game and mod folder has its own file.

| Command | Does |
| --- | --- |
| `achievements` | lists them in the console, earned ones ticked |
| `achievement_unlock <id>` | earns one (needs `cheats 1` or `developer 1`) |
| `achievement_reset [id]` | forgets one earned achievement, or all of them |
