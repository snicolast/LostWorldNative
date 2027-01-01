# The Lost World in NicoEngine

[NicoEngine](https://github.com/snicolast/NicoEngine) is the engine the Nico
recompilations share. This game meets it twice:

- **The game draws with the engine's renderer.** The game's build compiles
  NicoEngine's `render/` into `LostWorld.exe`, from that repository at one
  fixed commit: see "The renderer is the engine's" below.
- **The engine runs the game** inside its own program, with its editor and
  options, from a module this game's build makes: `build/nico_lw.dll`, with
  the game's scene builder, its emulator and its sound, the engine's Model 3
  adapter and the game's own recompiled program (`build/gen`, made from your
  ROM by this game's build). The engine opens this folder as a project and
  loads that library: see "The game as the engine's module" below. Nothing
  the engine does there changes how the game plays by itself.

The engine asks every game for the same things, through its **game API**
(the engine's `docs/GAME_API.md` and `api/nico_game_api.h`). This file says
what this game gives, where it is, and what in the game must not be deleted
or renamed although the game itself may not use it.

**API version kept: 6** (`src/engine/nico_game.cmake`, `NICO_GAME_API`).

## Debug in the editor

Under **Debug > Start at**, choose **Cabinet** for normal startup or
**Stage 1** through **Stage 5** before the first F5. Restart NicoEngine to
change the launch stage after the board has started. This setting is read
once per launch. The module sets the route while the course screen is
open and again as the game reads it. Once player 1 is in the requested
stage, the remaining entries follow it in order, wrapping after Stage 5.
If the stage cannot be reached in 20,000 emulated frames, the module
releases the inputs and shows the current screen. The `[debug] TLW`
lines on stdout report the requested stage, route reads and outcome.

**Debug > Skip LOD culling** bypasses the distance rejection during live
play, like `LW_NOLOD`. Detail selection and fades still apply. Leave
`LW_NOLOD` unset to switch the check back on from the editor.

## Motion Smooth

LostWorld.exe and nico_lw.dll use the pinned engine's
`model3/motion/vertex_motion.h` for both ordinary vertex pairs and rigid
scenery. The builder identifies the world and camera cuts, including the
forest loop, and pairs repeated models before the HUD rearranges vertices.
The game keeps its rain and actors out of rigid scenery. Visible and back
faces share the same history and both contribute to the movement count.

Both builds index the previous scene by triangle by default. To compare
with the original per-vertex index, set `NICO_R3D_MOTION_TRIANGLES=0`
before starting LostWorld.exe or the host. Clear it or set it to `1` to
use triangles again. This choice belongs to the builder and is independent
of vertex upload reuse.

Both builds write opaque and kept back faces directly to the scene
and link complete triangles together by default. Before starting
the game or host, set `NICO_R3D_DIRECT_EMIT=0` to use the staging buffers
or `NICO_R3D_LINK_TRIPLES=0` to link corners individually.
Each switch works independently. Clear it or set it to `1` to restore
the default. Triangle linking still requires the triangle index.

TLW adopted the engine's phase 3D paths (NicoEngine #220 and #221)
in TLW #317 and update 52. TLW keeps its own builder. Its
constructor turns on the triangle index, fast copy pairing, direct output
and triangle linking, and `r3d_scene.cpp` hands each viewport's opaque and
back ranges to the engine's `model3_mesh::ViewportPass`. The model walker,
rain exclusions, HUD timing and draw order are unchanged. Translucent
faces are still staged until the opaque range of the viewport is done.

Both builds also enable phase 4D fast triangle linking (NicoEngine
#225 and #226). The scenery check reads only current vertex flags
and colour, so the linker can classify a whole face before writing
its previous positions. Start the game or host with
`NICO_R3D_FAST_LINKS=0` to use the original triangle linker with
Motion Smooth still on. Clear the variable or set it to `1` to
restore fast linking. This option has no effect on the per-corner path.
Since TLW #324 both builds pin NicoEngine `81b7d37` (#229), which lowers
the per-vertex cost of the travel limit in the same linker.

## Pairing repeated models

Both builds use NicoEngine's `model3/motion/copy_pairing.h` before rigid
tracking, vertex linking and HUD reordering. Both use reusable buffers
and grouped key lookups by default. Set `NICO_R3D_PAIR_COPIES=0` before
launching the game or host to restore the reference path. Clear the
variable or set it to `1` to use fast pairing again. Other nonempty
values select the reference. Both paths keep pairing enabled.
The switch is independent of triangle indexing and world tracking.

## Compact world tracking

LostWorld.exe and the module use compact history tables and the combined
ground and draw-distance pass by default. Set `NICO_R3D_WORLD_COMPACT=0`
before launching the game or the host to restore the original tracker.
Clear the variable or set it to `1` to use compact history again. Other
nonempty values select the original tracker. Each tracker reads it once.

TLW still rejects the forest loop for motion and carries the camera through
it for the atmosphere. The executable keeps its rain flag and six-bit fade.
The module keeps its eight-bit fade and the adapter identifies the rain.
Compare `world_track_ns` and `build_ns` with identical input, triangle
index and upload settings. Use a separate profile prefix for each run.

## Real3D mesh cache

Both builds take the local polygon decoder, VROM cache and draw records from
NicoEngine's `model3/scene/`. TLW keeps its scene builder, including the LOD
switch, rain handling, camera tracking and the two ways of anchoring the HUD.
The draw list indexes the original viewport and instance in build order, before
the standalone HUD splits viewports. Read the paired key from `instances()`.

Both builds replay cached local polygons on the CPU by default, without
periodic logging. To override this, set `NICO_R3D_MESH` before starting
LostWorld.exe or the engine hosting `nico_lw.dll`. Use `off` for direct
reads, `check` to compare the cache with live polygons while drawing the
live result, or `replay` to enable counters on the normal cached path.
In `check`, look for checked models, increasing hits and zero mismatches
on stderr. Clear the variable to return to silent replay.

Palette lookups, placement and texture offsets are
still applied for each copy. Polygon RAM and models borrowing their initial
corners stay on the direct path. See the engine's `docs/MODEL3_SCENE.md`.

The `scene_motion` and `module_motion` tests cover both HUD layouts and
detail changes in all three modes. For a live comparison, repeat the same
forest loop, rain, HUD and Stage 2 sequence with Motion Smooth enabled in
both hosts, keeping other settings fixed.

### Reusing vertex uploads

LostWorld.exe opts into NicoEngine's vertex upload reuse at startup. When
several images use the same 3D scene, the renderer can keep its vertices
and back faces in the buffer. Motion Smooth still interpolates each image.
The engine handles rain colour changes and buffer reallocations.

Set `NICO_R3D_REUSE_UPLOADS=0` before launch to force a copy on every image.
Clear it to restore the game's default. The module leaves the choice to
its host. Set `NICO_R3D_REUSE_UPLOADS=1` on the host
to match the standalone game. The renderer profile reports skipped bytes
in `reused_bytes` and CPU copy time in `vertex_copy_ns`.

### Scene and renderer measurements

Both TLW builders use NicoEngine's optional Real3D counters. In CMD, from
a writable game folder, run the development build with a fresh prefix:

```bat
set "NICO_R3D_PROFILE=%CD%\tlw-forest"
set "NICO_R3D_MESH="
LostWorld.exe
```

This preserves normal replay. The builder writes `tlw-forest.scene.csv`
and the Vulkan renderer writes `tlw-forest.render.csv`. Existing files
with that prefix will be replaced. Use a different prefix for Stage 4
to compare polygon RAM with the forest. For a module run, build the host
with the matching engine revision as well. Clear `NICO_R3D_PROFILE`
afterwards. See the engine's `docs/MODEL3_SCENE.md` and run
`python tools/model3/profile_report.py` from the engine checkout with
the two CSV paths. Keep each scene sample separate from the images
generated by Motion Smooth.

The scene CSV separates tracking, letterbox removal, copy pairing, rigid
tracking, vertex linking, HUD placement, viewport sorting and texture
replacement. Both layouts pair vertices before HUD placement. The standalone
HUD can split viewports and reorder vertices. Keep the module and standalone
results separate. Use the normal profiler with `NICO_R3D_PROFILE_VERTICES`
unset. The report verifies that the stages plus the scene walk and remaining
time add up to the full build time for each frame.

### Scene build time, phase by phase

The two TLW scenes measured in every phase are the Stage 1 forest (3D
frames 26441 to 27441, the T-Rex chase with rain) and the Stage 4 boss
fight with polygon RAM (11408 to 12408). Each phase compared its own
before and after runs, so the cumulative figure is an estimate: it
multiplies those ratios and never adds the percentages, because the
measurement conditions changed between phases (headless, windowed at 60
or 120 Hz, other binaries). Mean CPU scene build time, LostWorld.exe:

| Phase | Measured as | Forest, ms | Stage 4, ms |
| --- | --- | ---: | ---: |
| 1, mesh replay (TLW #303, #304, news 48) | headless, 3 runs | 6.085 to 5.414 (-11.03 %) | 2.332 to 2.043 (-12.39 %) |
| 3A, triangle index (TLW #311, news 50) | windowed 120 Hz, 3 pairs | 5.544 to 4.600 (-17.03 %) | 2.135 to 1.992 (-6.70 %) |
| 3B, compact world (TLW #312, #313) | windowed, 3 pairs (mostly 60 Hz) | 4.711 to 4.567 (-3.06 %) | 2.028 to 2.003 (-1.23 %) |
| 3C, fast copy pairing (TLW #314, #315) | windowed 120 Hz, 3 pairs | 4.444 to 4.229 (-4.85 %) | 1.915 to 1.845 (-3.70 %) |
| 3D, direct output and triangle linking (TLW #316, #317, news 52) | windowed 120 Hz, 1 pair | 4.089 to 3.081 (-24.67 %) | 1.837 to 1.420 (-22.68 %) |
| **Estimate since phase 1, chained** | | **×0.5129, -48.71 %** | **×0.6012, -39.88 %** |

![Phase 3D, CPU scene build time against 3C](img/real3d_phase3d.svg)

![Estimated cumulative Real3D CPU scene build time index](img/real3d_cumulative.svg)

The p95 fell in every windowed phase; in 3D from 4.383 to 3.340 ms in
the forest and from 2.931 to 2.236 ms in Stage 4. Mean GPU time per
image moved by less than 0.2 % (1.501 to 1.499 ms and 1.427 ms). These are CPU times for building a scene, not frame rates. Phase
2A (TLW #307, news 49) halved the renderer's vertex copies instead
(`vertex_copy_ns`, 52.1 % of the bytes skipped in both scenes) and does not change
build time. Every phase kept the same current positions, previous
positions and back faces. Where each phase acts in a build, and LAM's
figures, are in the engine's `docs/MODEL3_SCENE.md`.

### Phase 4 and the end of the Motion Smooth block (19 December 2026)

The Motion Smooth optimization block closed with TLW #323, #324 and
update 53. These are CPU replays of recorded states (four paired runs,
48 warm-up states each, mean of the four medians), a different method from
the table above, so they are **not** chained into its estimate:

| Change | Forest, ms | Boss, ms |
| --- | ---: | ---: |
| TLW #323, fast links by default: linking only | 0.861 to 0.821 (-4.67 %) | 0.337 to 0.322 (-4.48 %) |
| TLW #323, full builder | 2.350 to 2.314 (-1.53 %) | 0.990 to 0.974 (-1.64 %) |
| TLW #324, NicoEngine #229, full builder | 2.832 to 2.611 (-7.83 %) | 1.150 to 1.077 (-6.35 %) |

These cover the scene builder only, not GPU work, presentation or frame
rate. Overall performance is a separate matter: TLW #321 releases surplus
prepared frames after a queue spike (median resident memory after a
fast-forward to the boss 767.1 to 636.4 MiB, presents per second about
118 in both, preparation p95 6.7 to 7.9 ms, one run each), and no frame
rate gain is claimed for the block.

Checks for #324: 26/26 tests; geometry, previous positions, movement counts
and view parameters matched on 2,002 recorded states; 234 RGB frame pairs
matched (forest and boss at interpolation 0.5 and 1.0, plus 74 frames of
the Stage 1 gatehouse with shadows); every scene state reached the renderer
in automated 120 Hz runs.

### After that block (22 December 2026)

The engine moved on to its renderer (phase 5, NicoEngine #231 to #238; its
`docs/SHARED_RENDERER.md`). TLW still pins `81b7d37` (#229) in both builds.
`LostWorld.exe` compiles the engine's renderer, so it gets these when the
pin moves:

- #235: the vertex buffer grows without losing the old one if memory runs out.
- #236: render targets left incomplete by a failure are made again.
- #238: writes to the texture memory are joined into one copy.

The other pull requests move code to shared headers for Star Wars Trilogy's
renderer. The scene builder is the same in both commits. `nico_lw.dll` is
drawn by the engine that opens it, so there it already uploads only the
texture rows that change (1,384 to 83 MiB over 75 recorded seconds)
whatever this pin says. None of this is a frame rate figure.

### SYNC TO MONITOR (1 January 2027)

Both builds pin `b4a2398`: `81b7d37` with one addition, the board kit's
frames by the monitor's refreshes (`board_by_refresh`, `board_refreshed` in
`model3/board/board.h`, and `frame/monitor_sync.h`; NicoEngine #304, which
has it on top of the engine's main too). Nothing of the versions since
`81b7d37` comes with it. `App::sync_to_refresh` in `src/runtime/app.cpp`
calls it once per refresh.

## The game's side: `src/engine/`

Compiled into the game's module for the engine (`nico_lw`, below) and by
an engine that still compiles the game into itself; `LostWorld.exe` never
has it.

| File | What it is |
| --- | --- |
| `nico_game.cmake` | What goes into the engine's side of the game: the API version, the game's id, the adapter's own files, the emulator's files, the 68000 core, the control modules. The engine's `cmake/nico_game_module.cmake` reads it for the module (and the engine's `CMakeLists.txt`, where it compiles the game in). |
| `game_scene.h` | The game as the engine's Model 3 adapter sees it: identity, the builder's setup (HUD marks, no cinematic bars), the HUD's sides and bands in a wide picture, the procedural skies, the texture pack. |
| `live_game.h`, `live_game.cpp` | The game running in the engine. `live_game.cpp` gives the game's table (`nico_game_entry`, plain C, the module's one export): starting the boards with the same steps as `app.cpp` (`src/runtime/cabinet.h`) for the cabinet's game, holding it, its controls, its settings, stopping it, and its frames, made by the engine's adapter (`new_source`, `new_live_frames`: the engine's `model3/model3_tables.h`). `live_game.h` has what is still C++: the board's moments around each frame's build, the skies, the objects, the report. |
| `live_host.cpp` | What the emulator asks of whoever hosts it, stood in for: the PC edition's modes (survival, shuffled encounters, records, boss maker) are never on inside the engine. |

Inside the engine the game is the cabinet's: a coin and START, attract mode,
no menu of the PC edition, nothing written to `save/` but the cabinet's
EEPROM (kept apart from the game's own).

## The pieces

| # | Piece | This game |
| --- | --- | --- |
| 1 | Identity | `game_scene.h` (`NAME`, `ID`, `REPO`, `EXE`), `nico_game.cmake` (`NICO_GAME_ID`, `NICO_GAME_BOARD`) |
| 2 | Scene | `src/video/r3d_scene.*`: `R3DSceneBuilder` with `build`, `set_vrom`, `instances()`, and `R3DViewport::build_index`, in the adapter's form of the scene (`src/engine/adapter_scene.h`, below) |
| 3 | Frame state | `src/video/r3d_state.*`: `R3DFrameState`; `LWS1` snapshots (`src/runtime/debug_snapshot.cpp`) |
| 4 | Material traits | The builder's `R3D_*` vertex flags, which the engine's adapter turns into its materials. The game's own rain streaks are given by `game_scene.h`'s `rain` (the engine's rain falls in their place); scenery fading into the distance is not given yet (`traits`) |
| 5 | Culled faces | The builder keeps the faces its back-face test leaves out (`set_keep_backs`, `R3DScene::backs`; `game_scene.h`, `KEEPS_BACKS`) |
| 6 | Wide screen and HUD | The builder's `set_hud_edges` (`R3D_HUD_LEFT`, `R3D_HUD_RIGHT`) and `set_remove_letterbox`; the top rows' band (`game_scene.h`, `bands`, after `frame_prep.cpp`'s `hud_band`) |
| 7 | Packs and skies | `src/video/texture_pack.*`, `text_hd.*`, `pack2d.*`, `sky_pack.*` with `set_procedural`, `sky_procedural.*`, read from the folder the engine gives |
| 8 | Life | The table's `start`, `hold`, `shown`, `stop` (`live_game.cpp`) |
| 9 | Runtime hooks | `live_host.cpp`: 12 stand-ins, and the gun outputs' two (piece 14) |
| 10 | Controls | The engine's light gun module (`NICO_MODULE_GUN`, its `modules/light_guns.h`), run by the engine: the table's `controls` gives each gun's aim, trigger and reload and the cabinet's buttons to the game's `Inputs`, and asks the engine for a long rumble when a player loses a life (as strong and as long as the game's own window's); `gun_needs` tells the module who plays, how far the guns reach and the enemies' boxes for the aim assist. The engine draws the guns' sights (the game's own crosshair is its window's), and the module's White border the frame Sinden guns look for (the window's WHITE BORDER: the same presenter call) |
| 11 | Settings | The table's `setting_count`, `setting`, `set`: sound, sky and weather sound. The gun module's pages and a pad's vibration are the engine's |
| 12 | Recompiled program | `build/gen` with `files.cmake` and `fns.h`, made by the engine's Model 3 tools from this game's `tools/model3_game.py` (below); the board and sound board it runs on are the engine's Model 3 kit (`NICO_GAME_KIT board sound motion`: a Step 1.5 board, its `ppc_rt.h`), this game's part of them `src/runtime/runtime.cpp` and `src/runtime/game_hooks.h` |
| 13 | Weather | The table's `weather_heard`: the engine's rain and lightning play the PC edition's rain loop and thunder (`src/audio/weather_sound.*`, `res/sound/`), as loud as the setting Weather sound. No `weather` of its own: the cabinet's game has none |
| 14 | Gun outputs | The table's `gun_outputs_game` (`lostwsga`, the ROM set's name the programs know) and `gun_outputs_have` (`NICO_OUTPUTS_SHOTS | NICO_OUTPUTS_AMMO`: the recoil follows the shots the game counts, and the bullets left are sent); at each of the game's frames `live_host.cpp` gives the engine's server the players, read from the RAM as the game's own program reads them (`src/runtime/gun_players.cpp`), and a state put back as `jumped` |
| 15 | Pad style | Nothing to give: the game has no menu of its own inside the engine |

From version 2 the engine's host calls the game's table; from version 6
the frames of pieces 2, 3, 5 and 6 go through it too (`new_source`,
`new_live_frames`, made by the engine's Model 3 adapter in the module).
What the Model 3 adapter reads around each frame (`live_before_build`,
`live_builder`, `live_after_build`, `live_skies`, `live_objects`,
`live_report`) is still C++, compiled with it into the module, until the
API has a part for the board.

## The game as the engine's module: `nico_lw`

The end of `CMakeLists.txt` makes `build/nico_lw.dll` with the engine's
`cmake/nico_game_module.cmake`, taken from the NicoEngine commit this game
pins, as the renderer is: this folder's `src/engine/`, the scene builder and
2D compiled as the adapter reads them (`NICO_IN_ENGINE`), the emulator and
the sound as `nico_game.cmake` lists them, the engine's Model 3 adapter and
the game API's frames. The recompiled program and the 68000
(`lw_program`, `lw_musashi`) are the same objects `LostWorld.exe` links, so
they are compiled once. The Windows workflow copies `tests/no_rom` to
`build/gen` to link both the executable and the module without a ROM. It
checks the module's exports and runs the unit tests. It never runs or
publishes the game.

The library exports `nico_game_entry` alone and speaks to the engine
through the API's plain C tables, so the engine and the game may be built
with different compilers. It opens no device: the engine gives it the
controls. `nicoengine.toml` at the top of this folder says where it is, for
the engine (not `hub.toml`, whose keys NicoLauncher checks). The engine
refuses a module of an API version it does not read, with the reason.

## Do not delete or rename

The engine compiles these and calls them by name. Changing one breaks the
engine's build of this game (its checks build this repository), not the
game's own.

**Files it compiles:** `src/video/` `r3d_scene.cpp`,
`r3d_screen.cpp`, `r3d_world.cpp`, `tilegen.cpp`, `sky_pack.cpp`,
`sky_procedural.cpp`, `texture_pack.cpp`, `text_hd.cpp`, `pack2d.cpp`; and
the files listed in `nico_game.cmake` (`NICO_GAME_LIVE_SOURCES`, the Musashi
core). A file moved or split there is fixed in `nico_game.cmake`, in the
same pull request.

**The adapter's form of the scene** (`src/engine/adapter_scene.h`): the
engine's Model 3 adapter reads a frame in the form this game's own renderer
drew it in, which is not the form the renderer takes now. Where the engine
compiles the builder it defines `NICO_IN_ENGINE`, and `r3d_scene.h`,
`r3d_scene.cpp`, `r3d_screen.cpp` and `r3d_world.cpp` fill that form: the
sides of the HUD as marks on the vertices, a viewport's `node` and
`build_index`, 8 bits of fading in. The few `#ifdef NICO_IN_ENGINE` there go
when the adapter reads the renderer's scene.

**The scene builder** (`r3d_scene.h`): `R3DSceneBuilder::build`, `set_vrom`,
`instances()`, `set_hud_edges`, `set_remove_letterbox`, `set_texture_pack`,
`model`, `model_word`; `R3DViewport::build_index`, `trans_first`,
`trans_count`; `R3DInstance::opaque`; `R3DVertex::replace` and `tex`; the
flags `R3D_HUD_LEFT`, `R3D_HUD_RIGHT` and the material ones (`R3D_TEXTURED`,
`R3D_ALPHA_TEST`, `R3D_TEX_ALPHA`, `R3D_MIRROR_U/V`, `R3D_SMOOTH_U/V`,
`R3D_LUMINOUS`, `R3D_FIXED_SHADE`, `R3D_SPECULAR`, `R3D_SHININESS_SHIFT`,
`R3D_INVERT_RGB`, `R3D_WORLD`, `R3D_ACTOR`, `R3D_TRANSLATOR`).
`instances()` and `build_index` are used by nothing in the game itself.

**The 2D and the packs:** `TileGen::compose`, `front_offset`,
`SKY_COORDS_W/H`; `TextHD::ROWS`, `ROW_TEXELS`, `CELLS_X/Y`, `CELL_TEXELS`;
`Pack2D`; `SkyPack::FIRST_SLOT`, `set_procedural`; `TexturePack::init`,
`set_max_slots`, `active`, `take_new_images`.

**The emulator** (`runtime.h`, `inputs.h`; `ppc_rt.h` is the engine's kit's): `game_thread`,
`load_rom`, `g_crom`, `g_banked`, `g_vrom`, `g_data_dir`, `g_ram`,
`RAM_SIZE`, `g_sound`, `g_audio`, `g_eeprom`, `g_hold`, `g_quit`, `g_parked`,
`g_boot_skip`, `g_fast_idle`, `g_skip_attract`, `g_free_play`, `g_subtitles`,
`g_realtime`, `g_qpf`, `g_r3d_latest`, `g_r3d_mutex`,
`g_texture_ram`, `g_video_vram`, `g_video_frame`, `g_video_mutex`,
`enemy_marks`, `enemy_box`, `g_inputs`, `set_player_aim`, `player_join`,
`join_update`, `gun_reach`, `g_aim_reach`, `g_select_aim`,
`select_dot_on_screen`, `rd32`, `ram::P1_LIVES`, `ram::P2_LIVES`,
`disk_flush`; and the cabinet's start (`cabinet.h`): `cabinet_rom`,
`cabinet_memory`, `cabinet_clock`, `cabinet_clock_end`, `cabinet_start`.

**What `live_host.cpp` stands for** (declared by the game, defined by the
modes the engine leaves out): `frame_log`, `console_prompt`, `stats_frame`,
`stats_enter`, `stats_state_loaded`, `survival_enabled`,
`survival_owns_inputs`, `survival_frame`, `survival_enter`,
`survival_spawn_call`, `random_spawns_enter`, `random_spawns_frame`,
`g_boss_maker`, `boss_maker_frame`. A new function the runtime calls from
one of those modes needs a stand-in there too.

## The game's calibration: `src/video/look.h`

How strong each of the engine's effects is for this game when a player turns
it on (today SUN: `look::SUN = 0.40f`, where 1 is the strongest). It is set
in NicoEngine's editor (Game > Calibrate the effects), which rewrites this
header. The game's own program compiles it in (`app.cpp`, the renderer's
`set_sun`) and so does the engine (its `model3/game_look.h`): its
SUN option stays on or off in the game's menu. **Do not delete or rename**
`look.h` or `look::SUN`.

`look::SELF_LIT = 1.50f` is no effect: it is how bright this game draws a
self-lit polygon that has no shade of its own (lamps, fire, the jungle's
backdrops), always. The renderer, which is every game's, takes it from here.
`look::CONTRAST = 0.00f` is the same kind: this game's picture is shown as
drawn, where the engine's renderer otherwise gives a world a little more
contrast (0.22 of a gentle S-curve, Sega Rally 2's), which drew this game
about 4 of 255 darker in the shade.
So it does three tunings of effects that this game has its own way and
another game otherwise: `look::HDR_KNEE = 0.80f` and
`look::HDR_LEAST = 0.90f` (HDR lighting: where the whites start to roll off,
and how far a bright scene is closed down) and `look::SKY_GLOW = 1.00f`
(bloom: all of a bright sky glows, not only around the sun); and
`look::SHADOW_DEPTH = 0.75f`, `look::SHADOW_RANGE = 220.0f` and
`look::SHADOW_INDOORS = 0.0f` (sun shadows: how much of the sun's light they
cut, how far ahead of the camera they are drawn, and that no scene is too
small for them: the engine leaves them out of a small world, as indoors,
where it is not told otherwise); and `look::AO_RADIUS = 8.0f`, `look::AO_LOW = 25.0f`,
`look::AO_HIGH = 35.0f`, `look::AO_TRACED = 1.20f` and
`look::AO_ACTORS = true` (ambient occlusion: its reach, the heights above
the ground between which it fades out, how much it darkens with ray tracing,
and that its rays meet the dinosaurs too: the engine
keeps the models that move in a level of their own, which its occlusion
skipped, so tracing it took the shading off their bellies and legs); and
`look::ACTORS_SOLID = false` (traced sun shadows: a model that moves casts
as the scenery does, as in this program, whose `R3D_ACTOR` is any model not
aligned with the scenery: a door hanging open or a barrier as much as a
dinosaur. The engine otherwise takes such models for cars: solid whole,
their cut-outs and their glass too, from any height, which shaded the
booth's door and the ground by the barrier at the start of the jungle); and
`look::ALPHA_DLAA = true` (DLAA and DLSS: the 3D image's alpha goes through
DLAA too, a second run. The engine otherwise
smooths it with a plain filter of its own, whose edge is softer than DLAA's
where DLSS enlarges the image: the trees the fog hides against the fogged
backdrop of the T-Rex's forest showed their outlines, a dark pixel beside a
light one); and `look::LAMP_TURNS = true` (the night's torches: the game has
the hardware's one spotlight light player 1's torch in a frame and player
2's in the next, and leaves the torch of a player not in the game at the
exact middle of the screen. The engine keeps the two apart and draws both
in every picture, without the one left in the middle: each flickered on
and off, and in the last fight the T-Rex's head, in the middle of the
screen, stayed lit with no one aiming at it); and `look::AO_RAYS = 6` and
`look::SHADOW_RAYS = 4` (ray tracing: the rays a pixel of the occlusion
sends and those over the sun's disc at a soft shadow edge, as this
program's own renderer traced them. The engine otherwise sends 20 and 24,
for games whose shade went grainy with fewer; in the jungle, where nearly
every ray meets something and nearly all the shade is half-light, they made
the game heavier than it was before it moved to the engine's renderer:
issue 249).

## Shared with the game's own window

Some rules are the game's and both hosts use them, so they cannot drift
apart: `enemy_box` (`runtime.h`, the aim assist's boxes),
`select_dot_on_screen` (`inputs.h`, the stage select screen's gun) and the
cabinet's start (`cabinet.h`: the ROM from a data folder, the game's memory
and EEPROM, the clock, the sound and the game's thread). The game's window
reads its controls with the engine's own code, the light gun module and the
pads and mice under it (`app_input.cpp`), so the guns cannot drift apart
either. Others are still written twice and are worth watching when they
change: `frame_prep.cpp`'s `hud_band` and `game_scene.h`'s `bands`.

## The same picture in both: `tools/compare_with_engine.py`

The game's program and `NicoEngine.exe` draw with the same renderer, the
game fed by its own scene builder and the engine through its Model 3
adapter, and the two pictures are meant to agree. This
tool draws a snapshot (F9: `out/snap`) with `LostWorld.exe` and with
`NicoEngine.exe` and says how far apart the two pictures are: with every
effect off, with one on at a time, and with all of them as the game starts
with.

    python tools/compare_with_engine.py --engine D:\NicoEngine\NicoEngine.exe out\snap\snap_1234.bin

The numbers go to `out/compare/report.txt` and the pictures (the game's, the
engine's, their difference) to `out/compare/<snapshot>/`. Under its table the
report has a map of each case, in numbers, of where in the picture the two
differ; `ratio` says how bright the game's picture is against the engine's
where they do, and `solid` how much of that is whole surfaces and not
outlines a pixel or two wide (the engine's finer drawing leaves those); two
cases, `self_plain` and `self_full`, draw the game
against itself: how far apart two runs of the same program are; and the
`full_no_` cases are all the effects but one, for differences that only
show when effects are on together. The `_fronts` cases
(`shadows_fronts`, `rt_shadows_fronts`, `rt_ao_fronts`, `full_fronts`) run
the engine with the casters this program has, the polygons turned towards
the camera alone: the engine's shadow map and rays also take those turned
away (a hill's far side casts its shadow). With `--other <another
LostWorld.exe>` the second picture is another build of this game's, kept
from before a change, in the engine's place. The pictures hold
data of the ROM, as the snapshots do: they are for your own use. It needs an
engine with `--shot`.

## The renderer is the engine's

The game has no renderer of its own: `LostWorld.exe` is built with
NicoEngine's `render/` (the presenter, the menu's layer, the 3D renderer
with its rain, shelter and ray tracer, the sky's motion, DLSS, the reading
of pictures, and every shader). What stays here is what makes a frame of
this game: the scene builder (`src/video/r3d_*`), the 2D layers
(`tilegen`), the packs and the skies. The game hands the builder's scene
straight to the renderer.

- **Which NicoEngine**: one commit, written with its archive's URL and
  SHA256 in `third_party/deps.txt` (for `build.bat` and `CMakeLists.txt`)
  and in `hub.toml` (for NicoLauncher). It is downloaded like SDL3 and
  miniz, with no git. Moving to another commit is a pull request:
  `python tools/pin_engine.py <commit>` writes both places.
- **Which files**: the engine names them, not this game.
  `CMakeLists.txt` includes the engine's `render/render.cmake` and takes
  `NICO_RENDER_SOURCES`, `NICO_RENDER_INCLUDE` and `nico_render_shaders`
  (every shader and its ray traced variants) from it, so a file the
  renderer gains or splits comes with a newer pin, with no change here.
  DLSS, volk and the Vulkan headers are still chosen here.
- **Trying a change of the renderer**: with `NICO_ENGINE_DIR` set to a
  NicoEngine checkout, `build.bat` builds from that folder instead.
- **What the game asks of the renderer** is in `app.cpp` (`App::init`): the
  window's class, the pipelines' file (`save/pipeline_cache.bin`), FXAA
  where DLSS does not start, the score's halves, the sky's scale, the
  calibration of `look.h`, and the faces turned away from the camera, which
  cast shadows.
- **How the builder speaks to it** (`r3d_scene.h`): a HUD's 3D at the sides
  of the screen in viewports of their own (`r3d_anchor_hud`), scenery fading
  into the haze as `R3D_APPEARS`, the game's own rain marked
  (`r3d_world.cpp`), and the metal panels of the Stage 1 gatehouse marked
  `R3D_UNCLIPPED_CASTER`, the engine's `Material::Surface::UnclippedCaster`
  (NicoEngine #228, TLW #322), so their sun shadow no longer pops in as the
  jeep climbs past the booth.
- **At start-up** the window opens dark with the engine's mark, and says
  "Compiling shaders" with a bar while the pipelines are compiled (the first
  run after the shaders change): the renderer's doing, nothing is called for
  it here.
- **DLSS in launcher builds** goes through `dlss_bridge.dll`, whose two
  sides are the renderer's code; `tools/check_dlss_bridge.py` checks that
  the one `hub.toml` names is of the ABI the renderer asks for.
- **Tests**: the renderer's own are NicoEngine's. This repository's checks
  build the shaders from the downloaded commit, so a commit that does not
  build with this game is found before it is merged.

## The recompiler is the engine's

The ROM tool, the analyser and the recompiler are NicoEngine's
`tools/model3/` (its `docs/MODEL3_TOOLS.md`), the same ones every Model 3
game runs. What is this game's is one file, `tools/model3_game.py`: its
ROM's chips and how they interleave, where its CROM is and how its boot code
copies it to RAM, its vblank waits, and its hooks (what they call is
`src/runtime/game_hooks.h`).

- **The same commands**: `tools/romtool.py`, `analyze.py` and `recomp.py`
  are three lines each that run the engine's with that file
  (`tools/nico_tools.py`, copied unchanged from the engine's
  `tools/model3/in_game/`), with the same arguments as before, so
  `build.bat` and `hub.toml` run what they always ran.
- **Which engine's**: the pinned one, read straight from its archive in
  `third_party/downloads/` (no unpacking). That is why `build.bat` runs
  `get_deps.bat` before extracting the ROM; NicoLauncher fetches every
  file before its first step anyway. `NICO_ENGINE_DIR` (a checkout, above)
  gives the tools too; `NICOENGINE_DIR` names a checkout for the tools
  alone.
- **`out/missing.txt`** and `tools/extra_entries.txt` add functions as they
  did: the engine's analyser reads both.
- **`tools/encounters.py`** takes the engine's analyser's RAM image the
  same way.
- **Checked** on 2026-12-12 with the real ROM: the engine's tools (at
  `deb27de`) gave the same `build/gen`, file for file, the same `out/`
  listing and report and the same `data/ram_boot.bin` as this game's own
  scripts did, and `encounters.py` the same list.
