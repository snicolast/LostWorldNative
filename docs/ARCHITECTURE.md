# Native port architecture

Goal: a PC executable that runs the original logic of The Lost World
translated to C++, with its own engine for graphics, sound and controls. The game
still needs your `lostwsga.zip` to load its data; the repository never
contains ROM data (`data/` is in `.gitignore`).

## Original hardware (Model 3 Step 1.5)

| Part | Original | In the port |
|---|---|---|
| CPU | PowerPC 603e, 100 MHz | Code translated to C++ (static recompilation) |
| GPU | Real3D Pro-1000 (scene graph in memory, matrices, textures in VROM) | A scene builder that reads the same structures (`src/video`) and NicoEngine's Vulkan renderer, built into the game (Vulkan 1.2; `docs/NICOENGINE.md`) |
| 2D layer | Tilegen (HUD, text) | Own 2D layer over the 3D scene |
| Sound | 68000 + 2× SCSP | Musashi 68000 + own SCSP (`src/audio`), resampled to the output device |
| Guns | Analog position read | Mice and light guns (raw input), gamepads (SDL3, with gyro) |

## What we already know about the program

- The reset vector (`0xFFF00100`) initialises the hardware, clears RAM and copies
  three blocks from CROM to RAM (table at `0xFFF00058`):
  - `FFE00000 → 00000000` (1 MB)
  - `FFF20000 → 000FFFFC` (237 KB)
  - `FFF9C000 → 0019C000` (27 KB)
- Then it jumps to `0x00000000`: **the whole game runs from RAM**, which makes
  recompilation easier (fixed code, no dynamic loading).
- About **240,000 instructions (938 KB)** reachable in **1,636 functions**.
- The decoder recognises 100% of the reachable code (the 4 "unknowns"
  are empty exception vectors).
- 95 indirect `bctr` jumps (switches/jump tables) to resolve.
- Heavy floating-point use (`fmuls`, `fadds`, `fctiwz`...): 3D logic and
  matrices on the CPU, which gives us direct access to camera and projection for
  widescreen and VR.
- Hardware regions accessed: `0x84000000`–`0x9C000000` (Real3D),
  `0xC0000000`–`0xC1000000`, `0xF0040000` (inputs), `0xF0100000` (system
  control and interrupts), `0xF0800000`/`0xF0C00000` (PCI bridge).

## Build pipeline

```
lostwsga.zip ──romtool.py──▶ data/*.bin   (LostWorld.exe also reads the zip directly: rom_zip.cpp)
data/crom.bin ──analyze.py──▶ out/listing.asm, functions.txt, report.txt
              ──recomp.py──▶ build/gen/*.cpp  (one C++ function per PPC function, 40 per file)
gen/*.cpp + src/ ──CMake/Ninja/MSVC──▶ LostWorld.exe   (build.bat does all of it, then runs ctest)
```

The three scripts are NicoEngine's (`tools/model3/`, read from the engine the
game pins); what is this game's is `tools/model3_game.py`: its chips, its
CROM and boot copy, and its hooks (`docs/NICOENGINE.md`, "The recompiler is
the engine's").

The recompiled code (`build/gen`, derived from the ROM) is never in the
repository and never distributed: everyone builds their own executable from
their own `lostwsga.zip`. The renderer is NicoEngine's (`docs/NICOENGINE.md`),
downloaded at one fixed commit and compiled into the game; its shaders are
compiled to SPIR-V headers at build time by glslang (target Vulkan 1.2); the
68000 of the sound board is Musashi, whose opcode tables are generated at build
time too. SDL3 (gamepads only) and miniz (the zip) are fetched by CMake.

## How the recompiled code runs

The recompiler (`tools/recomp.py`) turns every PowerPC function into a C++ function `fn_XXXXXXXX(Ctx& c)`:
registers live in `Ctx`, memory goes through `rd8/16/32` and `wr8/16/32`
(`ppc_rt.h`), which take the fast path into the 8 MB RAM array and fall back
to `rt_rd*_slow`/`rt_wr*_slow` for everything else (the devices: Real3D,
tilegen, inputs, sound port, SCSI, EEPROM). The board those run on, a Step 1.5
board with its 53C810, and the sound board (its 68000 and two SCSPs, the PC's
output) are NicoEngine's Model 3 kit (its `model3/board`, `model3/sound`,
`docs/MODEL3_BOARD.md`), compiled from the engine the game pins; what is this
game's own on that board is `src/runtime/runtime.cpp` (the kit's `BoardGame`:
the I/O board's ports, the flow and modes at each vblank, the boot run through
unseen, the saved states, the hooks below) and `src/audio/cabinet_sound.h`
(the weather's rain and thunder over the board's sound).
Every basic block adds its instruction count to `c.cycles`; `POLL(pc)` at the
back branches calls `rt_event` when the next timeline event is due, which is
how vblanks, timers and interrupts happen at the original 100 MHz pace. A few
functions are wrapped or replaced by the runtime (`IDLE_LOOPS`, subtitles,
projection for the aim assist, the gun aim in a wide view: the hooks of
`tools/model3_game.py`); `rt_hook_function` lets the modes trace or intercept a
function by address.

The game itself is unchanged: the modes (bosses, survival, random spawns,
weather) and the fixes work by reading and writing game RAM at the addresses
documented in `docs/game_ram.md` (in the code: `src/runtime/game_ram.h`), or by
intercepting calls.

## Threads

| Thread | Where | What |
|---|---|---|
| Game | The engine's board kit with `runtime.cpp`, started by `app.cpp` with a 512 MB stack (the recompiled code nests deeply) | Runs the recompiled game at real speed, publishes a Real3D frame at each command-port write (unchanged 64 KB pages shared with the previous frame) and the 2D layer memory at each vblank (dirty pages only), drives the sound board, saves/loads states at safe points (`state_point`, at the game's waits for the vblank: the copy is taken there, the file is written by a helper thread) |
| Window | `app.cpp` (`App::run`) | Win32 messages, inputs (mice/light guns, gamepads), the menus, and one image per monitor refresh: picks the newest prepared frame, interpolates the 3D between game frames (`set_interpolation`), composes and presents (`VkPresenter::frame`). Beside it: `app_input.cpp` (keyboard, mice and guns, gamepads: `Controls`, on NicoEngine's light gun module), `frame_prep.cpp` (the 2D chain and the preparation thread), `boss_mode.cpp`, `display_clock.cpp` (when each image is on screen, how far behind the game it runs) and `pacing_log.cpp` (`LW_FRAMELOG`, `LW_PACING`), `rom_load.cpp` (the ROM at start), `debug_snapshot.cpp` (F9, `--replay`) and `debug_aids.cpp` (the `LW_*` menu drivers, logs and pictures) |
| Preparation | `FramePrep` (`frame_prep.cpp`) | For every game frame as soon as it is published: builds the 3D scene (`R3DSceneBuilder`) while a helper thread (`Worker`) composes the 2D layers (`TileGen::compose`, 2D replacements, HD text), so the window thread only draws. Prepared frames come from a pool that keeps up to six warm and gives back the surplus gradually, one entry at a time, once a queue spike has cleared (TLW #321) |
| Audio | The engine's kit, `model3/sound/audio_out.cpp` | WASAPI output; pulls from the `AudioStream` queue the sound board fills (resampling and rate control there) |
| Boss state makers | separate processes (`--make-boss-state N`) | Play headless up to each boss and save its state, one at a time while the game runs |

Shared state crosses threads as immutable `shared_ptr` snapshots
(`R3DFrameState`, `Prepared`) or under short mutexes; the game thread is never
blocked by drawing.

## One frame, end to end

1. The game writes culling/polygon RAM, the texture FIFO and the tilegen; at
   the command-port write `r3d_flush` snapshots the Real3D pages (shared where
   unchanged) with the vblank it belongs to and wakes the preparation thread.
2. Preparation builds `R3DScene` (viewports, vertices with their previous
   position for interpolation, LOD, the world tracker's camera estimate) and
   the 2D layers of the same vblank (`Layers2D`), and queues the result.
   The builder walks the scene graph, writing opaque and kept back faces
   straight into the scene, then tracks the world and camera, takes out the
   cinematics' bars, pairs repeated models and links each vertex to its
   previous position by whole triangles, and only then places the HUD,
   sorts the viewports and marks texture replacements (NicoEngine's Real3D phases
   1 to 4D, fast triangle linking included, on by default; `docs/NICOENGINE.md`, "Scene build time, phase
   by phase").
3. At each monitor vblank (`DisplayClock` in `display_clock.cpp`, DWM timing or `VK_KHR_present_wait`)
   the window thread takes the frame due, sets the interpolation fraction and
   records the GPU passes (`R3DRenderer::record`): a strip of the procedural
   sky's cloud panorama, ray tracing build (if any), sun shadow map, the world
   into HDR colour + motion + glow (MSAA or DLAA; the glow only with bloom on),
   ambient occlusion at half resolution, bloom, light shafts, diffusion,
   exposure, and the composition into the swapchain image (2D back layer or
   procedural sky where the 3D leaves them visible, the 3D image, 2D front
   layer and HD text, replacement pictures, sharpening, crosshairs).
   The scene's vertices and the faces turned away are written to the GPU
   once per game frame, and the images drawn between game frames read them
   again: the engine's vertex upload reuse, which `LostWorld.exe` turns on
   at start (`NICO_R3D_REUSE_UPLOADS=0` copies them for every image; see
   [NICOENGINE.md](NICOENGINE.md)).
4. One frame is in flight at a time (a single fence), which keeps the light
   gun's latency low; with `VK_KHR_present_wait` at most two images wait for
   the screen.

## 2D layers and replacements

`src/video/tilegen.cpp` composes the four tilegen layers into a back picture
(behind the 3D) and a front picture (HUD, text). On top of the original pixels:
`TextHD` draws the game's letters from vector fonts (an atlas per glyph
pattern), `Pack2D` recognises 8x8-cell pictures by hash and swaps in PNGs
(`textures/2d`, `textures/2d_back`), `SkyPack` recognises the 512x512 backdrops
by hash and either swaps in a PNG (`textures/sky`) or draws the procedural sky
(the renderer's `sky_procedural.glsl`, with a CPU twin here, `sky_procedural.cpp`,
which a test keeps in step with it), and the renderer's `SkyMotion` moves
the back layers between game frames with the camera. `TexturePack` does the same
for 3D textures (`textures/`, by hash of the decoded texture).

## Saved state

`save/` holds `settings.ini` (the menu; one table, `frontend_table.cpp`, drives the
file, the rows and their behaviour), `controls.ini` (the players' keys of PLAYER 1
KEYS and PLAYER 2 KEYS: NicoEngine's file and Virtua Cop 2's format, read and written
by the engine's `frame/settings.h` through `app_input.cpp`), `eeprom.bin` (the arcade's settings and
records), `survival/` (arenas unlocked, records), `pipeline_cache.bin` (the
GPU's compiled pipelines, `VkPipelineCache`; ignored when it comes from
another GPU or driver) and the game states: the
bosses' in `save/boss/` and the survival arenas' in `save/survival/`, in the
`LGWS` format (version 2):
the call chain, the CPU context, RAM, device pages, texture RAM and the sound
board (`SNDS`), all run-length packed. A state is only loaded from the same
call chain it was saved in (the main loop), so loads happen at `IDLE` points.

## Modes

- **Boss mode** (`bosses.h`, `runtime.cpp`; the window's side in `boss_mode.cpp`): a saved state per boss, made by a
  helper process (`--make-boss-state`, `boss_maker.cpp`); retry from the pause menu.
- **Game flow** (`game_flow.cpp`): what the port adds around the arcade game at
  each vblank: subtitle language and stage captions, FREE PLAY, who is playing,
  the menu standing in for the attract, PLAY > CLASSIC's way in, and calling
  each mode's frame.
- **Mode hooks** (`game_modes.h`): each mode is an entry of hooks (function
  entry, indirect call, vblank, state loaded, takes over the arcade game, drives
  the boot) in the table in `game_modes.cpp`. `runtime.cpp` and `game_flow.cpp`
  walk the table and name no mode, so a new mode adds one entry there.
- **Survival** (`survival.cpp`): the game's own encounter machine
  (`encounter_script.h`) is held at one stop and fed waves; laps restore a
  marked state under a fade.
- **Random spawns** (`random_spawns.cpp`): the arcade game with its encounter
  scripts shuffled per stage.
- **Weather** (`weather.cpp`, the renderer's `r3d_weather.h`, `weather_sound.cpp`): presets
  that drive the renderer's fog, rain, lightning and the sound.
- **Achievements and stats** (`stats.cpp`): read from game RAM at every vblank
  on the game thread; the menu shows copies.

## Settings

The menu (`src/ui/frontend.cpp`) owns `FrontendSettings` (`frontend_settings.h`)
and `save/settings.ini`, read and written by `frontend_settings.cpp` through the
settings table (`frontend_table.cpp`, whose rows are `Frontend::Setting`,
`frontend_rows.h`).
The `Frontend` class is one, its methods spread over files by what they do:
`frontend.cpp` (setup, the menus' rows and navigation, keys and mouse, the
records' rows), `frontend_draw.cpp` (drawing primitives, the backdrops, the
lightning, the side menus and `draw`), `frontend_page.cpp` (the settings page:
OPTIONS, SETTINGS, RECORDS), `frontend_screens.cpp` (splash screens, the
restart notice, the drop-down list), `frontend_gun_test.cpp` (GUN TEST) and
`frontend_keys.cpp` (PLAYER 1 KEYS and PLAYER 2 KEYS);
`frontend_style.h` holds the colours they share.
`settings_bridge.cpp` turns them into the command-line `Options` (`options.cpp`,
one table for the parser and `--help`) and back; `app.cpp` hands the options to
the renderer (`App::apply_video_options`, at the start and after each change in
the menu) and to the sound (`apply_sound_options`). The first start (no `aa`
in the file) picks the anti-aliasing: on an NVIDIA card DLAA, or DLSS QUALITY on a
screen above 1440p (`nvidia_card`, `screen_height` in `app.cpp`); on other cards, or
when DLSS cannot start, FXAA (`compose.frag`). DLAA and DLSS start
with the renderer: leaving the settings with them changed offers RESTART NOW, which
saves, closes and starts the same exe again (`LW_RESTARTED`: no logo).

## Tests

`ctest` (run by `build.bat`): tilegen composition against golden hashes, FNV-1a
in C++ and Python, the options table, the sky scroll reconstruction, the audio
queue, the ROM layout from the zip, the encounter script reader (against
`tools/encounters.py`), the SCSP's part of the saved states, the weather sound,
the procedural sky (CPU against GLSL), the scene builder's cached frame reads
(`R3DStateReader`), the helper thread (`Worker`), the menu settings to options
and back (`settings_bridge`), `save/settings.ini` (written and read back, older
files, the `[arcade]` section), the display clock and frame pacer (`display_clock`, with made-up vblanks and wake-ups) and the 2D replacement matching (`Pack2D`, on
synthetic screens). Full-game checks are headless runs
(`--headless --frames N`, deterministic: `out/ram.bin` and `out/real3d/*` can be
compared by hash) and `--shot N` captures.

## NicoEngine

[NicoEngine](https://github.com/snicolast/nicoengine) runs this game inside
its own program, from a module this game's build makes: `build/nico_lw.dll`,
with the game's scene builder, the engine's board and sound kit and the
game's side for the engine in `src/engine/` (never part of `LostWorld.exe`).
What the engine uses, and must not be deleted or renamed, is in
[NICOENGINE.md](NICOENGINE.md).
