// GUN OUTPUTS in this game: the players' shots, hits, lives and start lamps
// read from the game (gun_players.cpp) for NicoEngine's server (its
// modules/light_gun_outputs.h), the recoil and rumble of the light guns'
// force-feedback programs. The server is polled from the game's frames and,
// while the game stands still behind a menu, from the window; a lock keeps
// the two apart. Inside NicoEngine the engine opens it: src/engine/
// live_host.cpp gives it the players.
#pragma once
#include <string>

constexpr int GUN_OUTPUTS_PORT = 8000;              // MAME's network outputs' port
constexpr const char* GUN_OUTPUTS_GAME = "lostwsga";   // the ROM's name, as MAME's and Supermodel's
// The outputs have DemulShooter's names, as Virtua Cop 2's, the bullets
// (P1_Ammo, P1_Clip) included: Hook Of The Reaper's game files take the recoil
// from their fall and the reload from their rise when the gun's recoil
// priority puts Ammo_Value first (gun_outputs/lostwsga.txt, the game file
// shipped with the game, gives it the recoil from P1_CtmRecoil instead). The
// shots, hits and bullets are seen in the game's RAM (game_ram.md): the recoil
// follows the shots the game counts, so the menus, the course select, the
// attract's demonstration and a gun with no game fire nothing, and a pickup's
// gun whose shots use no bullets still kicks.

// The window's thread: the server opened on 127.0.0.1:port (false, and why in
// `error`, when it cannot be: the port taken), closed ("mame_stop" to its
// programs), how many programs it has (-1: closed)
bool gun_outputs_open(int port, std::string& error);
void gun_outputs_close();
int gun_outputs_clients();
// --outputs-log: every change written to `path` as "frame name = value" (tests)
bool gun_outputs_log(const char* path);
// While the game stands still (the menus): no recoil or rumble left on, and a
// program that connects now welcomed
void gun_outputs_held();
// At exit: "mame_stop" to the programs, the log closed
void gun_outputs_end();

// The game thread: every vblank, and a game state put back (no shot or hit from the jump)
void gun_outputs_frame();
void gun_outputs_state_loaded();

// The players at this frame, from the game's RAM (game_ram.md), on the game
// thread: `status` 1 playing, 2 on the CONTINUE screen, 0 out (the attract
// too); `shots` the game's count of each player's shots; `ammo` the bullets
// left in their gun; `lamp` START's
struct GunPlayers {
    int status[2] = {0, 0}, lives[2] = {0, 0}, shots[2] = {0, 0}, ammo[2] = {0, 0};
    bool lamp[2] = {false, false};
};
GunPlayers gun_players();
