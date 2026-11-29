// Switching the cabinet on: what every host of the game does to start the
// boards, the same way, written once. The game's window (app.cpp) and
// NicoEngine (src/engine/live_game.cpp) both start the game with these and
// add only their own around them (the window its menus, records and weather;
// the engine nothing). What is not here is a host's own: where the ROM is
// looked for, the sound's settings, what is held at the start
#pragma once
#include <cstdint>
#include <string>
#include <vector>

// The ROM from a data folder, as build.bat extracts it: crom.bin,
// banked_crom.bin and vrom.bin into the game's memory (and g_data_dir), the
// sound board's program and samples into `sound_program` and `sound_samples`.
// false, with `error` saying why, when crom.bin is not there or the rest is missing
bool cabinet_rom(const std::string& dir, std::vector<uint8_t>& sound_program, std::vector<uint8_t>& sound_samples,
                 std::string& error);
// The game's memory and the cabinet's own (operator settings, rankings),
// read from `eeprom` (its folder made if missing; written back as the game
// changes it, unless `read_only`). false: no memory for the game
bool cabinet_memory(const std::string& eeprom, bool read_only);
// The clock the game is paced by: Windows' timer at 1 ms, the time it
// starts from, and whether it keeps to real time (false: as fast as it goes)
void cabinet_clock(bool realtime);
// Windows' timer back as it was, if cabinet_clock set it
void cabinet_clock_end();
// The power-on screens gone through unseen (at full speed, silent, nothing
// on screen) up to the SEGA logo, or seen and heard as on a cabinet
void cabinet_unseen(bool unseen);
// The sound started and the game's thread with it (512 MB of stack: the
// game's code uses the original CPU's stack as memory and nests many calls),
// the power-on screens `seen` or not. false: the thread could not be started
bool cabinet_start(bool seen);
