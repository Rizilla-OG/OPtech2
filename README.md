<p align="center"><img src="stuff/pics/opentech2_splash.png" alt="OpenTech2 engine" width="100%"></p>

[![Linux](https://github.com/Rizilla-OG/OPtech2/actions/workflows/linux_x86_64.yml/badge.svg)](https://github.com/Rizilla-OG/OPtech2/actions/workflows/linux_x86_64.yml)
[![Windows](https://github.com/Rizilla-OG/OPtech2/actions/workflows/win_mingw.yml/badge.svg)](https://github.com/Rizilla-OG/OPtech2/actions/workflows/win_mingw.yml)
[![macOS](https://github.com/Rizilla-OG/OPtech2/actions/workflows/macos.yml/badge.svg)](https://github.com/Rizilla-OG/OPtech2/actions/workflows/macos.yml)

OpenTech2 is an open source Quake II engine. It started as a fork of
[Yamagi Quake II Remaster](https://github.com/yquake2/yquake2remaster) and is built for two things:
an original game being made on it, and anyone who mods Quake II.

It plays both the classic game and the 2023 re-release, including the re-release's episodes and mods
built for it. Step by step it is becoming a modern engine: no arbitrary limits, mods that need no engine
changes, an in-game editor, physics, a multi-threaded renderer and, next, real-time lighting. It still
runs well on modest hardware.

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
<tr>
<td><img src="docs/assets/img/m3-hero-q2arpg-sky.jpg" alt="q2arpg on OpenTech2: a soldier with its level plate and health bar under an orange sky, the loot HUD and minimap"><br><b>Vulkan by default (M3).</b> q2arpg, which comes with it, on the threaded renderer: monster bars, loot and its HUD.</td>
<td><img src="docs/assets/img/m3-stress-fight.jpg" alt="The stress map: soldiers attacking among spinning pillars and thousands of items"><br><b>The threaded renderer.</b> 3823 entities and a 300-soldier fight at over 700 fps; faster than M0 everywhere.</td>
</tr>
<tr>
<td><img src="docs/assets/img/m3-model-fx.jpg" alt="The same soldier nine times with a different effect shader each: frozen, burning, shock, dissolve, hologram, ghost, glow and more"><br><b>Effect shaders.</b> Frozen, burning, shock, dissolve, hologram, ghost and more, picked by the game; mods define their own in <code>effects.txt</code>.</td>
<td><img src="docs/assets/img/m3-key-bindings.jpg" alt="The key bindings menu with its player, weapon, inventory and multiplayer tabs"><br><b>Key bindings in tabs.</b> Every re-release bind, and a tab a mod fills with its own keys.</td>
</tr>
</table>

## Where it stands

Work is split into milestones, each building on the one before. The latest release is **M3.5.1**
(tag `m3.5.1`, a bug-fix release for M3.5). Work between milestones comes out as pre-release previews.
More detail: the
[roadmap](https://rizilla-og.github.io/OPtech2/roadmap.html), the [project page](https://rizilla-og.github.io/OPtech2/)
and [CHANGES.md](CHANGES.md).

| Milestone | State |
|---|---|
| **M0 Foundation**: one-command build, screenshot regression check, benchmark | Done |
| **M1 Remove limits**: 60 Hz server tick, 8192 entities, maps past +-4096 units, packet splitting, IQM models, true-color textures, saves that load across builds | Done |
| **M2 Modding and gameplay systems**: mod folders, Lua, data definitions, menus as data, the re-release's episodes and game libraries, monster navigation, animation layers, Jolt physics, the in-game editor and TrenchBroom loop, text in any language, achievements | Done (`m2`) |
| **M3 Multi-threaded renderer and presentation**: Vulkan and OpenGL 3 from a threaded frontend (after Doom 3 BFG), faster than M0 everywhere, frame pacing, FreeSync-aware caps, FSR 1, SMAA, cel shading, a new video menu, effect shaders (mods add their own), toon explosions, key bindings in tabs | Done (`m3`) |
| **M3.5 Temporal image quality**: motion vectors, TAA, AMD FSR 3 upscaling, FSR 3 frame generation on Vulkan, render scale up to 2x, an FSR 3 video preset | Done, released as `m3.5` |
| **M4 Lighting and shadows**: materials (normal, specular, parallax and glow maps), per-pixel lights, soft shadow maps, baked plus dynamic GI, HDR and post-processing, decals, a light editor; raster only (no ray tracing); lightmaps stay as the low-end option | Planned |
| **M4.5 Modder visuals**: entity highlights, colour grading and fog per area, data-driven particles, decals, mirrors and security cameras, a mod's own post-processing shaders, a PS1 render mode | Planned |
| **M5 Supporting systems**: hot reload of everything, replays, one-click game packaging, sound occlusion and reverb, large outdoor spaces, a Blender pipeline, bots for the re-release, IQM ragdolls | Planned |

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

Mods built for the re-release work too:

- A game or mod folder that has `game_x64.so` (`game_x64.dll` on Windows) and no `game.so` is run with
  the re-release game API (version 2023), for both the server and the client side.
- Such a folder shows in the Mods menu even if it has no pak file (q2arpg is one).
- If a mod's map list has only one episode (Quake II PSX, for example), New Game starts it directly.
- Saving, loading and level changes use the mod's own save files.

To build id's stock re-release game code for Linux, see `tools/rerelease/stock_game`.

## Quake 1 maps

OpenTech2 can load Quake 1's maps (BSP 29) and play them with Quake II's player, weapons and physics:
Quake 1's monsters, items, doors, keys, runes, bosses and secrets, with the re-release's HD models where you
have them. Bring your own copy of Quake (Steam or GOG; the re-release has the HD models), then set it up and play:

```
python3 tools/setup_quake1.py
build/release/OpenTech2 +set game quake1 +set cm_quake1maps 1 +map start
```

The script finds Quake and links or copies its data into a `quake1` folder in your OpenTech2 user folder
(`--quake <folder>` if it can't find it). `cm_quake1maps` is off by default. Setup and the full list of what works:
[Quake 1 Maps](https://github.com/Rizilla-OG/OPtech2/wiki/Quake-1-Maps) on the wiki.

## Map tools

Maps are compiled with [ericw-tools](https://github.com/ericwa/ericw-tools) (qbsp, vis, light).
OpenTech2 is tested with **ericw-tools 2.0.0-alpha11**. To get exactly that version (official release,
sha256 checked) into `build/tools/ericw-tools/`:

```
python3 tools/get_ericw_tools.py
```

Useful flags:

- `qbsp -qbism -subdivide 240`: compile to Quake II's extended map format. `-subdivide 240` splits faces
  the way stock maps are split, which the software renderer needs.
- `light -world_units_per_luxel N`: lightmap detail set per map (one lightmap pixel per N units), instead
  of tied to the texture scale.

`tests/maps/make_limits_map.py` shows complete command lines.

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

Saves store every field by name, so old saves keep loading after the game code changes.

For coders: if you add, remove or change a field in a saved struct (`edict_t`, `gclient_t`,
`level_locals_t`, `game_locals_t`, or any struct inside them), run `python3 tools/gen_save_fields.py`
and commit the table it writes.

## Mods

You can stack several mod folders on top of the game. List them lowest first, separated by commas
with no spaces, on the command line:

```
+set fs_mods hires,mymod
```

- If two folders have the same file, the later folder wins.
- A folder set with `+set game` goes on top of all of them.
- Saves and settings still go to the game folder.
- Players who join a server get the server's mod list.

A mod can change the game with plain files, no engine or game code needed. Each file goes in the mod
folder (`<folder>` is the mod folder's name):

| File | What it does | Guide |
|---|---|---|
| `scripts/<folder>.lua` | Gameplay script in sandboxed Lua 5.4 | [SCRIPTING.md](mods/SCRIPTING.md) |
| `defs/<folder>.items` | Change or add items; weapon damage, spread and speed | [DEFINITIONS.md](mods/DEFINITIONS.md) |
| `defs/<folder>.monsters` | Change or add monsters | [DEFINITIONS.md](mods/DEFINITIONS.md) |
| `menus/<name>.menu` | Change the stock menus or add new ones (Lua can fill lists) | [MENUS.md](mods/MENUS.md) |
| `menus/keys_game.menu` | The mod's own tab in the key bindings menu | [MENUS.md](mods/MENUS.md) |
| `defs/<folder>.materials` | What each texture is made of, and its footstep sounds | [MATERIALS.md](mods/MATERIALS.md) |
| `effects.txt` | The mod's own effect shaders: a built-in look with its own colour, speed, pattern size and transparency | [EFFECTS.md](mods/EFFECTS.md) |

Examples: [mods/survival](mods/survival/README.md) is a small script-only mod.
[mods/testmod](mods/testmod/README.md) is a mod with its own game library (new weapons, effects, HUD,
movement).

## Monster navigation

Monsters find their way to you instead of getting stuck on walls.

When a map loads, the engine builds a navigation mesh for it with Recast/Detour: one per monster size,
in under a second. It is cached in `navigation/<map>.otnav` in the game folder.

When a walking monster can't go straight at you, it follows the mesh:

- around walls;
- down ledges, up to the height it can take: 256 units for most, 128 for Tanks, 64 for the Supertank,
  never for bosses (set with `drop_height` in a monster definition);
- onto lifts (`func_plat`): it calls the lift and rides it.

On the re-release data the engine also reads the bot navigation files (`bots/navigation/<map>.nav`):

- Monsters that can jump (Berserker, Gunner, Infantry, Mutant, Parasite) jump onto ledges, over barriers
  and across gaps where those files mark a jump.
- Player-sized monsters climb ladders.
- Any walking monster uses teleporters when its path goes through one.

Commands:

- `g_monster_nav 0` turns it off (monsters chase the stock way); `2` logs ledge drops, lift rides,
  jumps, climbs and teleports; `3` also draws each monster's path (single player only)
- `cl_shownav 1`, `2`, `3` draw the small, medium and large mesh
- `nav_info`, `nav_path x1 y1 z1 x2 y2 z2 [small|medium|large]`, `nav_rebuild` in the console

## Checks

More than 50 automatic checks test the engine. They compare screenshots with reference images, run a
timedemo benchmark, and test multiplayer and packet splitting, the limits and stress maps, IQM models,
savegames, mods, scripts and definitions, menus, monster navigation, physics, re-release game libraries
(including q2arpg) and the editor.

Every check uses a temporary HOME folder, so your own config and saves are never touched. Most run on a
fixed 60 Hz clock, so they play out exactly the same every time.

```
python3 tests/run_all.py --headless      # the checks that need no window or sound device
python3 tests/run_all.py --list          # every check, and the script behind it
python3 tests/run_all.py --data both     # on the classic and the re-release data
```

## Physics

Gibs, debris, props (`misc_physics_prop`) and exploding barrels are real physics objects, run by Jolt
Physics (MIT license, bundled in `src/common/physics/jolt`). They:

- tumble, bounce off walls and settle where they land;
- ride lifts and get pushed by doors;
- get thrown around by explosions and shots;
- get shoved aside when players and monsters walk through them.

Re-release game libraries can use the same physics (q2arpg's loot drops do). Players and monsters still
move the classic Quake II way. `g_physics 0` turns it off and gives the stock behaviour back.

## Graphics

There are two renderers:

- **Vulkan** (`vid_renderer vk`, the default) gets every new feature.
- **OpenGL 3** (`vid_renderer gl3`) needs OpenGL 3.2 or newer.

Options → Video has five pages (Display, Quality, Upscaling, Performance, Advanced) and presets. A new
install starts on High. Every setting is also a cvar:

| cvar | what it does |
|---|---|
| `vid_fullscreen` | 0 windowed, 1 exclusive, 2 borderless (default) |
| `r_threaded` | 1 (default): the renderer draws on its own thread while the game works on the next frame. 0: one thread |
| `r_framestats` | 1: every 2 seconds, print where the frame time goes (frontend, drawing, render thread waiting) |
| `r_vsync` | 0 off, 1 on (default), 2 adaptive, 3 mailbox (Vulkan only) |
| `vid_maxfps` | Frame cap. 0 (default) = automatic: your refresh rate, or a few fps under it with `vid_vrr 1` |
| `vid_vrr` | 1: your display uses FreeSync or G-Sync |
| `vid_maxfps_background` | Frame cap while the window is in the background (default 30) |
| `vk_antilag` | AMD Anti-Lag 2 on Vulkan, if your driver has it. Off by default; when on, rendering uses one thread |
| `r_renderscale` | Size of the 3D view. Below 1 (down to 0.25): draw smaller and scale up. Above 1 (up to 2): draw bigger and shrink down (sharper) |
| `r_upscaler` | How the 3D view is scaled up. 0 nearest (big square pixels), 1 AMD FSR 1 (default), 2 AMD FSR 3 (Vulkan only; also smooths edges) |
| `r_framegen` | 1: AMD FSR 3 frame generation, which adds a generated frame between every two real ones. Vulkan with `r_upscaler 2`; needs `vid_restart` |
| `r_sharpen` | AMD contrast adaptive sharpening, from 0 (off) to 1 |
| `r_smaa` | SMAA anti-aliasing on the finished image (on by default) |
| `r_celshading`, `r_cel_outline`, `r_cel_bands` | Cel shading: on/off, outline width, number of light steps |
| `cl_explosion_fx` | 1 (default): cartoon fireball explosions. 0: Quake's own |

AMD FidelityFX FSR 1 and SMAA are MIT licensed; their shader code is in `stuff/shaders` with their licences. AMD's
FidelityFX SDK 1.1.4 (FSR 3, MIT) is in `src/client/refresh/vk/fsr3` with its licence.

## Editor

Press F8 (or type `editor`) to open the in-game entity editor (Vulkan and OpenGL 3). You can move, turn,
add, delete and change the map's entities while the level runs, with undo.

- Entity keys get dropdowns, checkboxes and colour pickers, read from FGD entity definition files.
- Modder tools: select many entities at once, snap grid with nudge keys, drop to floor, focus, copy by
  dragging, lines showing what triggers what, linking, and click to place.
- Box volumes need no compile. Any trigger can be a plain box you stretch by handles on its faces.
  `misc_spawn_zone` spawns monsters inside its box; `trigger_lua` tells Lua scripts who walks in and out.
- Changes are saved to `maps/<map>.edits` next to the map and load with it. The map file itself is not
  changed. `editor_bake` and `editor_export` write the changes into the map.

Full guide: [mods/EDITOR.md](mods/EDITOR.md). The editor is experimental: back up your maps and game
folders first, and report problems on [GitHub](https://github.com/Rizilla-OG/OPtech2/issues).

## Code scanning

Every push to `main` runs CodeQL and cppcheck (full rule set) on GitHub; both are clean, with bundled
libraries (Recast/Detour, Jolt Physics, Lua, miniz, stb, glad, volk, pl_mpeg, minimp3, HandmadeMath) left out. To run
the same scans locally before pushing:

- `tools/ci/run_cppcheck.sh`: no output means clean (cppcheck 2.13 or newer)
- `tools/ci/run_codeql.sh`: builds into `build/codeql` and lists the results (needs the CodeQL CLI)

The pre-commit hook (turn it on with `git config core.hooksPath .githooks`) runs cppcheck on the source
files you are committing and stops the commit if it finds anything.

`tools/nightly_check.sh` builds, runs every check and cppcheck, reads GitHub's CI and alert state, and
writes a report to `build/nightly/`. It can run from a systemd user timer, and skips its run while a
game is open.

## License

GPL version 2, as Quake II and Yamagi Quake II. See [LICENSE](LICENSE).
