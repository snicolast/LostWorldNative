// The list of game modes and the walks over it (game_modes.h)
#define WIN32_LEAN_AND_MEAN   // runtime.h brings windows.h: no min/max macros
#define NOMINMAX
#include "game_modes.h"

#include "game_flow.h"
#include "gun_outputs.h"
#include "ppc_rt.h"
#include "random_spawns.h"
#include "runtime.h"
#include "stats.h"
#include "survival.h"
#ifdef NICO_GAME_MODULE
#include <cstdio>
#include "debug_start.h"
#include "game_ram.h"

namespace lw_debug {
static Start launch;
void begin(int stage) {
    launch = Start{stage};
    printf("[debug] TLW launch lw_stage=%d\n", stage);
    if (stage) rt_hook_function(NEXT_STAGE);
}
}  // namespace lw_debug
#endif

namespace {

#ifdef NICO_GAME_MODULE
bool debug_starting() { return lw_debug::launch.stage != 0; }
void write_stage(uint32_t i, uint32_t stage) {
    wr32(ram::PLAYLIST + 4 * i, stage);
}
void debug_enter(Ctx&, uint32_t fn) {
    if (!debug_starting() || fn != lw_debug::NEXT_STAGE) return;
    const uint32_t index = rd32(ram::PLAYLIST_INDEX);
    lw_debug::launch.prepare(index, write_stage);
    printf("[debug] TLW next stage %d at slot %u, frame %llu\n", lw_debug::launch.stage,
           unsigned(index + 1), (unsigned long long)g_frame);
}
bool debug_frame(Ctx&) {
    if (debug_starting())
        lw_debug::launch.frame(g_inputs.p[0], g_frame, rd32(ram::COURSE_SELECT), rd32(ram::GAME_MODE),
                               rd32(ram::PLAYLIST_INDEX), rd8(ram::STAGE), write_stage);
    return false;
}
bool debug_ready() {
    if (!lw_debug::launch.done) return false;
    printf("[debug] TLW %s at frame %llu, requested %d, actual %u, mode %X, select %X, index %X\n",
           g_frame >= lw_debug::TIMEOUT ? "timeout" : "ready", (unsigned long long)g_frame, lw_debug::launch.stage,
           unsigned(rd8(ram::STAGE)) + 1, unsigned(rd32(ram::GAME_MODE)), unsigned(rd32(ram::COURSE_SELECT)),
           unsigned(rd32(ram::PLAYLIST_INDEX)));
    lw_debug::launch = {};
    return true;
}
#endif

// Survival: waves at one stop of a stage (survival.cpp)
bool survival_call(Ctx& c, uint32_t addr) {
    return c.lr == SURVIVAL_SPAWN_RETURN && survival_spawn_call(c, addr);
}
bool survival_boot_done() {
    return !survival_owns_inputs() || g_frame > 200000;   // (survival gives up first)
}

// Random spawns (random_spawns.cpp)
bool random_spawns_vblank(Ctx&) {
    random_spawns_frame();
    return false;
}

// Play statistics (stats.cpp)
bool stats_vblank(Ctx&) {
    stats_frame();
    return false;
}

// GUN OUTPUTS: the recoil and the rest for the light guns' programs (gun_outputs.cpp)
bool gun_outputs_vblank(Ctx&) {
    gun_outputs_frame();
    return false;
}

// --make-boss-state (boss_maker.cpp)
bool boss_maker_on() { return g_boss_maker >= 0; }
bool boss_maker_vblank(Ctx&) {
    if (g_boss_maker >= 0) boss_maker_frame();
    return false;
}

// In the order their vblank runs
const GameMode MODES[] = {
#ifdef NICO_GAME_MODULE
    {.name = "debug start", .on_function = debug_enter, .on_vblank = debug_frame,
     .takes_over = debug_starting, .owns_boot = debug_starting, .boot_done = debug_ready},
#endif
    {.name = "survival", .on_function = survival_enter, .on_call = survival_call, .on_vblank = survival_frame,
     .takes_over = survival_enabled, .owns_boot = survival_enabled, .boot_done = survival_boot_done},
    {.name = "stats", .on_function = stats_enter, .on_vblank = stats_vblank, .on_state_loaded = stats_state_loaded},
    {.name = "random spawns", .on_function = random_spawns_enter, .on_vblank = random_spawns_vblank},
    {.name = "gun outputs", .on_vblank = gun_outputs_vblank, .on_state_loaded = gun_outputs_state_loaded},
    {.name = "boss maker", .on_vblank = boss_maker_vblank, .takes_over = boss_maker_on},
};

}  // namespace

void game_modes_function(Ctx& c, uint32_t fn) {
    for (const GameMode& m : MODES)
        if (m.on_function) m.on_function(c, fn);
}

bool game_modes_call(Ctx& c, uint32_t addr) {
    for (const GameMode& m : MODES)
        if (m.on_call && m.on_call(c, addr)) return true;
    return false;
}

bool game_modes_vblank(Ctx& c) {
    bool hold = false;
    for (const GameMode& m : MODES)
        if (m.on_vblank && m.on_vblank(c)) hold = true;
    return hold;
}

void game_modes_state_loaded() {
    for (const GameMode& m : MODES)
        if (m.on_state_loaded) m.on_state_loaded();
}

bool game_mode_takes_over() {
    for (const GameMode& m : MODES)
        if (m.takes_over && m.takes_over()) return true;
    return false;
}

const GameMode* game_mode_owning_boot() {
    for (const GameMode& m : MODES)
        if (m.owns_boot && m.owns_boot()) return &m;
    return nullptr;
}
