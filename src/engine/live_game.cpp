// The Lost World running inside NicoEngine (live_game.h). The game's
// emulator (src/runtime and src/audio) is compiled as it is; this file
// stands where the game's own window does (src/runtime/app.cpp): it starts
// the boards the way that file does for the cabinet's own game. The few
// things the emulator asks of whoever hosts it are in live_host.cpp.
// Compiled by the engine only (docs/NICOENGINE.md), never by the game's build.
//
// What the game's window adds for the PC is left out: the menus, the saved
// settings, the records and achievements, the survival and boss modes, the
// shuffled encounters, the weather. The game is the cabinet's: a coin and
// START. It is played with the mouse, the keyboard or gamepads, through the
// engine's light gun module, which the engine runs (version 2 of its game
// API): the game gets each gun's aim, trigger and reload, and tells the
// module who is playing and what there is to shoot at.
#include "live_game.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "cabinet.h"
#include "debug_start.h"
#include "disk_writer.h"
#include "eeprom.h"
#include "inputs.h"
#include "game_ram.h"
#include "game_scene.h"   // (its name, its id, its repository and program)
#include "gun_outputs.h"  // (GUN_OUTPUTS_GAME)
#include "model3_tables.h"   // (its frames: the engine's Model 3 adapter, compiled with the game)
#include "nico_game_api.h"
#include "ppc_rt.h"
#include "r3d_scene.h"
#include "runtime.h"   // (and with it the game's sound: src/audio)

namespace game {

namespace {

// (a build for where there is no ROM: CMakeLists.txt)
#ifdef NICO_LIVE_STANDIN
constexpr bool STANDIN = true;
#else
constexpr bool STANDIN = false;
#endif

// What the engine gives the game (its folders, a pad's rumble): from start to stop
const NicoHost* g_host = nullptr;
// The sound board's gain, 0..10: 5 is the cabinet's own
int g_volume = 5;
// The skies: 0 the cabinet's own pictures, 1 drawn anew (the game's own program's SKY: PROCEDURAL, as it starts)
int g_sky = 1;
// The rain and thunder heard with the engine's weather (the game's own
// program's WEATHER SOUND, as it starts): off, low, medium, high
int g_weather_sound = 2;
constexpr float WEATHER_SOUND_LEVEL[4] = {0.0f, 0.5f, 1.0f, 1.6f};
const char* const WEATHER_SOUNDS[] = {"Off", "Low", "Medium", "High"};
// The engine's lightning strikes heard so far (weather_heard)
int g_strikes_heard = 0;
// Each player's lives at the last step (the game's own count: game_ram.h)
constexpr uint32_t LIVES[2] = {ram::P1_LIVES, ram::P2_LIVES};
uint32_t g_lives_was[2] = {0, 0};

// ---- The table's settings: the sound and the skies (the guns' are the engine's) ----
const char* const SKIES[] = {"Original", "Procedural"};
constexpr const char* STARTS[] = {"Cabinet", "Stage 1", "Stage 2", "Stage 3", "Stage 4", "Stage 5"};
static_assert(sizeof(STARTS) / sizeof(STARTS[0]) == lw_debug::STAGES + 1);
int start_at = 0;
bool debug_boot = false;   // latched before the board starts
std::atomic<bool> skip_lod_cull{false};
constexpr size_t SETTINGS = 5;

int setting(size_t index, NicoSetting* out) {
    *out = NicoSetting{};
    out->hint = out->unit = "";
    if (index == 3) {
        out->id = "lw_stage", out->group = "Debug", out->label = "Start at", out->kind = NICO_SETTING_CHOICE;
        out->choices = STARTS, out->value = start_at, out->most = lw_debug::STAGES, out->step = 1;
        out->hint = "Choose before the first F5. Restart NicoEngine to change an active game. Cabinet restores normal startup.";
        return 1;
    }
    if (index == 4) {
        out->id = "lw_no_lod", out->group = "Debug", out->label = "Skip LOD culling", out->kind = NICO_SETTING_SWITCH;
        out->value = skip_lod_cull.load(), out->most = 1, out->step = 1;
        out->hint = "Bypass the distance rejection like LW_NOLOD. Mesh selection and fades still apply.";
        return 1;
    }
    if (index == 0) {
        out->id = "volume", out->group = "Sound", out->label = "Sound", out->kind = NICO_SETTING_LEVEL;
        out->value = g_volume, out->initial = 5, out->least = 0, out->most = 10, out->step = 1;
        out->hint = "The dinosaurs, the guns and the music: 5 is as loud as the cabinet";
        return 1;
    }
    if (index == 1) {
        out->id = "sky", out->group = "Effects", out->label = "Sky", out->kind = NICO_SETTING_CHOICE;
        out->choices = SKIES, out->value = g_sky, out->initial = 1, out->least = 0, out->most = 1, out->step = 1;
        out->hint = "The skies drawn anew with soft clouds that drift, sharp at any size, or the cabinet's own pictures";
        return 1;
    }
    if (index == 2) {
        out->id = "weather_sound", out->group = "Sound", out->label = "Weather sound", out->kind = NICO_SETTING_CHOICE;
        out->choices = WEATHER_SOUNDS, out->value = g_weather_sound, out->initial = 2, out->least = 0, out->most = 3, out->step = 1;
        out->hint = "Rain and thunder where the engine's weather (Effects) rains and strikes";
        return 1;
    }
    return 0;
}

int set(const char* id, int value) {
    if (!strcmp(id, "lw_stage")) {
        if (value < 0 || value > lw_debug::STAGES) return 0;
        start_at = value;
        return 1;
    }
    if (!strcmp(id, "lw_no_lod")) {
        if (value < 0 || value > 1) return 0;
        skip_lod_cull = value != 0;
        return 1;
    }
    if (!strcmp(id, "volume")) {
        if (value < 0 || value > 10) return 0;
        g_volume = value;
        g_sound.set_volume(float(value));
        return 1;
    }
    if (!strcmp(id, "sky")) {
        if (value < 0 || value > 1) return 0;
        g_sky = value;
        return 1;
    }
    if (!strcmp(id, "weather_sound")) {
        if (value < 0 || value > 3) return 0;
        g_weather_sound = value;
        g_sound.weather().set_level(WEATHER_SOUND_LEVEL[value]);
        return 1;
    }
    return 0;
}

// ---- The weather (version 3): the game asks for none in the cabinet's
// game (its own program's weather is RANDOM SPAWNS' and survival's, never
// on in the engine); it hears the engine's rain and lightning ----
void weather_heard(const NicoWeatherHeard* now) {
    g_sound.weather().set_rain(now->rain);
    if (now->strikes != g_strikes_heard) {
        g_strikes_heard = now->strikes;
        if (now->last_strike >= 0) g_sound.weather().strike(now->last_strike);
    }
}

// ---- Life ----
// Switches the cabinet on as the game's own program does (src/runtime/
// cabinet.h, the same steps), from the ROM files of the data folder, and
// starts the game's thread: no menu of the PC edition, no records. The
// cabinet's own memory is kept in the save folder
bool start_game(const std::string& data_dir, const std::string& save_dir, std::string& error) {
    if (STANDIN) {
        error = "this build has a stand-in where the game's recompiled program goes (NICO_LIVE_STANDIN): it can start no game";
        return false;
    }
    // The ROM, as the game's build left it in its data folder
    std::vector<uint8_t> program, samples;
    if (!cabinet_rom(data_dir, program, samples, error)) return false;
    printf("ROM: %s\n", data_dir.c_str());

    // The sound board, with the game's own defaults (how loud: as set,
    // live_set). The rain and the thunder its PC edition adds go with the
    // engine's weather (weather_heard), as loud as Weather sound says
    g_sound.init(std::move(program), std::move(samples), &g_audio);
    g_sound.set_volume(float(g_volume));
    Scsp::set_cubic(true);
    g_sound.set_rear_boost(0);
    g_sound.weather().load("res/sound");
    g_sound.weather().set_level(WEATHER_SOUND_LEVEL[g_weather_sound]);
    g_audio.set_speakers(AudioStream::Speakers(0));

    // The cabinet's memory (operator settings, rankings): one of the engine's
    // own, so the game's own program keeps the one it has
    if (!cabinet_memory(save_dir + "/eeprom.bin", false)) {
        error = "no memory for the game";
        return false;
    }
    cabinet_clock(true);
    // The cabinet's game from its SEGA logo: nothing held, its attract as it
    // is, no free play but the operator's, no subtitles, the power-on
    // screens gone through unseen and silent
    g_hold = false;
    g_skip_attract = false;
    g_free_play = false;
    g_subtitles = 0;
    debug_boot = start_at != 0;
    lw_debug::begin(start_at);
    if (!cabinet_start(false)) {
        error = "the game's thread could not be started";
        g_audio.stop();
        return false;
    }
    return true;
}

int start(const NicoHost* host, char* error, size_t error_size) {
    std::string why;
    gun_outputs_to(host);   // (before the game's thread gives its first frame)
    if (!host || !start_game(host->data_dir ? host->data_dir : "", host->save_dir ? host->save_dir : "", why)) {
        gun_outputs_to(nullptr);
        if (error && error_size) snprintf(error, error_size, "%s", host ? why.c_str() : "no host");
        return 0;
    }
    g_host = host;
    return 1;
}

void hold(int on) { g_hold = on != 0; }

// false while there is nothing to show yet: the game goes through its
// power-on screens unseen, at full speed, up to the SEGA logo
int shown() { return !g_boot_skip; }

// The game's thread parked, the sound stopped, the cabinet's memory written
void stop() {
    // (the game's thread cannot be unwound: it parks itself at its next frame)
    g_quit = true;
    for (int i = 0; i < 100 && !g_parked; i++) Sleep(10);
    gun_outputs_to(nullptr);
    g_host = nullptr;
    g_audio.stop();
    disk_flush();   // the cabinet's memory, if the game wrote to it
    cabinet_clock_end();
}

// ---- Controls ----
// The cabinet's controls, as the engine's light gun module gives them (the
// engine's modules/light_guns.h has what does what), and a long jolt for the
// pads of a player who loses a life, as strong and as long as in the game's
// own window (its app_input.cpp; each shot and each reload are the module's own)
void controls(const NicoControls* now) {
    if (debug_boot && g_boot_skip) return;   // the board is driving course selection
    Inputs& in = g_inputs;
    for (int p = 0; p < 2; p++) {
        const NicoGunState& gun = now->gun[p];
        in.p[p].coin = now->cabinet.coin[p] != 0, in.p[p].start = now->cabinet.start[p] != 0;
        in.p[p].trigger = gun.trigger != 0, in.p[p].offscreen = gun.reload != 0;
        if (gun.aims) set_player_aim(p, gun.aim[0], gun.aim[1]);
        if (gun.join) player_join(p);
    }
    in.test = now->cabinet.test != 0, in.service = now->cabinet.service != 0;
    if (!now->keys_held) return;   // (behind another window, or held: no credit is carried on, nobody is hit)
    join_update();                 // (a credit and then START, each held for a moment)
    for (int p = 0; p < 2; p++) {
        const uint32_t lives = rd32(LIVES[p]);
        if (in.p[p].playing && lives < g_lives_was[p] && g_host && g_host->rumble) g_host->rumble(g_host->self, p, 1.0f, 0.9f, 0.38f);
        g_lives_was[p] = lives;
    }
}

// Who is in a game, how far beyond its screen the guns reach (as the
// picture's width set it, live_before_build), and a box around each enemy the
// game placed on screen in its last frame, for a pad's aim assist (runtime.h,
// enemy_box: the same boxes as the game's own window)
void gun_needs(NicoGunNeeds* out) {
    out->playing[0] = g_inputs.p[0].playing, out->playing[1] = g_inputs.p[1].playing;
    out->reach = gun_reach();
    out->target_count = 0;
    for (const EnemyMark& m : enemy_marks()) {
        if (out->target_count == NICO_TARGETS) break;
        const ScreenBox b = enemy_box(m);
        float* box = out->target[out->target_count++];
        box[0] = b.x0, box[1] = b.y0, box[2] = b.x1, box[3] = b.y1;
    }
}

size_t setting_count() { return SETTINGS; }

const NicoGameInfo INFO = {NICO_GAME_API_VERSION, NAME, ID, REPO, EXE, "model3"};

const NicoGame TABLE = {
    &INFO,
    start, hold, shown, stop,
    NICO_MODULE_GUN, controls, gun_needs,
    nullptr,                      // (no line of its own: the guns' say it all)
    setting_count, setting, set,
    nullptr, nullptr, nullptr,    // (no switches)
    nullptr,                      // (its art packs are read by the engine's adapter, as the board's)
    nullptr,                      // (no weather of its own asked for: the cabinet's game has none)
    weather_heard,
    GUN_OUTPUTS_GAME, NICO_OUTPUTS_SHOTS | NICO_OUTPUTS_AMMO,   // the light guns' force feedback (live_host.cpp): the shots the game counts, the bullets left
    model3_new_source, model3_new_live_frames,   // its frames: its snapshots', and the game running's
};

}   // namespace

// ---- The board's moments (live_game.h) ----

// As the game's own window for each picture: the guns cover the whole of it,
// the sides of a wide one too, and the game is told how far beyond its own
// screen that is (it then aims its shots and draws its X from where the gun
// points, not from the eight bits the cabinet's gun gives)
void live_before_build(R3DSceneBuilder& builder, float wide, nico::Lighting) {
    builder.set_skip_lod_cull(skip_lod_cull.load());
    g_aim_reach = std::max(0.0f, (wide - 1.0f) / 2.0f);
}

void live_builder(R3DSceneBuilder&, TexturePack&) {}
bool live_skies() { return g_sky != 0; }
std::vector<nico::WorldObject> live_objects() { return {}; }
std::string live_report(const std::vector<uint32_t>&) { return {}; }

// The stage select screen marks the gun with a small textured dot in its top
// view (in a stage the game draws an X with no texture): the game maps the
// gun another way there, and keeps its dot on its own 4:3 picture
void live_after_build(const R3DScene& scene) { g_select_aim = select_dot_on_screen(scene); }

}   // namespace game

// The one name the game gives the engine (the engine's api/nico_game_api.h)
extern "C" const NicoGame* nico_game_entry(void) { return &game::TABLE; }
