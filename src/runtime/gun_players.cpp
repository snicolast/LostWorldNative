// The players as GUN OUTPUTS sees them (gun_outputs.h, gun_players), read
// from the game's RAM: for the game's own server (gun_outputs.cpp) and for
// NicoEngine's (src/engine/live_host.cpp)
#define WIN32_LEAN_AND_MEAN   // runtime.h brings windows.h: no min/max macros
#define NOMINMAX
#include "gun_outputs.h"

#include "game_ram.h"
#include "ppc_rt.h"
#include "runtime.h"   // io_written

namespace {

// The output port of the cabinet's I/O board (as the inputs, 0xF0040000 +
// register): what the game last wrote to it
constexpr uint32_t OUTPUT_PORT = 0xF0040014;
constexpr uint8_t LAMP_BIT[2] = {0x04, 0x08};   // START 1 and START 2's lamps

}  // namespace

GunPlayers gun_players() {
    using namespace ram;
    GunPlayers g;
    const uint8_t port = io_written(OUTPUT_PORT);
    for (int p = 0; p < 2; p++) {
        // The player's slot: 1 / 2 playing, 0 on the CONTINUE screen, 3 out (the attract too)
        const int slot = rd8(p ? P2_SLOT : P1_SLOT);
        g.status[p] = slot == 1 || slot == 2 ? 1 : slot == 0 ? 2 : 0;
        g.lives[p] = int(rd32(p ? P2_LIVES : P1_LIVES));
        g.shots[p] = rd16(COUNTERS + 0x10 * uint32_t(p) + 0xC);
        g.ammo[p] = int(rd32(GUN_AMMO + 4 * uint32_t(p)));
        g.lamp[p] = (port & LAMP_BIT[p]) != 0;
    }
    return g;
}
