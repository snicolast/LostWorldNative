// GUN OUTPUTS in this game (gun_outputs.h): game_outputs.h's outputs from the game's RAM
#define WIN32_LEAN_AND_MEAN   // runtime.h brings windows.h: no min/max macros
#define NOMINMAX
#include "gun_outputs.h"

#include <mutex>

#include "game_flow.h"   // g_frame
#include "game_outputs.h"

namespace {

std::mutex g_mutex;
gun_outputs::Live g_live;

// The game's players at this frame (gun_players.cpp), as the server takes them
gun_outputs::Game read_game() {
    const GunPlayers now = gun_players();
    gun_outputs::Game g;
    for (int p = 0; p < 2; p++) {
        g.status[p] = now.status[p], g.lives[p] = now.lives[p], g.shots[p] = now.shots[p];
        g.lamp[p] = now.lamp[p];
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
