# TODO

Known gaps and cleanups, beyond the milestone plan. Add to it when leaving
something unfinished; remove an entry in the commit that fixes it.

## Code quality

- **`cl_perf` overlay is Linux-only, GPU stats AMD-only** (`src/client/cl_stats.c`
  reads `/proc` and amdgpu's sysfs). Plan for one look on every platform:
  1. Split it: the overlay (layout and drawing, no OS code) and a stats layer
     per platform filling one shared record; a value a platform can't give
     shows a dim "-" in a fixed row, the layout never changes. First step:
     Linux only, same values, nothing visible changes.
  2. GPU frame time from the renderer itself (GL timer queries, Vulkan
     timestamp queries): works on every vendor and OS, the main GPU number;
     vendor load/VRAM/temperatures become extras where available.
  3. Windows stats layer: `GetProcessTimes` / `GetSystemTimes`, thread times,
     `GetProcessMemoryInfo`, DXGI `QueryVideoMemoryInfo` for VRAM (any
     vendor); test in Wine and CI.
  4. macOS stats layer: `getrusage` / `host_statistics`, `task_info`,
     `task_threads`; CI compiles it, nobody here can run it.
  Linux extras: NVML for NVIDIA load/VRAM beside amdgpu's sysfs.
  Look: a compact panel in the top right corner, in a smaller font, instead
  of covering the top half of the screen.
- **Re-release content fixes have no common home**: Quake II 64 changelevel
  flags, Q2Game.kpf / localization paths, map key handling. Fold them into the
  data-driven definitions.
- **`tests/run_all.py` isn't on CI yet**: add `run_all.py --headless` to the
  Linux workflow (needs the game data, so probably a self-hosted runner; the
  nightly check runs it locally meanwhile).
- **Definitions are numbers only**: weapons take numbers for the ten stock
  weapons and hand grenades (not fire rate, not the mission pack weapons);
  monsters take health, mass, skin, scale and damage, not speed, attacks or
  AI. A new monster's base must be a stock one.
- **Scripting API is small**: three events and player functions. Grow it with
  the data-driven definitions (entities, damage, think, spawn).
- **Monster navigation, phase 4**: lifts, ledge drops and the re-release
  `.nav` files' barrier and long jumps, ladders and teleporters are done
  (monsters climb with their run animation: there's no climb animation).
  Left: trains and doors as lifts, and `.nav` links onto spots narrower than a
  monster's mesh (crates, narrow ledges) that only bots can use.
- **GL3 reports every texture as having alpha**: solid and alpha formats
  are both `GL_RGBA`, so `GL3_Upload32` always returns true.
  Only `imagelist` shows it; return whether a pixel below 255 alpha was seen.

## Re-release support

- Re-release HUD pictures with partial alpha draw solid: no renderer has a
  see-through picture call (`Draw_FillColor` only does boxes). Fully
  transparent ones are skipped. Needs a renderer API addition (all five).
- Re-release bots (deferred, the last open item of the re-release parity
  list): the re-release keeps its bot brain in the engine (`Bot_RegisterEdict`,
  `Bot_MoveToPoint`, `Bot_FollowActor` and the game's `Bot_*` exports), so its
  games' bots need an engine-side bot AI on our navigation mesh (moving,
  following, picking items and targets). Only for re-release games' deathmatch
  and coop bots; our own game has its own bots. Pick it up with the next
  multiplayer work (after M3, or as part of M5), when the nav mesh has had the
  lift, jump and ladder work it needs for players too.
- Quake II 64: `hackflags` key ignored (monster/camera behaviour), camera
  scenes can't be skipped.
- Re-release `CS_CD_LOOP_COUNT` (map music loop count, "0" on Quake II 64
  maps) reaches the client but isn't used: its meaning isn't known (the
  original's cd_loopcount switched to track 11 after that many loops).
- Debug drawing: `info_world_text` (world text) not tried on a map yet; text
  size and the static text's angles are ignored (always console size, facing
  the view); remote clients don't see it (kept in the local process).

## Effects (M2 step 4)

- Done: temp entities, muzzle flashes, trails, events, entity drawing
  (AddEntityModels, 2026-11-23), the view weapon (AddViewWeapon, with
  powerup shells) and shadow lights (AddShadowLight, 2026-11-24) all run in
  the game library.
- Re-release shadow lights (RF_CASTSHADOW, game library's AddShadowLight
  since fx ext 8) light as plain dlights with the map's intensity (1.3-5)
  as the dlight's radius, so they barely show (upstream did the same).
  Real shadow lights (radius, cone, shadow maps) belong to M3 renderer work.
- Flaky: `q2arpg` check failed once in the full suite (save loaded 15 units
  off the saved spot, 2026-11-24), passed 3/3 alone. Watch it.
- `fxtest` only sends position + direction; stock types with other data
  can't be sent with it.

## Menus (M2)

- Done 2026-11-24: every stock menu is a data page (`stuff/menus/*.menu` +
  Lua, `src/client/menu/datamenu.c`, `menu_lua.c`, `menustyle.c`; reference
  `mods/MENUS.md`; check `data-menus`), plus options > game and HUD; the
  stock C menus stay as `menu_builtin <name>`.
- Left: the classic picture main menu is still C (`main.menu` only applies in
  the re-release look); the join server "searching" popup is the classic
  text box in both looks; the video page's multisampling cap
  (`vid_msaa_max`) comes from GL3 only, Vulkan lists every count.
- Later: game library menus in C through an extension hook (draw + keys),
  for libraries like q2arpg that want their own; engine/data menus stay the
  fallback for re-release games.

## Monster AI

- **Monsters get stuck on corners a lot** (riz, 2026-11-30). Look at how a path
  corner is turned: the steering target probably sits on the corner itself, so a
  wide monster scrapes the wall. Ideas: aim past the corner (offset by the
  monster's radius), Detour's corridor smoothing (`findStraightPath` with area
  crossings), and the stuck-step-around fallback triggering earlier. Repro first:
  which maps and monsters (classic or re-release data, q2arpg?).
- **Exploding barrels sometimes lose the explosion** (riz, 2026-11-30): the
  pieces fly (physics debris) but the explosion sprite/effect doesn't show.
  Check `barrel_explode` against the effect it sends (TE_EXPLOSION1 vs the
  re-release's) and whether the debris spawn uses up the temp-entity/effect
  slot in the same frame; which data and game library it happens on.

- FindTarget keeps a noise or sight for FRAMETIME * tickrate framenums, and
  framenum counts at 10 Hz, so 0.6 s at 60 Hz (stock: one think). Narrowing
  it to 1-2 framenums breaks hearing (monster-nav check): the monster hears
  in the first frame and sets the noise as its enemy, but never reaches
  ai_run (the stand-to-run hand-off loses the sound target at 60 Hz; a
  re-hear within the window rescues it). Fix the hand-off, then narrow the
  window (code review, 2026-11-23).
- Clear-shot checks (M_CheckClearShot) are in for soldier, gunner, infantry,
  gladiator (and Xatrix's), iron maiden, parasite, tank and supertank. Left:
  shambler lightning offset search (our shambler is a different port),
  Gunner Commander (not in yet).
- Active dodging is in (M_CheckDodge, shared M_MonsterDodge for soldier,
  gunner, infantry, medic, iron maiden, brain). Left: the Xatrix soldiers
  (soldierh) keep their own duck-only dodge (no duck / sidestep callbacks);
  gekk and stalker keep theirs; berserker had the shared one already.
- Per-monster re-release tweaks done: soldier, tank, mutant, medic, iron
  maiden, hornet (incl. Quake II 64's), supertank grenades, stalker, carrier,
  gekk; infantry cocking and run-and-shoot, tank dropped arm (both only
  with the re-release data, detected at run time). Not ported: flyer pinning (part of the re-release's alternate flying), boss attack
  checks via M_CheckAttack_Base (same numbers as ours), Makron health bar
  handover (we have no boss health bars).

## Prediction

- Jumping on a moving lift could miss a tick around takeoff and landing
  (client and server disagreeing for a tick). The `lift` check on the fixed
  test clock now shows under a unit both standing and jumping; confirm in play
  at a real frame rate before dropping this.
- Re-release games, riding trains and lifts: the client carries the player
  at the mover's speed from its last two positions, so when the mover speeds
  up, slows, stops or turns the carry is a frame late: 2-5 unit hitches
  (101 of 591 misses on a train.bsp ride, the rest under 0.4 units). Fix:
  send the mover's exact velocity and next stop. Stock Quake 2 doesn't
  carry at all, so this is already better than stock.
- Re-release games, combat: 3-7 unit misses for a few frames while being
  shot (knockback?); not reproduced headless with monsters firing at a god
  mode player. Get `cl_showmiss 2` from a real fight.

## Renderer performance

- **Video menu, classic look:** the quality page (the longest, 16 rows on OpenGL 3) touches the VIDEO banner
  by a few pixels; its `y` key doesn't move it (find what places it). Disabled sliders' values aren't dimmed in
  the classic look (only choices').
- **Vulkan validation warnings older than M3** (also in main): VK_EXT_surface_maintenance1 needs its instance
  extension (VUID-vkCreateDevice-ppEnabledExtensionNames-01387, under gamescope) and the swapchain asks for
  fewer images than minImageCount (VUID-VkSwapchainCreateInfoKHR-presentMode-02839).
  Also, under gamescope with screenshots: "layout transition on presentable image ... not acquired" (vkQueueSubmit).

- **Next after the menu look: run the test suite in parallel** (riz, 2026-11-30). The checks are independent;
  3-4 at once (each with its own temporary HOME, build dir and gamescope) should bring a full `--data both` run
  from ~37 min to 10-15.

- **A beam entity that moves isn't drawn.** An RF_BEAM entity whose origin changes every frame (a q2arpg tracer
  sliding its back end towards the hit, tried 2026-11-30) never shows, though it spawns and stays linked; a still
  beam draws fine. Stock maps' moving lasers may hit this too. Look at cl_entities.c's beam lerp
  (LASERLERP_NSKIPS, prev/current origin) and how the beam is culled. (The tracer bug itself was q2arpg's: its
  start beside the eye; fixed there with a barrel-tip start.)

- **Cel shading extras (riz, 2026-11-30, later):** paper grain (`r_cel_paper`) and shadow hatching
  (`r_cel_hatching`), each its own on/off setting, on top of the hand-drawn line work.

- **GL3: SMAA doesn't smooth the cel outlines** (they're drawn on top after it; Vulkan draws them first).

- **GL3 particles at a reduced render scale** keep their full pixel size (Vulkan scales them down with
  the view); scale `gl3_particle_size` by `r_renderscale` when the FBO is smaller.

- **Vulkan's textures look a little sharper than OpenGL 3's** (same views of mgu2m1, after matching their
  brightness on 2026-11-30): compare default texture filtering and anisotropy (`vk_texturemode`,
  `r_anisotropic`) with GL3's; the new video menu's quality settings should mean the same on both.

**Vulkan review (2026-11-30, for M3).** In order of payoff:
1. **[done 2026-11-30: static world buffer, water included; 36 -> 172 fps on mgu2m1. Left: driver
   overhead from many small draws and binds (batch by texture/lightmap, fewer UBO allocations, then
   indirect draws)]** World vertices copied every frame (`R_DrawPoly`, `DrawLightmappedChains`,
   `Vk_RenderLightmappedPoly`): every visible surface's vertices go into the
   dynamic buffer, and dynamic light bits are written into every vertex
   (`SetLightFlags`). Fix: a static GPU vertex buffer built at map load, per-frame
   index lists only, light masks per surface (also lifts the 32-light cap).
2. **Dynamic buffers live in host memory** (`HOST_VISIBLE | HOST_CACHED`): the GPU
   reads vertices over PCIe on discrete cards. Static geometry moves to
   device-local memory (1); what stays dynamic could use a device-local +
   host-visible (ReBAR) heap where there is one.
3. **Animated light styles re-upload lightmaps per surface per frame**
   (`vk_surf.c` R_SetCacheState + `QVk_UpdateTextureData`): each update is a staging
   copy plus two image-layout barriers on the whole lightmap page, many per frame
   on maps with flickering lights. Fix: keep each style's lightmap layer on the GPU
   and blend them in the shader by the style values (GL3 does this).
4. **Models are animated and lit on the CPU** (`vk_mesh.c`: lerp + per-vertex
   shading every frame, one strip/fan list per model). Fix: frames in a GPU buffer,
   lerp in the vertex shader (two frames + backlerp as push constants).
5. **Texture uploads wait on the GPU** (`createTextureImage` -> `QVk_SubmitCommand`
   waits a fence per texture; `QVk_ReleaseTexture(.., true)` does
   `vkDeviceWaitIdle`): slow level loads; stalls if done mid-game. Batch level-load
   uploads into one submit; free textures after the frames using them finish.
6. **Vulkan 1.0 instance** (`vk_common.c` apiVersion): the plan's minimum is 1.2
   (timeline semaphores, descriptor indexing, buffer device address) and the
   temporal/RT work needs 1.2/1.3 features. Raise it with the M3 rebuild.
7. **All renderer state is global** (`vk_activeCmdbuffer`, `r_newrefdef`,
   `r_framecount`, `vk_state`...): fine for one render thread, but the frontend
   (culling, chains, visible-surface lists) must stop writing into shared model
   data (`surf->texturechain`, `surf->visframe`, `dlightframe`) before the split.
8. Smaller: per-draw `vkCmdPushConstants` of the full view matrix; sky and
   alpha surfaces rebuilt per frame (small); the known brown-rectangle flicker in
   the lower right (likely a 2D pass or StretchRaw state; check while in here).
Already good: particles are built by worker jobs (`Vk_DrawParticles_Worker`),
two frames in flight, dynamic uniform offsets, present-mode choice.

- Vulkan is CPU-bound on big maps (riz, 2026-11-23): 16 fps on mgu2m1 (Call of
  the Machine, 22 MB QBSP, re-release data), render submit 63 ms/frame on one
  core, (AMD 6750 XT)GPU 0% busy; GL3 is fast at the same spot. ref_vk (vkQuake2) rebuilds
  and uploads world surface vertices on the CPU (AMD 5900X) every frame. Fix: keep world
  geometry in static GPU buffers (as GL3) and only record draws per frame;
  profile first (perf on ref_vk at that spot). Fits M3 (renderer work).

- Vulkan: a flat brown screen-aligned rectangle flickers in the lower right
  on base1 when standing still at the spawn (riz, 2026-11-23, re-release
  data, his config: fov 100, r_msaa_samples 8, vk_directrender 1, desktop
  fullscreen). Gone as soon as the player moves; caught by pausing over and
  over. Not seen in GL3. Not reproduced in 3 x 25 windowed screenshots (fresh
  and his config, paused and not). Suspect a 2D or translucent draw from a
  buffer reused while in flight. For the M3 renderer rework.
- Vulkan test run with riz's config died on SIGABRT while writing a 2560x1400
  PNG screenshot (inside miniz, main thread; 2026-11-23), right at the test's
  90 s timeout. Likely harness noise, but nothing in the game calls abort
  there: check if it comes back.

## Frame generation (noted 2026-12-01)

- **Driver-side frame generation checked (2026-12-04): works.** afmf-linux 1.3.1 on riz's RX 6750 XT (RADV): loads
  (`AFMF_ENABLE=1`; `AFMF_LOG=3` for its log), one generated frame per real frame, about 0.9 ms GPU at 1600x900, and
  the generated frames are clean (gun, crosshair and HUD steady). Stress map (300 soldiers): uncapped ~157 real fps
  without it, 120 real + 120 generated with it; capped at 40: 40 real + 40 generated, nothing held back. Open:
  - With `r_validation 2` the layer causes `VUID-vkAcquireNextImageKHR-semaphore-01779` (10 a run) and one
    `VkPresentInfoKHR-pImageIndices-01430`; none without it. Looks like the layer's own acquire, not ours.
  - riz's `lsfg-vk` layer fails to load (no `vkGetInstanceProcAddr`, the loader skips it): harmless.
  - riz to feel it in real play (input latency, pacing at his refresh rate).
- **Render scale up to 2x (M3.5, riz 2026-12-04).** `r_renderscale` 0.25 to 2 on Vulkan and GL3: above 1 the world
  images (colour, depth, MSAA, motion vectors, TAA/FSR 3 history) are bigger than the screen, then a good downscale
  filter; menu slider to 2.
- **In-engine FSR 3 frame generation done (2026-12-04, `r_framegen`).** Open:
  - HUD-less colour for AMD (copy the image before RP_UI, pass as `HUDLessColor`) so the optical flow ignores the
    HUD; generated frames look fine without it so far. Maybe later: UI in its own image, composited by AMD.
  - Interpolation without the FSR 3 upscaler (an `INTERPOLATION_ONLY` context fed by TAA/native frames).
  - Anti-Lag 2 together with frame generation: untested; AMD's swapchain does its own pacing.
  - A faint ghost at the gun's edges in generated frames (gun motion vectors); riz to judge in play.
  - riz to feel it in real play (latency, pacing at his refresh rate, VRR).

## Builds and releases

- TrueType console text looks blocky in GL3 at small window sizes (800x600, con_textscale 0.8); Vulkan draws it smoothly since 2026-11-22. Check the GL renderers' font sampling.

- Website (`docs/`): no screenshots yet of the barrier jumps, leaps, ladders
  or teleporters; the monster AI clip is parked (see NOTES.md).
- Quake II PSX on Linux runs on our game.so (it ships only a Windows
  `game_x64.dll`); its own game code runs only in the Windows build.

## For M3 preview 2 (code review of m2..m3-preview-1, 2026-12-01)

- **Important:** GL3 particles grow at lower `r_renderscale` (divide point size by GL3_RenderScale, like Vulkan's R_PixelSize).
- **Important:** `r_vsync 3` without MAILBOX picks IMMEDIATE (tears); `r_vsync 0` without IMMEDIATE/MAILBOX lands on FIFO
  while RE_IsVsyncActive says off (auto cap aims too high). Map mailbox-missing to FIFO; report the present mode picked.
- **Important:** effect shader fields leak onto linked models (modelindex2-4) in cl_entities.c: decide inherit or clear.
- DataMenu_Key: QMF_DISABLED bind/field items still take keys.
- g_fx_test "" / dead monsters keep net.fx (incl. the through-walls bit).
- GL3 incomplete post FBO fallback: glViewport uses scaled w/h with no offset.
- frame.c: vid_maxfps between 0 and 1 no longer clamped (0 = auto); comment still says 1..999.
- update.c: cl_update_previews is archived with a build-based default (a full release inherits a preview's 1);
  Update_TagOrder uses strtof (m3.10 < m3.9, comma locales): parse major/minor as integers.
- SV_WorldText PVS from feet (add viewheight); SV_WorldText/SV_Explosion bypass server demo recording; SV_Explosion's
  fallback should reject non-explosion types.
- The moving-beam bug above (suspects: server beam culling by clusternums[0], old_origin overwrite, client lerp).

## Performance: what the 2026-12-01 bottleneck pass found and left (perf profiles, Vulkan + GL3, 1080p)

Done that day: frame pacer spin margin (about half the CPU at a cap), cvar hash, renderer worker pool (crowded
q2arpg scene 320 -> 580 fps), map-load file lookups (358k -> 32k failed opens), parallel nav tiles (4.2 -> 0.6 s),
debug draw scan. Left, biggest first:
- ~~Models are animated on the CPU every frame~~: done 2026-12-01 (branch m3-gpu-models, `r_gpumodels`). Frames
  and weights live on the GPU, both renderers' vertex shaders lerp/skin; CPU per frame down a third (Vulkan) and a
  quarter (GL3) in a q2arpg crowd, pixel-identical. Left in it: the joints' pose (slerp per joint) is still on the
  CPU (cheap); Vulkan stencil shadows (`r_shadows`) keep the CPU path.
- ~~Vulkan dynamic lights / lightmaps~~: done 2026-12-01 (branch m3-vk-dlights). The cost was animated light
  styles (1-31) rebuilding + uploading every frame (never cached); now only when a style value changes. Dynamic lights
  were already per pixel; the shader now decides light reach itself, so lit surfaces stay in the static buffer.
  Left: GL3 does the same (per-frame path for dlit surfaces) once m3-gl3-static-world is merged; a style change still
  rebuilds on the CPU at 10 Hz (lightmap layers per style in the shader, as GL3, would end that).
- **MD5 model conversion on every map load** (Mod_LoadModel_MD5, quaternions, Mod_LoadCmdCompress: about 30% of a
  warm mgu2m1 load). Cache the converted models (as nav caches are).
- **Image format probing:** each image still tries png/tga/jpg/its own in every loose folder (32k failed opens on
  mgu2m1). An index of each folder's loose files at start would answer most without a syscall.
- **pk3/kpf archives:** every file opened from one re-opens the archive and scans its directory (minizip). Keep
  each archive's file list in memory, as PAKs are. Cheap on stock data, costly for big mod archives.
- Validation layer warnings at start (unrelated, older): VUID-vkCreateDevice-ppEnabledExtensionNames-01387,
  VUID-VkSwapchainCreateInfoKHR-presentMode-02839.

- **Offscreen views (M4 prep, Vulkan)**: views drawn into `*viewN` images. Still to do: GL3 (FBOs); world
  surfaces that show a view (mirror/camera textures); the player's own model in mirror views (RF_VIEWERMODEL);
  a view drawn after the main view (now they must come first); motion vectors/TAA for them; a game API to ask
  for a view (security cameras from map entities).
