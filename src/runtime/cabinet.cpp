// Switching the cabinet on (cabinet.h)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <mmsystem.h>   // timeBeginPeriod

#include <cstdlib>

#include "cabinet.h"
#include "ppc_rt.h"
#include "runtime.h"

namespace {
bool g_timer_set = false;

// A folder as a whole path, for a message
std::string whole(const std::string& path) {
    char full[MAX_PATH];
    DWORD n = GetFullPathNameA(path.c_str(), MAX_PATH, full, nullptr);
    return n && n < MAX_PATH ? std::string(full, n) : path;
}
}   // namespace

bool cabinet_rom(const std::string& dir, std::vector<uint8_t>& sound_program, std::vector<uint8_t>& sound_samples,
                 std::string& error) {
    if (GetFileAttributesA((dir + "/crom.bin").c_str()) == INVALID_FILE_ATTRIBUTES) {
        error = "No crom.bin in " + whole(dir) + ".\nIt is one of the files build.bat extracts from your own lostwsga.zip.";
        return false;
    }
    g_data_dir = dir;
    if (!load_rom("crom.bin", g_crom, true)) {
        error = "crom.bin in " + whole(dir) + " could not be read";
        return false;
    }
    load_rom("banked_crom.bin", g_banked, false);
    load_rom("vrom.bin", g_vrom, false);
    load_rom("sound_program.bin", sound_program, false);
    load_rom("sound_samples.bin", sound_samples, false);
    if (g_banked.empty() || g_vrom.empty() || sound_program.empty() || sound_samples.empty()) {
        // An older romtool.py stopped at the first missing chip and left
        // crom.bin without the rest: say so, not a black screen
        error = "The ROM in " + whole(dir) + " is incomplete: it has crom.bin but not\n"
                "banked_crom.bin, vrom.bin, sound_program.bin and sound_samples.bin.\n\n"
                "Your lostwsga.zip probably lacks some chips. Get a complete lostwsga.zip,\n"
                "put it next to build.bat and run build.bat again.";
        return false;
    }
    return true;
}

bool cabinet_memory(const std::string& eeprom, bool read_only) {
    g_ram = static_cast<uint8_t*>(calloc(RAM_SIZE + 8, 1));
    if (!g_ram) return false;
    const size_t slash = eeprom.find_last_of("/\\");
    if (slash != std::string::npos) CreateDirectoryA(eeprom.substr(0, slash).c_str(), nullptr);
    g_eeprom.load(eeprom, read_only);
    return true;
}

void cabinet_clock(bool realtime) {
    if (!g_timer_set) timeBeginPeriod(1);
    g_timer_set = true;
    QueryPerformanceFrequency(&g_qpf);
    QueryPerformanceCounter(&g_start_time);
    g_realtime = realtime;
}

void cabinet_clock_end() {
    if (g_timer_set) timeEndPeriod(1);
    g_timer_set = false;
}

void cabinet_unseen(bool unseen) {
    g_boot_skip = g_fast_idle = unseen;
    g_sound.set_dsp_enabled(!unseen);
    g_sound.set_muted(unseen);
}

bool cabinet_start(bool seen) {
    g_audio.start();
    cabinet_unseen(!seen);
    HANDLE thread = CreateThread(nullptr, 512u << 20, game_thread, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    if (!thread) return false;
    CloseHandle(thread);
    return true;
}
