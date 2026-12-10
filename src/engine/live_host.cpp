// What The Lost World's emulator asks of whoever hosts it: the game's own
// window has these (src/runtime/app.cpp), and so do the modes its PC edition
// adds to the cabinet's game, each in a file of its own (survival.cpp,
// random_spawns.cpp, stats.cpp, boss_maker.cpp); inside NicoEngine they are
// stood in for here. Compiled by the engine only (docs/NICOENGINE.md).
//
// Apart from live_game.cpp, which starts the game and gives it its controls:
// a test of the engine's runs the emulator's own code with a game of its own
// in that file's place (its tests/live_test.cpp).
#include <atomic>

#include "game_flow.h"
#include "gun_outputs.h"
#include "live_game.h"
#include "nico_game_api.h"
#include "ppc_rt.h"
#include "random_spawns.h"
#include "runtime.h"
#include "stats.h"
#include "survival.h"

void frame_log(const char*, ...) {}   // (the game's frame log: a debugging aid of its window)
void console_prompt() {}              // (the terminal the game's own program was started from)

// Records and achievements belong to the game's own program and its save
// folder: a game run here counts nothing
void stats_frame() {}
void stats_enter(Ctx&, uint32_t) {}
void stats_state_loaded() {}

// The light guns' force feedback (GUN OUTPUTS): the server is the engine's
// (version 4 of its game API), given the players at each of the game's
// frames, on the game's thread, as the game's own program reads them
// (gun_players.cpp), while the game runs (live_game.cpp says where to:
// game::gun_outputs_to)
namespace {
std::atomic<const NicoHost*> g_outputs_host{nullptr};
std::atomic<bool> g_jumped{false};   // a state was put back since the last frame
}   // namespace

namespace game {
void gun_outputs_to(const NicoHost* host) {
    g_jumped = false;
    g_outputs_host = host;
}
}   // namespace game

void gun_outputs_frame() {
    const NicoHost* host = g_outputs_host;
    if (!host || !host->gun_outputs) return;
    const GunPlayers g = gun_players();
    NicoGunOutputs now{};
    for (int p = 0; p < 2; p++) {
        now.status[p] = g.status[p], now.lives[p] = g.lives[p], now.shots[p] = g.shots[p], now.ammo[p] = g.ammo[p];
        now.lamp[p] = g.lamp[p] ? 1 : 0;
    }
    now.jumped = g_jumped.exchange(false) ? 1 : 0;
    host->gun_outputs(host->self, &now);
}
void gun_outputs_state_loaded() { g_jumped = true; }

// The survival mode and the shuffled encounters are the PC edition's, picked
// in its menu: here the game is the cabinet's. Neither is ever on, no arena
// reached is kept for them, and no call of the game's is left out
bool survival_enabled() { return false; }
bool survival_owns_inputs() { return false; }
bool survival_frame(Ctx&) { return false; }
void survival_enter(Ctx&, uint32_t) {}
bool survival_spawn_call(Ctx&, uint32_t) { return false; }
void random_spawns_enter(Ctx&, uint32_t) {}
void random_spawns_frame() {}

// Making the boss states (--make-boss-state, its boss_maker.cpp) is a tool of
// the game's own program: never asked for here
int g_boss_maker = -1;
void boss_maker_frame() {}
