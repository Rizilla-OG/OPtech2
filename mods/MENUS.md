# Menus

Menu pages are text files, so mods can change the stock menus and add their
own with no compiler. A page can also have a small Lua script for the parts
that change while you play (lists, buttons that do more than run a command).

## Where the files go

```
mymod/menus/<name>.menu      the page
mymod/menus/<name>.lua       its script (optional)
```

`menu <name>` in the console opens a page.

**Replacing stock menus:**

- The game ships some menus as pages in `baseq2/menus/`: options,
  multiplayer, single player, download options and deathmatch flags.
- Put a page with the same name in your mod folder and it replaces the stock
  one everywhere it opens (the main menu, ESC, other menus).
- The menus still written in C (key bindings, load and save, servers, video,
  player setup...) can be replaced the same way, by name: `menus/keys.menu`
  replaces `menu_keys`.
- If several folders have the page, the top of the stack wins (`fs_mods`
  folders, then `game`).
- `menu_builtin <name>` opens the stock menu even when a page replaces it.

A page is re-read every time it opens: edit the file, close the menu, open it
again, and the change shows.

## The format

Blocks of `"key" "value"` pairs, written like map entities. `//` starts a
comment. The **first block** sets up the page; **every block after it** is one
item (a row) on the page:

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

Two menu looks exist (see [The look](#the-look) below): the **classic** Quake II
look and the **re-release** look. Some keys only matter for one of them.

| key | meaning |
|---|---|
| `banner` | A picture above the items (`m_banner_options`). The re-release look shows the page's name in its top bar instead (LOAD GAME for `m_banner_load_game`). |
| `title` | A line of text, used instead of a banner. |
| `status` | A status line. `$name` shows a cvar's value (`dmflags = $dmflags`). |
| `if` | A [condition](#conditions). When it's false, the page doesn't exist and the stock menu of the same name opens instead. |
| `open` | A function in the page's script, run before the items are built. |
| `scroll` | A text file that scrolls up the screen like the credits (`+` starts a bold line). The page needs no items; escape leaves. |
| `picture`, `picture_text` | Classic look: draw only this picture (like the quit screen), or `picture_text` if the picture is missing. The items still react to keys. The re-release look draws the items normally. |
| `preview` | `player`: show the player setup's turning model (`ui_pmodel` / `ui_pskin`), plus the skin's icon in the classic look. |
| `panel_right` | Re-release look: the panel ends this many units right of the middle, leaving room for a preview. |
| `bar_title` | Re-release look: the top bar's title when the page has no `banner` or `title`. Without it, the page's name is used. |
| `tabs` | Re-release look: tabs in the top bar, written `label=page;label=page;...` (include this page). TAB, `1`-`9` or a click picks one. A tab whose page file doesn't exist is hidden, so a page can list a tab that a mod may add later. |
| `tab_cvar`, `tab_lua` | What picking a tab does: set `tab_cvar` to the tab's page name, then run the script function `tab_lua`. Without `tab_lua`, the tab's page simply replaces this one. |
| `height` | Classic look: center the page as if it were this many pixels tall. |
| `line` | Classic look: pixels between rows (default 10; the key binding pages use 9, like the stock ones). |
| `script` | Use this script file instead of `menus/<name>.lua`, so pages can share one (`loadgame` and `savegame` both use `saves`). |
| `keys` | A script function that sees every key press first. `fn(key, id)` gets the key's name (`leftarrow`, `del`, `y`, `enter`...) and the selected item's `id` (`""` if none). Return true if you handled the key. |
| `x`, `y` | Classic look only: position in pixels (menu scale) from the screen's middle. Without `y` the page is centered. (The re-release look always centers its panel.) |

### Items

| type | what it is | its keys |
|---|---|---|
| (any) | Without a `label`, only the widget shows (for a value under a heading). `cursor` shifts the cursor sideways (the stock player setup uses -48). | |
| `slider` | a number between two values | `cvar`, `min`, `max`, `step`, `format` (`%.1f`), `abs` (yes: keep the cvar's sign), `command` and `lua` (run after a change) |
| `choice` | one of several values | `cvar`, `options` (`name=value;name=value`, or `$tabs` for the page's own tabs, used for the classic look's "page" row), `command` and `lua` (run after a change), `mask` |
| `toggle` | a choice of `no=0;yes=1` | `cvar` |
| `invert` | yes/no; yes makes the cvar negative, keeping its size (like invert mouse on `m_pitch`) | `cvar` |
| `action` | runs a command on enter | `command`, `lua` |
| `field` | a text box for a cvar, saved when the page closes (or before any action runs) | `cvar`, `length` (max characters), `visible` (box width, default `length`), `numbers` (yes: digits only) |
| `bind` | shows the keys bound to a command. Enter waits for a key and binds it; del or backspace unbinds | `command`, `scope`: `keyboard` (keyboard and mouse, the default), `gamepad`, `gamepad_alt` (with the alt selector held), `all` |
| `label` | text only (a section heading) | |
| `space` | a blank line | |
| `list` | items made by the page's script | `source` |

Keys every item takes:

| key | meaning |
|---|---|
| `label` | the text shown |
| `alttext` | a translation key for the label (`$m_sound_volume`) |
| `status` | its status line (help text) |
| `gap` | extra pixels above it |
| `x` | classic look: pixels right of the item column |
| `if` | a [condition](#conditions); the item is hidden when it's false |
| `align` | actions only: `right` lines the label up with the others in the classic look |

**Disabled items:** `disabled` takes a condition, like `if`. While it's true,
the item is dimmed: it can be selected but does nothing. `disabled_status`
replaces its status line, to say why:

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

**Choices that set several cvars:** list the cvars in `cvar`, separated by
spaces, and give each option one value per cvar, also separated by spaces. The
choice shows whichever option is closest to the cvars' current values:

```
{
"type" "choice"
"label" "crosshair color"
"cvar" "crosshair_color_r crosshair_color_g crosshair_color_b"
"options" "white=1 1 1;red=1 0 0;orange=1 0.5 0"
}
```

**Bits of a cvar:** with `mask`, a choice changes only those bits of the cvar
and leaves the rest alone. The deathmatch flags work this way (`dmflags` bit 8
is "no falling damage"):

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

`if` (and `disabled`) take one or more names separated by spaces. All of
them must be true. Put `!` in front for "not" (`!ingame`):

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

The key bindings pages (`keys`, `keys_weapon`, `keys_inventory`, `keys_multiplayer`) have a fifth tab, **game**.
It only shows when your mod ships `menus/keys_game.menu`. Put your mod's commands in it as `bind` items. Start
with the header below (copied from the stock pages) so the tabs and the classic look's "page" row work:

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

`menus/<name>.lua` runs each time its page opens.

- Each page script has its own globals; scripts don't see each other's. The
  standard Lua functions and the `menu` table are available.
- It runs in the same sandbox as gameplay scripts: no file access (no
  `dofile`, `loadfile`, `require`; `load` takes text only).
- Each call stops after 1,000,000 instructions.
- An error is shown in the console and the page carries on without that part.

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

A `list` function returns a table of entries. By default each entry becomes
an action row, with these fields:

| field | meaning |
|---|---|
| `label`, `alttext`, `status` | as for items |
| `command` | console command run on enter |
| `action` | Lua function run on enter |
| `id` | passed to the page's `keys` function while this entry is selected (items in the file can have an `"id"` too) |
| `disabled` | shown, but enter does nothing |

An entry can also be any other item type: give it a `type`, and its other
fields become that item's keys. Example: `{ type = "choice", label =
"renderer", cvar = "ui_v_renderer", options = "a=1;b=2" }`. Same for a
`slider` (with `min`, `max`, `step`), a `toggle`, a `bind` or a `label`. Its
`if` is checked too.

Bigger examples shipped with the game:

- Load and save (`menus/loadgame.menu`, `savegame.menu`, `saves.lua`): shows
  one page of slots at a time; left and right flip pages; del asks to delete
  and y confirms.
- Video (`menus/video.menu`, `video.lua`): settings that need a video restart
  are held in `ui_v_*` cvars until you press apply.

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

There are two looks. `ui_menustyle` picks one:

- `-1` (default): by the game data. Re-release look on the re-release data,
  classic look on the classic data.
- `1`: always the re-release look.
- `0`: always the classic Quake II look.

The re-release look draws every menu, data pages and C menus alike: a dark
panel, a bar on the selected row, values on the right, sliders as bars. A
heading followed by an unlabelled value is drawn on one row. The main menu is
a text list (`menus/main.menu`; its `"if" "styled"` keeps the classic look's
pictures for classic mode. `styled` is a condition you can use too).

Mouse: hover selects, click picks (a choice steps to its next option; clicking
a slider's bar sets it), right button goes back, the wheel scrolls. A page too
tall for the screen is drawn smaller.

## Checking a page

`python3 tests/menus/datamenu_check.py` drives test pages with
`presskey <key>` and `menu_pointer <x> <y>` (both need `developer 1`) and
compares the shipped pages with the stock menus.
