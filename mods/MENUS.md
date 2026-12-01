# Menus

Menu pages are text files: mods can change the stock menus and add their
own, no compiler needed. A page can come with a small Lua script for the
parts that change while you play (lists, buttons that do more than a
command).

## Where the files go

```
mymod/menus/<name>.menu      the page
mymod/menus/<name>.lua       its script (optional)
```

`menu <name>` in the console opens a page. The game ships the options,
multiplayer, single player, download options and deathmatch flags menus as
pages (`baseq2/menus/`): a page with the same name in a mod folder replaces
one, everywhere it opens from (the main menu, ESC, other menus). Files are
looked up the usual way, so the top folder of the stack wins (`fs_mods`,
then `game`). `menu_builtin <name>` opens the stock menu anyway; the stock
C menus (key bindings, load and save, servers, video, player setup...)
can be replaced by name too: `menus/keys.menu` for `menu_keys`.

A page is read again every time it opens: edit the file, close the menu and
open it again to see the change.

## The format

Blocks of `"key" "value"` pairs, written like map entities. `//` starts a
comment. The first block is the page, every block after it an item:

```
// mymod/menus/mymod.menu
{
"title" "My mod"
"status" "fov $fov"
}
{
"type" "slider"
"label" "field of view"
"cvar" "fov"
"min" "70" "max" "130" "step" "5" "format" "%.0f"
}
{
"type" "toggle"
"label" "always run"
"cvar" "cl_run"
}
{
"type" "action"
"label" "start the first map"
"command" "map base1"
}
```

### Page keys

| key | meaning |
|---|---|
| `banner` | a pic above the items (`m_banner_options`); the re-release look names the page in its top bar instead (LOAD GAME from `m_banner_load_game`) |
| `title` | a line of text instead, when there's no banner |
| `status` | a status line; `$name` is a cvar's value (`dmflags = $dmflags`) |
| `if` | a condition (below): when it doesn't hold, the page isn't there and the stock menu of the same name opens instead |
| `open` | a function of the page's script, run before the items are built |
| `scroll` | a text file scrolled up the screen as the credits (`+` starts a bold line); the page needs no items; escape leaves |
| `picture`, `picture_text` | the classic look draws this picture alone (quit), `picture_text` when it's missing; the items still take keys; the re-release look draws the items |
| `preview` | `player`: draws the player setup's turning model of `ui_pmodel` / `ui_pskin` (and, classic look, the skin's icon) |
| `panel_right` | the re-release look: the panel ends this many units right of the middle (room for a preview) |
| `bar_title` | the re-release look: the top bar's title when the page has no `banner` or `title` (else the page's name) |
| `tabs` | the re-release look: tabs in the top bar, `label=page;label=page;...` (this page among them). TAB, `1`-`9` or a click picks one. A tab whose page file isn't there is left out (checked as the page opens), so a page can name a tab a mod may fill in |
| `tab_cvar`, `tab_lua` | what picking a tab does: sets `tab_cvar` to the tab's page, then runs the script's `tab_lua`; with no `tab_lua` the tab's page replaces this one |
| `height` | the classic look: centered as if the page were this tall (pixels) |
| `line` | pixels between rows in the classic look (10; the binding pages use 9 as the stock ones) |
| `script` | the script file to use instead of `menus/<name>.lua` (pages sharing one: `loadgame` and `savegame` use `saves`) |
| `keys` | a function of the page's script asked first about each key: `fn(key, id)` gets the key's name (`leftarrow`, `del`, `y`, `enter`...) and the selected item's `id` (`""` if none), and returns true when it used the key |
| `x`, `y` | the classic look only: pixels (menu scale) from the screen's middle; centered without `y` (the re-release look always centers its panel under the banner's place) |

### Items

| type | what it is | its keys |
|---|---|---|
| (any) | without a `label` the widget alone (a value under a heading); `cursor` moves the cursor (the stock player setup's -48) | |
| `slider` | a number between two values | `cvar`, `min`, `max`, `step`, `format` (`%.1f`), `abs` (yes: keeps the cvar's sign), `command` and `lua` (run after a change) |
| `choice` | one of several values | `cvar`, `options` (`name=value;name=value`; `$tabs`: the page's own tabs, as its top bar shows them, for the classic look's "page" row), `command` and `lua` (run after a change), `mask` |
| `toggle` | a choice of `no=0;yes=1` | `cvar` |
| `invert` | yes makes the cvar negative, keeping its size (invert mouse: `m_pitch`) | `cvar` |
| `action` | runs a command on enter | `command`, `lua` |
| `field` | text typed into a cvar, saved when the page closes (and before any action runs); without a `label` the box alone | `cvar`, `length` (characters), `visible` (the box's width, `length` by default), `numbers` (yes: digits only) |
| `bind` | the keys bound to a command, in the value column: enter waits for a key and binds it, del or backspace unbinds | `command`, `scope`: `keyboard` (keyboard and mouse, the default), `gamepad`, `gamepad_alt` (with the alt selector held), `all` |
| `label` | text only (a section heading) | |
| `space` | a blank line | |
| `list` | items made by the page's script | `source` |

Every item takes `label`, `alttext` (a localization key for the label,
`$m_sound_volume`), `status` (its status line), `gap` (extra pixels above
it), `x` (pixels right of the item column, classic look), `if` (left out
when it doesn't hold) and, for actions, `align` (`right` lines the label up
with the others in the classic look).

**Disabled items:** `disabled` takes a condition (as `if`); while it holds the
item is shown dimmed, can still be selected, and does nothing, and
`disabled_status` replaces its status line, to say why:

```
{
"type" "toggle"
"label" "AMD Anti-Lag 2"
"cvar" "vk_antilag"
"disabled" "lua:no_antilag"
"disabled_status" "Vulkan on an AMD driver that has Anti-Lag 2 only"
}
```

A script's list entries take `disabled` and `disabled_status` too.

**Choices with several cvars:** a space separated `cvar` takes space
separated values, one each. While the page is open the choice shows the
option nearest to the cvars' values:

```
{
"type" "choice"
"label" "crosshair color"
"cvar" "crosshair_color_r crosshair_color_g crosshair_color_b"
"options" "white=1 1 1;red=1 0 0;orange=1 0.5 0"
}
```

**Bits of a cvar:** with `mask` a choice changes only those bits, as the
deathmatch flags do (`dmflags` 8 is "no falling damage"):

```
{
"type" "choice"
"label" "falling damage"
"cvar" "dmflags"
"mask" "8"
"options" "no=8;yes=0"
}
```

### Conditions

`if` takes names separated by spaces; all must hold, `!name` for not:

| name | holds when |
|---|---|
| `ingame` | a game is running |
| `gamepad` | a gamepad is connected (and the screen has room) |
| `tall` | the screen has room for the long options page |
| `episodes` | the game data has several episodes (the re-release) |
| `levelselect`, `mods` | the stock menus would offer them |
| `haptic`, `gyro` | the gamepad rumbles / has a gyro |
| `joypreset` | the gamepad speeds match a `joy_sensitivity` preset |
| `uncalibrated` | the gyro has no calibration yet |
| `restart` | a single player game runs and its level-start autosave is there (load's "Restart level") |
| `curl` | the engine was built with HTTP downloads |
| `game=<name>` | the `game` cvar is that (`game=ctf`; `game=baseq2` also when it's empty) |
| `lua:<fn>` | the page script's function returns true |
| anything else | a cvar of that name, not 0 |

### Your own key bindings tab

The key bindings pages (`keys`, `keys_weapon`, `keys_inventory`, `keys_multiplayer`) have a fifth tab, **game**,
that shows only when your mod ships `menus/keys_game.menu`. Put your mod's commands in it as `bind` items; copy
the stock pages' header so the tabs and the classic look's "page" row work:

```
{
"bar_title" "key bindings"
"line" "9"
"script" "keys"
"open" "open_game"
"tabs" "player=keys;weapon=keys_weapon;inventory=keys_inventory;multiplayer=keys_multiplayer;game=keys_game"
"tab_cvar" "ui_k_tab"
"tab_lua" "switch_tab"
}
{
"type" "choice"
"label" "page"
"cvar" "ui_k_tab"
"if" "!styled"
"options" "$tabs"
"lua" "switch_tab"
}
{
"type" "bind"
"label" "throw grenade"
"command" "grenade"
"scope" "keyboard"
"status" "the help line for this row"
}
```

Keep it to about 24 rows: a longer page is drawn smaller to fit the screen. q2arpg ships one (its loot,
skills and weapon slot keys).

## Scripts

`menus/<name>.lua` runs each time its page opens, in an environment of its
own: globals it sets are its own, the standard functions and the `menu`
table are read through. It runs in the same sandbox as the gameplay
scripts (no files: no `dofile`, `loadfile`, `require`; `load` takes text
only), and each call stops after 1,000,000 instructions. An error is
printed in the console and the page goes on without that part.

The page names the script's functions:

```
// mymod/menus/maps.menu
{
"title" "Pick a map"
}
{
"type" "list"
"source" "maps"
}
{
"type" "action"
"label" "count the clicks"
"lua" "click"
}
```

```lua
-- mymod/menus/maps.lua
function maps()
	local lines = {}

	for _, name in ipairs({ "base1", "base2", "base3" }) do
		lines[#lines + 1] = { label = name, command = "map " .. name, status = "start " .. name }
	end

	return lines
end

clicks = 0

function click()
	clicks = clicks + 1
	menu.print("clicked " .. clicks .. " times")
end
```

A `list` function returns entries, each one becoming an action: `label`,
`command`, `alttext`, `status`, `action` (a function run on enter), `id`
(handed to the page's `keys` function while the entry is selected; items in
the file take an `"id"` too) and `disabled` (shown, but enter does nothing).
An entry with a `type` other than `action` becomes that item instead, every
text or number field being one of its keys: `{ type = "choice", label =
"renderer", cvar = "ui_v_renderer", options = "a=1;b=2" }`, a `slider` with
`min`, `max`, `step`, a `toggle`, a `bind`, a `label`. Its `if` is asked too.

The shipped load and save pages (`menus/loadgame.menu`, `savegame.menu`,
`saves.lua`) are a fuller example: a page of slots at a time, left and right
turn the page, del asks and y deletes. `menus/video.menu` and `video.lua`
keep the settings that restart the video in `ui_v_*` cvars until apply.

The `menu` table:

| function | what it does |
|---|---|
| `menu.cvar(name)` | a cvar's value as text (`""` if unset) |
| `menu.value(name)` | as a number |
| `menu.set(name, value)` | sets it (a whole number is written as one: `1`, not `1.0`) |
| `menu.command(text)` | runs a console command (after the call returns) |
| `menu.open(page)` | opens a page, a data one or a stock one (`options`) |
| `menu.condition(name)` | a condition name from the table above (not cvars) |
| `menu.episodes()` | `{ { name = "Quake II", index = 0 }, ... }`; `menu_episode <index>` asks for the skill |
| `menu.mods()` | the mod folder names the mods menu offers |
| `menu.print(...)` | to the console |
| `menu.renderers()` | the renderers this build has: `{ { name = "[OpenGL 3.2]", value = "gl3" }, ... }` |
| `menu.modlist()` | `{ { name = "ctf", display = "...", description = "Quake II Capture The Flag" }, ... }`; `menu_setmod <name>` switches |
| `menu.campaigns()` | `{ { name, index, levels = { "Unit 1: Base", ... } }, ... }`; `menu_pickstart <index> <level - 1>` picks one |
| `menu.achievements()` | `{ { id, name, description, hidden, unlocked, date = "2026-11-30" }, ... }` (see ACHIEVEMENTS.md) |
| `menu.languages()` | the translations there are: `{ { name = "english", display = "English" }, { name = "russian", display = "Русский" }, ... }` (`localization/loc_<name>.txt`) |
| `menu.maps()` | the start server maps: `{ { title = "Outer Base", name = "base1", line = "title\nname" }, ... }`; `menu_beginserver <map> <rules>` starts one |
| `menu.servers()` | the join server list's 8 slots: `{ { name = "<no server>", address = "" }, ... }`; the joinserver page is built again as servers answer |
| `menu.playermodels()` | scans the player models: `{ { name = "male", skins = { "grunt", ... } }, ... }` |
| `menu.save(slot)` | a save slot's (`"quick"`, `"save3"`) menu line and whether it holds a save: `line, valid` |
| `menu.status(text)` | the page's status line until it reloads (`""` gives its own back); in `open` it sets the page being built |
| `menu.reload()` | builds the page again after the call (its lists changed), keeping the selected line |

The shipped single player page is a small example: `baseq2/menus/game.menu`
and `game.lua` (in the source: `stuff/menus/`).

## Commands for pages

| command | what it does |
|---|---|
| `menu <name>` | opens a page |
| `menu_builtin <name>` | opens a stock menu even when a page replaces it |
| `menu_newgame <skill>` | a new single player game (0 easy to 3 hard+) |
| `menu_episode <index>` | picks an episode, then asks for the skill |
| `menu_setmod <folder>` | switches to a mod (as the mods page's apply) |
| `menu_pickstart <campaign> <level>` | picks a level for the next new game (level select) |
| `menu_joypreset` | applies `joy_sensitivity`'s preset speeds |
| `menu_calibrategyro` | calibrates the gyro |
| `menu_beginserver <map> <rules>` | starts a server as start server's begin (rules 0 deathmatch, 1 coop, 2 tag, 3 ctf), from `timelimit`, `fraglimit`, `capturelimit`, `hostname`, `ui_maxclients` |
| `menu_searchservers` | searches the LAN for servers (join server's refresh) |
| `menu_back` | closes the top menu, as escape |
| `menu_close` | closes every menu (after a load or a save) |
| `menu_reload` | builds the top data page again |
| `menu_cursor <n>` | puts the top page's cursor on its item `n` (from 0) |
| `menu_deletesave <slot>` | deletes a save (`quick`, `save3`) |
| `menu_console` | closes the menus and opens the console |
| `menu_oggenable` | starts or stops OGG music after `ogg_enable` changed |
| `menu_language` | the game's text and the open pages switch to the `language` cvar's translation |

## The look

`ui_menustyle -1` (the default) picks the look by the game data: the
re-release look on the re-release's data, the classic Quake II look on the
classic data; `1` and `0` force one. The re-release look draws every menu,
pages and stock C menus alike: a dark panel, a bar on the selected row,
values on the right, sliders as bars, a heading directly above an unnamed
value drawn on its row, and on the main menu a text list (`menus/main.menu`,
whose `"if" "styled"` leaves the classic look its pictures; `styled` is a
condition too).
The mouse works it: hover selects, a click picks (a choice steps to its
next option, a click on a slider's bar sets it), the right button goes
back, the wheel moves. A page too tall for the screen is drawn smaller.

## Checking a page

`python3 tests/menus/datamenu_check.py` drives test pages with
`presskey <key>` and `menu_pointer <x> <y>` (both need `developer 1`) and
compares the shipped pages with the stock menus.
