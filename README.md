<p align="center"><img src="stuff/pics/opentech2_splash.png" alt="OpenTech2 engine" width="100%"></p>

[![Linux](https://github.com/Rizilla-OG/OPtech2/actions/workflows/linux_x86_64.yml/badge.svg)](https://github.com/Rizilla-OG/OPtech2/actions/workflows/linux_x86_64.yml)
[![Windows](https://github.com/Rizilla-OG/OPtech2/actions/workflows/win_mingw.yml/badge.svg)](https://github.com/Rizilla-OG/OPtech2/actions/workflows/win_mingw.yml)
[![macOS](https://github.com/Rizilla-OG/OPtech2/actions/workflows/macos.yml/badge.svg)](https://github.com/Rizilla-OG/OPtech2/actions/workflows/macos.yml)

OpenTech2 is an open Quake II engine, forked from
[Yamagi Quake II Remaster](https://github.com/yquake2/yquake2remaster) and built for two things: an
original game in development on it, and anyone who mods Quake II. It runs the classic game and the 2023
re-release (its episodes, and game libraries such as mods built for it), and it is moving step by step
towards a modern engine: no arbitrary limits, mods without engine changes, an in-game editor, physics,
then a multi-threaded renderer and real-time lighting, while staying playable on modest hardware.

- Project page and roadmap: https://rizilla-og.github.io/OPtech2/
- Downloads for Windows and Linux (milestones, and previews between them): https://github.com/Rizilla-OG/OPtech2/releases
- Guides for players, mappers and modders: the [wiki](https://github.com/Rizilla-OG/OPtech2/wiki)
- Every change: [CHANGES.md](CHANGES.md). The upstream readme: [README.yamagi.md](README.yamagi.md)

## Why OpenTech2

It doesn't try to out-feature Unreal or Unity; it stands out where they are weak:

- **Instant iteration. Change anything. Blink. It's there.** Edit a running level live, save a map in
  TrenchBroom and play it seconds later; next, hot reload of everything a mod or game changes.
- **Moddable by default.** Every game ships with the in-game editor, Lua, plain-text data files and stacked
  mod folders: players get the tools the developer used.
- **Tiny and fast.** A small download that starts in a second and runs at hundreds of frames a second on a
  Steam Deck or an old laptop, with low latency for fast shooters.
- **The home of the boomer shooter.** Real Quake movement and feel, brush levels and TrenchBroom out of the
  box, modern rendering on top, a Classic look for purists.
- **Free and open.** GPL, no royalties, no runtime fees.

## A look around

<table>
<tr>
<td width="50%"><img src="docs/screenshots/readme/editor.jpg" alt="The in-game editor over a running level: three health packs picked at once with a gizmo, lines to what they trigger, the entity list and the entity's keys"><br><b>The in-game editor (F8).</b> Pick, move and change anything in a running level; the real monster moves as you drag it.</td>
<td width="50%"><img src="docs/screenshots/readme/box_volume.jpg" alt="A misc_spawn_zone box in the editor with its handles, and its monsters, count and wait keys in the Entity window"><br><b>Box volumes, no compile.</b> Triggers, monster spawn zones and Lua zones are boxes you place and stretch by their faces.</td>
</tr>
<tr>
<td><img src="docs/screenshots/readme/trenchbroom_loop.jpg" alt="The editor's TrenchBroom loop panel reading 'fast compile done in 0.03 s, reloading' over a small test room"><br><b>The TrenchBroom loop.</b> Save the map in TrenchBroom; the game compiles it in the background and drops you back where you stood.</td>
<td><img src="docs/screenshots/readme/physics.jpg" alt="A heap of guns lying on their sides on the floor with tall rarity beams and sparks, from the q2arpg mod"><br><b>Jolt physics.</b> Gibs, debris, props and (in q2arpg, which comes with it) loot tumble and settle; Quake movement stays Quake.</td>
</tr>
<tr>
<td><img src="docs/screenshots/readme/languages.jpg" alt="The Options menu in Russian, with the language choice set to Русский"><br><b>Text in any language.</b> Sharp TrueType text at any size: accents, Cyrillic, Greek, Japanese and Korean, and the re-release's translations.</td>
<td><img src="docs/screenshots/readme/achievements.jpg" alt="An 'Achievement unlocked: Outer Base' popup at the top of the screen in game"><br><b>Achievements.</b> The re-release's own count; mods add theirs in a text file.</td>
</tr>
</table>

## Where it stands

Early days. Each milestone builds on the formats the one before it settles. The latest release is
**M2** (`m2`), the finished modding milestone; M3 work comes out as pre-release previews.

| Milestone | State |
|---|---|
| **M0 Foundation**: one-command build, screenshot regression check, benchmark | Done |
| **M1 Remove limits**: 60 Hz server tick, 8192 entities, maps past +-4096 units (extended QBSP, BSPX lightmaps), packet splitting, IQM models, true-color textures, more sound formats, saves that load across builds | Done |
| **M2 Modding and gameplay systems** | Done: released as `m2` |
| **M3 Multi-threaded renderer and presentation**: Vulkan (flagship) and OpenGL 3 drawn from a threaded frontend (after Doom 3 BFG), Vulkan's speed on big maps, frame pacing, FreeSync-aware caps, FSR 1, a new video menu, effect shaders and toon explosions | In progress: all 20 tasks and every check done, release next (on `main`) |
| **M3.5 Temporal image quality**: TAA, AMD FSR 2/3 upscaling, FSR 3 frame generation on Vulkan | Planned |
| **M4 Lighting and shadows**: materials, per-pixel lights, shadow maps, optional ray tracing, HDR, a light editor; lightmaps stay as the low-end option | Planned |
| **M5 Supporting systems**: hot reload of everything, Steam Workshop from the editor, replays, one-click game packaging, sound occlusion and reverb, large outdoor spaces, a Blender pipeline, bots for the re-release | Planned |

What M2 brought:

- **Mods without engine changes:** stacked mod folders, sandboxed Lua 5.4 scripts, items, weapons,
  monsters and surface materials in text files, every menu a data page, a client game module and
  game-defined network fields.
- **The re-release:** its episodes (Quake II, The Reckoning, Ground Zero, Call of the Machine, Quake II
  64), its game libraries with their saves, HUD, prediction and weapon wheels (id's own game and mods
  built on it, such as [q2arpg](https://github.com/Rizilla-OG/q2arpg), which ships in the download), and
  its monster AI and map entities in the classic game, which keeps running on the classic data too.
- **Game systems:** monster navigation (ledges, lifts, jumps, ladders, teleporters), an animation system
  (layers, frame events), and Jolt physics for gibs, debris, props, barrels and movers.
- **In-game editor (F8, experimental):** fly around the map you're playing and move, turn, add, delete
  and change its entities live, with undo, FGD entity definitions, multi-select, a grid, linking, click
  to place, and box volumes (triggers, monster spawn zones and Lua zones placed with no compile).
  Changes stay beside the map in an edits file until you bake or export them.
- **TrenchBroom loop:** save the level's `.map` in TrenchBroom and the game compiles it in the
  background with ericw-tools and loads it again, with you back where you stood.
- **Text in any language:** text drawn from TrueType fonts at its on-screen size, sharp at any scale;
  UTF-8 everywhere, so accents, Greek, Cyrillic and (with the re-release's fonts) Japanese and Korean show
  and can be typed; a language choice in Options for the re-release's translations.
- **Achievements:** defined per game and mod in text files, earned from maps, Lua or game libraries, with
  a popup and a page; the re-release's own count, and OpenTech2 adds Ragdoll Physics.

What M3 has so far (on `main`, coming in the M3 release):

- **A threaded renderer** (after Doom 3 BFG): the main thread works out what each view draws, its culling on
  every core, while the render thread draws the frame before. Faster than M0 everywhere (the classic demos on
  OpenGL 3: 0.30 to 0.19 ms a frame; the re-release's on Vulkan: 1.3 to 0.26 ms); the 3823-entity stress map
  runs at 905 fps idle and 716 in a 300-soldier fight. Checked with a thread sanitizer. Numbers in the wiki's
  Graphics and Display and Maps, Models and Limits pages.
- **Two renderers, Vulkan and OpenGL 3.** OpenGL 1.4, 4.6 and the ES builds are retired (old settings start
  OpenGL 3); the software renderer stays for the automated tests.
- **The world and models on the GPU:** Vulkan keeps the whole world there (Call of the Machine's mgu2m1 went
  from 36 to about 1000 frames a second in `timerefresh`, its worst dips in play from 45 to 400), OpenGL 3 now
  too, and on both renderers models animate on the GPU, skinned MD5 and IQM models included.
- **Display options:** a frame pacer (a capped game no longer burns a CPU core), vertical sync off, on,
  adaptive or mailbox, an automatic frame cap that knows FreeSync and G-Sync displays, a background cap, and
  AMD Anti-Lag 2 on Vulkan.
- **Render scale with AMD FSR 1** (upscaling and sharpening) on both renderers.
- **SMAA anti-aliasing**: a crisp look for little cost. New installs start on the High preset (borderless,
  4x multisampling, SMAA, 16x anisotropic).
- **Key bindings in tabs** with every re-release bind (wheels, weapon slots, chat, gestures), and a tab a mod
  fills in with `menus/keys_game.menu` (see mods/MENUS.md).
- **Cel shading:** outlines and toon lighting for a comic book look, on both renderers.
- **A new video menu:** five pages, presets from low to ultra plus classic, a help line on every option,
  and options that can't work right now shown dimmed with the reason.
- **The in-game editor runs on Vulkan** as well as OpenGL 3.
- **Effect shaders on any model**, picked by the game with net fields (and mods add their own in `effects.txt`): frozen, burning, shock, dissolve,
  hologram, ghost, glow, paint, and a shield bubble that shatters (see the wiki's Net Fields page).
- **Damage numbers and world text** drawn by the engine, styled in `worldtext.txt`.
- **Toon explosions** (`cl_explosion_fx`): a banded fireball, streaks, debris and a flash; games can colour
  them (server extension 7).
- **Faster:** models animated on the GPU (a third less CPU per frame in a q2arpg crowd), flickering lights no
  longer rebuilt every frame (another third), dynamic lights that keep lit walls on the GPU, renderer worker
  threads kept between frames (a crowded fight about 1.8x the frame rate), a frame cap that uses about half the
  CPU, faster map loads, first-visit navigation built on every core.
- **For q2arpg:** its elements on monsters, dissolving corpses, Borderlands-style monster bars, loot glowing
  by rarity, painted chests, shield bubbles and element-coloured blasts.

## Build

```
cmake --workflow --preset default
```

Output lands in `build/release/` (`OpenTech2`, `OpenTech2-server`). Point it at a Quake II install:

```
build/release/OpenTech2 -datadir "<path to Quake 2>"
```

## Re-release episodes

Point `-datadir` at the 2023 re-release's `rerelease` folder:

```
build/release/OpenTech2 -datadir "<path to Quake 2>/rerelease"
```

The Game menu then lists Quake II, The Reckoning, Ground Zero, Call of the Machine and Quake II 64,
each starting with its own intro.

Game libraries built for the re-release (its game API 2023) load too: a game or mod folder with
`game_x64.so` (`game_x64.dll` on Windows) and no `game.so` gets it, for both server and client game.
Such a folder shows in the Mods menu even without a pak file (q2arpg), and a mod whose map list has one
episode (Quake II PSX) starts it from New Game.
Saves, loads and level changes use the game's own save files. `tools/rerelease/stock_game` builds
id's stock game for Linux.

## Map tools

Maps are compiled with [ericw-tools](https://github.com/ericwa/ericw-tools) (qbsp, vis, light).
OpenTech2 is tested with **ericw-tools 2.0.0-alpha11**. To get exactly that version (official release,
sha256 checked) into `build/tools/ericw-tools/`:

```
python3 tools/get_ericw_tools.py
```

Compile for Quake II's extended format with `qbsp -qbism -subdivide 240` (the software renderer needs
faces subdivided like stock maps); `light -world_units_per_luxel N` adds decoupled lightmaps.
`tests/maps/make_limits_map.py` shows the full command lines.

## Models

OpenTech2's model format is **IQM** (Inter-Quake Model, version 2): one binary file holding the mesh,
skeleton and animations. Export it from Blender with the [IQM exporter](https://github.com/lsalzman/iqm)
(add-ons up to Blender 5.0). Each animation shows up as a frame group named after it. Materials name
the skin image. Stock MD2 and the other formats keep loading.

## Test maps to play

```
python3 tools/install_test_content.py [--extra your_model.iqm]
build/release/OpenTech2 -datadir "<path to Quake 2>" +map optech2_iqm
```

`optech2_iqm` shows IQM models still and animated, `optech2_limits` goes past the stock limits,
`optech2_stress` has ~3800 entities. The script only adds `maps/optech2_*` and `models/optech2/` to your
game folder.

## Savegames

Saves store every field by name, so they keep loading after the game code changes. After adding,
removing or changing a field of a saved struct (`edict_t`, `gclient_t`, `level_locals_t`,
`game_locals_t` and what they contain), run `python3 tools/gen_save_fields.py` and commit the table
it writes.

## Mods

Stack mod folders on top of the game, lowest first: `+set fs_mods hires,mymod` (commas, no spaces, on
the command line). A later folder's files replace the same files in an earlier one, `+set game` goes
on top of them all, and saves and settings still go to the game folder. Players joining a server get
its list.

Each mod folder can run a gameplay script in sandboxed Lua 5.4, `scripts/<folder>.lua`: see
[mods/SCRIPTING.md](mods/SCRIPTING.md). Items can be changed or added in a text file,
`defs/<folder>.items` (weapons take damage, spread and speed numbers there too), and monsters in
`defs/<folder>.monsters`: see [mods/DEFINITIONS.md](mods/DEFINITIONS.md). Menu pages are text files too,
`menus/<name>.menu`, with an optional Lua script for lists: a mod can change the stock menus or add its
own, see [mods/MENUS.md](mods/MENUS.md). Surface materials (what each texture is made of, and its
footstep sounds) are in `defs/<folder>.materials`: see [mods/MATERIALS.md](mods/MATERIALS.md). [mods/survival](mods/survival/README.md)
is a small example script mod. For a mod with its own game library (new weapons, effects,
HUD, movement), see [mods/testmod](mods/testmod/README.md).

## Monster navigation

Every map gets a navigation mesh when it loads (Recast/Detour; one per monster size, built in under
a second, cached in `navigation/<map>.otnav` in the game folder). Walking monsters that can't walk
straight at you follow it: around walls, off ledges as high as each can take (most 256 units, Tanks 128,
the Supertank 64, bosses never; `drop_height` in a monster definition), and onto lifts
(`func_plat`), which they call and ride. With the re-release's data, the barrier jumps in its bot
navigation files (`bots/navigation/<map>.nav`) are added too: monsters that can jump (Berserker,
Gunner, Infantry, Mutant, Parasite) jump up onto ledges, over barriers and across gaps where those
files mark it; player-sized monsters climb their ladders, and any walking monster takes their
teleporters when its path goes through one.

- `g_monster_nav 0` turns it off (the stock chase), `2` logs ledge drops, lift rides, jumps, climbs and teleports, `3` also
  draws each monster's path (single player)
- `cl_shownav 1`, `2`, `3` draw the small, medium and large mesh
- `nav_info`, `nav_path x1 y1 z1 x2 y2 z2 [small|medium|large]`, `nav_rebuild` in the console

## Checks

More than 50 automatic checks cover the engine: screenshots against reference images, a timedemo
benchmark, multiplayer and packet splitting, the limits and stress maps, IQM models, savegames, mods,
scripts and definitions, menus, monster navigation, physics, the re-release game libraries (and q2arpg),
and the editor. They all use a temporary HOME, so your own config and saves are never touched, and most
run on a fixed 60 Hz clock, so they play out the same way every time.

```
python3 tests/run_all.py --headless      # the checks that need no window or sound device
python3 tests/run_all.py --list          # every check, and the script behind it
python3 tests/run_all.py --data both     # on the classic and the re-release data
```

## Physics

Gibs, debris, props (`misc_physics_prop`) and exploding barrels are rigid bodies in a Jolt Physics
world (MIT license, bundled in `src/common/physics/jolt`): they tumble, bounce off the map's brushes,
settle where they land, ride lifts and get pushed by doors, get thrown around by explosions and shots,
and players and monsters shove them aside when they walk through. Re-release game libraries can use the
same world (q2arpg's loot drops do). Players and monsters themselves still move the Quake II way.
`g_physics 0` gives the stock behaviour back.

## Graphics

Two renderers: **Vulkan** (`vid_renderer vk`, the default), the flagship that gets every new feature, and **OpenGL 3**
(`gl3`, OpenGL 3.2 or newer). Options → video has five pages (display, quality, upscaling, performance,
advanced) and presets; the same settings are cvars:

| cvar | what it does |
|---|---|
| `r_vsync` | 0 off, 1 on (default), 2 adaptive, 3 mailbox (Vulkan) |
| `vid_maxfps` | frame cap; 0 (default) automatic: the refresh rate, a few under it with `vid_vrr 1` |
| `vid_vrr` | 1: the display is FreeSync or G-Sync |
| `vid_maxfps_background` | frame cap while the window isn't in front (30) |
| `vk_antilag` | AMD Anti-Lag 2 on Vulkan, where the driver has it (off; on draws single threaded) |
| `r_renderscale` | draw the 3D view at this fraction (0.25 to 1) and scale it up |
| `r_upscaler` | 1 AMD FSR 1 (default), 0 nearest (big square pixels) |
| `r_sharpen` | AMD contrast adaptive sharpening, 0 off to 1 |
| `r_smaa` | SMAA anti-aliasing on the finished image (on by default) |
| `r_celshading`, `r_cel_outline`, `r_cel_bands` | cel shading: on, line width, light steps |
| `cl_explosion_fx` | toon fireball explosions (on); 0 keeps Quake's |

AMD FidelityFX FSR 1 and SMAA are MIT licensed; their shader code is in `stuff/shaders` with their licences.

## Editor

F8 (or `editor`) opens the in-game entity editor on the Vulkan and OpenGL 3 renderers: move, turn, add,
delete and change map entities, live in the running level, with undo. Keys get dropdowns, checkboxes
and colour pickers from FGD entity definitions. Modder tools: pick many entities at once, a grid with
nudge keys, drop to the floor, focus, copy-drag, lines between what triggers what, linking and click to
place. Box volumes need no compile: any trigger can be a plain box with handles on its faces,
`misc_spawn_zone` spawns monsters in its box and `trigger_lua` tells Lua scripts who walks in and out.
Changes go to `maps/<map>.edits` beside the map and load with it; `editor_bake` and `editor_export`
make them part of the map. See [mods/EDITOR.md](mods/EDITOR.md). The editor is experimental: use it
only on backed-up maps and game folders, and report problems on
[GitHub](https://github.com/Rizilla-OG/OPtech2/issues).

## Code scanning

Every push to `main` runs CodeQL and cppcheck (full rule set) on GitHub; both are clean, with bundled
libraries (Recast/Detour, Jolt Physics, Lua, miniz, stb, glad, volk, pl_mpeg, minimp3, HandmadeMath) left out. To run
the same scans locally before pushing:

- `tools/ci/run_cppcheck.sh`: no output means clean (cppcheck 2.13 or newer)
- `tools/ci/run_codeql.sh`: builds into `build/codeql` and lists the results (needs the CodeQL CLI)

The pre-commit hook (`git config core.hooksPath .githooks`) runs cppcheck on the staged source files and
stops the commit on a finding. `tools/nightly_check.sh` builds, runs every check and cppcheck, reads the GitHub CI and alert state and
writes a report to `build/nightly/`; it can run from a systemd user timer and skips while a game is running.

## License

GPL version 2, as Quake II and Yamagi Quake II. See [LICENSE](LICENSE).
