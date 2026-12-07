# OPtech2 changes

What OpenTech2 changed on top of Yamagi Quake II Remaster, newest first. Each release has its
tag on the [releases page](https://github.com/Rizilla-OG/OPtech2/releases); under it, the days the
changes were made, with new things first and fixes after. The upstream history is in
`CHANGELOG.old`.

## Not released yet

### 2026-12-06

- **The macOS build compiles again.** FSR 3 frame generation named its thread with a call macOS doesn't have in that form; the macOS build now skips naming it. The Windows build with Microsoft's compiler links again: its FSR 3 files were given GCC's options, which made it compile the Vulkan loader's header as a file of its own and lose the loader.

- **Quake 1 maps are a feature now.** `cm_quake1maps 1` (off by default) loads Quake 1's maps with your own Quake re-release data; the README, the project page and the wiki's Quake 1 Maps page say how. `python3 tools/setup_quake1.py` sets it up in one go: it finds Quake (Steam or GOG, re-release or original), links its paks and soundtrack into a `quake1` folder, copies the monster models (HD ones from the re-release) and writes the item and monster definitions.

- **Quake 1 maps, opt-in.** `cm_quake1maps 1` loads Quake 1 maps (BSP29, the 1996 game and the Quake re-release) with Quake II gameplay; off by default, so other maps are untouched. Quake 1 maps have no brushes, so each solid or liquid leaf is turned into one (the space the map's BSP tree cuts out for it, boxed to the world's bounds): players, monsters, physics and the navigation mesh collide with the world (the old converter's stand-in brushes left you stuck in place). Quake 1's own entities work too: level exits, secrets (counted, with the Quake 1 sound), fake walls, spike traps (blaster bolts), ambient sounds, the end-of-level camera and the start map's skill halls and gates. Items and monsters with Quake 1 names are mapped with definition files (a mod folder's defs/<folder>.items and .monsters), and the Quake 1 map keys `wad`, `worldtype` and `mdl` no longer print warnings. Trigger brushes (the "Trigger" texture on teleporters) are hidden, as in Quake 1, and the GL3 renderer skips no-draw faces on doors, platforms and other brush entities as it already did on the world. Monsters now act like Quake 1's: the map's visibility is converted to Quake II's (what each spot sees and hears), so monsters no longer hear every shot through every wall (and the renderer skips what can't be seen); patrolling monsters walk their paths instead of running in place; and the dog, knight, death knight and zombie get Quake 1's health (they spawned with none and stood still). Lighting is right: faces keep Quake 1's light styles, where every face had all four set and was lit up to four times over (maps looked fully lit), and flickering and switchable lights work. Vulkan hides no-draw faces on brush entities too. Runes work as in Quake 1: each episode's rune is kept from map to map (and in saves; a new game clears them), a finished episode's way in on the start map is walled off, you come back to the start map at its second start, and the gate to the end opens with all four. Both bosses are in: Chthon rises when you take e1m7's rune, throws lava balls and is only hurt by the map's lightning (three hits, one on easy), and Shub-Niggurath dies only to a telefrag, then the game ends with Quake 1's message and starts over on the start map with the runes cleared. Lava fireballs leap out of the lava and burn what they hit, and bubbles drift up out of underwater vents. Quake 1's area sounds are back: the water and wind you hear near water and under open sky, from the levels Quake 1 kept for each part of the map, played as looping speakers. Quake re-release models (`progs/*.md5mesh`, such as the two bosses) get their skins: the re-release names them `progs/<model>_00_00.lmp` rather than in the model, and a `.lmp` picture now takes its colours from Quake 1's palette when the data has one. On Quake 1 maps the player moves at Quake 1's speeds: runs at 320 instead of 300 and slides a little more (friction 4 instead of 6). The map loader marks the map and the game sets a player movement flag, so online clients predict the same. Animated objects whose model has more than one animation work (the first known one plays), and Quake 1's large flame plays its own: Quake 1's torches and flames now flicker. Quake 1's secret doors read Quake 1's flags: "open once" doors stay open, and doors marked shootable can be shot open even when a button also opens them (Quake II read those flags differently). Quake 1's key doors lock: without the silver or gold key you get "You need the silver key", with it the key is used up and both halves open and stay open. Quake 1's "don't link" doors no longer turn into crushers. Quake 1's teleport-in monsters work: on Quake 1 maps monsters go through teleporters too, and firing a teleporter sends the monsters waiting in it (the shamblers of e1m3's closets and the like), facing the way the destination faces. Quake 1 items no longer vanish when they start inside the floor: they're placed where Quake 1's item boxes put them (health and ammo boxes measured from their corner), and an item that still doesn't fit stays where the map put it. Quake 1 secret doors read t_width and t_length (how far each move goes). Quake 1's "no touch" triggers fire only when something fires them, so chains like e4m8's timed triggers run (Quake II read that flag as "monsters can touch it", or as "wait to be switched on"), and Quake 1's trains no longer pick up Quake II's start-on and use-origin flags. Quake 1's shootable triggers work: a trigger with "health" (the hidden wall plates you shoot to open secrets) fires when shot and can be shot again after its wait. Their worldspawn `fog` now uses Quake 1's density scale (it was read as Anachronox's, 200 times too dense: re-release Quake maps showed nothing but fog).

- **Quake 64 movement in our game.** On Quake 64 maps in single player you can't crouch, as on the N64 and in the re-release (a hint says so the first few times you try). Our game now sends the re-release's N64 movement flag, so the client's prediction matches.
- **Smooth cut scene cameras.** Our game's target_camera (the Quake 64 intro flyby) now moves every server frame instead of every 0.1 s, and the client interpolates a frozen player's view between server frames instead of snapping to the newest one.

- **Call of the Machine map keys.** Our game now reads the re-release keys its maps use. `power_armor_type` and
  `power_armor_power` give any monster a power screen or shield, or take it away (17 maps). `reinforcements` and
  `monster_slots` set what a medic commander or carrier summons and how much: mgu4m3's carrier sends stalkers, its
  commanders laser and hyperblaster soldiers. Each summon picks from the list as the re-release does, and each
  monster uses its strength's worth of slots. Without the keys they summon the classic way.
- **More re-release keys and the legacy head.** `item_legacy_head` (+5 maximum health, mgu3secret) spawns. Worldspawn
  `instantitems` uses powerups on pickup (always on the Quake II 64 maps), `loop_count` is passed to the client,
  `no_grapple` keeps the CTF grapple away, and `hub_map` and `mapversion` are read. A `trigger_relay` with
  `crosslevel_flags` waits for those unit flags. Lights' `mangle` key no longer prints a warning.
- **Lua: monster power armor.** `game.entity` gives monsters' `power_armor` (`"none"`, `"screen"`, `"shield"`) and
  `power_armor_power`.
- **Spawn keys no longer leak.** A Lua `game.spawn` with keys, then a monster summoned later, could hand those keys
  to the new monster; monsters spawned during play start from no keys now.
- **Spawn check baseline.** 123 re-release warnings gone; 37 left, nearly all in the dev maps in `old/` and `test/`.
- **Spawn check.** A new check (`spawns`, `tests/maps/spawn_check.py`) loads every stock map of the classic and
  re-release data on the dedicated server, about 330 in 15 seconds. Each must load and spawn, and its "no spawn
  function" and "is not a field" warnings must match the saved list in `tests/maps/spawn_baseline.json`. A new
  warning fails the check; a fixed one is reported, and `--update` writes the new list.

### 2026-12-05

- **README in plainer words.** Shorter sentences, lists instead of dense paragraphs, a table of the files a mod can
  use, and clearer cvar descriptions. No facts changed.
- **Mod guides in plainer words.** ACHIEVEMENTS, ANIMATION, EFFECTS and MATERIALS: lists instead of long
  paragraphs, a table of the `fx` bits with an example, and what Kex does with OpenTech2 effects.
- **DEFINITIONS and SCRIPTING guides in plainer words.** Lists instead of long paragraphs, clearer `fire_rate`
  and `aggression` notes, and a table of the fields `game.entity` returns.
- **MENUS and EDITOR guides in plainer words.** Tables for the page keys every item takes, script list
  entries, editor box colours and FGD key types; lists instead of long paragraphs. The editor guide now says
  q2arpg supports live editing (it said q2arpg was getting it).
- **Site front page in plainer words.** The M2 milestone and the speed-up list are now bullet lists. The
  "What computer do I need?" answer is up to date (Vulkan 1.2 or OpenGL 3.2; the OpenGL 1.4 and software
  renderers are no longer offered), and the download note no longer calls the release a preview.
- **"How it works" page in plainer words.** It also no longer says every data file reloads live: menus
  reload when a page opens, materials when a map loads, items and monsters when the game restarts.
- **Roadmap page in plainer words.** The milestone summaries explain their jargon (M1's protocol, M3's
  threading) in everyday words.
- **News archive in plainer words.** M1's technical notes (float positions, packet splitting, BSPX lightmaps)
  explained in everyday words; the page no longer says M3 is under way, and its buttons say "Latest news".

## M3.5.1 "Duct Tape" (`m3.5.1`, 2026-12-04, hotfix)

Fixes from playtesting the M3.5 builds.

- **Quake 64's intro flyby is smooth and shows its monsters.** Cutscene cameras moved 10 times a second on a 60 Hz
  server (OpenTech2's game), and with re-release games (q2arpg, id's game) the server sent no monsters during the
  flyby: the game's view offset was not a number there, so the camera saw nothing.
- **Hidden items stay hidden until their trigger** (re-release data on OpenTech2's game). Items marked "can't be
  taken" or "thrown out when triggered" had all their flags wiped as invalid, so Quake 64's planted explosive charges
  lay out from the start (and could be picked up) and hidden secrets such as boss1's quad, a combat armor in mgu1m2
  and an invulnerability in mgu1m4 sat in plain sight. Triggered items now keep "can't be taken" and are thrown out
  when the map asks, as the re-release does.
- **32-bit Windows no longer crashes on maps with moving platforms** (Quake 64's, for one): the physics kept its
  movers in a table whose entries 32-bit MinGW lined up on 8 bytes, where Jolt's vectors need 16.

## M3.5 (`m3.5`, 2026-12-01 to 2026-12-04)

### 2026-12-04

- **32-bit builds again:** AMD's FSR 3 SDK only builds 64-bit, so 32-bit builds leave it out; there `r_upscaler 2`
  and frame generation fall back as on a card without them.
- **Code review fixes (M3 and M3.5).** Vulkan no longer rebuilds its swapchain every frame or two when FSR 3
  can't start with a render scale above 1 (the world size followed whether FSR 3 had failed, and the rebuild
  cleared the failure). Re-release games keep model slot 255 free, as it means the player's model there (a map
  with 255+ models drew one model as the player). Loose items (`g_physics`) are only removed when they're really
  out of the world (inside the solid outside a sealed map, or past 65536 units), not past 4096, so big maps keep
  their items; keys and power cubes are never loose, so a blast can't knock one out of reach. The load-time folder
  lists don't judge names with backslashes (Windows opens those). `setenv` refuses while connected to a remote
  server, which could otherwise send it (programs the game starts later inherit the environment).
- **Render thread and editor fixes (deeper review).** The render thread copies each entity's joint name with the
  frame, so a level change can't pull it away mid-draw. An error mid-frame no longer leaves half a frame for the
  next one to be added to. The editor hands each draw only the vertices it uses (it copied the whole list every
  draw, slowing threaded frames badly), and frees its old font pictures (Vulkan has 8 slots: the editor's text
  vanished after a few UI scale changes). Rebuilding a view on the render thread takes turns with the main
  thread's frontend (world surfaces could flicker), the worker pool can't be started twice at once, and renderer
  jobs on worker threads queue their prints and treat errors as fatal instead of unwinding another thread's
  stack. The sound restart, gyro calibration and server search popups show again (they drew outside a frame).
  `exec op2.cfg` falls back to `yq2.cfg` as startup does, so "reset defaults" matches. Vulkan frees the frontend's
  lists on `vid_restart`.
- **Re-release games keep model slot 255 free for brush models too.** A map with 254 or more brush models (doors,
  lifts, walls) put one in slot 255, which a re-release game reads as "the player's model", so that brush was
  drawn as a player. Brush models now skip the slot and go on past it, and the client loads models past a gap
  (it stopped at the first empty slot). New check `rr-models` (the limits map with id's stock re-release game);
  `cl_configcounts` also prints slot 255.
- **Version 0.3.5-dev** on the way to the M3.5 release; the how-it-works page shows M3.5's TAA, FSR 3 and frame generation.
- **Release packages carry every bundled library's license** in `misc/docs/` (AMD FidelityFX SDK and FSR 1, SMAA,
  Dear ImGui, Recast/Detour, Lua; only Jolt's before). The roadmap no longer lists Steam Workshop from the editor
  (not possible with a GPL engine). `tools/code_stats.py` counts the FidelityFX SDK as a bundled library.
- **New video preset: fsr 3** (between ultra and classic). The view is drawn at 0.67 scale and rebuilt to full by
  AMD FSR 3, which smooths edges itself; 16x anisotropic, light sharpening, bloom, no multisampling. Faster than
  high with a similar look. Vulkan; OpenGL 3 gets FSR 1 with SMAA.
- **Faster map loads from loose folders.** While a map loads, each loose folder's file list is read once, so
  the many files that aren't there (every image is tried as png, tga, jpg and its own type in every folder) are
  answered without asking the system: failed file calls loading mgu2m1 went from 33.8k to 10.6k. The lists are
  dropped when the load ends (or fails), so files written later are always found.
- **No Vulkan validation error at start under gamescope.** Gamescope's layer turns on
  `VK_EXT_swapchain_maintenance1`, which needs `VK_EXT_surface_maintenance1` on the instance; that one (and
  `VK_KHR_get_surface_capabilities2`) is now enabled when the system has it.
- **SMAA smooths the cel shading outlines on OpenGL 3 too.** They're drawn into the view before SMAA (as on
  Vulkan) instead of on top after it, where they stayed jagged; same width at any render scale.
- **The motion vector view works at render scale 2 (Vulkan, `r_motionvectors 2`).** The motion image is world
  size, and above scale 1 the screen showed only its top-left part; the postprocess pass now reads it scaled.
- **Escape opens the menu again in re-release games.** The re-release game sets layout flags that are not
  windows (hide HUD, hide crosshair, intermission); any of them made Escape send `putaway` instead of opening
  the menu. Only the layout, inventory and help flags count as an open window now.
- **The FSR upscaler is now FSR 3.1 (Vulkan, `r_upscaler 2`).** AMD's FidelityFX SDK 1.1.4 FSR 3 replaces the
  older FSR 2.2: same setting, AMD's newer upscaler, and it shares one AMD library with the frame generation to
  come. The video menu's upscaler choice now reads "AMD FSR 3". Its shaders are made by `tools/gen_fsr3_shaders.sh`
  (FSR 2's copy and script are gone). Fixes to AMD's code so it runs here: its working memory laid out on 32-byte
  steps (GCC builds crashed), the Vulkan 1.1 core name of one call, and both aspects in barriers on our
  depth+stencil image. Checked on base1 under validation (with and without MSAA) and the Windows build under Wine.

- **Render scale up to 2x (Vulkan and OpenGL 3).** `r_renderscale` now goes up to 2 (video menu, upscaling page):
  above 1 the 3D view is drawn bigger than the screen and averaged down, a supersampling that smooths edges and
  shimmer for GPU time (2 draws four times the pixels). On Vulkan the world images (colour, depth, MSAA, motion
  vectors, TAA's history) are made at the bigger size, again whenever the scale changes, and the warp pass averages
  each screen pixel from the world pixels it covers; OpenGL 3 draws its view into a bigger buffer and filters it
  down. Not with FSR 3, which takes no input bigger than its output (it stays at 1 there), nor Vulkan's
  `vk_pixel_size`. On base1 at 1600x900 (RX 6750 XT, Vulkan) 2x runs at 514 fps against 995 at 1. Checked under
  validation with MSAA, TAA, cel shading at 1.5 and FSR 3.

- **AMD FSR 3 frame generation (Vulkan, `r_framegen 1`).** A frame made up by AMD's FSR 3 now sits between each two
  the game draws: about twice the images on screen for a little more input lag. Video menu, upscaling page: "frame
  generation" (on apply; restarts the video). It works with the FSR 3 upscaler (whose work it reuses) at any render
  scale, needs Vulkan 1.2 and two spare GPU queues (`r_framegen_available` says if this GPU has them; the console
  names them at start), and falls back to the normal swapchain when AMD's can't start. Menus, the console and other
  frames without the 3D view get no generated frame. Best with the frame rate capped a bit under half the refresh
  rate. `r_framegen 2` shows only the generated frames (a test view). On base1 (RX 6750 XT) the HUD and gun stay
  steady. Stress map (300 soldiers fighting, god mode, view spinning, 1280x720, RX 6750 XT): capped at 60, 60 drawn
  frames show as 120 (48 as 96 while 300 soldiers fire); uncapped, 469 drawn frames a second become 278 drawn + 278 made. AMD's FidelityFX SDK 1.1.4 code (MIT) does the work:
  frame interpolation, optical flow and AMD's frame generation swapchain, which presents from its own threads on
  the spare queues; our graphics queue is guarded by a lock and screenshots are read before it takes the image.
  Fixes to AMD's code: leaked semaphores and UI objects, a descriptor pool without room for storage buffers, a line
  width of 0, its wait for presents racing its own present thread. Checked under validation on base1 and the stress
  map, and the Windows build under Wine.

- **FSR 3 frame generation leaves the HUD alone.** AMD now gets a copy of each finished view before the HUD goes
  on, so its motion estimate and made-up frames see the world only and the HUD is laid over them as drawn (no
  ghosting at the gun or HUD edges). The UI pass stops for the copy and goes on over the image, using the "load"
  UI pass that's now always made.

- **Fix: Vulkan screenshots read the image before it's presented.** They were read after present, when the image
  belongs to the display (a validation error on every screenshot); frame generation already did it this way.

- **Fix: Vulkan validation error from the damage and pickup flash.** It was queued for the world pass but drawn
  after the pass ended, inside the HUD pass with a pipeline made for the world pass. It's now drawn before the world
  pass ends, and a batch of coloured quads never spans two passes.

### 2026-12-03

- **Loose items' touch box is no bigger than the model** (or the stock item box): the extra 12 units each way are
  gone, so you pick an item up when you reach it, not from beside it.
- **AMD FSR 2 upscaling on Vulkan.** Options → video → upscaling → upscaler → AMD FSR 2 (`r_upscaler 2`). The world
  is drawn at the render scale with a tiny camera shift each frame, and FSR 2 rebuilds the full picture from this
  frame and the ones before: at half scale it keeps far more detail than FSR 1, close to full resolution. At render
  scale 1 it works as a strong anti-aliasing. It takes TAA's and SMAA's place while on (both greyed in the menu),
  works with MSAA, and the sharpening slider still applies. GL3 keeps FSR 1. AMD's FidelityFX FSR 2.2.1 (MIT) is
  built in; its shaders were made once with AMD's shader tool under Wine (`tools/gen_fsr2_shaders.sh`). The Vulkan
  device now also turns on 16-bit shader math where the GPU has it, for FSR 2's faster shaders. Cel outlines are
  left out while FSR 2 upscales from below full scale (for now).

- **Vulkan can draw more than one view a frame.** A view can now go into an image of its own instead of the
  screen, at any size, and the image can then be drawn as a picture (`*view1` to `*view8`). It's the base for
  mirrors, security cameras, planar water reflections and, in M4, each light's shadow view. `r_viewtarget_test 1`
  shows it: a second camera behind and above you, in the top right corner. The gun in your hands isn't drawn in
  these views. GL3 and the software renderer skip them for now.

- **The Vulkan world is drawn in 16-bit float colour.** The world's image now holds light past full white
  (`r_hdr 1`, the default; `0` and a `vid_restart` go back to 8-bit). Nothing looks different yet: it's the
  base bloom, tonemapping and the M4 lighting build on, done now so TAA and the effects after it don't have to
  be redone. The world no longer goes straight into the screen image (`vk_directrender`) while it's on.

- **TAA and motion vectors work with MSAA on Vulkan.** With multisampling, a quick pass copies each pixel's
  first depth sample into a plain depth image, which the motion vectors and TAA read (ambient occlusion will
  too). TAA was greyed out in the video menu whenever MSAA was on; it isn't any more.

- **The plan after M3, in detail.** The roadmap, site, wiki and README now spell out M4 and M4.5: materials with
  normal, specular, parallax and glow maps (in the existing `defs/*.materials` files, `_n`/`_s`/`_h`/`_g`
  textures picked up by themselves), soft shadows (PCSS on Ultra), HDR with AgX or ACES, bloom, ambient
  occlusion, water reflection and refraction, motion blur, decals that stay, and a PS1 render mode; IQM ragdolls
  join M5. Ray tracing is dropped, even as an option: all lighting stays raster, so it runs on any Vulkan 1.2
  card. Depth of field and screen-space GI aren't planned; volumetric fog and GPU particles come after M5.

- **Player models on re-release game libraries draw again.** A re-release game's "this client's model" number
  (255) went out as an ordinary model slot, so the stand-in the camera leaves where you stood at a unit's end
  (Quake 64's end scenes), other players in co-op and their bodies drew as the missing-model diamond. The server
  now turns it into the engine's own player-model number.

### 2026-12-02

- **Items are rigid bodies too.** With `g_physics`, weapons, ammo, health, armour, powerups and keys tumble out
  when dropped and lie on their widest face, and map-placed ones (single player and co-op) settle where they were
  put; blasts throw them like gibs and barrels. Bullets, pellets and rails now shove the loose items they pass
  through (items are triggers, so shots used to go straight through them). Their touch box follows the model as
  it lies, so walking onto any part of an item still picks it up. Left stock: deathmatch's map items (they respawn
  at their spot), team items, `no_touch` items, items resting on a mover, and CTF flags and techs. New
  `g_physics_items` (default 1) turns it off.

### 2026-12-01

- **Motion vectors and TAA: review fixes.** A model's remembered pose only counts when the motion pass ran the frame
  right before (after a map change or a pause in it, the old one could be used: wrong motion, or, for a skinned model
  in a reused slot, frames past its end). A left-handed gun takes its mirrored camera shift out, and a new gun model
  or a restart shows no motion. TAA reads its history only inside the world view and starts over when the view's
  size changes (view size, render scale). Entity numbers past 8191 get no motion id. The video menu greys TAA on a
  GPU that can't run it (`r_taa_available`, set by the Vulkan renderer).
- **Vulkan: the depth buffers are synchronized between frames.** The render passes' dependencies only covered
  colour, so a frame's depth clear could race the depth reads and writes of the frame before (cel outlines, motion
  vectors and TAA read it), and its last layout change could race its own writes. The validation layer's
  synchronization check went from 37 reports in a short run to 1 (the screenshot code reading a swapchain image
  after it was shown, left for later).
- **TAA, temporal anti-aliasing** (M3.5, Vulkan; Video, Quality page, or `r_taa 1`). The camera shifts by a
  different sub-pixel amount every frame and each new frame is blended into the ones before, found again through the
  motion vectors: edges and the shimmer of fine textures smooth out, a little softer than without. Moving things
  bring their own motion (the nearest one around each pixel), the old frames are read with a sharp filter and kept
  inside this frame's colours (no ghosts), and bright pixels don't flicker. Off by default (the default look stays
  crisp), needs MSAA off, and SMAA rests while it's on; no measurable cost on the stress map. The motion vectors
  leave the shift out, and now run right after the world, before the warp pass.
- **Motion vectors, step 2: models, doors and lifts** (M3.5, Vulkan). Every solid model is drawn into the motion
  vectors placed both where it is and where it was the frame before, pose included (MD2, MD5 and IQM, from the
  model data already on the GPU), so a running soldier or a swinging arm shows its own motion. The view weapon
  moves with the camera and shows only its sway. Doors, lifts and rotating brush models that moved are drawn the
  same way. The client gives each drawn model an id that stays the same from frame to frame (`entity_t.motion_id`,
  renderer API 22). About 1% on the stress map (721 against 728 fps, 300 soldiers fighting and 500 rotators).
- **Motion vectors, step 1: the camera** (M3.5, Vulkan). A new pass after the world works out, for every pixel,
  how far it moved on screen since the last frame, from its depth and the previous frame's camera: what TAA and
  FSR 2 will read. Moving models and doors come next. Off until those use it; `r_motionvectors 1` makes them,
  `2` shows them as colours (grey still, red and green moving). Not with MSAA (TAA and FSR 2 replace it).
- **`setenv` no longer reads the environment back, and not over rcon** (a CodeQL finding). `setenv NAME` used to
  print the variable, and console output can go to a remote rcon client, so a server's environment could be read
  over the network; now it only sets one (`setenv NAME VALUE`), and refuses while output goes to rcon. It also kept
  a pointer to a stack buffer in the environment (`putenv`); `setenv`/`_putenv_s` copy the value.
- **README refreshed for M3.** "Where it stands" is a short table with links (the long M2 and M3 lists live on the
  site and in CHANGES); "A look around" has M3 pictures (Vulkan with q2arpg, the stress map, effect shaders, key
  binding tabs); the graphics table has `vid_fullscreen`, `r_threaded` and `r_framestats`; the mods section points
  to `effects.txt` and the mod key bindings tab.
- **`yq2.cfg` is now `op2.cfg`, `yq2_levelsel.lst` is `op2_levelsel.lst`.** The defaults file the builds ship (run
  right after `default.cfg`, and by "reset to defaults") and the level select list take OpenTech2's name. A game
  folder with only the old names still gets them read.
- **Screenshots moved to the wiki.** The 125 test and A/B shots no page linked moved from `docs/screenshots/` to
  the wiki's `images/`, each on the page it belongs to; 16 that the wiki already had were removed. `docs/screenshots/`
  keeps the shots the README, site and wiki link.
- **Old files out of the repo:** the Quake II icon and its header (the OpenTech2 icon replaced them), Yamagi's
  `quake2.exe` wrapper, the entity.dat generator, the Dockerfile and uncrustify config, `quake2-start.sh`, the stale
  `shaders.bat` (`shaders.sh` builds every shader) and three site pictures no page shows. Also upstream's `.agents/`
  folder (Yamagi's instructions for AI tools; OpenTech2 takes no upstream merges, so there's nothing to keep it clean
  for); `README.yamagi.md` links to it on Yamagi's repository instead. And upstream's manual in `doc/` (the wiki
  replaced it; the CI packages now carry our CHANGES and mod docs in `misc/docs` instead, as the releases do), the
  CD ripper script, the savegame table generators `fngen` and `mmgen`, and the Coverity workflow (no scan token).
  `OpenTech2 -h` points to the wiki's Console Variables page.
- **32-bit Windows builds again.** The frame pacer's high-resolution timer (`CreateWaitableTimerExW`) is looked up at
  run time: 32-bit MinGW's headers don't declare it. Windows without it falls back to the plain timer, as before.
- **CI builds again (Linux, Windows MSVC, MinGW, macOS).** The Makefile (what CI and the Windows downloads build
  with) was missing the shared frontend and the GPU model files, and today's thread fixes used GCC's atomic
  builtins, which MSVC lacks; small atomic helpers in `shared.h` now cover both. Downloads built with CMake were fine.

## M3 (`m3`, 2026-11-30 to 2026-12-01)

### 2026-12-01

- **Mods define their own effect shaders in `effects.txt`.** Effect numbers 32 to 255 are a mod's: a line each
  gives one a name, a built-in look (frozen, burning, shock, dissolve, hologram, ghost, glow, shield, shield break,
  paint), its colour, and how it's tuned: speed, pattern size, rim glow and how see-through it is. The game sends the
  number in the `fx` net field as for a built-in look. Vulkan and OpenGL 3; the built-in looks draw exactly as before.
  See mods/EFFECTS.md. Renderer API 21 (`entity_t.fx_shape`); game libraries built for the fx extension are unchanged.
- **Docs: M3's numbers.** README, the site and the roadmap show M3's tasks and checks done: the threaded renderer,
  frame times against M0, the stress map over the milestones (new screenshot `m3_stress_fight.png`), the key binding
  tabs and the High default.
- **OpenGL 3: skeletal models no longer stall the driver.** Each MD5/IQM model wrote its bones into the uniform
  buffer the model before was still being drawn from, so the driver waited on the GPU once per model; each model now
  gets a fresh buffer store. The re-release demos on OpenGL 3 went from 0.65-0.90 ms a frame to 0.46-0.52 ms (p99
  1.6-1.75 ms to about 0.8 ms), now faster than M0 there too. Pictures unchanged.
- **Two data races fixed, found by a thread sanitizer run (M3).** The view weapon's light level (`r_lightlevel`,
  sent to the server for the muzzle flash) was written on the render thread while the client read it; both now use
  atomic stores and loads. The renderers' thread pool marked itself busy with SDL's atomics, which a sanitizer can't
  see; it now uses the compiler's (same ordering), so the main thread's frontend and the render thread sharing the
  pool show clean. The sanitizer runs (demos, menus, video restarts, threading switched off and on, a live fight;
  Vulkan and OpenGL 3) report nothing else in the engine: what's left is inside libxcb and the GPU drivers.
- **Menu text at 1080p (and some other sizes) is back.** The TrueType font's glyph pages of 512x512 or smaller
  went into the shared picture atlas, where their glyph positions were wrong, so text at those sizes drew nothing:
  at 1920x1080 the video menu's rows were blank, and a long page shrunk to fit at 2560x1440 lost its text. Glyph
  pages (`pics/ttf_*`) now always get their own texture, on Vulkan and OpenGL 3.
- **Mods can add their own key bindings tab.** The key bindings pages show a fifth tab, **game**, when a mod ships
  `menus/keys_game.menu` (see mods/MENUS.md); left out otherwise. A tab whose page file isn't there is now left out
  of any page's top bar, and a choice's `"options" "$tabs"` lists the page's tabs (the classic look's "page" row).
- **The frontend runs on the main thread (M3 step 5).** What a 3D view draws (the world's visible surfaces, the
  entities in view) is now worked out on the main thread as the client hands the view over, while the render thread
  draws the frame before: the Doom 3 BFG split. The frontend keeps its own culling state and writes into a ring of
  view slots; the frame's command list carries the slot's number and the backend draws from it. Entity culling runs
  as jobs on every core. Pictures are unchanged. `r_framestats 1` prints where a frame's time goes every 2 seconds
  (scene copy, frontend, drawing; the render thread's play and present time, the main thread's wait). `r_showtris`
  now shows the view's drawn surfaces instead of scanning the whole map.
- **A new install starts on the High preset.** The video menu showed "custom" on a fresh config because the
  defaults matched no preset. Now MSAA defaults to 4x (`r_msaa_samples 4`, was 0), GL3's texture filter to
  trilinear (`gl_texturemode GL_LINEAR_MIPMAP_LINEAR`), and the High preset uses 16x anisotropic filtering (was 8x),
  the default since earlier today. Existing configs keep their values; pick High once to match.
- **Borderless by default, and the menu pointer follows the desktop cursor.** New installs start borderless
  (`vid_fullscreen 2`); the Fullscreen choices now read windowed / exclusive / borderless. In a window the menu
  pointer sits under the desktop cursor (it used to drift away from it) and the desktop cursor hides over the game.
- **Software renderer: no crash from text past the screen's edge.** A bitmap character past the left or right edge
  wrote beyond the screen buffer (rows aren't clipped); such characters are now skipped. Small windows showed it once
  their text moved to the bitmap font.
- **The key bindings page has the re-release's binds,** in four tabs (Player, Weapon, Inventory, Multiplayer; TAB or
  1-4 switch them, and the classic look has a "page" row; one long page was shrunk until it couldn't be read). New: the
  weapon wheel (`+wheel`), the inventory wheel (`+wheel2`), run / walk, one key per weapon slot (pressing again
  cycles the slot's weapons, as the re-release does), chat, team chat, the scoreboard, and the gestures with point / ping.
  While a bind waits for its key, TAB and 1-9 go to the bind, not the tabs.
- **720p is the smallest listed resolution; small windows use the bitmap font.** The TrueType font turned to mush
  at 640x480, so the video menu now lists 1280x720 and up (Auto and Custom stay). A window under 720 lines tall
  (a custom size, an old config) draws menus and the console with Quake's bitmap font, readable at any size.
- **Vulkan tells the video menu its MSAA limit.** It now sets `vid_msaa_max` from the GPU's sample counts, as GL3
  does, so the menu's multisampling list and the preset match the hardware (Vulkan showed "custom" without it).
- **Vulkan is the default renderer.** New installs start on Vulkan (`vid_renderer vk`, was `gl3`); if it can't
  start, OpenGL 3 and then the software renderer are tried, as before.
- **New installs start sharper and at the desktop's size.** `r_anisotropic` now defaults to 16 (was 4): floors and
  walls seen at an angle stay sharp further out, for almost no cost. `r_mode` defaults to -2, a window the size of the
  desktop, instead of a fixed small mode (the defaults also disagreed: 11 in the renderers, 4 in the client).
  Existing configs keep their saved values.
- **M3: the renderer draws on its own thread.** The game and the client build the next frame while a render
  thread draws and shows the one before (the Doom 3 BFG split; one frame of extra latency). Two command lists take
  turns: the client writes one, the thread plays the other. At each sync point the client waits for the thread to
  finish, and OpenGL 3's context moves to whichever thread draws. Whatever the renderer asks of the engine from the
  thread (files, memory, cvars, commands, screenshots) runs on the main thread, its prints are passed on, and an
  error in it ends the frame and is raised on the main thread. Changing a cvar the renderer reads, and running a
  renderer command, wait for the thread first. The new `r_threaded` cvar (default 1) turns it off; the software
  renderer, and Vulkan with AMD Anti-Lag 2 on, always draw on the main thread; `vk_antilag` now defaults
  to 0 (off), so Vulkan is threaded by default too, and the menu says what turning it on costs. OpenGL 3
  screenshots read the screen where the frame is drawn and write the file on the main thread. Every test shot is
  identical threaded and not; demo1's timedemo runs 8 to 18% faster. Renderer API 19.
- **Fix: flares no longer get a black square around them with cel shading.** Light flares (the PSX maps have
  dozens, the N64 and mission pack maps some) wrote to the depth buffer as whole squares, so cel shading's outline,
  which draws where depth jumps, traced the square's edges on Vulkan. Flares only add light, so they no longer
  write depth, on Vulkan and OpenGL 3.
- **M3: the client only reaches the renderer directly at known sync points.** Map registration, picture and
  model loading, editor textures and renderer restarts each pass one gate first, where the coming render thread
  will be waited for; nothing else calls the renderer outside the command list. Text widths no longer go
  through the renderer's font pages (which could make textures while the client asked): they are read from the
  font files in the face the client draws in, so they are safe to ask at any time. Picture sizes are kept by the
  client after the first question, until the next map or renderer restart. A frame of play, the menus and the
  editor now need no sync at all; the new `r_syncdebug` cvar (1: frames that synced, 2: every sync and its
  caller) shows any that do. Renderer API 18.
- **M3: everything the client draws goes through one command list.** The frame's start, the 3D view, the end
  of the world pass, the palette, the font and every 2D draw (the console, the HUD, the menus, cinematic frames,
  the editor's interface) are now written to a list with their own copies of the names, text, pixels and
  triangles they use, and the list is played to the renderer in order when the frame ends. The client no longer
  draws behind the renderer's back, and the list is what the coming render thread will take each frame.
  Questions such as picture sizes and text widths, and texture uploads, still go straight to the renderer.
  Vulkan screenshots are now taken at the end of the frame, after it is shown, as OpenGL 3's already were.
- **M3: a shared frontend works out what each frame draws.** Once a frame, after the view is set up, one piece of
  shared code walks the world and lists its visible surfaces (opaque, translucent, sky, in the walk's order) and the
  entities that are drawn (scale fixed, models out of view culled, solid and translucent apart). Vulkan and OpenGL 3
  used to do this each their own way; both now draw from that list. Nothing looks different: two demos on both
  data sets and both renderers match the old builds to the pixel. It's the list the render thread will take later.
- **Fixes from the second M3 code review.** Vulkan with `r_flashblend 1` lit walls twice (the glow blob and the
  shader); the shader now leaves them to the blob. Navigation tiles built in parallel could print Recast errors at
  the same moment; they take turns now. A beam or shadow light in no visible cluster (a light inside a ceiling
  fixture) was never sent; the cluster at its origin decides now, and inside solid it's sent. Configs from
  m3-preview-1 kept `cl_update_previews 1` (its old default) so a full release would still report previews; it's
  set back to "follow the build" once. World text for one player stays out of server demos. OpenGL 3 forgot to
  clear its bind cache when it freed the static world. Vulkan waits for the GPU once, not once per model, when a map
  change frees hundreds of models. The Vulkan device check is restructured instead of hiding a cppcheck finding.
- **Site, README and wiki: GPU models and lights.** The speed sections, `r_gpumodels`, the formatting and the faster
  hook; a CPU-vs-GPU comparison shot. `tools/code_stats.py` leaves out changes to spacing alone, so the tree-wide
  formatting doesn't count as new code.
- **All our C and C++ code is in one style.** The whole tree (Yamagi's code and ours, not the bundled libraries)
  went through `.clang-format` once: mostly the indent of wrapped lines and spacing in macros, about 5% of lines.
  No code changed; both renderers draw the same frames to the pixel. `git blame` skips this commit through
  `.git-blame-ignore-revs`. What the pre-commit hook never formats stays as it was: the re-release game code (kept
  close to id's), the shader-source files and a generated table.
- **The pre-commit cppcheck takes seconds, not minutes.** It ran cppcheck's exhaustive level, which spent 5 minutes
  each on `vid.c` and `sv_entities.c`; the hook now uses the normal level (all our sources in about 7 s instead of
  5.5 minutes) and CI keeps the exhaustive one. Two pointer-to-const fixes in the software renderer and one
  explained suppression (a false positive about the Vulkan device check) came with it.
- **Dynamic lights keep the world on the GPU (OpenGL 3 too).** As on Vulkan: the lightmap shader works out which
  lights reach a surface (in front of it, within the light's reach of its plane, as the CPU marked them), so a
  surface lit by a rocket or a muzzle flash stays in the static world buffer instead of going back to the per-frame
  path. Brush models (doors, lifts) no longer catch light from behind.
- **Dynamic lights keep the world on the GPU (Vulkan).** The shader already lit surfaces per pixel, but a surface a
  light reached (a rocket, a muzzle flash, a glowing powerup) left the static world buffer and had its vertices
  copied every frame to carry the light's flag. The shader now works out itself which lights reach a surface (in
  front of it, within the light's reach of its plane, as the CPU marked them), so lit surfaces stay in the static
  buffer. Same picture (within rounding, checked with hyperblaster fire lighting ~180,000 pixels), and firing no
  longer costs measurable CPU.
- **Flickering lights cost far less on Vulkan.** A surface lit by an animated light style (flicker, pulse, strobe)
  had its lightmap rebuilt and uploaded every frame, though light styles change only 10 times a second. Now it's
  rebuilt only when one of its styles has changed; the picture is the same frame for frame. In q2arpg's opening
  room the CPU's work per frame fell by more than a third (light map building was the top item, 13% of the frame;
  now it no longer shows). Dynamic lights were already drawn per pixel by the shader.
- **Models animate on the GPU (Vulkan and OpenGL 3).** Each model's frames, and the skinning weights of MD5 and IQM
  models, go to the GPU once, the first time the model is drawn (OpenGL 3 keeps them in texture buffers); the vertex
  shader blends the frames or skins the vertex there. Each frame the CPU now only sends a small block per model, plus
  the joints' matrices for a skinned one, instead of blending, skinning, lighting and uploading every vertex itself.
  Pictures match the old path pixel for pixel on both renderers (classic MD2 frames, skinned re-release models, IQM
  animation layers, powerup shells). In a q2arpg crowd the CPU's work per frame fell by about a third on Vulkan and a
  quarter on OpenGL 3; model drawing went from about 9% of the frame to under 1%. `r_gpumodels 0` goes back to the CPU
  path; on Vulkan, models that cast stencil shadows (`r_shadows`) keep it.
- **Moving beams are drawn.** A beam whose start moves (q2arpg's sliding tracer, moving lasers) vanished: the
  server sized it at its start only, so once the start slid into a wall it was in no area and stopped being sent.
  Beams are now linked over their whole line and sent when any part of it can be heard. Our own game also stopped
  copying a beam's start over its far end every frame (the re-release game already left beams alone).

- **rr-hud check: explosion effects off.** base1's opening explosions, now bright toon fireballs, could land in
  the kill feed's corner and count as text.

- **Windows CI downloads its build tools reliably.** `makebuildenv.sh` fails on HTTP errors, retries, checks
  each archive arrived whole and stops if one won't unpack: a truncated SDL3 download broke the 32-bit build twice
  (it went on and died later on missing headers, showing the README badge as failing).

- **Site and README: the speed work.**

- **Navigation builds on every core.** A map's first visit builds its monster navigation tile by tile; the tiles
  now build in parallel and join the mesh in the same order, so the mesh and its cache file are the same.
  mgu2m1: 4.2 s to 0.6 s.

- **Debug lines cost nothing when there are none:** drawing scanned all 8,192 slots twice a frame.

- **Maps load faster: 91% fewer file lookups.** Loading mgu2m1 tried and failed to open 358,135 files: the
  client checked every surface's texture for a download (about 40,000 surfaces naming 167 textures), even with the
  server in the same process, and the map loader read each surface's `.mat` file the same way, each lookup
  searching every game folder first. Now a local game skips the download check, a remote one checks each texture
  once, and each texture's material file is read once: 32,219 failed lookups, start to loaded and quit in 2.8 s
  instead of 3.5 s.

- **Renderer work on all cores without new threads every frame.** Skinned models (the re-release's MD5
  monsters), particles and image smoothing were split across new threads made and joined on every call, costing
  about as much as the work. A pool of workers is made once per renderer and kept; the calling thread does a share
  too. q2arpg on base1 with 150 guns and six monsters in view: `timerefresh` went from about 320 to 580 fps
  (Vulkan, 1080p). The per-call debug line that filled the log with `developer 1` is gone.

- **The frame pacer spins far less.** With a frame cap it slept until 2 ms before each frame and spun the rest;
  it now learns how much its naps overshoot and spins only that much (a few hundred microseconds on Linux).
  Same frame timing, about half the CPU: a 144 fps cap went from 10.8 to 5.7 CPU seconds over a 19 s run, 60 fps
  from 4.8 to 3.2. On Windows it naps on one high-resolution timer (Windows 10 1803 and newer) instead of making
  a new timer for every nap.
- **Cvar lookups by name use a hash table** (they walked all ~400 cvars; the effects library and physics look
  some up every frame).

- **The test suite no longer asks GitHub for updates** (`OPTECH2_NO_UPDATE_CHECK`, set by `run_all.py` and the
  q2arpg check): its dozens of game starts ran into GitHub's request limit.

- **Cel shading works with multisampling on Vulkan.** Its outlines read the world depth, which MSAA makes
  multisampled; they switched themselves off then, so with MSAA on (the High and Ultra presets) turning cel shading
  on seemed to do nothing. The outline pass now reads the first sample of a multisampled depth.
- **Fixes from a code review of M3 preview 1:** OpenGL 3 particles keep their size at any render scale; Vulkan's
  mailbox vsync falls back to plain vsync (never tearing) where the driver lacks it, and the automatic frame cap
  follows the vsync mode actually picked; a model's effect shader carries over to its linked models (a player's
  weapon) with its see-through and through-walls looks; disabled menu rows only let you move past them;
  `g_fx_test ""` clears the test effects, corpses included; OpenGL 3 draws the view full size and in place if
  its post-process buffer can't be made; `vid_maxfps` between 0 and 1 rounds up to 1 (below 0: automatic);
  `cl_update_previews` follows the build unless you choose (-1, "as this build"), and release tags compare as whole
  numbers (m3.10 after m3.9); damage numbers and coloured explosions are judged from the player's eye, are kept in
  server-recorded demos, and the explosion call accepts only explosion types.

- **Site: the download section names M3 preview 1.**

- **Update check (Linux and Windows).** A few seconds after start, one request asks GitHub for OpenTech2's
  releases (nothing else is sent; the user agent is just "OpenTech2"). When a newer release is out, the console
  says so and the main menu shows "Update available", which opens its page (`update_open`). It never blocks;
  the test suite turns it off (`OPTECH2_NO_UPDATE_CHECK`). `cl_update_check` turns it off and `cl_update_previews` picks
  whether previews count (on in preview builds); both are in Options, game and HUD. Releases are ordered
  m2-preview-7 < m2 < m3-preview-1 < m3, so an older full release never shows as an update.

- **M3 threading design settled: the Doom 3 BFG split plus jobs.** Game, client and frontend on the main
  thread with the frontend's heavy work as jobs on every core, the backend on its own render thread. The site's
  "How it works" page and the roadmap say so.

- **Site: "How it works" page,** a flow chart from a game tick to the display (game thread, client, M3's
  frontend and backend threads) beside how Quake II did it; M3 progress with effect shaders, explosions, damage
  numbers and monster bars, and their screenshots; roadmap at 14 of 19.
- **M3: OpenGL 3 keeps the world on the GPU, like Vulkan.** The world and its brush models go into one static
  buffer at map load (mgu2m1: 320,230 vertices, 17 MB); a frame sends only 32-bit indices into it, and surfaces a
  dynamic light reaches this frame keep the per-frame path with their exact light bits. OpenGL 3 already batched
  well, so the gain is smaller than Vulkan's (mgu2m1 outdoors: about 2,190 to 2,370 fps in `timerefresh`), but both
  renderers now share the design the threaded frontend builds on.

- **Coloured explosions: server extension 7 `Explosion(origin, type, color, scale)`.** A game sets off an
  explosion of a temp entity type (its sound and model) in a colour and size: the fireball's bands, streaks and
  light follow the colour (q2arpg's element blasts: shock blue, corrosive green, cryo ice). Sent as `svc_explosion`
  to clients on our protocol; others get the plain temp entity. Games built for extension 5 and 6 still connect.

- **New explosions (`cl_explosion_fx`, on by default).** Rockets, grenades and barrels go off as a toon
  fireball (effect shader 11 on the explosion model: white-hot where it faces you, through yellow and orange to
  smoke, cooling and breaking apart), with bright streaks shooting out, dark debris and hot sparks, and a hard
  flash. `cl_explosion_fx 0` keeps Quake's (the classic look). Our game's effects library hands explosions to the
  engine while it's on.

- **Paint effect shader (fx 10).** Recolours a model to the game's colour by brightness, keeping the texture's
  detail, with a pulsing rim (q2arpg's red and white loot chests; team colours). `g_fx_test 10` to try it.

- **q2arpg check runs with `developer 1`.** q2arpg's cheat commands now need it as well as cheats.

- **Shield effect shaders (fx 8 shield, 9 shield break).** A bubble floating just off the body: a cage of
  glowing hex edges, solid toward its outline, with a light sweeping up (the amount sets its strength: a hit's
  flash, a faint recharge shimmer); the break pops it apart cell by cell. The body itself stays plain (the bubble
  is drawn as a shell, pushed out along the model's normals). Vulkan and GL3; `g_fx_test 8` or `g_fx_test 9,0.6` to try them.

- **Glow effect shader (fx 7).** A soft pulsing rim glow and tint in the game's colour (q2arpg: floor loot by
  rarity, screenshot `m3_q2arpg_loot_pile_glow.png`). Bit 16 of `fx` also draws a faint glowing copy over walls, for modders. `g_fx_test 7,1,1` to try it.

- **Effects extension 13: WorldVisible.** A game library's client code can ask whether any map geometry lies
  between two points (q2arpg shows a monster's bars only when it can be seen). Re-release game libraries can now
  offer the effects extension too and read other entities' net fields (q2arpg's Borderlands-style monster bars).

- **World text: damage numbers and other floating text (M3).** A game library sends text that floats at a point
  in the world with the server extension's `WorldText` (version 6): to one player or everyone who can see the
  spot, by a style name. Clients on our protocol (`svc_worldtext`) draw it outlined over the view, under the HUD:
  it pops in, rises, shrinks away, grows when near, and hides behind walls if its style says so. Any number at
  once (64), each at its own spot. Styles are built in (`damage`, `damage_crit`, `damage_fire`, `damage_shock`,
  `damage_corrosive`, `damage_cryo`, `damage_explosive`, `damage_shield`, `pickup`, `status`, `default`); a game
  or mod adds or changes them in `worldtext.txt` (colour, size, rise, life, pop, walls, spread). The server
  extension now also accepts games built for an older version (they get the table with their own version), so
  q2arpg 0.9.13 keeps its physics.

- **Net fields from re-release game libraries.** A re-release game library (q2arpg) can now send net fields
  too: the server reads them from the game's own entities (they used to be read from our copies of them, so
  re-release libraries were left out). q2arpg sends its monsters' effect shaders and bars this way.

- **Effect shaders on models (M3).** A game puts an effect on any entity's model with two net fields: `fx`
  (bits 0-7 the effect: 1 frozen, 2 burning, 3 shock, 4 dissolve, 5 hologram, 6 ghost; bits 8-15 the amount,
  0-255) and `fx_color` (`0xRRGGBB`; 0 is the effect's own colour). Frozen turns it to ice with frosted edges and
  glints, burning chars it with flame bands crawling up, shock runs flickering arcs over it, dissolve eats it away
  as the amount rises with a glowing edge, hologram and ghost draw it see-through, in one colour with scanlines or
  pale with a glowing rim. On Vulkan and OpenGL 3, from one shader file (`stuff/shaders/model_fx.glsl`; OpenGL 3
  embeds it with `gen_gl3_modelfx.py`). Our game sends both fields; `g_fx_test 1` (or `g_fx_test 4,0.5`: effect,
  amount) puts an effect on every live monster to try them. Renderer API 17 (entity_t's `fx`, `fx_amount`,
  `fx_color`); the effects extension goes to version 12 (the same fields in `optech2_entity_t`).

### 2026-11-30

- **Menu readout:** the bottom bar's frame rate shows "--" until it has a number, instead of 0 when a menu
  has just opened.

- **The site follows M3.** The front page is about M3's progress (a new hero shot from q2arpg, the features
  so far with fresh pictures, what's next), and all the M0 to M2 news moved to `docs/news.html`. The roadmap has
  M3 at 10 of 18 (with the q2arpg tasks) and the new M4.5, modder visuals.

- **Cel shading: hand-drawn line work.** Lines are found by how the slope of 1/distance turns: a flat surface
  keeps its slope from any angle, so a corner now gets its line however it's seen (before, the same corner had a
  line from some angles and none from others). Each part has its own setting, all on Vulkan and OpenGL 3:
  `r_cel_outline` the silhouettes' width (0: none), `r_cel_creases` the corner lines' width (1; 0: none; thinner
  than the outline looks inked), `r_cel_wobble` how far lines waver like a pen stroke (0: straight; the wobble's
  pattern turns with the view, so it stays on the world while you look around), `r_cel_ink` their colour (hex
  `2a1a10` or `r g b`; black by default). The video menu's quality page has them all (ink: black, dark brown,
  navy, dark green, sepia).

- **A new menu look (M3): "ops terminal".** The re-release menu look (every menu on the re-release data, or
  `ui_menustyle 1`) is redrawn in OpenTech2's colours with a sci-fi terminal feel: a top bar naming the page
  (`OT2 :: VIDEO`) with its tabs (`[1] DISPLAY` ... `[5] ADVANCED`: TAB, 1-9 or a click), navy panels with grey
  lines, the selected row lit and outlined with a `>` prompt and a blinking cursor, amber values (`[ ON ]` when
  selected), sliders as rows of blocks, headings as `// NAME`, an info box beside the rows with the help line
  and the setting's cvar, and a bottom bar with the keys and the renderer, resolution and frame rate. Menus use
  their own font, **Share Tech Mono** (SIL Open Font License, shipped in `baseq2/fonts/`; `r_ttffont_menu`),
  with Hack and Noto behind it for other scripts. Data pages take `tabs`, `tab_cvar` and `tab_lua`; the video
  pages use them, and keep their page row in the classic look only. Renderer API 16 adds `DrawSetFont`.

- **SMAA anti-aliasing (M3), and a crisp default look.** `r_smaa 1` (Options → video → quality → SMAA)
  smooths jagged edges on the finished image, on Vulkan and OpenGL 3: SMAA 1x at its High preset (Jorge Jimenez
  et al., MIT licence, in `stuff/shaders`). It runs after FSR's upscale, so it works at any render scale, and on
  Vulkan after the cel shading outlines, so those come out smooth too (on OpenGL 3 the outlines are drawn after
  it). It costs three quick full screen passes, much less than multisampling. New games start with SMAA on and
  4x anisotropic filtering, which is the medium preset; every preset but classic turns SMAA on. `r_smaa 2` and
  `3` show its edges and blending weights, for debugging. The screenshot check pins both off, so its references
  stay those of the plain renderer.

- **Docs for M3 so far:** README (what M3 has so far, a Graphics section with the new cvars), the site ("Coming in
  the next preview" with pictures, the roadmap at 8 of 16), the wiki.

- **A new video menu (M3).** Options → video has five pages, switched with left and right on a "page" row
  (the cursor stays there, so right again goes on): **display** (renderer, mode, fullscreen, ui scale, vertical
  sync, variable refresh, max fps, background fps, brightness, field of view), **quality** (texture filter,
  anisotropic filtering, multisampling, the renderer's colour settings, bloom, dynamic light, cel shading with
  its outline width and light steps), **upscaling** (render scale, AMD FSR 1 or nearest, sharpening),
  **performance** (AMD Anti-Lag 2, fps counter, performance overlay) and **advanced** (Vulkan's pixel size and
  colour boost). A **preset** row on every page sets low, medium, high, ultra or classic (the original look:
  square texture pixels, no smoothing, at today's speed) and shows custom otherwise. Changes that restart the
  video stay pending across the pages until apply. Every option has a help line; options that can't work now
  (the upscaler at full scale, the outline settings with cel shading off, Anti-Lag on OpenGL 3) are shown dimmed
  with the reason.
- **Menu pages: disabled items and `menu_cursor`.** Any item takes `disabled` (a condition) and
  `disabled_status` (why); `menu_cursor <n>` moves the top page's cursor (see `MENUS.md`).

- **Cel shading (Vulkan and OpenGL 3)**, for a comic book look (KMQuake2 has one; q2arpg's standalone game will
  use it). `r_celshading 1` draws dark outlines wherever the view's depth bends or jumps: model silhouettes,
  world corners and creases (a screen-space pass over the depth, so models and the world share one style, and it
  works with any model format and with render scale); `r_cel_outline` is the line width in pixels (1.5). Models
  are lit in `r_cel_bands` flat steps (3), keeping their light's colour. Vulkan keeps the world depth readable
  after its pass for this (outlines are off with multisampling for now); OpenGL 3's postprocess framebuffer
  holds its depth in a texture instead of a renderbuffer. A game can turn it on in its own config.

- **Render scale with AMD FSR 1 on OpenGL 3 too.** `r_renderscale`, `r_upscaler` and `r_sharpen` work as on
  Vulkan: the view is drawn into the postprocess framebuffer at the render scale, FSR 1's edge adaptive upscale
  fills a full size buffer, and its sharpening runs on the way to the screen with the screen blend. It needs
  OpenGL 3.3 (packing functions from an extension below 4.2); older drivers get the plain stretch. AMD's
  shader code is embedded by `stuff/shaders/gen_gl3_fsr.py` (`gl3/header/fsr1_glsl.h`). Underwater views keep
  their warp at full size.

- **Display options (M3), part one.**
  - **A frame pacer:** the main loop sleeps until shortly before the next frame is due instead of spinning, so a
    frame cap no longer keeps a CPU core at 100% (60 fps cap: 100% to about 20% of a core, same pacing).
  - **Vertical sync modes** (`r_vsync`): 0 off (no waiting, may tear; Vulkan now uses immediate mode, it took
    mailbox before), 1 on (the new default), 2 adaptive (tears only when a frame is late), 3 mailbox (Vulkan: no
    tearing, no cap; plain vsync on OpenGL 3).
  - **An automatic frame cap** (`vid_maxfps 0`, the new default): the refresh rate with vsync; with
    `vid_vrr 1` (a FreeSync or G-Sync display) a few frames under it, so every frame stays in its range.
    `vid_maxfps_background` (30) caps an unfocused window.
  - **AMD Anti-Lag 2 on Vulkan** (`vk_antilag`, on where the driver has `VK_AMD_anti_lag`, RADV and AMD's own
    on RDNA cards): the driver paces the CPU so input is read as late as possible; markers before input and
    before present (renderer API 15 `LatencyMarker`).
  - **Render scale with AMD FSR 1 on Vulkan:** `r_renderscale` (0.25 to 1) draws the 3D view smaller and
    upscales it with FSR 1's edge adaptive upscaler (`r_upscaler 1`, the default; 0: nearest, pixelated);
    `r_sharpen` (0 off to 1) adds FSR's contrast adaptive sharpening, at any scale. AMD's FidelityFX FSR 1
    shader code (MIT licence) is in `stuff/shaders` with its licence. OpenGL 3 follows.
  - The video menu has the vsync choice, "auto" max fps and a variable refresh toggle until its redesign.
  - The software renderer doesn't ask SDL for vsync on its dummy driver (headless tests), which faked a 60 Hz
    display and slowed them.

- **Test windows stay hidden.** Checks that need a real OpenGL or Vulkan window run inside a headless
  gamescope session when it is installed (`tests/hidden_display.py`): same rendering, nothing on the desktop.
  `OPTECH2_SHOW_WINDOWS=1` shows them. The screenshot references are taken that way now (800x600, whatever the
  desktop's scaling).

- **Vulkan looks as bright as OpenGL 3.** Its `vk_intensity` default goes from 2 to 1.5 (OpenGL 3's
  `gl3_intensity`): measured on eight views of mgu2m1, Vulkan was 35% brighter, now within 2%. Vulkan's reference
  screenshots are updated.

- **Vulkan: the whole world from the static buffer now, about 1000 fps on mgu2m1's `timerefresh`** (36 this
  morning; OpenGL 3: 681). A still surface was taken for a scrolling one (the scroll helper gives -64, a whole
  number of tiles, for still surfaces too), so only water and lava had used the static buffer; whether a surface
  scrolls now comes from its flags. The world's surfaces carry no dynamic lights in the buffer: a surface a
  light reaches this frame takes the per-frame path with that light's bit, so lights never shine through walls.

- **Vulkan: brush models drawn in batches (M3).** Doors, lifts, trains and walls were drawn one surface at a
  time (a vertex copy, a descriptor bind and a draw each); playing mgu2m1 the driver spent 64% of the game's
  CPU time on those. Their still surfaces are now sorted by texture and lightmap and drawn from the static world
  buffer, one bind and one draw per batch. Light styles still update them; scrolling surfaces keep the old path.

- **Vulkan: the world in one static GPU buffer (M3), 36 to 172 fps on mgu2m1.** Every world surface's vertices,
  water and lava included, go into GPU memory once when a map loads; each frame only sends the indices of what
  it draws, instead of copying every visible vertex (water is cut into many small pieces, megabytes a frame on
  Call of the Machine's maps). Dynamic lights no longer rewrite vertices: the shader drops lights out of reach,
  as for brush models. `timerefresh` at mgu2m1's start, 1080p: 36 fps before, 172 after (OpenGL 3: 681; the
  rest is driver overhead from many small draws, next). Scrolling surfaces keep the per-frame path.

- **Version 0.3.0-dev:** M3 work, after the M2 release (0.2.0).

- **A check that keeps graphics code in the renderers (M3).** The `api-boundary` check scans the engine's
  sources for OpenGL or Vulkan calls, types and headers outside the renderers and fails on any; today there
  are none, which the threaded renderer depends on.

- **The editor on Vulkan.** F8 opens the in-game editor on the Vulkan renderer too: its windows, boxes,
  gizmos and lines are drawn by a new Vulkan pipeline for tool UI (blended triangles with a colour per vertex,
  clipped per window), the same two calls the OpenGL 3 renderer has.

- **Two renderers: Vulkan and OpenGL 3 (M3).** The OpenGL 1.4, OpenGL 4.6, OpenGL ES 3 and OpenGL ES 1
  renderers are retired, so the threaded renderer work lands on two backends instead of five. A config that
  names one of them starts on OpenGL 3 instead, with a line in the console saying so. The video menu offers
  Vulkan and OpenGL 3; the software renderer is still built, out of the menu, for the automated tests and as
  the last fallback when neither starts. GL4 had nothing GL3 lacks (its settings were GL3's under another name).

- **Renderer: a self-contained scene (M3, step 1).** Each frame Vulkan and GL3 copy the scene they draw (the view,
  entities, lights, particles, light styles and visible areas) into their own memory first, so they never read the
  client's arrays while drawing: the groundwork for drawing on a thread of its own. Nothing looks different.

- **Roadmap: M3 under way** (3 of 15: the self-contained scene, the old renderers retired, the API boundary;
  the Vulkan world on the GPU, about 25 times faster on mgu2m1), on the `m3-renderer` branch.

- **The README shows the engine:** a gallery of the editor, box volumes, the TrenchBroom loop, physics, text in
  any language and achievements, for people who find the repository on GitHub.

- **M2 is a full release now** (marked Latest on GitHub, at the top of the releases page); the previews between
  milestones stay pre-releases. The README and site say so.

- **Why OpenTech2, in the README and on the roadmap.** Five reasons it stands out next to Unreal and Unity
  (instant iteration, "Change anything. Blink. It's there."; moddable by default; tiny and fast; the home of
  the boomer shooter; free and open), and M5 gains the work behind them: hot reload of everything, Steam
  Workshop from the editor, replays, test checks for modders, one-click game packaging.

## M2 (`m2`, 2026-11-30)

### 2026-11-30

- **Windows build: the TrenchBroom loop's code is in the Makefile** (the MinGW build failed to link without it;
  the M2 Windows downloads are built with this one-line fix on top of the tag).

- **The re-release's unit and episode achievements count.** Its maps name one on the map itself (base2 for
  unit 1, the last map of each unit, the expansions' finales); leaving the unit now earns it, as in the
  re-release. The achievements check covers it on the re-release data.

- **Options: the language line moved below the stock lines,** so on the re-release data the page keeps the
  stock layout (it sat above "customize controls" and pushed the rest down).

- **The renderer plan.** The roadmap, site and README now say where the renderers are going: Vulkan as the
  flagship with every modern option, OpenGL 3 for compatibility, the other renderers retiring in M3, which also
  brings frame pacing, FreeSync-aware caps, FSR 1 and a new video menu; then M3.5 (TAA, FSR 2/3, frame
  generation) and M4 (lighting, optional ray tracing, HDR).

- **Locked doors in monster navigation.** The navigation mesh is cut at every door, and a door locked for
  navigation takes its doorway out of monster paths, as the re-release does: a `func_door` that something else
  opens (it has a targetname) starts locked, and `info_nav_lock` toggles it. A locked door that's open doesn't
  block. Works for our game and re-release game libraries (their own lock flag). Navigation caches are built
  again once (format 11). New door-locks check.

- **Weapon wheel icons without ammo** are dimmed to 55% instead of 35%, and the one you're pointing at to
  80%, so dark icons like the HyperBlaster's stay readable (it nearly vanished under the selection frame).

- **Model beams in re-release games.** A beam entity with a model of its own (the re-release parasite's
  proboscis, Call of the Machine's shambler lightning) is drawn as that model laid end to end from start to end,
  as the re-release does, instead of a laser beam: the parasite's tongue reaches the player now instead of
  curling at its head. Laser beams (the world's model) look as before.

- **Code scanning.** Six effects lines did their math in double precision and stored it in floats; they use
  float math now, clearing the code scanner's "floating-point cast loses precision" alerts.

- **Editor: modder tools.** Pick more than one entity (Ctrl+click, Ctrl+A, Shift+click a run in the list),
  and the arrows, ring, Delete and Copy act on all of them. Moves snap to a grid you set (`[` and `]`, 1 to
  256 units), the arrow keys and Page Up/Down nudge one grid step, End drops the picked entities to the floor,
  F flies the camera to them, and Shift-dragging an arrow moves copies. Lines show what triggers what (yellow
  out of the picked ones, cyan into them, a Links checkbox for all); L then a click links the picked entities
  to another (a free `targetname` is made up), and P then a click places a new entity on the floor where you
  point. The Entities list finds by class, any value or `key=value`, and picks everything found. New console
  commands `editor_select_add`, `editor_picked`, `editor_nudge`, `editor_drop`, `editor_copy`, `editor_link`,
  `editor_grid`, `editor_focus` and `editor_camera`, and a new editor-tools check.

- **Box volumes.** A trigger with no brushes takes its shape from `mins` and `maxs` keys, a box around
  its origin, so triggers can be placed in the in-game editor with no compile. A trigger added in the editor
  gets a 64 unit box, and a picked box has a handle on each face to drag it bigger or smaller on the grid.
  Works for every trigger in the stock game, live, from the edits file, baked and exported. New box-volumes
  check.

- **Monster spawn zones.** `misc_spawn_zone`, a box volume placed in the editor with no compile, spawns
  monsters on the floor inside its box: a random pick from its `monsters` list (separated by `;`), at most `count` alive at once,
  one every `wait` seconds, up to a `total`, then it fires its `target` when they're all dead. Using it turns it
  on and off. In the stock FGD; new spawn-zone check.

- **Lua zones.** `trigger_lua`, a box volume (or brushes), sends Lua scripts `zone_enter` when a player
  goes in and `zone_leave` when they come out, die or leave, with the zone's name and the player. Using it
  turns it on and off. In the stock FGD; new lua-zone check.

- **TrenchBroom loop.** Save the level's `.map` in TrenchBroom and the game compiles it in the background with
  ericw-tools and loads it again, with you back where you stood. The game finds the `.map` in `maps/` or
  `mapsrc/` of a game folder, or `editor_source <path>` sets it once per map. Saving runs a fast compile; Full
  compile (or `editor_compile full`) runs vis and light at release quality. `editor_watch` and `editor_tools`
  cvars; new map-loop check.

- **Scalable Unicode text.** Text is drawn from TrueType fonts at the exact size it appears on screen, so it
  stays sharp at any HUD, console or menu scale, and every character a font has shows: accents, Greek,
  Cyrillic, and with the re-release's data Japanese and Korean too. A chain of fonts fills in characters:
  `r_ttffont` (Hack, shipped) first, then `r_ttffont_fallback` (the re-release's Noto Sans, Noto Sans JP
  and KR). Strings are UTF-8; bytes that aren't valid UTF-8 stay Quake's own glyphs, so green text and old
  mods look the same. Centred text (centerprints, menus, the weapon wheel, the re-release HUD) is measured by
  its real width. Every renderer (GL1, GL3, GL4, GLES3, Vulkan, software) shares the new code (renderer API
  14 adds DrawStringWidth).

- **Unicode in the console and commands.** Console and notify lines draw as text, so translated messages
  and UTF-8 from scripts or players show their real characters, and a character is never split over two
  lines. The command parser no longer treats bytes 128 and up as spaces, so `echo`, `say`, cvars and config
  files keep UTF-8 text whole, and the terminal and log files get it as written (Quake's green text still
  comes out as plain letters there).

- **Typing any language.** Text typed beyond ASCII (accents, Cyrillic, Greek, an input method's Japanese or
  Korean) goes into the console, the chat line and menu text fields as whole characters; the arrows,
  Backspace and Delete step over whole characters, and the cursor sits after the text it follows, measured.
  New `typetext <text>` (developer 1) types text from scripts, beside `presskey` for keys (for tests).

- **Language in the Options menu.** A **language** choice lists the translations the game data has
  (`localization/loc_<language>.txt`: English, French, German, Italian, Russian and Spanish on the re-release
  data), each in its own language, and switching changes the game's text and the menus' translated labels at
  once. The classic data has no translations, so the choice doesn't show there. New `menu.languages()` for
  menu scripts and `menu_language` command.

- **unicode-text check.** Typing and editing UTF-8 in the console and chat, the printed text, Japanese drawn
  through the fallback font on the re-release data, and the language switch.

- **Calmer physics.** Blasts throw gibs, debris and props less hard (4 units a second a point of damage, at most
  600 instead of 900; gibs from a rocket left at over 1000 units a second, now about 500), spin them half as much,
  and splash damage no longer pushes a body a second time on top of the blast. New `g_physics_push` (default 1)
  scales every push from shots and blasts.

- **Achievements.** Every game and mod can define achievements in `defs/<folder>.achievements` (id, name,
  description, hidden), and players earn them from a map's `target_achievement` (the re-release's thirteen end
  of unit and campaign ones now count), a Lua script's new `game.achievement(player, id)`, or a game library's
  `svc_achievement`. Earning one shows a popup at the top of the screen; an **Achievements** page (main menu in
  the re-release look, Options in the classic look) lists them, earned ones ticked with the date, hidden ones as
  ??? until earned. They're kept per game folder in `achievements.txt`. OpenTech2's own **Ragdoll Physics**
  goes to whoever knocks a physics prop or barrel 256 units with one explosion (bounces included). Commands `achievements`,
  `achievement_unlock` (cheats or developer) and `achievement_reset`; new achievements check; mods/ACHIEVEMENTS.md.

- **README rewritten.** The OpenTech2 banner at the top, what the engine is for, where each milestone
  stands and what comes next, an up-to-date summary of M2 (editor tools and box volumes included), and a
  short guide to the checks in place of the long list.

## M2 preview 7 (`m2-preview-7`, 2026-11-28 to 2026-11-29)

### 2026-11-29

- **Editor: live editing.** Changes in the editor happen in the running level as you make them:
  drag a monster and the real monster moves, change a key and the entity respawns with it, and adding,
  copying, deleting, undo and redo all show at once. A **Live** checkbox turns it off (only the boxes change;
  waiting changes go through when it's on again); the world's own keys still need a reload. It works on the
  host's machine, through a new game library extension, `optech2_edit` (find the entity a map entity
  spawned as, spawn or respawn one from its keys, remove one): our game has it, q2arpg is getting it. Map
  entities remember their place in the level's entity text (`map_index`). A removed monster leaves the
  level's kill count; one not meant for the current skill doesn't spawn. Typing waits until you leave
  the field; a respawn reuses the slot it frees (dragging can't run the level out of entities); doors and
  trains linked by "team" wait for a reload; quotes in values become apostrophes; after a reload or a
  loaded save with unsaved edits, the editor works out what the level holds and sends the rest. Saves
  keep each entity's map place. New check `live-edit`. Also: a `healthtarget` relay fires on the killing
  blow too.
- **Editor fixes (second review):** a lone door or lift can be live-edited (it counted as its own team);
  its touch trigger and other helpers go with it when it's moved or deleted; an entity that removes itself
  when it spawns (a light with no name) no longer uses up a slot each drag frame; removing a monster the
  level never counted (a friendly) leaves the kill count alone; the safe fall ends on any landing (it could
  keep a player silent to monsters); entities may have up to 1024 keys in a map with edits (64 before; a
  warning past that). `editor_bake` bakes from the entities the level loaded (a `.ent` override and the
  engine's map fixes included), only bakes an edits file in your game folder, and undoes the bake if it
  can't set that file aside. `tools/gen_fgd.py` reads entity notes with no colour (4 light classes were
  brush entities).
- **Windows builds:** the editor no longer uses `M_PI` (MinGW's C++ headers don't have it), and the
  engine's own targets are built as C++17 (Jolt's headers need it; MSVC defaulted to C++14).
- **The editor is experimental:** use it only on maps and game folders you have backed up, and report
  problems on GitHub (https://github.com/Rizilla-OG/OPtech2/issues).
- **Re-release map entities in the stock game.** Quake II PSX and Call of the Machine maps use
  re-release entities our game library didn't have; on Linux (where PSX only ships a Windows game
  library) and anywhere our game runs them, they were dropped. Now: `target_healthbar` (boss health
  bars at the top of the HUD, two at most, staying `delay` seconds after the boss dies; Jorg's moves over
  to the Makron), `trigger_health_relay` with a monster's `healthtarget` (fires once the monster is down
  to `speed` of its health), `trigger_coop_relay` (fires only when every co-op player is inside; AUTO_FIRE
  checks by itself), `trigger_safe_fall` (the next landing does no damage and makes no noise) and
  `info_nav_lock` (locks doors for navigation). New keys: `healthtarget`, `itemtarget` (a monster's
  dropped item fires it), `message2`, `alpha`, and `noise_start` / `noise_middle` / `noise_end` (replace a
  mover's sounds; "" or "0" silences one). All 20 PSX single player maps now load with no unknown
  classes. The stock FGD gains these classes and the re-release's rendering, shadow light and mover
  sound keys (464 classes). `tools/gen_save_fields.py` handles short arrays of entity pointers. New
  check `rr-entities`.
- **Editor: entity definitions (FGD files).** The editor reads every `fgd/<name>.fgd` in the game
  folders in play (the format TrenchBroom uses; a class in a higher folder replaces a lower one) and
  edits each key by its type: a searchable classname list, dropdowns for choices, spawnflags as named
  checkboxes, colour pickers, a list of the map's targetnames for `target` keys, number-only fields,
  hover help for every key, and "Add a key this class has". Boxes take the definitions' size and
  colour. The engine ships `fgd/optech2.fgd` for the stock game (459 classes), written by the new
  `tools/gen_fgd.py` from the game code's entity notes and spawn field tables; mods ship their own
  (q2arpg's re-release FGD works as is). The editor now opens and closes with **F8** (F10 is Quake's
  quit key); worldspawn can't be deleted. The stock FGD also lists the map compiler's keys (ericw-tools'
  sunlight, minimum light, dirt, bounce, phong, spotlight and falloff settings on the world, lights and
  brush entities), with help text. A choice whose value and label are the same shows once.
- **In-game editor (work in progress, GL3 and GL4 for now).** F8 or `editor` opens it over the
  game (Dear ImGui 1.93.1, bundled); single player pauses while it's open. Hold the right mouse
  button to look; WASD flies, Space up, C down, Shift fast. Every map entity gets a box coloured by
  kind (monsters, items, player starts, lights, triggers, brush entities, other), with Show
  checkboxes and a distance slider; click one, or pick it in the Entities list. The Entity window
  edits its keys (type in a value, x removes a key, add new ones), deletes or copies it, and places
  a new entity of any class ahead of the camera. The picked entity gets a gizmo: drag an arrow to
  move it along that axis (8 unit steps, Ctrl moves freely), the ring to turn it (15 degree steps).
  Undo and redo (Ctrl+Z, Ctrl+Y), Ctrl+S saves, Ctrl+D copies, Delete deletes. Console:
  `editor_select <n>`, `editor_set <key> <value>`, `editor_delete`, `editor_undo`, `editor_redo`,
  `editor_save`, `editor_reload`. Renderer API 13 adds `UITexture` and `DrawUITriangles`.
- **Map edit files (`maps/<map>.edits`).** The editor saves its changes to a map as a list of
  edits in the user's game folder (change, delete, add, in the map's own key/value format), not
  into the map; when the map loads, the server applies them to its entity list before the game
  spawns anything, so it works with every game library, re-release mods included. An edit finds
  its entity by number, or by class and origin if the map was rebuilt; one that matches nothing is
  skipped with a message. "Save and reload the level" saves and restarts the map to play it.
  `editor_bake` writes the changes into a copy of the map in the game folder (lighting and BSPX
  data copied unchanged); `editor_export` writes `maps/<map>.ent` (loaded in place of the map's
  entities), or with a `.map` path merges the changed keys into a copy of the map's source,
  `<name>_edited.map`. `editor_select` takes a classname too; new `editor_add <class> [x y z]`.
  `flushmap 1` now reads the map file again even if an older copy is still held. New check
  `map-edits`; mods/EDITOR.md documents the editor and the file.
- **Model lighting is sampled 16 units above the origin.** A model lying on its side (a physics
  item) can have its origin just under the floor, where the light lookup found nothing and the
  model turned pitch black; anything standing samples the same floor as before. The BSPX light
  grid now reads the point asked for too (it used the entity's origin).
- **Physics bodies can't slip through the world:** each frame a Quake trace goes from a body's last
  place to its new one; one that crossed a wall or floor goes back to just before it and bounces
  off (small fast drops fell through floors). New console command `modelbounds <model> [frame]`
  (a model's frame bounds, baked and from its bones). Server extension 5 adds `ModelBounds` (the
  first frame's bounds) for sizing a body to its model.
- **Physics props:** with `g_physics 1` the exploding barrels (`misc_explobox`) are rigid bodies:
  they tip, roll, get shoved when you walk into them (at walking pace, slower the heavier they are),
  knocked by shots and thrown by blasts, and still explode the same. New map entity
  `misc_physics_prop`: any `model`, a `size` (full size, origin at the bottom middle; 32 cube by
  default), `mass` (100), and `health` to make it break into debris (none: it can't break).
  Players and monsters collide with a box that grows to fit the prop as it turns. Blasts and shots
  move heavy things less (by the square root of the mass). Lua `game.spawn` takes map keys as a
  fifth argument (`{model = "...", mass = 50}`).
- **Doors, lifts and trains in the physics world:** every brush entity is a moving solid in it,
  built from its own brushes, so lifts carry gibs and props, doors and trains push them out of the
  way, and rotating doors swing them. Quake's own pusher code leaves rigid bodies alone (they never
  block a door, so a train doesn't crush a barrel any more).
- **Physics (Jolt):** gibs, heads and debris are rigid bodies in a Jolt Physics world (v5.7.0, MIT,
  bundled in `src/common/physics/jolt`). They tumble and bounce off the map's solid brushes, settle
  where they land, fly off from explosions, get knocked by shots, and players and monsters shove them
  aside walking through (each one is a moving box in the physics world). Players and monsters still
  move the Quake II way (the plan's hybrid). `g_physics 0` gives the stock gibs back. The engine
  builds the world from the map at load (`Physics: N world triangles`) and steps it each server
  frame; game libraries get it through the server extension, version 4 (`PhysAddBox`,
  `PhysGetState`, `PhysImpulse`, `PhysRadialPush`...), with a new `MOVETYPE_PHYSICS`. A save keeps
  the gibs: loading gives them new bodies where they lie. Lua `game.entity` tells `physics` and
  `speed`. New check `physics`. Builds with CMake and the Makefile, Linux and Windows.
- **Behaviour definitions:** weapons take `fire_rate` (percent of the stock firing pace, 10 to 400;
  every weapon, the mission packs' too) and monsters take `speed_percent` (their whole animation,
  walking and attacks, 10 to 400), `aggression` (the chance they attack, in percent, 0 to 1000; `0`
  never attacks, also up close) and `pain_delay` (seconds before they can flinch again, 0 to 60).
  Kept in save games. `mods/DEFINITIONS.md` documents them.
- **Lua API:** `game.after(seconds, function)` (timers), `game.monsters()`, `game.entity(number)`
  (classname, health, position, frame, enemy...), `game.damage(number, n)`, `game.remove(number)`
  and `game.command(name, function)` (console commands for players); a new event `monster_spawn`,
  and `monster_damage` / `monster_death` now end with the monster's entity number. Events from the
  old level's scripts no longer run while the next level spawns. `mods/SCRIPTING.md` documents them;
  new check `behavior-defs`.
- **Animation layers:** skeletal models (IQM, MD5, MDR...) can play a second animation mixed in over
  the whole body or from one joint down (upper body shooting while the legs run). The game sets it
  with two new net fields, `layer_frame` and `layer_weight` (Lua `game.set_layer`); the joint comes
  from a `.anim` file next to the model (`"layer_joint" "spine"`). The joints below it blend
  relative to their parents, so the upper body stays on the hips. Done in the renderers' shared
  skinning code, so every renderer draws it. New Lua `game.find(classname)` and
  `game.set_frame`. `mods/ANIMATION.md` documents it; new check `anim-layers`. Renderer API 12,
  effects extension 11 (adds `LoadFile` / `FreeFile` for the effects library).
- **Frame events:** a model's `.anim` file can tie sounds to frames, `"event" "4 footstep"` (the
  floor's step sound, from its material) or `"event" "22 sound guard/swing.wav"`, for any model, MD2
  too; they fire on the client when the model's frame (or its layer's) changes to that frame.
  `cl_showanimevents 1` prints them as they fire.
- **Footstep fix:** the step sound's floor was found with a trace towards a fixed point far below
  the map's middle instead of straight down, so far from the middle of a big map it could hit a
  wall or a ledge beside the player and pick that surface's material. It now traces straight down.
- **IQM models keep their skeleton:** the loader used to bake every frame and drop the bones, so IQM
  models were never skinned while drawing. It now also stores the joints, each joint's pose in every
  frame and the vertex weights, so `r_skeletalanimation 1` (the default) skins them from their bones
  and animation layers work on them. With `r_skeletalanimation 0` they draw from the baked frames
  as before.
- **Changelog:** this file is sorted by release and by day, newest first, with fixes after the new
  things.
- **Startup splash:** a plain start (nothing on the command line) shows the OpenTech2 logo on the
  dark brand color, fading in and out over about 3 s, before the demo loop; any key or click skips
  it, `cl_splash 0` turns it off. The picture is `baseq2/pics/opentech2_splash.png` (from
  `stuff/pics/`, made by `stuff/icon/opentech2/tools/make_splash.py` from the logo SVG).
- OpenTech2's own icon and logo (`stuff/icon/opentech2/`: SVG, PNG 16-1024, `.ico`, `.icns`, a Linux
  desktop entry, colors and font in its README): the window icon, the Windows executable's icon and
  the macOS app bundle's icon and name. The Quake II icon files stay in the tree, unused.
- **Surface materials:** `defs/<folder>.materials` in every folder of the mod stack (read lowest
  first, again on each map load) defines materials in blocks like map entities: `name` (up to 15
  letters), `footsteps` (a sound path prefix; 1-8 after it, the ones that exist; default
  `player/steps/<name>`) and `textures` (texture names made of it, `*` and `?` wildcards). A
  texture's material is the last matching pattern's, else its re-release `textures/<texture>.mat`
  file's; the map loader puts it in every surface, so step sounds and the game's traces use it. A
  block with a name already used changes that material. Mistakes are printed with file and line and
  skipped. Ships `baseq2/defs/baseq2.materials` (the re-release's 15 materials and ladder). New
  commands `materials` (the list) and `material` (the surface in front of you). Up to 64 materials
  with step sounds per level (was 32), 8 versions each (was 5). `mods/MATERIALS.md` documents it;
  new check `materials`.
- **Flare gun:** a flare lights the room around it for its 15 seconds (green-white, radius 320,
  flickering a little); before, only each spark flashed. Done with a new game net field `light`
  (radius / 8 and the color packed in an int32, `NetLight()`), which our effects library adds as a
  light on any entity that has it, so game code can light anything that way.
- `give all` / `give weapons` / `give ammo`: the mission pack weapons and ammo the data in use has
  no models for (Ground Zero and The Reckoning's, on the classic paks) are left out with one line
  saying how many, not a line each.
- **Monster health bars:** our HUD draws a bar over each monster the player can see (nothing of the
  world in between, within 2048 units, fading out over the last 512), from the game's `health` /
  `max_health` net fields: green, yellow under half, red under a quarter, with the recent damage
  shown pale before it drains. Off by default; turn them on in the console: `cl_healthbars 1` (only
  monsters that are hurt), `cl_healthbars 2` (every monster), `cl_healthbars 0` (off again). Saved
  in config.cfg. Effects extension version 10 adds `EntityCount`, `EntityBox` (an entity in the
  current frame: where it is drawn and its box) and `ProjectToScreen` for the game library. Check
  `health-bars`.

### 2026-11-28

- **Net fields:** a game library can add its own fields to every entity's state (extension
  `optech2_netfields`: name, type int8 to int32 or float, offset in its edict; at most 16). The
  server reads them as each snapshot is built and sends the changed ones as varints in the entity
  delta (bit `U_NETFIELDS`, our protocol only), with the field list once after the serverdata
  (`svc_netfields`), in client and server demos too. The game library's client side reads them by
  name (fx extension version 9: `NetFieldIndex`, `EntityNetField`). Our game sends monsters'
  `health` and `max_health`. Console command `netfields [entity | all]`; `net-fields` checks the
  list, a change after a hit and a demo replaying it.
- `serverrecord` on our protocol writes the tick rate byte after the serverdata as connecting
  clients get it (it was missing). Server demos still don't play in the client: their frames carry
  no player state (as upstream).

Fixed:

- The client asked the server to download pictures and sky sides it already had in another format
  (the re-release's `pics/friend.png` for markers, its png skies): "Downloading pics/friend.pcx /
  Server does not have this file" on every level. A picture found as png, tga or jpg is no longer
  downloaded, and a client never downloads from a server running in the same process (it reads the
  same files); downloads are for remote servers.

## M2 preview 6 (`m2-preview-6`, 2026-11-24)

### 2026-11-24

- Re-release games' monster paths use the mesh for the monster's size (its request carries no mover,
  so the engine finds the monster at the request's start): a Tank is no longer sent through a gap
  only a soldier fits. `sv_rr_pathlog` shows the mover's size; `rr-paths` checks a Tank heading for
  the wide gap.
- **Re-release `func_eye` (Call of the Machine's hub cameras):** turns to watch the nearest player
  in its view cone and radius and back afterwards, fires its targets the first time it sees one
  (`eye_position`, `pathtarget`, `radius`, `vision_cone`, `speed`); it was a still brush.
- **Monster navigation:** each monster has its own drop height for ledges on its path (stock 256;
  Gladiators, Medics, Brains, Iron Maidens 192; Tanks, Shamblers, Arachnids 128; Supertank 64;
  bosses never), and monster definitions take `"drop_height"` (0-256). `ledge-drops` checks a
  Supertank staying on a 128 ledge and walking off it with `drop_height` 128.
- **Video menu:** multisampling lists only the sample counts the GPU gives (`vid_msaa_max`, from
  GL_MAX_SAMPLES in GL3/GL4, lowered when the driver refuses a window with more), with the limit on
  its status line; picking 16x on a driver that only gives 8x fell back to 8x without a word.
- **Mods:** a folder with a game library this build can load (game.so / game_x64.so; .dll on
  Windows) is listed as a mod even without a pak, so q2arpg (`q2rpg` in the user folder) shows in
  the mods menu and runs from it. Game libraries load with the user folder as the working directory,
  so files they write by relative path (q2arpg's `q2rpg/loot_stats.csv`) land there and never where
  the game was started.
- **Menus:** player setup is a data page (`menus/playerconfig.menu`, `playerconfig.lua`), drawn as
  the stock one: page keys `preview` `player` (the turning model and skin icon) and `panel_right`,
  `menu.playermodels()`, item key `cursor`; an item without a label is its widget alone. Every stock
  menu now has a data page (the C menus stay as `menu_builtin`). `data-menus` compares it and checks
  a skin change.
- **Menus:** join server is a data page (`menus/joinserver.menu`, `joinserver.lua`), drawn as the
  stock one: it searches the LAN on opening and is built again as servers answer (`menu.servers()`,
  `menu_searchservers`); data pages draw the stock menus' popup ("searching..."). `data-menus`
  compares it.
- **Menus:** start server is a data page (`menus/startserver.menu`, `startserver.lua`), drawn as the
  stock one: `menu.maps()`, `menu_beginserver`; fields take `numbers`, and a page's fields are
  written to their cvars before an action runs; Lua list entries take `gap`; choice option names
  hold 64 characters (map titles with their file name). `data-menus` compares it and starts a server
  from it.
- **Menus:** credits and quit are data pages: page keys `scroll` (a text file scrolled as the
  credits; the id credits without it) and `picture` / `picture_text` (the classic look draws the
  quit picture; the re-release look asks "Quit? yes / no"), command `menu_back`. An empty credits
  file no longer runs past its end; a page without items no longer crashes on opening. `data-menus`
  checks both.
- **Menus:** the gamepad, sticks and gyro menus are data pages (`menus/joy.menu`, `sticks.menu`,
  `gyro.menu` + scripts), drawn as the stock ones: conditions `haptic`, `gyro`, `joypreset`,
  `uncalibrated`, commands `menu_joypreset`, `menu_calibrategyro`; sliders take `abs` and run their
  `command` after a change. `data-menus` compares them with the stock ones (its shipped-pages run is
  split in two to stay under the time limit).
- **Menus:** mods and level select are data pages (`menus/mods.menu`, `levelselect.menu` + scripts),
  drawn as the stock ones: `menu.modlist()`, `menu_setmod`, `menu.campaigns()`, `menu_pickstart`;
  choices and sliders run their `lua` function after a change; the page key `height`. Level select's
  data page opens over the game page as the stock one. `data-menus` checks both.
- **Menus:** the address book is a data page (`menus/addressbook.menu`, nine fields, drawn as the
  stock one); fields take `visible` (the box's width) and may have no label.
- **Menus:** the video menu is a data page (`menus/video.menu`, `video.lua`) as the stock one: the
  renderers this build has (`menu.renderers()`), the settings that restart the video kept until
  apply, each renderer's own settings; new on it: max fps and dynamic light. New page options > game
  and HUD (`menus/gameoptions.menu`): FPS counter, speed, performance overlay, hide HUD, HUD safe
  zone, crosshair size, message time, console text size, gun hand, show gun, view kick, footsteps,
  wheel slow motion, pause after loading. Lua list entries with a `type` become that item (choice,
  slider, toggle, bind, label) from their fields. Items running `menu_reload`, `menu_close` and the
  like no longer show the submenu `>`. `data-menus` checks the video page's apply.
- **Menus:** the key binding pages are data pages (`menus/keys.menu`, `multiplayer_keys.menu`,
  `buttons.menu`, `altbuttons.menu`), drawn exactly as the stock ones in both looks: the new item
  `"type" "bind"` (`command`, `scope` keyboard / gamepad / gamepad_alt / all) shows the bound keys,
  enter binds the next key, del unbinds, with the stock pages' prompt and cursor; the page key
  `line` sets the classic row spacing. The menu cursors now blink on engine time (they used real
  time, so shots under fixedtime could catch another frame). `data-menus` compares the four pages
  with the stock ones and checks binding.
- **Menus:** load game and save game are data pages (`menus/loadgame.menu`, `savegame.menu`, one
  script `saves.lua`), looking as the stock ones: 14 slots a page over 4 pages, left/right turn the
  page, del then y deletes, "Restart level" on top in single player, the quicksave and autosave
  slots kept. New for pages: the page keys `script` (share a script) and `keys` (a script function
  asked first about each key, with the selected item's `id`), list entries' `id` and `disabled`,
  `menu.save`, `menu.status`, `menu.reload`, the commands `menu_close`, `menu_reload`,
  `menu_deletesave` and the condition `restart`. mods/MENUS.md documents them; `data-menus` checks
  saving, turning the page, deleting and the look.

Fixed:

- A single player game after a CTF game was played as deathmatch (ctf stayed 1 and the game forced
  deathmatch); starting one now clears ctf as it clears deathmatch and coop.
- **CTF:** the HUD layout still used the CTF stat numbers from before they moved up one (upstream),
  so a held tech's picture number was drawn as a text string ("#w_etfrifle.md2" over the HUD) and
  the team, flag and ID-view slots read the wrong stats.
- A mod whose map list (mapdb.json) has one episode, like the re-release's Quake II PSX, started
  baseq2's base1 from the skill lines; a new game now starts that episode (psx/intro, psx/base0).
- With bloom on (GL3, GL4) the re-release menu look lost its panels and the sliders showed as white
  bars: the bloom pass left the blend function additive for the 2D drawing after it. The video page
  showed the mode [320 240] for auto and custom: choices now hold 64 options (the 35 video modes).
- On the re-release's data a level picked in level select was replaced by the episode chosen next;
  picking a level now asks for the skill and starts that level (`data-menus` checks it). Loading a
  save whose map is gone (a mod's or an old test map) ended in a fatal error; it is now refused with
  a message before anything changes. `load` with a bad save name stopped there in the message only.
- Level select from the data single player page closed that page and lost the picked level; an open
  data page could be wiped by a reload (a blank menu Escape couldn't leave) and the 17th page reused
  slot 0 even while open: pages now load only into slots that aren't open, and reopening an open
  page drops back to it; reopening the menu at the bottom of the stack hung the game (stock
  `M_PushMenu` loop); a page script's list tables are read raw, so a hostile `__len` / `__index` no
  longer aborts or hangs the game; in the re-release look a click on a key binding row starts
  binding, a click on a list box no longer resets it to its first entry; the gun's powerup shell no
  longer sticks when our entity isn't in the frame; `menu.open` goes through the stock menu's
  command (its data page or the stock one); a mod's save page no longer opens with no game running;
  the menu Lua state is freed at shutdown. `data-menus` checks open pages outliving 18 others,
  hostile metamethods and click to bind.

## M2 preview 5 (`m2-preview-5`, 2026-11-23 to 2026-11-24)

### 2026-11-24

- **Menus:** the re-release look for every menu, the stock C menus too (key bindings, load and save,
  servers, video, player setup, gamepad pages...), drawn from their widgets in `menu/menustyle.c`:
  rows one after another (a blank line or a wider gap becomes half a row), a heading directly above
  an unnamed value drawn on its row, the binding pages' keys in the value column ("press a key..."
  while waiting), player setup's panel left of its model, pictures left out. `ui_menustyle -1` is
  the new default: the re-release look on the re-release's data (its Q2Game.kpf mounted:
  `FS_RereleaseData`), classic on the classic data. The main menu is a text list in that look
  (`menus/main.menu`, `"if" "styled"`; the classic look keeps its pictures). The mouse works every
  menu in that look. `data-menus` checks the look by data set and a stock menu in it.
- **Data menus step 5:** mods/MENUS.md documents menu pages for modders (where the files go, every
  page and item key, conditions, scripts and the `menu` table, the commands, the look); README
  points to it.
- Data menus step 4, the re-release look (`ui_menustyle 1`, the default; 0 = classic): data pages
  draw a dark panel with an amber edge, rows 14 units high with a bar and accent on the selected
  one, labels left and values right (`< value >` on the selected choice), sliders as bars with their
  value, fields as boxes with a blinking cursor, `>` on items that open another menu, section labels
  in blue and the status line under the rows, all in the TrueType font. The mouse works data pages:
  a pointer follows it (hidden again by a key or the gamepad), hovering selects, a click picks
  (steps a choice, wrapping; a click on a slider's bar sets that value), the right button goes back
  and the wheel moves the selection. `menu_pointer <x> <y>` (developer 1) puts the pointer
  somewhere, for checks. The stock C menus keep the classic look.
- **Data menus step 3, Lua:** a page may come with `menus/<name>.lua`, run each time the page opens
  in an environment of its own, in the game scripts' sandbox (no files, 1,000,000 instructions per
  call, 16 MB). `"type" "list" "source" "fn"` turns fn()'s entries (`label`, `command`, `alttext`,
  `status`, `action = function`) into items, `"lua" "fn"` on an action runs fn() on enter, `"if"
  "lua:fn"` asks fn(), and the page key `"open" "fn"` runs before the items are built. The `menu`
  table: `cvar`, `value`, `set`, `command`, `open`, `condition`, `episodes`, `mods`, `print`. Script
  errors and endless loops are reported and the page carries on. The single player page now makes
  its first lines in `game.lua` (the four skills, or the re-release's episodes, which ask for the
  skill as before: `menu_episode <n>`), so it is a data page on both data sets. Menu pages are
  copied into `baseq2/menus/` on every build.
- **Data menus step 2:** the stock options, multiplayer, single player, download options and
  deathmatch flags menus ship as data pages (`baseq2/menus/`, from `stuff/menus/`), drawn exactly as
  the stock ones (checked pixel for pixel); copy one into a mod's `menus/` to change it there. New
  page keys `x`, `y`, `if` (a page whose condition fails leaves the stock menu: the single player
  page does that with several episodes, until data menus can list them) and item keys `if`, `align`;
  choices can set several cvars at once (crosshair colour: `"1 0.5 0"`, the nearest option shows),
  `invert` items flip a cvar's sign (invert mouse), a choice with `mask` changes only those bits of
  its cvar (each dmflags item), a page `status` line expands `$cvar` ("dmflags = $dmflags"), items
  take `x`, and choices follow their cvars while open (after "reset defaults"). Conditions: gamepad,
  tall, episodes, levelselect, mods, curl, ingame, `game=<name>`, or any cvar. New commands for what
  only C could do: `menu_newgame <skill>`, `menu_console`, `menu_oggenable`.
- **Data menus (M2 menus, step 1):** a menu page is a text file, `menus/<name>.menu`, in the game
  folder or a mod folder (the top folder's copy wins), in the same `"key" "value"` blocks as the
  definition files. Items: slider, choice, toggle, action (runs a command), field (a cvar, committed
  when the page closes), label and space; any item takes `gap`, `status` and `alttext`. `menu
  <name>` opens a page; a page named like a stock menu replaces it everywhere it opens from
  (`menus/options.menu` for `menu_options`, ESC's main menu, links from other menus); `menu_builtin
  <name>` opens the stock one anyway. New `presskey <key>` (developer 1): a key press as if typed,
  so checks can drive menus. New check `data-menus`.
- The game library draws our view weapon too (effects extension version 8, `AddViewWeapon`): the
  engine hands it interpolated, `cl_gun` and wide angle views are the library's call, and quad
  damage, invulnerability, double damage and the half damage powerup put their shell on the gun, as
  the re-release does (the engine never drew one): the whole gun tinted, with a thin rim (the view
  weapon's shell sits 0.15 units off it, not 4: that close to the eye 1 unit is about 50 pixels). A
  game library without it leaves the gun to the engine; `cl_cgame_entities 0` hands it back too.
  `cgame-entities` check covers it (cl_gun 0 both ways, the quad shell). The re-release's shadow
  lights (`dynamic_light` with `RF_CASTSHADOW`) are lit by the game library as well
  (`AddShadowLight`), the same dynamic light the engine added.

Fixed:

- On the re-release's data the options menu named the crosshairs wrong (its pics/ch1-ch29 aren't the
  classic cross, dot and angle: crosshair 1 is a ring and dot, 2 a plus, 3 a small gapped cross).
  The options page lists the re-release's 29 by shape there (`"if" "rerelease"`, a new condition);
  long `options` now fit (1024 characters).

### 2026-11-23

- **Software renderer:** big translucent and alpha surfaces (water, glass) also get the coarser mip,
  so they no longer quit on "D_SCAlloc: bad cache width".
- The game library draws the server's entities (effects extension version 7, `AddEntityModels`):
  animation frames, powerup shells, translucency, rotating and bobbing items, linked models (vwep,
  `modelindex2`-`4`), the power screen, flares, beams, the re-release flashlight and hologram, and
  lights of an entity's own. The engine still networks and interpolates them and draws them itself
  for a game library without it; `cl_cgame_entities 0` hands them back to the engine (for
  comparing). New check `cgame-entities`: the same scenes drawn both ways must match pixel for pixel
  (base1 on both data sets, mgu2m2's flares).
- Checks no longer rewrite `docs/screenshots/` on every run (every run left a dozen changed pictures
  in the tree): they keep their shots in `build/`, and `run_all.py --doc-shots` refreshes the docs
  pictures when wanted. The `q2arpg` check runs on the fixed 60 Hz clock (on a busy machine it once
  saved the player mid-move and failed), and takes 7 s instead of 17.
- Saving outside deathmatch no longer rebuilds the bot navigation nodes: every save relinked all
  node pairs, rewrote the node file and reloaded navigation, which added the item nodes again (45
  more nodes on each save on mgu2m2), so saves got slower the longer you played. Bots only play
  deathmatch, where it still runs.
- Software renderer draws the big re-release maps (Call of the Machine: mgu3m3, mgu3m2 quit with
  "D_SCAlloc: bad cache width 304"): surface cache blocks may be up to 4096 pixels wide (were 256
  and 64 KB), a surface too big for a quarter of the cache is cached at a coarser mip instead, the
  cache is 4x the 1997 size, and a surface built while the light buffers ran short is built again
  next frame instead of staying cached unlit. New check `big-maps` (re-release data).
- Gunner Commander (`monster_guncmdr`) ported from the re-release: a quarter bigger than the gunner,
  325 health, power shield (200), its own skin, sounds, pains and deaths (head shots, deaths from
  behind, pains that turn into deaths); a flechette chaingun that fires on the run and dodges
  sideways while firing, a mortar volley from a crouch and a forward grenade volley (both aimed with
  the landing pitch search, both dodge mid-volley and carry on), a kick for close enemies and a
  crouching counter that slams the floor (berserker slam damage) when ducking a shot; jumps onto
  ledges and across gaps like the gunner (spawnflag 8: no jumping). It needs the re-release gunner
  model's commander frames: on the classic data `monster_guncmdr` stays the gunner it was. Its
  sounds no longer replace the gunner's when both are on a map. `monster-attacks` check covers it on
  both data sets (and its gunner grenade flashes follow the renumbering).
- **New check `monster-attacks`:** infantry, gunner and shotgun soldier on both data sets; the
  re-release-only attacks show up with the re-release data only.
- **Gunners lob grenades as in the re-release:** each one at a pitch worked out to land on the enemy
  (pitch solver), only when such a lob exists and the enemy is 100 units off or more (stock refused
  when the enemy stood above it and needed a straight line); they aim at the enemy (the stock code
  aimed at the gunner's own origin, so it never aimed up), face the blind-fire target first, and
  with the re-release data use the model's second grenade animation half the time.
- With the re-release data, infantry fight as in the re-release: they cock the gun before each burst
  (a cocked one fires straight away), bursts last 0.7-2 s, and from 375 units out with room ahead
  they run and shoot (q2test's run-and-shoot), turning a sidestep at the moment of firing into it.
  Tanks drop their left arm when they die. Both need the re-release's assets (the infantry model's
  47 extra frames, the tank's arm gib), so the game checks for them (`M_ModelNumFrames`,
  `gi.LoadFile`) and keeps the stock behaviour on the classic data. `ThrowGib` returns the gib.
- **Re-release fixes for mission pack monsters:** a stalker knocked off the ceiling falls instead of
  floating up forever (step physics flip it back to normal gravity; its ceiling-to-floor check lets
  it go); the carrier fires its grenades at a player below it in single player too (was co-op only);
  the gekk no longer dodges (the re-release turned its dodge off).
- **Supertanks use their grenade launcher (re-release):** mostly when the enemy is far or above
  them, lobbing each grenade at a speed and pitch worked out to land it on the enemy
  (`M_CalculatePitchToFire`, simulating the flight with gravity, bounces and our grenades' upward
  launch kick; the simulated flight passes through the shooter, whose muzzle can sit inside its own
  box).
- **Quake II 64's hornet (`monster_boss2` with spawnflag 8):** hyperblaster from alternating guns
  and its own rocket volleys, one every 4 frames from stepping launch tubes, as the re-release. The
  hornet no longer dodges or flinches at shots (`AI_IGNORE_SHOTS`).
- **Medic animations play the frames id meant (re-release):** the hyperblaster attack runs on to
  frame 34 instead of stopping mid-motion, the cable attack is frames 37-55 (Rogue's 33-60 began
  with the end of another animation). Iron maiden rockets fly at 650 on every skill (stock: 500 +
  100 per skill), the heat-seeking one's at 500 (re-release).
- Mutants leap slower (425 forward, 160 up; stock 600, 250) but their leap hits once whenever it
  connects (stock: only above 400 units a second, so most landings did nothing), and their deaths
  slide sideways with the fall, the body stopping to block partway (re-release).
- Tanks blind-fire with the blaster too (whichever weapon has a clear shot, one volley), refire the
  blaster on every skill (stock: hard and up), and stand still after pounding a body instead of
  running off with no enemy (re-release).
- **Soldiers fight like the re-release's:** the shotgun soldier cocks after every shot, also when an
  attack was cut short (it cocks first, then fires); soldiers refire half the time while they see
  you, on every skill (stock: only on nightmare); run-and-shoot a quarter of the time from 250 units
  out, on every skill, with blaster soldiers deciding midway and shotgun soldiers cocking on the
  run; shotgun soldiers use only their second attack up close (325 units); on first sight from 500
  units out, a machine gun soldier opens with a burst when its shot is clear.
- The software renderer no longer reports "Couldn't load pics/16to8.dat" on the re-release data
  (which has no such file): it says it builds the 16 to 8 bit color table itself, as it always did.
  A `16to8.dat` too short to use is freed.
- **Crash reports:** a fatal error or a crash (Linux signal, Windows unhandled exception) writes
  `crashes/crash-<date>-<time>.txt` in the user dir (`~/.local/share/OpenTech2`,
  `Documents/OpenTech2` on Windows) with the reason and message, a backtrace as module + offset
  (`addr2line -f -C -e <module> <offset>` names it), map, game, renderer, tick rate, the command
  line as given and the last 16 KB of console output, kept in memory so it is there even with the
  log file off. A fatal error also prints its text before shutdown, so it reaches `qconsole.log` (it
  only went to stderr); the Windows error box names the report. `crashtest fatal|drop|segv|abort`
  (needs `developer 1`) makes one. New check `crash-report`.
- **Active dodging (from the re-release, `M_CheckDodge`):** monsters with a dodge watch projectiles
  in flight within 512 units in front of them (bolts, rockets, grenades, BFG balls and the mission
  pack ones, flagged `FL_DODGE`, from a player or from the monster's current enemy; a stray shot
  from another monster no longer makes it the dodger's enemy, which started infighting) and dodge
  one that would hit them within a second, instead of stock Quake II's single check when a player
  fired. Soldier, gunner, infantry, medic, iron maiden and brain use the shared dodge with their
  duck and sidestep, as the re-release: lobbed grenades are only stepped away from, never ducked; a
  2.5 s window; sidesteps less often on easy and normal; ducks only for what hits within half a
  second; a short rest after each dodge (`dodge_time`, saved); one skill roll per projectile (the
  re-release rolled again every think, so monsters dodged nearly every shot on every skill). Their
  old dodge functions stay for old saves. `g_damagelog 1` also logs each dodge (`dodgelog`). New
  check `dodging` on optech2_ledge.
- Monsters check their shot is clear before attacking (from the re-release, `M_CheckClearShot`):
  soldier, gunner, infantry, gladiator (and Xatrix's), iron maiden, parasite, tank and supertank
  trace from each weapon's muzzle to the enemy's eyes or body, and only pick attacks that would get
  there; with none, they keep moving (a soldier behind waist-high cover used to fire into it). Ours
  also needs the line from the monster's middle to the muzzle clear, as the shot itself traces it.
  `g_damagelog 1` also logs every monster shot (`shotlog`). New check `clear-shot` on a generated
  map, `optech2_cover` (tests/maps/make_cover_map.py).
- Tables in the re-release HUD layout (the end-of-unit screen) space their columns at the HUD scale:
  the gap was one unscaled pixel-width space, so at 1440p columns ran together ("KillsSecrets").

Fixed:

- The MSVC build (Windows CI) failed on the crash report's compiler line (`__VERSION__` is GCC/Clang
  only); MSVC names itself by `_MSC_FULL_VER`. A crash report after 16 KB of console output with no
  newline could read past its buffer; it now writes the whole ring. The Windows error box names the
  report again for fatal errors (it was already written by then, so the path was dropped). A crash
  while stdio or malloc held a lock could hang in the report writer; the signal handler now gives it
  5 s.
- `randk` could return a negative number (1 in 2^32, `-INT_MIN` overflow); effects doing `randk() %
  n` got bad sound names or particles out of range. Beams drawn by the game library hand the engine
  their muzzle start, and flares and beams keep the engine's last position current (trails and
  sounds used a stale one).
- The game library's effects used the server game's random numbers (the game library's `randk`), so
  every particle drawn in a single player game changed the game's random numbers (a weapon's idle
  fidget moved when a laser was in view). Effects draw them from the engine again (`Rand` in the
  effects import now returns the engine's full `randk()`).
- **GL3, GL4:** the screen turned orange or white at some view angles on maps with re-release flares
  and fog (Call of the Machine, mgu2m2). A flare last in a draw batch left additive blending on, so
  the full screen blend drawn next (fog, height fog, damage) added its whole colour however faint it
  was. The batch now restores normal blending after a flare.
- "Couldn't find spawn point" on level changes into maps whose spawn points sit close together (Call
  of the Machine: mgu3m3 back to mgu3m2, `from_m3a`): every named player start was renamed to the
  first named start within 550 units (an old coop spot fix). That fix now only touches unnamed
  starts in coop.
- Monster muzzle flashes 243 and up were numbered one higher than the re-release's (243 was
  skipped), so each used the next one's muzzle position (gunner's second grenade animation,
  supertank grenades, prone soldiers, hover and Daedalus second blaster, medic commander
  hyperblaster; the last one read the empty end of the table) and a re-release game library's
  flashes showed as the wrong ones. Numbered as the re-release now.

## M2 preview 4 (`m2-preview-4`, 2026-11-22 to 2026-11-23)

### 2026-11-23

- The compass beep is a sound for that player only (new `LocalSound` in the server extension,
  version 3), not a stuffed `play` command, which a client without sound passed to the server as
  chat (every use printed "play misc/help_marker.wav").
- **Code review fixes (second pass):** a `target_poi` saved before its setup ran sets itself up
  after loading (setup was listed as a use function, so the save dropped it); `delay` commands run
  right away even during a `wait`, in the order they were given, and keep quoted `;` inside one
  command; `restart_level` passes the restart in its own `gamemap` command (a flag could make
  another level change skip saving); a script spawn only frees the entity it spawned when that one
  failed (not when a helper it spawned did); our game library falls back to 10 Hz with the server
  when the server extension does not connect (it ran 6x slow); configstring updates are numbered for
  the server's protocol, not the client being handled (an old-protocol client dropped them for
  everyone); non-solid brush entities rank by their box center in busy frames; wheel ammo indexes
  are checked before reaching the game library.
- Monsters no longer dance in place when the player fires every frame (from the re-release): a
  monster checks for a player in plain sight before noises, and keeps chasing a recent noise it can
  see (a visible noise counted as a dead enemy, so it stood, heard the next shot and ran, every
  other frame); when it loses sight it turns toward where it goes instead of snapping round in one
  frame.
- **Footsteps on every material:** step sounds come from the re-release's
  `player/steps/<material>N.wav`, picking only versions that exist (most materials have 4, some 5);
  they were looked for in `player/` with 1-5, a missing file, so most floors (and ladders) were
  silent. One engine lookup (`FootstepSfx` in the effects import) serves the engine and the game
  library.
- **Compass trail like the re-release's:** path points come back every `move_dist` units along the
  path, not only at its corners (a straight hall drew 2 arrows), so arrows run evenly the whole way;
  arrows are half the size and last 10 s, fading over the last 5.
- **Compass trail:** the extra arrow in front of the player sits on the floor like the others (it
  floated at body height, big and tilted, right in the view), and arrows closer than 64 units to the
  previous one are left out (corners close together piled them up).
- **Code review fixes, game effects:** the game library's effects drop their models when the
  renderer goes away (new `ClearModels` in the effects extension, version 6; `vid_restart` with an
  explosion on screen could crash); trails refresh the client state before drawing (they used the
  last frame's, or the last level's) and clearing effects clears it; `snd_restart` registers the
  library's effect sounds again; the header says AllocDlight never returns NULL; power screen hit
  sounds count from 0 on each new client frame.
- **Code review fixes, common:** configstrings for re-release client games map range by range at the
  smaller of our and its size (bounded by its 8192 models, our sounds, images and items went over as
  models); old-protocol clients and demos no longer get the wheel strings written as configstring 33
  (the map model): strings with no slot are left out; IQM models with overlapping meshes or more
  pose channels than frame data are refused (they wrote or read past their buffers); the navigation
  cache includes the map's entity text (a changed `.ent` file kept a stale mesh); `delay` runs on
  the engine clock it is checked against, keeps quoted words and runs `;`-separated commands; a map
  load that drops with an error no longer leaks its `.ent` buffer; the re-release surface table
  rebuilds for a new map at the same address (map checksum); `cvar_t`'s moved `default_string`
  documented.
- **Code review fixes, game:** saved Lua `game.state` up to 1 MB loads again (strings were capped at
  1024 on load); `target_poi` use and setup are in the save tables (objectives stopped updating
  after a load); footsteps play once per step at 60 Hz (the event check used the 0.1 s bob step, so
  about 6 played); powerup wheel slots 20-22 get their counts (the last packed byte was refused);
  `game.spawn` with an unknown classname frees the edict and returns false; weapon kick clears when
  no weapon frame runs (dead, no weapon); a full definitions string pool keeps fields as they were
  and skips new items instead of storing NULL names. The monster hearing window stays at 0.6 s for
  now (narrowing it breaks hearing at 60 Hz; see TODO).
- **Code review fixes, client:** game library effects only read entities the client has (they could
  reallocate the entity list mid-frame); an unknown mod effect drops with a message naming the
  missing library (skipping lost reliable data); the console finds its font cvar once (it walked all
  cvars per character); wheel slots with item, picture or ammo numbers out of range are left out;
  the underwater sound filter follows the sound system's own flag (it stayed off after reconnecting
  underwater); "##P" isn't decoded in chat and is taken out of player names (impersonation); fully
  transparent client game pictures aren't drawn; a parked HUD string slot isn't handed to two stats
  in one build; `cl_perf` starts a fresh window after being off; a comment garbled by a rename
  restored.

### 2026-11-22

- **Code review fixes, server:** no crash after a re-release game unloads (its pointer is cleared);
  classic game libraries run at 10 Hz (only our game and re-release ones run at `sv_tickrate`); the
  speed check refills per 1.6 s of game time at any tick rate; server time no longer runs 4% fast at
  60 Hz (frame length rounded up); a re-entered level settles 10 s at any tick rate; re-release
  bridge lookups stay inside its entity copies (resized when a save brings another count); doors and
  lifts rank by their box center when the entity cap picks the nearest; big servers get a smaller
  per-frame entity cap (1024 up to 16 players, 512 up to 64, 256 above) instead of 500 MB of
  buffers; the coop level restart starts the level afresh; the rate limiter sums the right second.
- **Code review fixes:** coop lives now run out (a respawn restored them from the level start) and
  come back in full at the end of a unit; the coop "why you wait" text shows its own string (layout
  commands like `loc_stat_cstring2` now count as text stats, so the stat goes to the client game in
  its own configstring numbering); the compass no longer reads past its trail when the whole path is
  close by (just the marker then); a `target_help` that sets the objective gives it its picture
  ("image", default "friend"); a "no end of unit" level change no longer shows a stale layout (the
  screen is tracked as shown); `restart_level` in multiplayer starts the level again from the
  entrance the players came in by instead of loading an autosave that may be an old single player
  one; a coop ping beeps once (was once per player, for everyone) and the compass beep is the user's
  alone; a dead Quake II 64 "attack the player" monster stays dead; the end of unit screen matches
  whole map names ("lab1" isn't "lab10"). The `coop` check adds lives running out and the level
  starting over.
- Our game uses the re-release's balance numbers where they differ from the 1997 ones: railgun 125
  damage / 225 kick in single player (was 150 / 250), Disruptor 135 in single player and 45 in
  deathmatch (was 45 / 30), Jorg 8000 health (was 3000), Ground Zero turret 50 health (was 240),
  Infantry gib health -65 (was -40). `g_classic_balance 1` brings back the 1997 numbers (health on
  the next map). The chainfist keeps its numbers: the re-release halved them because it fires it
  faster. weapon-defs and monster-defs checks pin the classic numbers (they test definitions against
  the 150 railgun).
- **Re-release client games get a HUD safe zone:** `cl_hud_safezone` (default 0.02, a share of the
  screen kept clear at its edges; the re-release's own value isn't known). Its coop lives number, 16
  units from the right edge, ran off the screen without one.
- Our game gets the re-release's coop squad respawn and lives (`g_coop_squad_respawn` 1,
  `g_coop_enable_lives` 0, `g_coop_num_lives` 2, latched, as there): a dead player comes back 3 s
  later next to a teammate who is out of combat (not hurt or firing lately, nothing after them) and
  on solid ground, or watches until one is; the HUD says why they wait. With lives on, each death
  takes one, a new level gives one back, a player out of lives watches until the next level, and
  when everyone is dead the level starts over after 5 s ("restart_level"; with no autosave it now
  loads the map again). New check `coop` (two clients: one dies and comes back next to the other).
- **Our game gets the re-release's end of unit screen:** each level of the unit with its kills,
  secrets and time, in the order visited, maps the unit leads to but not visited as ???, and the
  totals, when a level change ends the unit (not for "no end of unit" ones); also when a camera with
  `hackflags` 128 starts (Quake II 64's ending flybys). Time counts while a player is in the level,
  not during intermissions. The entries go with the game in saves and start over with the next unit.
- Our game gets the re-release's compass and points of interest (ported from its game code):
  `target_poi` (stages, teams, NEAREST / DUMMY / DYNAMIC / DISABLED, "image") sets where the compass
  points, `target_help` with flag 2 sets it too, every player starts with the compass outside
  deathmatch, and using it sends the trail along the navigation path and the objective marker; in
  coop, pointing ("wave 4", the D-pad up) pings the spot for everyone for 5 s. Re-release maps
  already carry the entities (base1: the compass leads to the communications link).
- Re-release games' `where` command puts the player's position on the clipboard (`SendToClipBoard`,
  did nothing), in a local game. Hit markers: four ticks around the crosshair when the player's
  attack lands, bigger for bigger hits, gone in a quarter second; re-release games already sent the
  damage (`STAT_HIT_MARKER`) and our game now does too (collected between frames, as shots fire when
  commands come in). No sound (the re-release's isn't in its data).
- Our game reads Quake II 64's monster and camera `hackflags` as the re-release does: 1 (attack the
  player: always sees and goes after the first player, keeps at it, not counted toward kills), 4
  (end cutscene: looks for nobody, a trigger spawn doesn't aim it at the player, gone at its path's
  end, soldiers use the fast walk, not counted), 2 on a camera path stop (the stand-in player
  teleports out and fades over the stop's wait). Not yet: 128 (end of unit message on a camera; our
  game has no end of unit screen). The client draws an entity see-through whenever its alpha is
  between 0 and 1 (re-release `s.alpha`; it only did for holograms).
- **`g_skip_cameras 1` (off by default, as in the re-release):** every camera scene can be skipped
  with any button, not only the ones the map marks skippable (re-release `hackflags` 64: Quake II
  64's intro and `command`); for the end-of-level flybys (`cargo`, `comm`, `conduits`, `station`,
  `storage`; their `hackflags` 128 isn't used by the re-release). A skip counts from 2 s after the
  scene starts (was 2 s into the level, so a held key skipped an end-of-level camera at once).
- **Wheel slow motion slows the player too:** movement commands use the slowed time (the world
  slowed but the player moved at full speed, so it hardly showed). Camera scenes: the help computer
  doesn't open during an intermission or camera scene, and the player's buttons still reach the game
  there, so the skippable Quake II 64 intro camera sees a key press.
- **Quake II 64's camera scenes:** a skippable camera (re-release `hackflags` 64, the intro) ends
  when a player presses any button after 2 s; our game reads the `hackflags` key now. No crosshair
  and no weapon or powerup wheel while the player is frozen (intermission, camera scenes), as in the
  re-release.
- **Default keys as in the re-release's own `default.cfg`:** E opens the weapon wheel and Q the
  powerup wheel (were the other way round), and the gamepad gets its layout: right trigger fire,
  left trigger or A jump, B or left stick crouch, X help, right stick center view, RB / LB the
  weapon / powerup wheel, D-pad left / right previous / next weapon, D-pad up wave. Wheel slow
  motion goes to 0.1 (`cl_wheel_slowtime`; 0.25 wasn't slow enough).
- **FFmpeg videos play to the end:** at the end of the file each decoder is drained of the frames it
  still holds (the last ~0.25 s were lost; Quake II 64's intro video `n64l0t.ogv` now shows 396 of
  its 397 frames, 6.60 s, was 6.35 s).
- **Our game:** re-release `target_changelevel` flag 32 (fade out, Quake II 64's intro and level
  ends): the screen fades to black over 1.3 s before the level changes, as the re-release does.
  Re-release game libraries already did it themselves (their screen tint reaches the client).
- **Localized texts:** escapes in the re-release's localization file are taken out properly (`\n` a
  line break, `\"` and `\\` the character); the backslash used to turn into a space, so multi-line
  texts had a stray space at each line break.
- **The weapon and powerup wheels take a gamepad:** while one is open the right stick points at its
  items (the cursor goes where the stick leans and stays on the last item when it comes back to the
  middle) instead of turning. Bind a button to open them, e.g. `bind SHOULDR_RIGHT +wheel` and `bind
  SHOULDR_LEFT +wheel2`.
- Slow motion while a weapon or powerup wheel is open, as in the re-release: in single player, game
  time (server and client) runs at `cl_wheel_slowtime` (default 0.25; the re-release's own speed
  isn't known) while drawing and input keep their pace. Also while a re-release game asks for slow
  time (`SERVER_FLAG_SLOW_TIME`, its help computer).
- Re-release `RF_NO_ORIGIN_LERP` is kept (as `RF_NO_ORIGIN_LERP`, 0x00800000) instead of dropped:
  the client draws such an entity at its new origin without sliding there. id's game doesn't set it;
  for mods built on it.
- Re-release games' looping sound volume and falloff (`loop_volume`, `loop_attenuation`:
  `target_speaker` volume and attenuation, -1 for no falloff) reach the client and set the loop's
  volume and distance falloff in both sound backends; they were dropped, so every loop played at
  full volume with the static falloff. New entity bit `U_LOOPSOUND` (two bytes): **protocol 2027**.
  Engine side only, id's game API is unchanged.
- **Re-release client games:** the chat line being typed goes to the module (`CL_GetTextInput`, with
  a blinking cursor), which draws it under its notify lines; the engine's own `say:` line stays
  hidden then. The HUD's low-ammo warning uses the count the game gives each weapon
  (`CL_GetWarnAmmoCount`, from the weapon wheel's list; was always the default 5).
- Re-release games pick the client slot a connecting player takes (`ClientChooseSlot`, never called
  before): in coop a player who comes back gets the slot that has their name, and with it their
  inventory and place; the host gets slot 1.
- Re-release games' per-player entities (`SVF_INSTANCED`: in coop, an item one player took stays for
  the others): each client's frame leaves out the ones the game's `Entity_IsVisibleToPlayer` says it
  shouldn't see (they were sent to everyone, so a taken item still showed to the player who took
  it).
- Re-release damage indicators (`svc_damage`, only logged before): an arc around the crosshair
  toward where each hit came from, red for health, white for armor only, green for the power shield,
  thicker for bigger hits, fading in a second.
- **Re-release markers:** the compass's trail (`svc_help_path`) draws an arrow (the re-release's
  `models/objects/pointer`, 6 times its size) at each point the game sends on the way to the
  objective, pointing on, fading after 4 s; points of interest (`svc_poi`: the objective the compass
  shows, coop pings) draw their icon in their color where the point is on screen, held at the screen
  edge while out of view, hidden near the crosshair when the game asks (`src/client/cl_markers.c`).
  Both were only logged.
- **Re-release games' pathfinding:** `GetPathToGoal` (their monsters' `M_NavPathToGoal`, the
  compass, `g_debug_monster_kills`) is answered from our navigation mesh (it always said "no
  navigation", so their monsters fell back to the stock chase). Same request and answer as the
  re-release's, for a player-sized mover like its own nodes; our ladder and teleporter links read as
  walking to them, a long jump may go 320 units. `sv_rr_pathlog 1` logs each request and answer. New
  check `rr-paths` (a Berserker with its jumping off goes through the slot in the low wall on
  `optech2_nav` and reaches the player in about 5 s).
- Re-release games' debug drawing (`Draw_Line`, `_Point`, `_Circle`, `_Bounds`, `_Sphere`,
  `_Cylinder`, `_Ray`, `_Arrow`, `_OrientedWorldText`, `_StaticWorldText`; they did nothing): the
  server bridge turns the shapes into lines kept for their lifetime in a local store
  (`src/common/debugdraw.c`, cleared on map change), and the client draws them: depth-tested lines
  dotted in the world like nav paths, the others (seen through walls) and world texts on top of the
  view. With id's game, `g_debug_monster_kills 1` (latched) now shows red boxes around the monsters
  still left to kill and blue ones around monsters waiting for a trigger. Single player and listen
  servers only. New check `rr-debugdraw` (screenshot `m2_rr_debugdraw_monster_kills.png`).
- A code of conduct (`CODE_OF_CONDUCT.md`, adapted from Contributor Covenant 3.0) with an email for
  reports; CONTRIBUTING.md links to it.
- **Project page:** the wheels work in every game now.
- The weapon and powerup wheels work with our own game library too (they needed a re-release game):
  it sends what each wheel holds (`CS_WHEEL_WEAPONS` / `_AMMO` / `_POWERUPS`, set at map start;
  slots also assigned at load so saves loaded from the menu work), the player's weapons, ammo and
  powerups in the re-release stat layout (stats 32-47, ammo counts 9 bits and powerups 2 bits each;
  the re-release's 12 ammo types keep their counts first, extra ones from mods show none), the
  weapon in hand, and takes `use_index` / `use_index_only`. Power Screen and Power Shield sit on the
  powerup wheel as on/off items. `rr-game` check pins `cl_run 0` (the shipped `yq2.cfg` turns
  running on, so the walk went off a ledge before the jump).
- **Project page:** Vulkan ships in every download now, Windows too.
- Builds ship `yq2.cfg` (the default keys: WASD, Q weapon wheel, E powerup wheel) in `baseq2/`,
  where the engine runs it after `default.cfg`; before, it stayed in `stuff/` (CMake) or `misc/`
  (Windows packages), so fresh installs got the old keys. Windows CI: the Vulkan renderer builds
  (the header path named the wrong folder), it builds only what the package ships (pakextract needs
  zlib, missing there), and a failed build stops the job instead of silently skipping the assets
  (font, key file).
- **Project page:** a "New in M2 preview 3" section of its own, its screenshots retaken at 2560x1440
  with OpenGL 3 (were 1280x720 software renderer), wheel, vendor and console shown full width.

Fixed:

- The Plasma Beam vanished while firing on the re-release data: our game switches to the firing view
  model `v_beamer2`, which the re-release doesn't have (it changes the skin instead). It keeps the
  normal model when `v_beamer2` isn't in the data.
- Hints with a key in them ("%bind:+wheel2:$map_item_wheel%...") showed the label as its
  localization key ("[q] $map_item_wheel"); the client game's bind drawing now localizes it ("[q]
  Open Equipment Wheel"). The end of unit screen no longer lists the intro cinematic ("ntro.cin") as
  a level: cinematics and pictures get no entry.
- The Widow's health multiplier (`health_multiplier` key, item/monster definitions) only scaled the
  skill part of her health; it scales all of it now, as in the re-release.
- Player commands rounded their time up even without slow motion (since the slow motion change),
  which shifted the timing of every command (the monster-defs check's railgun got two shots off
  instead of three). Rounding only applies while slowed now.
- The re-release's own demos (played behind the menu at startup) broke with "Illegible server
  message" since protocol 2027: the client read the loop sound bit in every protocol, and those
  demos use bit 36 for their own field. It is read only with our protocol now. New check `rr-demos`
  (demo1 and demo2 play 15 s each without errors).

## M2 preview 3 (`m2-preview-3`, 2026-11-21 to 2026-11-22)

### 2026-11-22

- **Project page and README:** M2 preview 3 (re-release game libraries and q2arpg, wheels, kill feed
  and chat, the modern console, Vulkan in the default build), new screenshots, download links to
  `m2-preview-3`.
- **The re-release bridge builds with MSVC:** the caller of a message import is found with
  `_ReturnAddress()` there (`__builtin_return_address` is GCC/Clang only).
- Beams get no color shell (q2arpg's elemental tracers come with one; drawn, it covered the view in
  the element's color), and a beam starting at our own eye (a re-release game's hitscan tracer
  starts where the shot does) comes out of the view weapon's muzzle (`hand` side).
- A shell on the view weapon keeps the classic size (growing it from its center pushed it through
  the camera); Vulkan shells are one-sided again (two-sided showed the inside of the player's own).
- RF_CUSTOM_LIGHT colors read as unsigned bytes (bright channels came out negative: a dark light).
- **Re-release games:** the engine commands their libraries use for saves. `autosave` (maps'
  target_autosave) saves to the autosave slot (save0) in single player when the game allows;
  `restart_level` loads it. The load menu puts "Restart level" first while a single player game runs
  (it opens on death), loading the level's autosave as the re-release's death menu does. `rr-saves`
  checks both (screenshot `m2_rr_restart_level_menu.png`).
- Shells on small models also grow from the model's center by about their push, so a flat shard's
  edges are covered too.
- Color shells (quad damage, the re-release's gold cash glow) stand off small models in proportion:
  4 units from 48 units up, less below, so a flat armor shard isn't two plates floating off its
  sides. Vulkan draws shells two-sided.
- **Re-release games:** a save loads while the player is dead (the "can the game save" check had
  gone into loadgame too: "can't save while dead"). `rr-saves` checks it.
- **Text in a color:** renderer API 11 adds `DrawStringScaledCol` (all five renderers; GL3/GL4
  through the tinting shader, Vulkan tinted quads, GL1 modulated, software by brightness).
  Re-release client games' colored font strings use it: q2arpg's better / worse stats show green /
  red.
- Re-release games' center prints show at once, as there; only typewriter prints (mission
  objectives) type out. They go to the client as localized prints of level 4 (typed) or 5 (at once).
  q2arpg's sell confirmations no longer come up seconds late.
- **Re-release client games get the eye where it is:** the view height was counted twice (our view
  offset has it in, the re-release keeps it apart), 22 units high, so q2arpg's health bars sank into
  monsters. The HUD player state now also carries the view as drawn (predicted origin, angles with
  kicks), so things projected onto the screen stay put while turning.
- **Re-release client games:** the built-in `_white` picture draws (a colored, see-through box):
  bars, text backing and q2arpg's minimap were missing (`Can't find pic: _white`).
- **q2arpg (a re-release game mod) runs:** built for Linux from a snapshot of its source with the
  stock game's build wrapper (`tools/rerelease/stock_game`, now also takes a mod's `q2rpg/` sources
  and VERSION), unchanged. Its HUD, XP, saves and loads work. New `q2arpg` check (skips without the
  snapshot in `research/q2arpg-snapshot`).
- **Re-release games:** weapon and powerup wheels. Hold `+wheel` (weapons) or `+wheel2` (powerups):
  the items the player has sit around a ring in the game's order, the mouse points
  (`cl_wheel_deadzone`), letting go switches (`use_index_only`). The pointed item's name and ammo
  show in the middle; items without enough ammo are greyed. `wheel_list` prints what the wheels
  hold, `wheel_aim <dx> <dy>` moves the cursor. The wheel configstrings (CS_WHEEL_WEAPONS / _AMMO /
  _POWERUPS, CS_CD_LOOP_COUNT, CS_GAME_STYLE) now get our own slots and reach the client: **protocol
  2026**. Level files hold the bigger configstring table; ones written before still load (told apart
  by length). The client game now gets configstrings in its own numbering (its air acceleration and
  N64 physics settings never matched before). `rr-hud` checks the wheel. Default keys (`yq2.cfg`)
  are WASD now (were ESDF with A/G turning), Q holds the weapon wheel and E the powerup wheel (Q and
  W used the quad damage and power shield, both on the powerup wheel). Not yet: gamepad stick, the
  re-release's slow motion while the wheel is open.
- **Re-release games:** the client game draws the kill feed. Server prints and chat go to its notify
  lines (top left, `cl_notifytime`) instead of the console's own, which stay hidden under them;
  deathmatch obituaries show there. `say` / `say_team` work: id's libraries leave chat to the
  engine's lobby system and answered "invalid game command", so the server says it itself. The
  library's `##P<n>` player names read as the player's name ("Riz entered the game", not "##P0
  ..."). The scoreboard's player tags draw (`/tags/default`: a full picture path without an
  extension now finds the file). New `rr-hud` check with screenshots
  (`docs/screenshots/m2_rr_hud_*.png`).
- `cl_showmiss` no longer reports misses while single player is paused (console or menu open): no
  prediction runs then, so it compared the server against old predictions, up to the spawn point.
- **Re-release games:** no more "client game: Bad stat_string index" error on a level change. While
  reconnecting the client reported server protocol 0, which the client game takes for an old
  (protocol 34) server, so it remapped the HUD's configstring numbers out of range if the HUD drew
  in that moment; it now reports our protocol until the new one is known.
- **Re-release games:** prediction no longer misses while the player stands in monster fire or runs
  uncapped frames. Projectiles and dead monsters go to the client as not solid (the player's
  movement passes through them on the server, but the client's prediction bumped into blaster bolts
  and pushed the player up to 19 units), and the miss check stores the exact position, so a server
  frame acking the same command twice no longer counts a miss. `rr-prediction` adds a stand in base1
  blaster fire with `cl_async 1` and uncapped frames: 0 misses (6 before).
- The Vulkan renderer is built by default (`VK_RENDERER` on in the CMake preset), so it ships with
  Linux releases too; checked with `screenshots-vk` (`screenshot_check.py --renderer vk`, own
  references in `tests/screenshots/reference/vk/`). With SDL3 it no longer prints "Loader import
  failed" on every start (SDL3's `SDL_Vulkan_LoadLibrary` returns true on success). The screenshot
  check runs without sound (the fixed test clock garbled it). Vulkan draws 2D pictures alpha
  blended, like the GL renderers (it only cut pixels below 66% alpha, which broke the TrueType
  console font into fragments); the font gets its own texture instead of a place in the
  small-picture atlas.
- Re-release game libraries (game API 2023, as id's quake2-rerelease-dll builds them) load and play:
  a folder with `game_x64.so` (`game_x64.dll` on Windows) instead of `game.so` gets it; the client
  game module comes from the same library. The server talks to the library through a bridge
  (`src/server/sv_game_rr.c`) that keeps engine copies of the game's entities for linking, collision
  and snapshots, maps configstrings between the re-release layout and ours, converts player state,
  commands, entity flags and effects, sends localized prints as `svc_locprint`, and lets players and
  projectiles block only traces that ask for them. Saving and loading work with them (the game's own
  JSON saves: `WriteGameJson`/`ReadGameJson`, `WriteLevelJson`/`ReadLevelJson` in the usual save
  folders), and so do level changes: a level you leave is kept and comes back as you left it
  (monsters you killed stay dead). The game's `CanSave` is asked before saving. New check `rr-saves`
  (tests/rerelease/rr_save_check.py). The client loads the re-release library too (a folder's
  `game_x64` when it has no `game.so`), so the HUD and the client side come from the same library as
  the server's game, and it predicts the player's movement with the library's own movement code: the
  server sends the re-release movement state (exact position, velocity and view-angle offsets, all
  16 movement flags, timers in milliseconds, view height) in a new player state block of our
  protocol (`PS_RR_PMOVE`, only from re-release games), so client and server move the player exactly
  alike (no prediction misses; with our movement code the client was off on every frame).
  `cl_showmiss 2` prints each axis of a miss. New check `rr-prediction`
  (tests/rerelease/rr_predict_check.py). The server's player state header carries its upper 16 flag
  bits when any is set (`PS_MOREBITS`). Not yet: bots, debug drawing, the weapon wheel and other
  re-release-only configstrings. Messages the game builds while it plays a sound, prints or sets a
  configstring are kept intact (those used to be glued onto them), and its match-details data (meant
  for an online scoreboard) is dropped instead of left in front of its next message; both broke the
  client with "Illegible server message 0x00". Monster muzzle flash 255 and the 256-item inventory
  are rewritten for our protocol. `sv_rr_msglog 1` logs every message the game sends; one the client
  could not read is logged even without it, naming the game function that wrote it. On an illegible
  server message the client prints the commands before it and the packet's bytes. `rr_edicts
  [classname]` lists the game's entities with health and position. `tools/rerelease/stock_game`
  builds id's stock game for Linux out of tree. New checks `rr-game`
  (tests/rerelease/rr_game_check.py: base1 with the stock game: walk, jump, monsters move, a railgun
  kills a soldier) and `rr-layout` (tests/rerelease/layout_check.py: the C copy of the API matches
  id's headers, 299 sizes and offsets).

### 2026-11-21

- Loading a single-player save with `cl_loadpaused` pauses the server before the level runs (it used
  to pause only once the client had connected, so the level ran a frame or two first and things in
  the air moved); the `savegame` check runs on the fixed test clock now too.
- **A modern console:** a dark see-through panel with an accent line (`con_alpha`, default 0.82;
  `con_style 0` for the classic picture; drawn solid with the plain palette fill when no game runs
  behind it), text in Hack (shipped in `baseq2/fonts`, its license beside it; `r_ttffont` picks
  another monospaced font, `""` the bitmap font; a font that isn't found falls back to Hack), a
  little smaller than the menus (`con_textscale`, default 0.8), and keys repeat while typing in it
  or in a chat line (not the console key, Escape or Enter). With a TrueType font the console's
  columns are the font's own width and its lines 13 units apart, so text reads like a terminal (no
  gaps, underscores and descenders stay on their line). TrueType text everywhere runs at the font's
  width (menus, HUD and centered texts measure it that way too), single characters go through it,
  and its texture is smoothed (it was caught by `r_nolerp_list`'s `pics/conchars.*`). Renderers get
  `DrawFillColor` (a translucent rectangle; the software renderer dithers it) and `DrawCharAdvance`;
  renderer API version 10.
- Monster navigation adds the re-release navigation files' ladders and teleporters. Ladders (in the
  player-sized mesh): monsters that size climb them, rising at a steady speed with their run
  animation (stock monsters have no climb), then step over the top; ladders down are walked off like
  ledges. Teleporters: a monster whose path goes through one is sent on like a player (the pad and
  the rogue trigger_teleport); monsters that just wander onto a pad are still ignored. A teleport
  costs next to nothing however far it goes. The path API gets `OPTECH2_PATH_LADDER` / `TELEPORT`
  and the link types `LADDER` / `TELEPORT`. The load line counts both; `g_monster_nav 2` logs climbs
  and teleports. Cache version 10. New check `ladders` (tests/nav/ladder_check.py, map
  tests/maps/make_ladder_map.py).
- Monster navigation adds the re-release navigation files' long jumps too: one-way leaps across
  gaps, flagged by length. The re-release keeps them for flyers; here the monsters that jump take
  them, up to how far each leaps (Berserker, Gunner, Infantry 192 from takeoff to landing, Parasite
  256, Mutant 320): at the takeoff they face across and jump with their own animation, at the speed
  that lands them on the far side. A monster has made a jump once it's near the landing (not only at
  its height). The load line counts leaps. Cache version 9. New check `leaps`
  (tests/nav/leap_check.py, map tests/maps/make_leap_map.py).
- Monster navigation reads the re-release's bot navigation files (`bots/navigation/<map>.nav`,
  format NAV3) and adds their barrier jumps to the mesh: one-way links up onto ledges and over
  barriers, flagged by height. Monsters with a jump of their own (Berserker, Gunner, Infantry: 40;
  Mutant, Parasite: 68) take the ones they can make: at the takeoff they face across and jump (their
  own jump animation, up or down by the path). Jumps onto spots too small for a monster's mesh
  (crates, narrow ledges), or through gaps narrower than the monster, are left out. A monster back
  at the same takeoff 1-4 s after jumping gives up and chases the stock way for 5 s. The mesh cache
  includes the file's checksum (cache version 8). `g_monster_nav 2` logs jumps; the load line counts
  them. New check `jumps` (tests/nav/jump_check.py, map tests/maps/make_jump_map.py).
- `tools/ci/run_cppcheck.sh` and `tools/ci/run_codeql.sh` run the CI scans locally; the pre-commit
  hook runs cppcheck on the staged source files and stops the commit on a finding
  (`OPTECH2_SKIP_CPPCHECK=1` skips it once). `tools/nightly_check.sh` builds, runs every check,
  cppcheck and reads the GitHub CI and alert state, writing a report to `build/nightly/` (skips
  while a game runs). README (fixed clock, headless checks, code scanning) and project page updated.
- **cppcheck style rules are on and clean:** variables declared in the block that uses them, `const`
  on pointers and arrays that are only read, no names hiding other names (arguments that shadowed
  globals renamed only inside their own function), prototypes name their arguments like the
  definitions, floats read from file and draw-list data with `Q_ReadFloat` (memcpy) instead of float
  pointer casts. The last menu item of a layout no longer bumps an unused `y`. Vulkan texture modes
  take their sampler from the table instead of its index (same values). File-format structs keep
  every field (marked for cppcheck).
- cppcheck now checks the whole engine (before, a missing `YQ2ARCH` stopped it in `common.h`, so it
  only saw the game code). Fixes from that: key events out of range are ignored and the
  controller-alt menu can't bind past the key table; the hunk allocator catches `mmap` failures
  (`MAP_FAILED`, not `NULL`); missing out-of-memory checks in lighting, PVS, Half-Life models and
  the software renderer; signed shifts that overflow (network sequence flags, map surface flags) and
  negative shifts (sound, console) made safe; unsigned values no longer compared `< 0`; map, model
  list and download filters use `strtok_r`, the console clock and save names `localtime_r`; dead or
  doubled conditions merged. Model viewer: skins kept their blue channel (it was zeroed where alpha
  belonged), a file handle leak, unterminated anim path and unchecked allocations fixed.
- **CI cppcheck:** force-includes `tools/ci/cppcheck_shims.h` (SDL version macro, a plain
  out-of-memory check), skips bundled minimp3 and HandmadeMath.
- Hunk overflow error prints its sizes with the right format (they are `size_t`; `%d` could print
  garbage on 64-bit).
- Code scanning also skips the bundled single-file libraries (stb, pl_mpeg, volk); their warnings
  are upstream's.
- Image, model, video and screen buffer sizes are multiplied in 64-bit (`size_t`), so a huge or
  broken file can't overflow the size before it is widened; float math that went through `double` by
  accident uses the float versions (`ceilf`, `fabsf`). Fixes the 90 CodeQL alerts of this kind in
  our code.
- **cppcheck fixes:** the HUD layout stops on a bad stat or loc string index instead of reading out
  of range; map list and CTF warp use the thread-safe `strtok_r`, the clock uses `localtime_r`;
  `Q_fabs` is `fabsf` (no float/int pointer cast); dead branches removed (CTF capture bonus, killer
  yaw, supertank aim, target_changelevel, grenade pause frames, a door speed assignment); lift
  marking in the nav mesh can't fail, so it isn't a check any more; a few variables renamed or moved
  into the block that uses them.
- **CI cppcheck:** knows `YQ2ARCH` and that the aarch64 runner has no SDL3 headers, skips bundled
  glad and volk, and doesn't report callback parameters that can't be `const` or the re-release API
  struct (filled by the engine, no constructor).
- **`fixedtime <microseconds>` now drives one engine clock:** each frame moves it on exactly that
  much, so scripted `delay` commands and network timers line up with the same game tick on every
  run, and the game runs as fast as the machine can. Most automated checks use `fixedtime 16667`
  (one 60 Hz tick a frame); `lift` and `monster-defs` were flaky without it, and checks run several
  times faster. Checks that time real speed or run a separate server next to the client keep the
  real clock. Key presses are timed on the same clock (a scripted `+forward` on a fast-running fixed
  clock lost part of its time).
- **`g_monster_freeze 1`:** monsters stand still (no moving, turning or attacking) but still take
  damage. The damage check uses it so the target can't step out of the line of fire.
- **Fixes from the lift code review:** a lift at the top waits for monsters on it at most 10 s more
  (an idle monster could keep it from players below forever); a monster waiting at a lift gives up
  after 8 s and asks for another way (`g_monster_nav 2` logs it); a monster gets all the way onto a
  lift before sending it (a Tank's box over the edge hit the shaft); the floor on top of a lift is
  its own mesh area, used only by requests that ride lifts and costing more, so paths don't cut
  across it, and a monster whose next corner is an open shaft waits at its edge; the game finds the
  lift by the link's ends with the reach the mesh uses, picks the nearest of several, and skips
  targeted plats; lifts placed with an `origin` key go into the mesh in the right place; plats left
  out on some skills aren't in the mesh (cache version 6).
- **README:** status (M1 done, M2 so far), downloads, re-release episodes, monster navigation
  commands, and the checks list matches `run_all.py`.
- CI: removed the Microsoft code analysis (PREfast) step from the Windows MSVC build: the action is
  unmaintained and uses workflow commands GitHub is turning off. CodeQL and cppcheck still scan the
  code.
- Code scanning, re-release client game code (`src/game/rerelease`): fixed its 137 alerts. Real
  ones: the ammo and powerup counts in the stats were read and written through a misaligned
  `uint16_t` pointer (undefined behaviour; now `memcpy`). The rest change nothing at run time:
  default member initializers on the API structs (`pmove_t`, `sv_entity_t`, `touch_list_t`,
  `shadow_light_data_t`) and the HUD's own, initialized locals, `const` references, narrower scopes,
  renamed shadowing variables, C++ casts, dead stores and a dead spectator branch removed in
  `p_move.cpp`, slerp multiplies in double. cppcheck now runs with `--check-level=exhaustive` (it
  noted it was cutting its analysis short).
- CI: tag builds no longer attach `.tar.gz` files to the release (the release zips are made by hand
  while in alpha/beta); `RELEASE_TARBALLS` in `win_mingw.yml` turns it back on. Other tag builds now
  keep their artifacts.
- **Code scanning:** results in the bundled libraries (Recast/Detour, Lua, unzip; about 480 of 1054
  open alerts) are dropped before upload (`tools/ci/filter_sarif.py` for CodeQL; cppcheck skips them
  with `-i`). Fixed the alerts in our own code: a possible negative index in the path code, `memset`
  on Recast structs (now value-initialized), C casts, missing `const`, a script allocator `realloc`
  pattern, a redundant bound in the client game stats. In the re-release client game code: a missing
  `return` after `Com_Error` (would read past the muzzle flash table) and a 32-bit multiply widened
  too late.
- **Monster navigation, lifts:** `func_plat`s (not targeted ones) go into the mesh where they rest,
  at the bottom, with a two-way link from on top of the lift to the nearest floor beside its top
  (cache version 5); `Navigation:` prints how many, and names lifts it couldn't link (7 of about 50
  in the stock maps). Requests with `OPTECH2_PATH_ELEVATOR` use them and get `LINK_ELEVATOR` at a
  lift; `nav_path` uses them too. Walking monsters ride them (`M_NavLift` in `monster/misc/move.c`):
  onto the lift when it's at their end (else wait, or call it up from the top), send it, stand still
  while it moves, step off at the other end; `g_monster_nav 2` logs each ride. Stock `func_plat`
  starts only for players (Rogue's blocked check also lets a monster that bumps into one use it).
  New test map `tests/maps/make_plat_map.py` (a balcony 320 high, a lift beside it) and check
  `tests/nav/plat_check.py`: a Berserker rides up to the player in 7 s (stock chase: 12 s) and calls
  the lift and rides down.

Fixed:

- **lifts:** a Tank stood on a lift and never started it: its steps are shorter than its feet are
  off the mesh, so the path never passed the lift's start. A link's start now counts as passed
  within 8 units across. And a lift at the top now waits while a live monster stands on it (as it
  does for players), instead of going back down with a Tank that stopped to shoot (`plat_top_wait`,
  in the save table). `plat_check.py` rides a Tank up too.

## M2 preview 2 (`m2-preview-2`, 2026-11-20 to 2026-11-21)

### 2026-11-21

- **Monster navigation, ledge drops:** the mesh gets one-way links from a floor's edge down to floor
  up to 256 units below (not into water, lava or slime, nothing in the way), found along every ledge
  when it's built (cache version 4). Walking monsters take them: at a drop's start the path says
  `WALK_OFF_LEDGE` and the monster steps off the edge, which stock movement refuses
  (`M_NavWalkOff`). Requests choose how far they drop (`drop_height`, in steps of 64). `cl_shownav`
  draws the drops; `g_monster_nav 2` logs each one a monster takes; `g_monster_nav 3` also draws
  every monster's path as it follows it (single player). New test map `tests/maps/make_ledge_map.py`
  (a 128 and a 320 ledge) and check `tests/nav/ledge_check.py`: a Berserker on the low ledge walks
  off it to the player; on the high one it stays up.
- **Monster navigation:** a mesh for each of three monster sizes (small: the player, soldiers,
  berserker; medium: tank, gladiator; large: supertank), each kept 8 units further from walls than
  the size so monsters don't scrape corners. Monsters use the smallest they fit
  (`GetPathToGoalSized` in the `optech2_server` extension, now version 2); `nav_path ... medium`,
  `cl_shownav 2` and `3` show the others. Stock maps build in about 0.4 s, once. The test map's wall
  has a narrow slot too: player-sized monsters take it, bigger ones the wide gap.
- **Monster navigation, phase 3:** walking monsters that can't walk straight at their goal follow
  the navigation mesh (`M_NavStep` in `monster/misc/move.c`: asks for a path every 0.25 s or at each
  corner, falls back to the stock chase when there's none). `g_monster_nav 0` turns it off. On the
  test map (now a low wall: seen over, not climbed) a Berserker reaches the player around the wall
  in about 8 s; the stock chase took about 14 s. New check: `tests/nav/monster_nav_check.py`.
- **Monster navigation, phase 2:** the engine answers path requests the re-release way
  (`GetPathToGoal`: start, goal, flags and move distance in; return code, next two move points, path
  length and corners out), with the request and answer in plain C with the re-release's layout and
  codes (`src/common/header/optech2_path.h`). The server hands it to the game library through a new
  `optech2_server` extension (`gi_optech2` in the game library); an older game library just doesn't
  take it. A request's `draw_time` draws the path in magenta (single player); so does `nav_path`.
  Cheat command `navtest x y z` asks for a path from the player.
- **Navigation mesh (monster navigation, phase 1):** when a map loads, the server builds a
  Recast/Detour navigation mesh from the world's solid brushes (clip brushes included, doors and
  lifts not) for a player-sized monster, in 512-unit tiles, and caches it in
  `navigation/<map>.otnav` in the game folder (under 0.2 s for stock maps; then loaded in about 1
  ms). Console: `nav_info`, `nav_path x1 y1 z1 x2 y2 z2`, `nav_rebuild`; `cl_shownav 1` draws the
  mesh in single player. Recast/Detour 1.6.0 is bundled unmodified in `src/common/nav/recast` (zlib
  license); the engine now links C++. New test map `tests/maps/make_nav_map.py` and check
  `tests/nav/nav_check.py`.
- **Scripts:** `game.state(name)` gives a table that lasts across level changes and in save games
  (stored as text in the game save, read back with no code allowed; numbers, strings, booleans and
  tables, up to 1 MB).
- **Scripts:** `game.position(player)` and `game.yaw(player)`, to spawn things in front of a player.
- **Monster definitions:** `defs/<folder>.monsters` changes stock monsters or adds new ones based on
  them (`health`, `gib_health`, `mass`, `skin`, `scale`, `damage_percent`). A new monster spawns as
  its base and keeps its own classname. New check: `tests/mod/monster_check.py`.
- **Scripts:** combat events `player_damage` and `monster_damage` (return a number to change the
  damage), `player_death` and `monster_death` (with where it died); `game.spawn(classname, x, y,
  z)`.

Fixed:

- At 60 Hz monsters missed most sounds and sight alerts: they counted for one server frame, and
  monsters think every 6th. They now count for one monster think (0.1 s); a Berserker that can't see
  the player heard a shot 6 times of 6 (before: 0 of 6).
- Loading a save fired `level_start` for the map's own spawn before the saved level replaced it; it
  no longer does.

### 2026-11-20

- **Weapon definitions:** the item files take weapon numbers, `damage`, `kick`, `pellets`,
  `spread_h`, `spread_v`, `speed`, `radius_damage`, `damage_radius`, read by the ten stock weapons
  and hand grenades (stock values when left out; Quad still multiplies). A new weapon made with
  `"base"` fires like its base with its own numbers. New check: `tests/mod/weapon_defs_check.py`.
- **Save check compares items too:** the weapon in hand, the inventory, and the item every item
  entity holds (new cheat command `iteminfo`). With the health pack bug put back it fails ("18
  without an item").
- **Scripts:** `game.use(player, item)` uses an item like the `use` command (switches weapons); the
  survival example starts with the Shotgun in hand.
- **Scripts:** new `item_taken` event, after a player really took an item. `item_pickup` is asked on
  every touch (also for items the player can't take), so counting there over-counted; the survival
  example counted 10 pickups a second standing on full ammo.
- **Example script mod `mods/survival`:** a tougher start, a Quad limit per level and a pickup bonus
  in one Lua file; `tests/mod/script_check.py` plays it.
- **Saves match items by name:** game and level saves end with a table of item classnames, and
  loading maps the saved item numbers to the current ones (inventories, the weapon in hand, items
  lying in the level). A save keeps loading when mods add or remove items; an item the game no
  longer has is dropped with a message, and a dropped weapon in hand becomes the Blaster. Saves
  without the table load as before.
- **Item definitions:** `"gives"` makes an ammo pickup add to another item (a bigger shells box that
  gives Shells).
- **Scripts:** `game.weapon(player)`.
- **Item definitions in text files:** each folder in the mod stack can have `defs/<folder>.items`,
  read in stack order, with blocks written like map entities. A block for an existing item changes
  its fields (name, sounds, models, icon, amounts, ammo, flags, rotation); a new classname copies an
  existing item (`"base"`, behaviour included) and spawns in maps by that classname. Mistakes are
  printed and skipped (`mods/DEFINITIONS.md`). New check: `tests/mod/defs_check.py`. Scripts and
  definitions share one helper for the folder order.
- Gameplay scripts in Lua 5.4.8 (bundled in `src/game/lua`, unmodified): each folder in the mod
  stack runs `scripts/<folder>.lua`, lowest first, so several mods' scripts run together. Events:
  `level_start`, `player_spawn`, `item_pickup` (return `false` to refuse); functions for printing,
  cvars and player health and items (`mods/SCRIPTING.md`). Sandboxed: no io, os, package or debug,
  no file loading, text chunks only, an instruction limit per call and 64 MB of memory. Errors are
  printed and the game carries on. Cheat command `lua <code>`. New check:
  `tests/mod/script_check.py`.
- Players joining a server get its `fs_mods` (sent just before the game folder; the local player on
  a listen server already shares it). Other clients just receive an unused cvar.
- Changing the game folder with sound off (`s_initsound 0`) no longer crashes in the music code's
  restart.
- **Dedicated server:** commands after `+map` (like `+quit`, or settings) run right away instead of
  waiting for the first player to join; `+map base1 +quit` used to never exit.
- **Stack of mod folders:** `fs_mods` lists folders to load above `baseq2` and below the `game`
  folder, lowest first (`+set fs_mods hires,testmod`; space, comma or semicolon separated, up to
  16). A later folder's files override an earlier one's, the game library comes from the highest
  folder that has one, and writes still go to the game folder (or `baseq2`). Paths, `baseq2`, the
  game folder and repeats are skipped. Changing it in the console rebuilds the search path (latched
  while a server runs, like `game`). New check: `tests/mod/stack_check.py`.
- Going back to `baseq2` from a mod no longer makes the data folder (e.g. the Steam folder) the one
  configs and saves are written to; it's the user's folder again.
- The test mod also changes a HUD element (a "TEST MOD" label through the status bar layout) and
  player movement (jump speed 400 instead of 270, about twice as high, with prediction following
  it). `tests/mod/mod_check.py` compares it with the stock game: jump height, prediction misses and
  the label on screen.
- Code review fixes:
  - game libraries built against the old headers (mission packs, third-party mods) that call the
    engine's player movement get the server's air acceleration, not a value read past their struct;
  - `cl_showspeed` works again with the game library's movement (it read the engine's unused copy);
  - a client without a mod's game library skips that mod's effects (types 200 and up,
    `TE_MOD_FIRST`) instead of dropping from the server; `fxtest` only sends those types;
  - the `cl_perf` overlay can't write past its 24 lines on machines with many cores;
  - CMake builds with MinGW link `game.dll` statically, like the Makefile;
  - item names past the HUD's 256 slots: their parking slots are reset each level and reused oldest
    first;
  - a `target_changelevel` without a map no longer crashes the server;
  - the Windows release script copies the mission packs' own `CHANGELOG`;
  - clearer console message when a game library's effects extension can't be used.
- **Website:** a looping clip of 1,000 soldiers on the stress map at the top, questions and
  requirements, a table of new commands, credits, a site icon, a Quake II 64 link preview image and
  live build badges (also in the README).
- **`CONTRIBUTING.md`:** building, the checks, code style, `CHANGES.md` entries and pull requests.
- `tests/maps/make_stress_map.py --soldiers N --name NAME` builds bigger fights (the website clip
  uses 1000).
- **CI fixes from the first builds on `main`:** the C++ HUD code builds with MSVC (its spelling of
  the C++20, forced-include and warning options), and the macOS app bundle launches `OpenTech2`
  instead of `quake2`.
- CI: the build workflows (Linux x86_64 and aarch64, Windows MinGW and MSVC, macOS) and CodeQL run
  on pushes to `main` (they were set to a `master` branch, so pushes built nothing). Coverity only
  runs when started by hand.
- Yamagi's changelog renamed `CHANGELOG.old`; OpenTech2's own changes are in this file.
- **`SECURITY.md`:** what counts as a security problem in the engine and the game library, and how
  to report one privately.
- **Website:** the M1 download is replaced by the M2 preview (an interim build with the new names).

Fixed:

- Loading a save made since items are matched by name left health packs without their item ("Health"
  has no classname, and the save's table wrote an empty name), and touching one crashed. The table
  writes `*` and the pickup name for such items, saves with the empty names load correctly, and
  touching an item-less entity no longer crashes.
- The HUD showed during Quake II 64's camera scenes and level ends; like the re-release, it is
  hidden in intermissions on Quake II 64 levels and in deathmatch.

## M2 preview 1 (`m2-preview`, 2026-11-20)

### 2026-11-20

- **Windows:** `game.dll` is linked fully static, so its C++ runtime and winpthread are inside it
  (it needed `libwinpthread-1.dll` from MinGW). Cross-built and run under Wine: the client game
  module, movement and effects load from `game.dll`.
- **Test mod (`mods/testmod/`):** the Test Gun, a new weapon with its own effect (temp entity 201, a
  double helix drawn by the mod's client code), built from the game source with no engine change.
  `tests/mod/mod_check.py` builds it, checks no engine source is touched, and plays it (also in
  `run_all.py`).
- Entity events (footsteps with material sounds, item respawn, teleport, falling) run in the game
  library too (`src/game/cgame_fx/fx_events.c`, effects extension version 5: `EntityEvent`). All
  client effects the server triggers now come from the game library when it has the extension; the
  engine's copies remain as the fallback.
- Entity trails and flying lights (rocket, grenade, gib, blaster, BFG, flies, flags, tracker,
  ionripper, plasma) run in the game library too (`src/game/cgame_fx/fx_trails.c`); the engine's
  block became `CL_EntityTrails`, and effects extension version 4 adds `EntityTrails`, called for
  each drawn entity with effect flags.
- Muzzle flashes (players' `svc_muzzleflash`, monsters' `svc_muzzleflash2` / `3`: light, sound,
  smoke) run in the game library too (`src/game/cgame_fx/fx_muzzleflash.c`); effects extension
  version 3 adds `ParseMuzzleFlash` and gives entity angles with positions (`EntityState`).
- The stock temp entity effects (explosions, sparks, blood, beams, lasers, railgun, steam,
  widow/nuke effects... all 65) now run in the game library (`src/game/cgame_fx/`, copied from the
  engine's `cl_tempentities.c` and the particle helpers they use), through the effects extension,
  now version 2: it adds models, entities and lights to draw, client state (time, view, gun
  position), cvars, the palette, entity positions, level-load registration, per-frame effects and
  clearing. A mod changes or adds effects there; the engine's copy stays as the fallback for game
  libraries without the extension.
- **Effects extension (M2 step 4, part 1):** a game library can draw temp entities itself through
  `OPtech2_GetExtension("optech2_fx")` (`src/common/header/optech2_ext.h`): the engine hands it
  message reading, particles, dynamic lights, sounds and a world trace; temp entities go to the
  library first, so it can add its own types and replace stock ones, and the rest keep the engine's
  effects. New cheat command `fxtest [type]` sends a temp entity in front of the player; the client
  game check now draws its own type 200 through the extension.
- `give all` no longer gives the CTF runes and flags, as in the re-release: the Strength rune made
  every shot play its quad-like sound.
- **Renamed to OpenTech2:** executables `OpenTech2` / `OpenTech2.exe` and `OpenTech2-server` (no
  `quake2.exe` wrapper any more), window title, renderer names, user folder
  (`~/.local/share/OpenTech2`, `Documents\OpenTech2` on Windows, `~/.opentech2`), README, website
  and CI package names. The GitHub repository keeps its name.
- The game library's player movement is a plain build of `src/common/shared/pmove.c` (both binaries
  build with hidden symbols, so each keeps its own copy), and its engine extensions live in
  `src/game/g_extension.c`. The client finds the game's movement whenever it opens the game library,
  also without a client game module.
- `tests/run_all.py` runs every check and prints one summary (`--headless`, `--quick`, `--only`,
  `--list`). Known gaps are listed in `TODO.md`.
- **Smoother lifts:** prediction moved the player against a lift one tick behind, a correction of
  about 3 units every frame while riding (the jitter on elevators, also in stock Quake II). Replayed
  commands now see moving brush models moved on by their speed, and the player is carried with the
  one under their feet (`cl_predict_movers`, on by default). On the lift test map the error while
  standing drops from about 3.4 to under 1 unit, and by about 85% in total. New:
  `tests/maps/make_lift_map.py`, `tests/pmove/lift_check.py`.
- **Player movement is game code:** the shared movement code (`src/common/shared/pmove.c`) is
  compiled into the game library, the game runs its own copy, and the client predicts with the game
  library's copy (`OPtech2_GetExtension("optech2_pmove")`, falls back to the engine's copy for games
  without one). A mod that changes movement now keeps prediction working. `pmove_t` carries
  `airaccelerate` instead of an engine global; the underwater sound filter is decided by the client
  from the view position. New check: `tests/pmove/pmove_check.py`.
- **Videos:** the CMake build now plays FFmpeg videos (`.ogv`, `.mpg`, `.avi`), as the Makefile
  build did (`AVCODEC_SUPPORT`, on when FFmpeg is found). The re-release's videos (Theora 1080p at
  60 fps) played for one second and stopped: their empty "repeat frame" packets now repeat the last
  frame instead of ending the video. Decoding and scaling use all cores, and a video that falls
  behind skips frames instead of slowing down, so it keeps real time with its sound.
- Game menu lists the episodes of the game data (from its mapdb.json), like the re-release: with the
  re-release data (`-datadir ".../Quake 2/rerelease"`) that is Quake II, Call of the Machine, The
  Reckoning, Ground Zero and Quake II 64. Picking one asks for the skill, then starts it with the
  data's own start command (intro video and first map), or at its first map if the data has none.
  Data without episodes keeps the easy / medium / hard menu.
- `func_eye` (Call of the Machine) spawns as a static brush model and `target_poi` (re-release
  objective marker) is removed, instead of both being reported as unknown.
- **The game library has its own client game module:** the HUD code of id's Quake II re-release
  (cg_main, cg_screen, p_move; github.com/id-Software/quake2-rerelease-dll commit 8dc1fc9, GPL 2) is
  built into it as C++20 (`src/game/rerelease/`, unchanged except three marked lines in q_std.cpp;
  build settings in `optech2_prelude.h`). The HUD now comes from that module by default; it draws
  the same as the built-in HUD (stock screenshot check pixel-identical). The game library links the
  C++ runtime (statically on Windows).
- **Client game modules (re-release cgame API 2022):** when a map starts, the client loads
  `GetCGameAPI` from the game library (or from the library named by `cl_cgame`) and hands it the
  engine's imports (configstrings in re-release numbering, cvars, zone memory, timing, client names,
  key bindings, pictures, strings). A loaded module draws the HUD, layouts, inventory and center
  prints; without one the built-in HUD is unchanged. Strings use the console font for now;
  localization returns the text as is.
- **Client game check:** `python3 tests/cgame/cgame_check.py` builds a small test module
  (`tests/cgame/test_cgame.c`), loads it on base1 and checks every value it reads back from the
  engine.
- **`cl_perf 1`:** performance overlay (top left, averaged over half a second): frame rate and frame
  time (average and worst), engine server and game time per tick, client and render submission time
  per frame, entities / lights / particles drawn, the game's and the whole system's CPU load, the
  load of every CPU core and of the game's busiest threads (by name), GPU load and video memory, GPU
  edge / hotspot / memory temperature, core and memory clock, power and fan speed (Linux; GPU values
  need amdgpu). Note: with `busywait 1` the frame limiter spins, so the game shows about one full
  core.
- cvar_t has the re-release layout (M2 groundwork for re-release client game modules): `modified`
  counts changes (engine code still treats non zero as changed), new `integer` field kept equal to
  the value, YQ2's `default_string` moved after it.
- Dependabot no longer checks the mission pack submodules (upstream code); it still checks GitHub
  Actions versions for the Windows build.
- **Project web page in `docs/` (GitHub Pages):** progress, what M1 changed, limits table,
  screenshots, downloads.

Fixed:

- With the client game module, names of items past the re-release HUD's 256 (mission pack, Quake II
  64 and mod items) showed another item's name. Stats the layout shows as text are now converted to
  the re-release configstring numbering, and strings without a slot there are parked in spare
  general slots.
- With the client game module, quick center messages fell behind the game (Quake II 64's "5... 4...
  3..." countdown ended seconds after the explosion): the re-release HUD queues each message for
  `scr_centertime`. A message that arrives while the previous one may still be up now replaces it at
  once, as in stock Quake II; messages sent together (within 0.2 s, e.g. "Transfer pump online." +
  "Valve opened." in Quake II 64) still queue so none is lost, and a lone message still types out.
- Quake II 64's second level (q64/complex) crashed on load (division by zero): its lights use the
  re-release's extra light styles 12-14, which weren't defined. Added them, and a light whose style
  is empty no longer crashes.
- The end of a video repeated old sound (a long note): once the decoded sound runs out the decoder
  now gives silence.
- Quake II 64's intro waited about 7 s after its camera scene. The re-release `target_changelevel`
  flags 16 (no end-of-unit screen) and 64 (leave at once) are now followed.
- With the client game module, a center message left a bar in the top-left corner (the console
  separator line it echoes, shown as a notify line). The module now handles center messages alone
  and the notify area is cleared after its echo, as the built-in center print does.
- Re-release map messages showed as keys (`$map_shoot_barrels_to_make_them_explo_0`). `Q2Game.kpf`
  (the re-release's localization and UI files) is now loaded from the data dir instead of the
  working directory, center and console prints with a `$key` are localized, and the client game
  module's `Localize` fills in the text and its `{}` / `{N}` arguments (shared with `svc_locprint`).
- The client game module's HUD was missing at HUD scale 2 and up (1440p, 4K): the engine passed the
  HUD rectangle in pixels, but re-release modules expect HUD units (pixels / scale) and multiply by
  the scale themselves. The cgame check now runs at scale 2.
- Quake II 64's intro (a camera scene ending in a level change) went to `maps/(null).bsp`:
  `target_changelevel` ignored being used without an activator, and pressing a key during the camera
  left the intermission before a next map was set. A key press now only leaves an intermission that
  has a next map (as in the re-release), a level exit without one stays put, and the intro goes on
  to q64/outpost.

## M1 (`m1`, 2026-11-20)

### 2026-11-20

- **Raised client limits:** render entities 512 to 4096, particles 4096 to 16384, explosions, beams
  and lasers 64 to 256, sustained effects 32 to 128, sound channels 32 to 128, queued sounds 128 to
  512.
- **Code style:** `.clang-format` (id style: tabs, Allman braces, return type on its own line) and a
  pre-commit hook in `.githooks/` that formats only the changed lines. Enable once per clone: `git
  config core.hooksPath .githooks`.
- Dynamic lights raised from 32 to 128 (GL3, GL4, GL1 and software renderers; Vulkan still uses the
  first 32). The per-surface light mask is now 4 words, sent to the GL3/GL4 shaders as a uvec4.
- `cl_testlights N` spawns N test lights (1 still means all of them).
- **Map loader:** removed the unused MAX_MAP_* bounds. Submodels are allocated per map (limit is now
  the model configstrings, MAX_MODELS - 1, with a clear error). A `.ent` override file can be any
  size (was lump size + 256 KB, larger files overran the map memory). Maps with more than 256 areas
  now fail with a clear error instead of overflowing the network area bits.
- **Mod list:** no longer stops at 32 mods.
- Entities per client frame raised from 256 to 1024, and now enforced: before, a frame with more
  than 256 visible entities could overwrite older frames the server deltas from. Client entity
  buffer raised from 1024 to 16384 to hold 16 such frames.
- Window title and renderer banner show the OPtech2 version (were still showing the upstream
  8.71RR16).
- **Multiplayer check:** `python3 tests/multiplayer/mp_check.py` runs a dedicated server and two
  hidden clients on q2dm1 and checks joining, chat both ways, seeing each other and movement (~40 s,
  no windows).
- **`delay <ms> <command>` console command:** runs a command later without holding up the command
  buffer (a long `wait` chain blocks the commands a server sends while connecting).
- Images (HUD pics, icons) per map raised from 256 to 2048. This moves the configstrings, so the
  network protocol is now 2025 (was 2024); older OPtech2 builds and saves will not match.
- `sv_tickrate` (server frames per second, default 10, applies from the next map): the server steps
  at that rate and protocol 2025 tells clients, which time interpolation by it. The game code still
  assumes 10, so leave it at 10 until the game is converted.
- **Game runs at any `sv_tickrate`:** physics steps by the real frame time, while thinks, monster
  and weapon frames and player animation keep their 0.1 s pace (`level.framenum` is now a 10 Hz
  counter, `level.ticktime` is one server frame). Lava/slime damage stays per 0.1 s. At 60 Hz,
  monsters still move in 0.1 s steps (client smoothing comes next). `sv_tickrate` is latched: set it
  before starting a game.
- Multiplayer check takes `--tickrate N`.
- **Client smoothing for high tick rates:** monsters and other things that move, turn or animate
  every 0.1 s have each change spread over the time since their previous one (at most 100 ms), so
  they move every frame at 60 Hz instead of jumping every 6th frame. Movement and animation frames
  are timed separately. Same result as before at 10 Hz. `cl_smoothmovers 0` turns it off.
- **Smoother view at high tick rates:** view bob, view and gun offsets, gun sway and damage/pickup
  flashes now update every server frame (their per-step amounts scaled to the frame time) instead of
  every 0.1 s. Weapon model animation frames are spread over 0.1 s like monsters
  (`cl_smoothmovers`). Lava/drowning and falling damage, player model animation, weapon kick and
  menu updates keep the 0.1 s pace.
- **Monsters at high tick rates work like the re-release:** they think every server frame and move
  and turn a share of each 0.1 s step (distances and yaw speed scaled), while animation frames,
  frame actions (firing, sounds), attack checks and random direction changes keep their 0.1 s pace.
  Monsters now move every frame on the server, not only through client smoothing.
- **Weapons at high tick rates (re-release style):** the weapon runs every server frame and fires as
  soon as an idle, ready weapon is told to fire or switch; animation frames and fire rates keep
  their 0.1 s pace (a weapon that just fired stays busy until its next frame). Press-to-shot delay
  at 60 Hz: 16-34 ms (was up to 100 ms). Recoil lasts until the next weapon frame.
- Tick rate check also compares fire rates of 8 weapons (ammo used while firing for 3 s).
- **`g_damagelog 1`:** prints every hit (time, attacker, target, damage, means of death), for tests.
- **Damage check:** `python3 tests/tickrate/damage_check.py` fires every weapon at a supertank for 3
  s at 10 and 60 Hz and compares damage per ammo (~4 min, no windows). Result: identical except
  rocket/grenade splash within 6%.
- Default tick rate is now 60 Hz (`sv_tickrate 60`). Set `sv_tickrate 10` before starting a game for
  stock timing. Multiplayer check defaults to 60 too (`--tickrate 10` for stock).
- **AI changes from the re-release:** monsters turn twice as fast when the enemy is right next to
  them (no endless circle-strafing); they see in a wider cone (about 107 degrees each side, was 73),
  except ambush monsters that have not seen an enemy (narrower); after first spotting someone they
  wait 0.6 s before firing (plus 0.4 s on easy, 0.2 s on medium); monsters pushed off their
  point_combat walk back to it; with a clear line to their goal they step straight at it instead of
  zig-zagging along the 8 chase directions; things stuck inside a solid stop building up velocity.
- **`sv_netstats 1`:** the server prints each client's traffic once a second (bytes and packets each
  way, frames held back by the rate limiter).
- **Packet splitting:** network messages bigger than 1200 bytes (connect gamestate, big full
  updates) go out as several UDP packets and are put back together on the other side, instead of
  relying on IP fragmentation that routers often drop. A lost fragment loses that one message, like
  a lost packet; reliable data is sent again as usual. Only used with clients on our own protocol;
  never over loopback (single player).
- `sv_netstats` also prints messages split per second and the largest split message; new client
  command `cl_netstats` prints the connection's totals (incl. messages reassembled and fragments
  thrown away).
- **`net_fragmentloss N` (testing):** throw away N percent of outgoing fragments to simulate a bad
  network.
- **Packet splitting check:** `python3 tests/multiplayer/split_check.py` fills base1 with 400
  shards, forces full updates (~13 KB, 11 fragments) and checks a clean and a 25% fragment-loss run
  (~1.5 min, no windows).
- **Limits test map:** `python3 tests/maps/make_limits_map.py` writes and compiles (ericw-tools 2.x:
  qbsp -qbism, vis, light with decoupled lightmaps) a 12288 unit hall with 320 brush models and 300
  sound speakers into `build/maps/optech2_limits.bsp`. `python3 tests/maps/limits_check.py` loads it
  and checks: extended QBSP load, over 256 models and sounds received and loaded, player placed and
  walking beyond +-4096, screenshots lit (~30 s; `--renderer gl3` uses a real window and saves the
  shots to `docs/screenshots/`).
- **`cl_configcounts`:** prints how many model and sound configstrings the client got and loaded,
  with the highest index.
- **Limits map:** a sealed shadow room (one low light, a thin post) and `--luxel N` (0 = no
  decoupled lightmap). Checked: GL3 draws the decoupled BSPX lightmap; a 4 unit lightmap gives a
  sharp post shadow, the stock one a soft blob
  (`docs/screenshots/m1_bspx_lightmap_stock_vs_4units.png`).
- **`python3 tools/get_ericw_tools.py`:** downloads the tested ericw-tools release (2.0.0-alpha11,
  Linux/macOS/Windows, sha256 checked) into `build/tools/ericw-tools/`, which the map scripts use by
  default. README section "Map tools" pins the version.
- **Savegames use a tagged format (version "OPT2-1"):** every saved field (517 across entities,
  clients, level and game) is stored with its name, kind and size, then matched by name on load.
  Saves keep loading after code changes: new fields keep their defaults, removed or resized fields
  are skipped. Old Yamagi saves ("YQ2-x") still load if they come from a build with the same game
  structures; otherwise the load stops with a message saying so (it showed a meaningless "bad string
  length" error). Level saves are ~12% smaller.
- `tools/gen_save_fields.py` generates the field table (`src/game/savegame/tables/savefields.h`)
  from the game headers; run it after changing a saved struct (the pre-commit hook refuses a stale
  table). Pointers it does not know stop it, so none are lost silently.
- **Save check:** `python3 tests/savegame/save_check.py` saves on base1 (health, weapons, spawned
  soldiers), loads in the same session and in a fresh game, and compares player and all entities
  exactly (paused around the snapshots); `--save-to DIR` / `--load-from DIR` test saves across
  builds.
- **WAV sounds:** 24 bit, 32 bit and 32 bit float samples (and the WAVE_FORMAT_EXTENSIBLE header
  most tools write) load; they are turned into 16 bit at load. Before, float/extensible files were
  refused, and 24 bit went to OpenAL as 8 bit mono (noise).
- `soundlist` shows the right length with the SDL sound backend (it printed output samples as
  milliseconds: 1 s showed as 22 s).
- **Sound demo to listen to:** `tools/install_test_content.py` also installs 9 clips (8 bit 11 kHz
  up to 24 bit and float, 96 kHz, stereo ping-pong and pan sweep, a 30 s piece) and
  `optech2_sound_demo.cfg`, which plays them in order with a label each (`exec
  optech2_sound_demo.cfg`, ~70 s).
- **Sound check:** `python3 tests/sound/sound_check.py` writes WAVs (8/16/24/float, 11-96 kHz,
  mono/stereo, a 3 minute file), loads them through OpenAL and SDL and checks length, channels and
  volume (~15 s per backend, no sound output).
- **True-color texture check:** `python3 tests/maps/texture_check.py` builds a room textured only
  with PNG/TGA images (300x200, 1024x1024, 4096x4096; no .wal files) and checks GL3 (`r_retexturing`
  1 and 0) and the software renderer. All load at their own size. The software renderer turns them
  into the 256 color palette (colors it lacks, like magenta, come out wrong).
- IQM models (Inter-Quake Model v2), the project's standard animated model format: skeleton, blend
  weights and animations are baked into frames at load (like MD5/MDR), each IQM animation becomes a
  frame group named after it. An `.iqm` next to a stock model of the same name replaces it.
  Little-endian systems only. Limits: 2048 vertices and 4096 triangles per model (shared with the
  other formats).
- **`misc_model` spawnflag 1 (ANIMATE):** loops `count` frames starting at `frame`, `wait` seconds
  per frame (default 0.1). Saves keep working (think function in the save tables).
- **`python3 tools/install_test_content.py`:** builds the test maps and the IQM test model and adds
  them to your game folder (only `maps/optech2_*` and `models/optech2/`; config and saves
  untouched), then prints the commands to play them: `optech2_iqm` (IQM showcase, still and looping
  animated models; `--extra model.iqm` adds your own), `optech2_limits`, `optech2_stress`.
- `gun_model` takes a full model path with extension (any format) besides the old
  `models/<name>/tris.md2` short form.
- **IQM check:** `python3 tests/models/iqm_check.py` writes a two-bone test model
  (`tests/models/make_iqm_test.py`) into a small map, loads it and checks the bent frames
  (`--renderer gl3` saves `docs/screenshots/m1_iqm_test_model.png`).
- **Entity limit raised:** `MAX_EDICTS` 2048 -> 8192, `maxentities` default 1024 -> 8192 (both
  clamped to 8192; a map may use up to that many).
- **Faster with thousands of entities:** pushers (doors, lifts, rotators) only test entities the
  area tree has near their move instead of every entity (same order, so blocking is unchanged); the
  server's area tree splits down to 256 unit cells, 8 levels deep (was always 4 levels). Stress map
  (3800 entities): server frame 0.85 ms idle / 3 ms in a 300 soldier fight at 60 Hz, ~550-700 fps.
- `host_speeds` reports in milliseconds with two decimals (was whole ms) and only prints for passes
  that ran a game or render frame; it repeated stale game times before.
- **Stress test map:** `python3 tests/maps/make_stress_map.py` (6144 unit room: 3000 items, 500
  rotating pillars, 300 soldiers, spawn closet) and `python3 tests/maps/stress_check.py` (GL3
  window, ~1 min: frame times idle and in a fight, base1 for comparison; needs >= 60 fps and a
  server frame under 16.7 ms).
- **Network check:** `python3 tests/multiplayer/net_check.py` measures KB/s per player at 10, 40 and
  60 Hz (idle, fight, 30 soldiers); `--rate-limit N` tests the limiter (~45 s per tick rate, no
  windows).
- **`playerinfo` cheat command:** prints game time, health, ammo and position on one line (for
  tests).
- **Tick rate check:** `python3 tests/tickrate/tick_check.py` runs base1 at 10 and 60 Hz and
  compares door speed, machine gun fire rate, rocket speed and berserker run speed (~40 s, no
  windows).

Fixed:

- Two clients started in the same second on one machine got the same qport, and the server treated
  them as one player. The qport now mixes in the process id.
- The server only sent the first 32 player stats; all 64 the game provides now reach the client.
- Doors, lifts and trains lost distance at high tick rates (a door stopped 3 units short of open and
  closed at 60 Hz). Pushes are still rounded to 1/8 unit, but the rounded-off part now carries into
  the next push.
- In single player the server only stepped on client network frames. With vsync on a 144 Hz monitor
  that was ~48 per second, so a 60 Hz server lost frames: game time ran ~6% slow and monsters
  stuttered. The local server now steps on its own clock (game time 4.98 s per 5 s real, was 4.68).
- Gun model jittered while turning at high tick rates. The sway used one server frame of view turn
  scaled up 6x; how many inputs land in a frame varies (0-3), so it jumped between 0 and 52 degrees.
  It is now smoothed over 0.1 s (21-28 degrees in the same turn, like stock at 10 Hz).
- Chaingunners (and other strafing monsters) slid sideways 3x too far and fast at 60 Hz. The
  sidestep cap is 8 units per 0.1 s, now split across server frames (re-release does the same).
  Rogue turrets turn at their 0.1 s speed too.
- The bandwidth limiter assumed 10 Hz (it summed the last 10 messages as "one second"), so at 60 Hz
  clients got 6x their `rate`. It now sums one second of messages at any tick rate. Server cap on a
  client's `rate` raised from 15000 to 100000 bytes/s; client default `rate` raised from 8000 to
  50000 (a 60 Hz fight is about 11-26 KB/s).
- With more than 1024 visible entities the server sent the 1024 with the lowest numbers, so monsters
  spawned after many map items were invisible. It now sends the nearest 1024.

## M0 (`m0`, 2026-11-20)

### 2026-11-20

- Forked from Yamagi Quake II Remaster (511b7b0e).
- Project named OPtech2 (Open Tech 2).
- **One-command build:** `cmake --workflow --preset default` (Vulkan renderer off).
- Screenshots from the GL3 renderer are captured at the end of the next frame, before the buffer
  swap. Before, they could come out black or stale.
- **`teleport x y z pitch yaw roll`:** the cheat command can now also set the view direction.
- **Screenshot regression check:** `python3 tests/screenshots/screenshot_check.py` (add `--update`
  to save new references).
- Timedemo now also prints frame-time stats (average, median, 95th and 99th percentile, worst) in
  ms.
- **Benchmark:** `python3 tests/benchmark/benchmark.py` plays the stock demos and compares with
  `tests/benchmark/baseline.json` (`--save-baseline` to replace it).
- Map loader accepts only Quake 2 (IBSP 38, extended QBSP/XBSP, BSPX) and Quake 3 (IBSP 46) maps.
  Quake 1, Hexen 2, Half-Life, Daikatana, SiN, Heretic 2, Kingpin and Doom map support removed.
- Fixed an uninitialized lump count when a map file has an unknown format.
- **Pack files:** only Quake 2 PAK and PK3/ZIP (pk2, pkz) are loaded. Quake 1/Half-Life WAD,
  Anachronox DAT, SiN and Daikatana pack formats removed.
- Network protocols 25 (Quake 2 test demos) and 51 (Heretic 2 demo) removed. Stock Quake 2 (26, 31,
  32, 34), re-release (2022, 2023) and OPtech2 (2024) remain.
- **Renamed to OPtech2 (v0.1.0-dev):** executables `optech2` and `optech2ded`, window titles,
  console banner and crash report. User data now lives in `~/.local/share/OPtech2` (was `YamagiQ2`).
