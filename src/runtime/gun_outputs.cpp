// GUN OUTPUTS in this game (gun_outputs.h): NicoEngine's light gun outputs
// (its modules/light_gun_outputs.h, the same server the engine opens for the
// game run inside it) fed with the players read from the game's RAM
// (gun_players.cpp). The engine's Live keeps the game's thread and the
// window's apart with a lock of its own
#include "gun_outputs.h"

#include <cstdint>

#include "game_flow.h"   // g_frame
#include "light_gun_outputs.h"

namespace {

// The game's: the recoil follows the shots it counts, and the bullets left are
// sent as well (P1_Ammo, P1_Clip)
struct GameLive : nico::gun_outputs::Live {
    GameLive() { game(GUN_OUTPUTS_GAME, nico::gun_outputs::SHOTS | nico::gun_outputs::AMMO); }
};
GameLive g_live;

}  // namespace

bool gun_outputs_open(int port, std::string& error) { return g_live.open(port, error); }
void gun_outputs_close() { g_live.close(); }
int gun_outputs_clients() { return g_live.clients(); }
bool gun_outputs_log(const char* path) { return g_live.log(path); }
void gun_outputs_held() { g_live.held(); }
void gun_outputs_end() { g_live.end(); }

void gun_outputs_frame() {
    const GunPlayers now = gun_players();
    nico::gun_outputs::Players g;
    for (int p = 0; p < 2; p++) {
        g.status[p] = now.status[p], g.lives[p] = now.lives[p], g.shots[p] = now.shots[p], g.ammo[p] = now.ammo[p];
        g.lamp[p] = now.lamp[p];
    }
    g_live.frame(g, g_frame);
}

void gun_outputs_state_loaded() { g_live.rebase(); }
