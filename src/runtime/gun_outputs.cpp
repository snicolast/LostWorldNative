// GUN OUTPUTS in this game (gun_outputs.h): game_outputs.h's outputs from the game's RAM
#define WIN32_LEAN_AND_MEAN   // runtime.h brings windows.h: no min/max macros
#define NOMINMAX
#include "gun_outputs.h"

#include <mutex>

#include "game_flow.h"   // g_frame
#include "game_outputs.h"
#include "game_ram.h"
#include "ppc_rt.h"
#include "runtime.h"   // io_written

namespace {

using namespace ram;

// The output port of the cabinet's I/O board (as the inputs, 0xF0040000 +
// register): what the game last wrote to it
constexpr uint32_t OUTPUT_PORT = 0xF0040014;
constexpr uint8_t LAMP_BIT[2] = {0x04, 0x08};   // START 1 and START 2's lamps

std::mutex g_mutex;
gun_outputs::Live g_live;

// The game's players at this frame (game_ram.h)
gun_outputs::Game read_game() {
    gun_outputs::Game g;
    const uint8_t port = io_written(OUTPUT_PORT);
    for (int p = 0; p < 2; p++) {
        // The player's slot: 1 / 2 playing, 0 on the CONTINUE screen, 3 out (the attract too)
        const int slot = rd8(p ? P2_SLOT : P1_SLOT);
        g.status[p] = slot == 1 || slot == 2 ? 1 : slot == 0 ? 2 : 0;
        g.lives[p] = int(rd32(p ? P2_LIVES : P1_LIVES));
        g.shots[p] = rd16(COUNTERS + 0x10 * uint32_t(p) + 0xC);
        g.lamp[p] = (port & LAMP_BIT[p]) != 0;
    }
    return g;
}

}  // namespace

bool gun_outputs_open(int port, std::string& error) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_live.server.is_open() || g_live.server.open(port, GUN_OUTPUTS_GAME, error);
}

void gun_outputs_close() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_live.server.close();
}

int gun_outputs_clients() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_live.server.is_open() ? g_live.server.clients() : -1;
}

bool gun_outputs_log(const char* path) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_live.log) fclose(g_live.log);
    g_live.log = fopen(path, "w");
    return g_live.log != nullptr;
}

void gun_outputs_held() {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_live.server.is_open()) g_live.quiet();
}

void gun_outputs_end() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_live.close();
}

void gun_outputs_frame() {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_live.server.is_open() && !g_live.log) return;
    g_live.frame(read_game(), g_frame);
    if (g_live.log) fflush(g_live.log);
}

void gun_outputs_state_loaded() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_live.outputs.rebase();
}
