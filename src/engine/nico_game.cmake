# The Lost World's side for NicoEngine (docs/NICOENGINE.md): what the engine
# compiles of this game, read by the engine's CMakeLists.txt from a checkout
# of this repository. The game's own build never reads it, and nothing in
# this folder is needed to build or play the game.

# The version of the engine's game API this side keeps (NICO_GAME_API_VERSION
# in the engine's api/nico_game_api.h): the engine warns when it asks for a
# newer one. From 2 on, the game gives its table (live_game.cpp,
# nico_game_entry) and the engine's host calls it; 3 adds the weather; 4 the
# light guns' force feedback (live_host.cpp gives the players at each frame);
# 5 the style a pad's buttons are named in (nothing for this side to give: it
# has no menu of its own inside the engine); 6 the frames through the table
# (live_game.cpp gives the engine's adapter's: model3_tables.h), which lets
# the game be a module of its own (nico_lw.dll, the CMakeLists.txt's end)
set(NICO_GAME_API 6)
set(NICO_GAME_ID lw)
set(NICO_GAME_BOARD model3)

# The Model 3 adapter, which reads the game's frames: the engine always takes
# the scene builder and the 2D of src/video (r3d_state, r3d_scene, r3d_screen,
# r3d_world, tilegen, sky_pack, and texture_pack, text_hd, pack2d; image_io
# is the engine's own, as it is the game's); these are this game's own
# besides (the procedural skies)
set(NICO_GAME_ADAPTER_SOURCES sky_procedural.cpp)

# The game running inside the engine: the cabinet's game alone. The board and
# the sound board are the engine's Model 3 kit (its docs/MODEL3_BOARD.md: a
# Step 1.5 board, its 53C810 included), with this game's own part of each
# from src/ (runtime.cpp, the weather's sound over the board's). The survival
# mode, the shuffled encounters, the weather, the records and the boss maker
# of the PC edition are not compiled: live_host.cpp stands for them. No music
# board, no Z80
# The module shares rigid scenery motion with LostWorld.exe.
set(NICO_GAME_KIT board sound motion)
set(NICO_GAME_LIVE_SOURCES
    runtime/runtime.cpp
    runtime/cabinet.cpp
    runtime/inputs.cpp
    runtime/game_flow.cpp
    runtime/game_modes.cpp
    runtime/gun_players.cpp
    audio/weather_sound.cpp)
set(NICO_GAME_LIVE_C_SOURCES)       # (C files from the repository's root)
set(NICO_GAME_LIVE_INCLUDE)         # (folders from the repository's root)
set(NICO_GAME_MUSASHI third_party/musashi)   # the sound board's 68000

# This folder: what stands for the game's window inside the engine (compiled
# with the emulator) and the game's table (starting it, its controls, its
# settings) with the board's moments
set(NICO_GAME_HOST live_host.cpp)
set(NICO_GAME_START live_game.cpp)

# The engine's control modules it is played with (NICO_MODULE_* in the API,
# also said in the table): the light guns (the engine's modules/light_guns.h),
# which the engine runs and whose state it gives the game
set(NICO_GAME_MODULES gun)
