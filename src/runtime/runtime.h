// What the window side (app.cpp) uses of the game running: the engine's
// Model 3 board kit (NicoEngine's model3/board/board.h: memory, devices, the
// game thread) with this game's own part of the board (runtime.cpp: its
// BoardGame), and the state the two threads share. The names below are the
// ones the game always had, now the board's own where the board keeps it.
#pragma once
#include <windows.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "board.h"
#include "eeprom.h"
#include "inputs.h"
#include "audio_out.h"
#include "../audio/cabinet_sound.h"
#include "../video/r3d_state.h"
#include "../video/tilegen.h"
#include "../common/clock.h"

// ROMs, loaded by main() from g_data_dir (the board's: board_roms())
inline std::vector<uint8_t>& g_crom = model3::board_roms().crom;
inline std::vector<uint8_t>& g_banked = model3::board_roms().banked;
inline std::vector<uint8_t>& g_vrom = model3::board_roms().vrom;
extern std::string g_data_dir;
bool load_rom(const std::string& name, std::vector<uint8_t>& out, bool required);
// What the game last wrote to a board's register (the I/O board's output port: GUN OUTPUTS' lamps)
inline uint8_t io_written(uint32_t a) { return model3::board_written(a); }

// Run limits and tracing (--frames, --diff, --trace)
extern int g_frame_limit;          // with --headless, 600 by default
extern bool g_collect_stats;       // the run ends with report()
extern std::map<uint32_t, uint64_t> g_trace_hits;   // function -> hit count
extern uint32_t g_diff_fn;
extern uint64_t g_diff_frame;
extern int g_boss_maker;           // --make-boss-state: boss index, -1 when not making one
extern std::atomic<int> g_subtitles;   // 0 none, 1 English, 2 Japanese (the board's own)

// Devices shared with the window thread
inline Eeprom93C46& g_eeprom = model3::board_eeprom();
extern CabinetSound g_sound;
extern AudioOut g_audio;
extern AutoInput g_auto;

// Sets up the board (its RAM and devices cleared, the ROMs loaded above)
// with this game's part of it. Before the game thread starts
void board_setup();
// The game thread: runs the recompiled program on a 512 MB native stack
DWORD WINAPI game_thread(LPVOID);
void frame_log(const char* fmt, ...);   // LW_FRAMELOG (app.cpp); does nothing without it
void console_prompt();             // before the process ends: the prompt of the terminal it was started from (app.cpp)
extern LARGE_INTEGER g_qpf;        // the performance counter's frequency (cabinet_clock)
inline std::atomic<bool>& g_realtime = model3::board_shared().realtime;   // pace the game to real time (off with LW_FAST)
extern std::atomic<bool> g_boot_skip;   // the power-on screens run through with nothing on screen
// The game runs on unseen and unheard, at full speed (its boot, or on to the
// route selection), or back in view, paced again and fading in
void set_unseen(bool unseen);
inline std::atomic<bool>& g_hold = model3::board_shared().hold;   // menus: the game stands still while set
// The menu stands in for the arcade's attract (runtime.cpp): with
// g_skip_attract set (app.cpp: the menu on, classic arcade), a game that ends
// opens the main menu (g_game_over_menu) instead of the attract, with the
// home state put back, and g_arcade_entry (1 to start it, PLAY) runs the game
// on to its route selection unseen, with a credit and START
extern std::atomic<bool> g_skip_attract, g_game_over_menu;
// The game is in its attract (logos, title, demo, rankings, INSERT COIN):
// app.cpp shows the author's credit over it
extern std::atomic<bool> g_in_attract;
extern std::atomic<int> g_arcade_entry;
// Shutdown handshake: ask, then wait for the park
inline std::atomic<bool>& g_quit = model3::board_shared().quit;
inline std::atomic<bool>& g_parked = model3::board_shared().parked;
// CPU time of the game thread, read once a second (and taken back to 0)
inline std::atomic<uint64_t>& g_game_busy_us = model3::board_shared().busy_us;
inline std::atomic<uint64_t>& g_game_frames = model3::board_shared().busy_frames;

// Aim assist: the enemies the game placed on screen during its last frame,
// from its own world-to-screen projection (fn_0003BE44, called by each enemy
// with the point it stands on). x, y in pixels of the 496x384 screen; scale =
// screen pixels per world unit at the enemy's distance
struct EnemyMark {
    float x, y, scale;
};
std::vector<EnemyMark> enemy_marks();
// What there is to shoot at around a mark, as a box in fractions of the
// screen: from the point the enemy stands on up its body, sized with its
// distance (`up`, `half_w`, `half_h` in world units). The aim assist's
// targets, for the game's window (app_input.cpp) and NicoEngine's side
// (src/engine/live_game.cpp) alike
struct ScreenBox {
    float x0, y0, x1, y1;
};
inline ScreenBox enemy_box(const EnemyMark& m, float up = 7, float half_w = 6, float half_h = 5) {
    const float cy = m.y - up * m.scale, w = half_w * m.scale, h = half_h * m.scale;
    return {(m.x - w) / SCREEN_W, (cy - h) / SCREEN_H, (m.x + w) / SCREEN_W, (cy + h) / SCREEN_H};
}

// What the game drew: the last closed 3D frame and the 2D layer memory of the
// frame on screen, each behind its mutex (the board's)
inline std::mutex& g_r3d_mutex = model3::board_shared().r3d_mutex;
inline std::shared_ptr<const R3DFrameState>& g_r3d_latest = model3::board_shared().r3d_latest;
inline std::condition_variable& g_r3d_cv = model3::board_shared().r3d_cv;   // notified when g_r3d_latest changes
inline R3DTextureRam& g_texture_ram = model3::board_shared().texture_ram;
inline std::mutex& g_video_mutex = model3::board_shared().video_mutex;
inline std::vector<uint8_t>& g_video_vram = model3::board_shared().video_vram;
inline uint64_t& g_video_frame = model3::board_shared().video_frame;
// Bumped each time a page of g_video_vram is copied again (g_video_mutex):
// a copy of it only needs the pages whose number has changed since
inline uint64_t (&g_video_page_serial)[TILEGEN_PAGES] = model3::board_shared().video_page_serial;
