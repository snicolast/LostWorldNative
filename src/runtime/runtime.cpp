// The Lost World's own part of the Model 3 board it runs on. The board
// itself (memory, devices, interrupts, the frame's timeline, the 53C810, the
// game thread) is the engine's kit (NicoEngine's model3/board,
// docs/MODEL3_BOARD.md); this is what the kit leaves to the game
// (model3::BoardGame): the I/O board's ports as the controls stand, the
// MIDI bytes to its sound board, the game's flow and modes at each vblank,
// the boot run through unseen, its saved states (boss mode, survival's home
// and mark), the modes' own calls, the aim assist's marks and the hooks the
// recompiled program calls (subtitles, the gun's aim), and the debugging
// aids (--trace, --diff, --frames' report, out/missing.txt). The window, the
// renderer and the menus are in app.cpp; runtime.h is the seam.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include <atomic>
#include <mutex>
#include <thread>

#include "board.h"
#include "bosses.h"
#include "game_flow.h"
#include "game_modes.h"
#include "game_ram.h"
#include "../common/game_hz.h"
#include "disk_writer.h"
#include "inputs.h"
#include "fns.h"
#include "runtime.h"
#include "../video/tilegen.h"
#include "stats.h"

std::map<uint32_t, uint64_t> g_trace_hits;   // function -> hit count

// --diff FN@FRAME: on the first call of FN at or after FRAME, saves the CPU
// state and RAM before and after running it (out/diff_before.bin,
// out/diff_after.bin) plus every device read (out/diff_mmio.bin), then exits.
// tools/diff_unicorn.py replays the call on an independent PowerPC emulator.
uint32_t g_diff_fn = 0xFFFFFFFF;
uint64_t g_diff_frame = 0;
bool g_diff_active = false;
std::vector<uint32_t> g_diff_mmio;   // (address, size, value) triples
void diff_run(Ctx& c, uint32_t fn);

// ---- Shared with the window side (app.cpp): see runtime.h ----
std::string g_data_dir = "data";
int g_frame_limit = INT32_MAX;   // --frames; with --headless, 600 by default
bool g_collect_stats = false;    // the run ends with report()
CabinetSound g_sound;
AudioOut g_audio;
AutoInput g_auto;
std::thread g_state_writer;   // writes a captured game state to its file (state_point) off the game thread
LARGE_INTEGER g_qpf;
// The WARNING notice and the copyright line shown at power-on are run through
// at full speed with nothing on screen: the game appears at the SEGA logo.
std::atomic<bool> g_boot_skip{false};
// The menu stands in for the attract (see attract_guard_frame and
// arcade_entry_frame)
std::atomic<bool> g_skip_attract{false}, g_game_over_menu{false}, g_in_attract{false};
std::atomic<int> g_arcade_entry{0};
// --subtitles off|en|jp / settings: 0 none, 1 English, 2 Japanese (the board's own)
std::atomic<int> g_subtitles{0};

uint64_t g_frame = 0;   // vblanks since power-on (game_flow.h; the board's count)

namespace {

constexpr uint64_t CPU_HZ = 100000000;      // PowerPC 603e at 100 MHz (Step 1.5)

// Dumps the Real3D and 2D layer memories (for the tools: real3d_view.py,
// tilegen_view.py) and texture RAM (texture_view.py reads texture_ram.bin)
void dump_video_memory() {
    CreateDirectoryA("out", nullptr);   // CreateDirectory does not create the parent
    CreateDirectoryA("out/real3d", nullptr);
    struct Region { uint32_t base, size; const char* name; };
    const Region regions[] = {
        {0x8C000000, 0x01000000, "culling_lo"}, {0x8E000000, 0x01000000, "culling_hi"},
        {0x98000000, 0x01000000, "polygon"},
    };
    std::shared_ptr<const R3DFrameState> latest;
    {
        std::lock_guard<std::mutex> lock(g_r3d_mutex);
        latest = g_r3d_latest;
    }
    for (auto& r : regions) {   // the 3D memories are taken from the last closed frame (consistent state)
        if (!latest) break;
        uint32_t top = 0;
        for (auto& [key, page] : latest->pages)
            if ((key << 16) >= r.base && (key << 16) < r.base + r.size) top = std::max(top, (key << 16) + 0x10000 - r.base);
        if (!top) continue;
        std::vector<uint8_t> buf(top, 0);
        for (auto& [key, page] : latest->pages)
            if ((key << 16) >= r.base && (key << 16) < r.base + top) memcpy(&buf[(key << 16) - r.base], page->data(), 0x10000);
        std::string path = std::string("out/real3d/") + r.name + ".bin";
        if (FILE* f = fopen(path.c_str(), "wb")) { fwrite(buf.data(), 1, buf.size(), f); fclose(f); }
        else fprintf(stderr, "[warning] could not write %s\n", path.c_str());
        printf("  %-12s %08X  %u KB\n", r.name, r.base, top / 1024);
    }
    std::vector<uint8_t> tilegen(0x200000);
    model3::board_read(0xF1000000, tilegen.data(), tilegen.size());
    if (FILE* f = fopen("out/real3d/tilegen.bin", "wb")) { fwrite(tilegen.data(), 1, tilegen.size(), f); fclose(f); }
    printf("  %-12s %08X  %u KB\n", "tilegen", 0xF1000000u, unsigned(tilegen.size() / 1024));
    g_texture_ram.dump("out/real3d/texture_ram.bin");
    printf("  texture_ram  (2048 x 2048, 16 bits)\n");
}

void report() {
    printf("\n================ REPORT ================\n");
    printf("Frames: %llu  cycles: %llu  MSR: %08X\n", (unsigned long long)g_frame,
           (unsigned long long)g_ctx.cycles, g_ctx.msr);
    model3::board_report();   // (the interrupts, the functions missing, the 53C810's copies)
    printf("\nSound: %u notes restarted on stopped voices (they used to be lost)\n", unsigned(Scsp::restarted()));
    g_sound.close_wav();
    if (!g_trace_hits.empty()) {
        printf("\nTraced functions (times called):\n");
        for (auto& [fn, n] : g_trace_hits) printf("  fn_%08X  %llu\n", fn, (unsigned long long)n);
    }
    if (FILE* f = fopen("out/ram.bin", "wb")) {   // for analysis with the tools
        fwrite(g_ram, 1, RAM_SIZE, f);
        fclose(f);
    }
    printf("\nVideo memories dumped to out/real3d/:\n");
    dump_video_memory();
    fflush(stdout);
}

}  // namespace

bool load_rom(const std::string& name, std::vector<uint8_t>& out, bool required) {
    std::string path = g_data_dir + "/" + name;
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) {
        if (required) fprintf(stderr, "Cannot find %s (run tools/romtool.py first)\n", path.c_str());
        return false;
    }
    fseek(f, 0, SEEK_END);
    out.resize(ftell(f));
    fseek(f, 0, SEEK_SET);
    fread(out.data(), 1, out.size(), f);
    fclose(f);
    return true;
}

// ---- Differential testing (--diff) ----
static void diff_save(const char* path, const Ctx& c, uint32_t fn) {
    FILE* f = fopen(path, "wb");
    if (!f) return;
    uint32_t hdr[8] = {0x4C574446 /*LWDF*/, fn, c.cr, c.xer, c.lr, c.ctr, c.msr, c.fpscr};
    fwrite(hdr, 4, 8, f);
    fwrite(c.r, 4, 32, f);
    for (int i = 0; i < 32; i++) fwrite(&c.f[i].u, 8, 1, f);
    uint8_t bank = 0;
    model3::board_read(0xF0100008, &bank, 1);
    fwrite(&bank, 1, 1, f);
    fwrite(g_ram, 1, RAM_SIZE, f);
    fclose(f);
}

// The recompiled function at addr (g_fn_table is sorted by address), or null
static inline const FnEntry* fn_lookup(uint32_t addr) {
    const FnEntry* end = g_fn_table + g_fn_count;
    const FnEntry* e = std::lower_bound(g_fn_table, end, addr, [](const FnEntry& f, uint32_t a) { return f.addr < a; });
    return e != end && e->addr == addr ? e : nullptr;
}

void diff_run(Ctx& c, uint32_t fn) {
    if (g_frame < g_diff_frame) return;
    g_diff_active = true;
    model3::board_hold_events(true);   // run the function once, with events held off
    model3::board_log_reads(&g_diff_mmio);
    diff_save("out/diff_before.bin", c, fn);
    if (const FnEntry* e = fn_lookup(fn)) e->fn(c);
    model3::board_log_reads(nullptr);
    diff_save("out/diff_after.bin", c, fn);
    if (FILE* f = fopen("out/diff_mmio.bin", "wb")) {
        fwrite(g_diff_mmio.data(), 4, g_diff_mmio.size(), f);
        fclose(f);
    }
    printf("diff: fn_%08X at frame %llu saved (%zu device reads)\n", fn,
           (unsigned long long)g_frame, g_diff_mmio.size() / 3);
    exit_from_game_thread(0);
}

namespace {
double g_boot_s = now_seconds();   // when the process started (the boot skip reports how long it took)
}  // namespace

// Exit from the game thread itself: nothing else pushes audio, so it is
// stopped here before the process goes away
[[noreturn]] void exit_from_game_thread(int code) {
    fflush(stdout);
    if (g_state_writer.joinable()) g_state_writer.join();   // a state still being written
    disk_flush();                                            // and the saves (EEPROM, records)
    g_audio.stop();
    console_prompt();
    ExitProcess(code);
}

namespace {

// The SEGA logo is the first boot screen that fills the screen (grey backdrop);
// the ones before it are a few lines of text on black
bool boot_logo_up() {
    static std::vector<uint32_t> back(BACK_W * SCREEN_H), front(SCREEN_W * SCREEN_H), raw(SCREEN_W * SCREEN_H);
    TileGen::compose(g_video_vram.data(), {.back = back.data(), .front = front.data(), .front_raw = raw.data()});
    int lit = 0;
    for (int y = 0; y < SCREEN_H; y++)
        for (int x = 0; x < SCREEN_W; x++) {
            uint32_t b = back[y * BACK_W + BACK_MARGIN + x], f = raw[y * SCREEN_W + x];
            lit += ((f >> 24) && (f & 0xFFFFFF)) || ((b >> 24) && (b & 0xFFFFFF));
        }
    return lit * 4 > SCREEN_W * SCREEN_H;
}
}  // namespace


// ---- Game states (boss mode) ----
// The recompiled code keeps the whole CPU in g_ctx and the emulated RAM; the
// native stack only mirrors the chain of PowerPC calls. Every frame the game
// waits for the vblank in one loop (IDLE in ppc_rt.h), called from its main
// loop, so a state taken there can be put back later, from inside the same
// loop, when the chain of saved return addresses on the PowerPC stack is the
// same: CPU registers, RAM, device memory (Real3D, 2D layer, banks) and the
// texture RAM are replaced; the timing, the sound board and the inputs carry on.
// (The board's devices' memory: NicoEngine's kit, board_save_memory and
// board_load_memory; the program's waits call the board's idle while
// g_state_op is set: model3::board_call_idle)
std::atomic<int> g_state_op{0};   // 0 nothing, 1 save, 2 load, 3 keep as home, 4 keep as the mark
static void set_state_op(int op) {
    g_state_op = op;
    model3::board_call_idle(op != 0);
}
namespace {
constexpr uint32_t STATE_MAGIC = 0x5357474C;   // "LGWS"
constexpr uint32_t STATE_VERSION = 2;

struct GameState {
    std::vector<uint32_t> chain;
    Ctx ctx{};
    std::vector<uint8_t> ram;
    // The devices' pages and texture RAM (the Real3D's pages unchanged since
    // the last frame closed are shared with it instead of copied)
    model3::BoardMemory memory;
    std::vector<uint8_t> sound;   // empty without the sound board
    uint8_t midi_ctrl = 0;
};
std::mutex g_state_mutex;
std::string g_state_path;            // file to write (save)
std::unique_ptr<GameState> g_state;  // state to put back (load)
std::unique_ptr<GameState> g_home;   // the arcade game as it was before the first boss fight
std::unique_ptr<GameState> g_mark;   // survival: the arena's first stop, where each lap starts again
bool g_state_keep_home = false;
std::atomic<int> g_state_result{0};  // 1 done, -1 failed
uint64_t g_state_since = 0;   // the frame a load was asked at (it gives up 600 frames later)
}  // namespace
bool g_logo_up = false;       // the boot has reached the SEGA logo (the game's main loop) once
namespace {

// Return addresses saved on the PowerPC stack, innermost first
std::vector<uint32_t> call_chain(const uint8_t* ram, uint32_t sp) {
    auto rd = [&](uint32_t a) { return a < RAM_SIZE - 3 ? bswap32(*reinterpret_cast<const uint32_t*>(ram + a)) : 0u; };
    std::vector<uint32_t> chain;
    for (int i = 0; i < 32 && sp && sp < RAM_SIZE - 8; i++) {
        uint32_t prev = rd(sp);
        if (!prev || prev <= sp) break;
        chain.push_back(rd(prev + 4));
        sp = prev;
    }
    return chain;
}

// Zero runs and literal runs: the RAM and the device pages are mostly empty
void put_packed(FILE* f, const uint8_t* p, size_t n) {
    fwrite(&n, sizeof(n), 1, f);
    size_t i = 0;
    while (i < n) {
        uint32_t zeros = 0, lit = 0;
        while (i + zeros < n && p[i + zeros] == 0) zeros++;
        size_t s = i + zeros;
        while (s + lit < n) {
            size_t z = 0;
            while (s + lit + z < n && z < 16 && p[s + lit + z] == 0) z++;
            if (z >= 16 || s + lit + z == n) break;
            lit += uint32_t(z) + 1;
        }
        fwrite(&zeros, 4, 1, f);
        fwrite(&lit, 4, 1, f);
        fwrite(p + s, 1, lit, f);
        i = s + lit;
    }
}
bool get_packed(FILE* f, std::vector<uint8_t>& out) {
    size_t n = 0;
    if (fread(&n, sizeof(n), 1, f) != 1 || n > (64u << 20)) return false;
    out.assign(n, 0);
    size_t i = 0;
    while (i < n) {
        uint32_t zeros, lit;
        if (fread(&zeros, 4, 1, f) != 1 || fread(&lit, 4, 1, f) != 1 || i + zeros + lit > n) return false;
        i += zeros;
        if (fread(out.data() + i, 1, lit, f) != lit) return false;
        i += lit;
    }
    return true;
}

std::unique_ptr<GameState> capture_state(const Ctx& c) {
    auto st = std::make_unique<GameState>();
    st->chain = call_chain(g_ram, c.r[1]);
    st->ctx = c;
    st->ram.assign(g_ram, g_ram + RAM_SIZE);
    model3::board_save_memory(st->memory);
    g_sound.save_state(st->sound);
    st->midi_ctrl = model3::board_midi_control();
    return st;
}

bool write_state(const char* path, const GameState& st) {
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    uint32_t head[4] = {STATE_MAGIC, STATE_VERSION, uint32_t(sizeof(Ctx)), uint32_t(st.chain.size())};
    fwrite(head, 4, 4, f);
    fwrite(st.chain.data(), 4, st.chain.size(), f);
    fwrite(&st.ctx, sizeof(Ctx), 1, f);
    put_packed(f, st.ram.data(), st.ram.size());
    const model3::BoardMemory& m = st.memory;
    uint32_t count = uint32_t(m.pages.size() + m.shared.size());
    fwrite(&count, 4, 1, f);
    for (auto& [key, page] : m.pages) {
        fwrite(&key, 4, 1, f);
        put_packed(f, page.data(), page.size());
    }
    for (auto& [key, page] : m.shared) {
        fwrite(&key, 4, 1, f);
        put_packed(f, page->data(), page->size());
    }
    put_packed(f, reinterpret_cast<const uint8_t*>(m.texture.data()), m.texture.size() * 2);
    put_packed(f, st.sound.data(), st.sound.size());
    fwrite(&st.midi_ctrl, 1, 1, f);
    bool ok = ferror(f) == 0;
    fclose(f);
    return ok;
}

std::unique_ptr<GameState> read_state(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return nullptr;
    auto st = std::make_unique<GameState>();
    uint32_t head[4];
    bool ok = fread(head, 4, 4, f) == 4 && head[0] == STATE_MAGIC && head[1] == STATE_VERSION &&
              head[2] == sizeof(Ctx) && head[3] <= 32;
    if (ok) {
        st->chain.resize(head[3]);
        ok = fread(st->chain.data(), 4, head[3], f) == head[3] && fread(&st->ctx, sizeof(Ctx), 1, f) == 1 &&
             get_packed(f, st->ram) && st->ram.size() == RAM_SIZE;
    }
    uint32_t count = 0;
    ok = ok && fread(&count, 4, 1, f) == 1 && count < 4096;
    for (uint32_t i = 0; ok && i < count; i++) {
        uint32_t key;
        std::vector<uint8_t> page;
        ok = fread(&key, 4, 1, f) == 1 && get_packed(f, page) && page.size() == 0x10000;
        if (ok) st->memory.pages.emplace_back(key, std::move(page));
    }
    std::vector<uint8_t> tex;
    ok = ok && get_packed(f, tex) && tex.size() == 2048 * 2048 * 2;
    ok = ok && get_packed(f, st->sound) && fread(&st->midi_ctrl, 1, 1, f) == 1;
    fclose(f);
    if (!ok) return nullptr;
    st->memory.texture.resize(tex.size() / 2);
    memcpy(st->memory.texture.data(), tex.data(), tex.size());
    return st;
}

void apply_state(Ctx& c, const GameState& st) {
    uint64_t cycles = c.cycles, next_event = c.next_event;
    c = st.ctx;
    c.cycles = cycles;
    c.next_event = next_event;
    memcpy(g_ram, st.ram.data(), RAM_SIZE);
    model3::board_load_memory(st.memory);
    if (g_sound.load_state(st.sound)) model3::board_set_midi_control(st.midi_ctrl);
}
}  // namespace

// Asks the game thread to save its state to a file / put one back, at its
// next wait for the vblank. game_state_result(): 0 pending, 1 done, -1 failed.
// keep_home: the game as it is just before the first load is kept in memory,
// and game_state_load_home() puts it back (to leave boss mode).
void game_state_save(const std::string& path) {
    std::lock_guard<std::mutex> lock(g_state_mutex);
    if (g_state_writer.joinable()) g_state_writer.join();   // the previous file first (its result is read already)
    g_state_path = path;
    g_state_result = 0;
    set_state_op(1);
}
static bool start_load(std::unique_ptr<GameState> st, bool keep_home) {
    std::lock_guard<std::mutex> lock(g_state_mutex);
    g_state_result = st ? 0 : -1;
    if (!st) return false;
    g_state = std::move(st);
    g_state_keep_home = keep_home;
    g_state_since = g_frame;
    set_state_op(2);
    return true;
}
bool game_state_load(const std::string& path, bool keep_home) {
    return start_load(read_state(path.c_str()), keep_home);
}
bool game_state_load_home() {
    std::unique_ptr<GameState> st;
    {
        std::lock_guard<std::mutex> lock(g_state_mutex);
        if (g_home) st = std::make_unique<GameState>(*g_home);
    }
    return st && start_load(std::move(st), false);
}
// The game as it is becomes the home state (survival mode starts from it).
// Only the first time: with a home already kept it would only replace a load
// still waiting (QUIT TO MAIN MENU puts the home back when the menu closes,
// and CLASSIC ARCADE right after it used to cancel that load: the game went on
// from where it was left, stuck when that was a survival arena)
void game_state_keep_home() {
    std::lock_guard<std::mutex> lock(g_state_mutex);
    if (g_home || g_state_op == 2) return;
    g_state_result = 0;
    g_state_since = g_frame;
    set_state_op(3);
}
// The game as it is becomes the mark (replacing the last one); load_mark puts it back
void game_state_mark() {
    std::lock_guard<std::mutex> lock(g_state_mutex);
    g_state_result = 0;
    g_state_since = g_frame;
    set_state_op(4);
}
bool game_state_load_mark() {
    std::unique_ptr<GameState> st;
    {
        std::lock_guard<std::mutex> lock(g_state_mutex);
        if (g_mark) st = std::make_unique<GameState>(*g_mark);
    }
    return st && start_load(std::move(st), false);
}
bool game_state_has_home() {
    std::lock_guard<std::mutex> lock(g_state_mutex);
    return g_home != nullptr;
}
bool game_state_pending() {
    std::lock_guard<std::mutex> lock(g_state_mutex);
    return g_state_op != 0;
}
bool g_attract_watch_reset = false;   // a state was put back: no game ended there (game_flow.cpp)
int game_state_result() { return g_state_result; }
bool game_state_valid(const std::string& path) {   // a state file this build can read
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    uint32_t head[4] = {};
    bool ok = fread(head, 4, 4, f) == 4 && head[0] == STATE_MAGIC && head[1] == STATE_VERSION && head[2] == sizeof(Ctx);
    fclose(f);
    return ok;
}

// At the program's waits for the vblank while one is asked (the board's idle)
static void state_point(Ctx& c) {
    if (model3::board_in_interrupt()) return;
    std::lock_guard<std::mutex> lock(g_state_mutex);
    if (g_state_op == 1) {
        // The copy is brief; the file is written by another thread, so the
        // game does not stop for the disk (the result comes when it is done)
        if (g_state_writer.joinable()) g_state_writer.join();
        g_state_writer = std::thread([path = g_state_path, st = std::shared_ptr<GameState>(capture_state(c))] {
            g_state_result = write_state(path.c_str(), *st) ? 1 : -1;
        });
        set_state_op(0);
    } else if (g_state_op == 2 && g_state) {
        // Only from the same chain of calls (the main loop); anywhere else
        // (a loading screen waiting in a nested loop) it tries again later.
        // Counted in frames: a nested wait goes round its loop thousands of
        // times a frame, and 600 of those made a load fail now and then (QUIT
        // TO MAIN MENU leaving the game in the survival arena)
        if (call_chain(g_ram, c.r[1]) == g_state->chain) {
            if (g_state_keep_home && !g_home) g_home = capture_state(c);
            apply_state(c, *g_state);
            game_modes_state_loaded();
            g_attract_watch_reset = true;
            g_state_result = 1;
        } else if (g_boot_skip || g_frame - g_state_since < 600) {
            return;
        } else {
            g_state_result = -1;
        }
        g_state.reset();
        set_state_op(0);
    } else if (g_state_op == 3) {
        // Not before the SEGA logo: the boot screens wait in nested loops, and
        // a home kept in one of them could never be loaded again (the game
        // does not come back to that chain of calls)
        if (!g_logo_up) return;
        if (!g_home) g_home = capture_state(c);
        g_state_result = 1;
        set_state_op(0);
    } else if (g_state_op == 4) {
        g_mark = capture_state(c);
        g_state_result = 1;
        set_state_op(0);
    }
}


static void enemy_marks_frame();

// ---- This game's part of the board (model3::BoardGame) ----
namespace {

class LwBoard final : public model3::BoardGame {
public:
    bool read8(uint32_t a, uint8_t& v) override {
        // The I/O board's ports, as the controls stand at the moment they are read
        model3::BoardInputs& in = model3::board_inputs();
        if (a == 0xF0040004) {
            in.system = g_inputs.system_port(false);   // (bank 1, the EEPROM's, is the board's)
        } else if (a == 0xF0040008) {
            in.player[0] = g_inputs.player_port(0);
        } else if (a == 0xF004000C) {
            in.player[1] = g_inputs.player_port(1);
        } else if (a == 0xF004003C) {   // ADC: 0 = P1 X, 1 = P1 Y, 2 = P2 X, 3 = P2 Y (the rest read 0)
            for (int ch = 0; ch < 4; ch++) in.adc[ch] = g_inputs.adc(ch);
        } else if ((a >> 16) == 0xF014) {
            // The RTC as this game has always been answered: its battery,
            // and no clock (the kit's runs on the game's time: untried here)
            v = a == 0xF0140001 ? 0x03 : model3::board_written(a);
            return true;
        }
        return false;
    }
    void midi(uint8_t v) override { g_sound.midi_write(v); }
    void vblank(uint64_t frame) override {
        g_frame = frame;
        enemy_marks_frame();
        game_flow_frame_start();   // language, stage captions, FREE PLAY, who plays (game_flow.cpp)
        if (g_frame % 60 == 0) {
            static double last_s = now_seconds();
            double now = now_seconds();
            double fps = now > last_s ? 60.0 / (now - last_s) : 0.0;
            last_s = now;
            printf("  frame %llu  (pc ~%08X)  %.0f fps\n", (unsigned long long)g_frame, g_ctx.pc_hint, fps);
            fflush(stdout);
        }
        g_auto.apply(g_frame);
        game_flow_modes(g_ctx);   // the attract and the game modes (game_flow.cpp, game_modes.cpp)
    }
    void screen(uint64_t) override {
        if (!g_logo_up && ((g_frame % 4 == 0 && boot_logo_up()) || g_frame > 3000)) g_logo_up = true;
        // A mode that drives the boot (survival: on to the chosen stage at full
        // speed, behind its loading screen) says when it is over.
        // Boss mode: on to the fight's state, behind the menu (app.cpp, update_boss_mode)
        const GameMode* boot_mode = game_mode_owning_boot();
        bool boot_done = boot_mode           ? boot_mode->boot_done()
                         : g_arcade_entry    ? arcade_entry_frame()
                         : g_logo_up && game_state_pending() ? false
                                             : (g_frame % 4 == 0 && boot_logo_up()) || g_frame > 3000;
        if (g_boot_skip && boot_done) {
            // The arcade game at its SEGA logo: the home state, also when
            // CLASSIC ARCADE was picked before the boot got here (it keeps
            // it only once the boot is over)
            if (!boot_mode) game_state_keep_home();
            set_unseen(false);   // the sound fades in from silence; real-time pacing starts from here
            printf("[boot] start screens skipped in %.1f s (frame %llu)\n",
                   now_seconds() - g_boot_s, (unsigned long long)g_frame);
        }
    }
    void sound_frame(double frame_hz) override {
        frame_log("G %llu %.6f\n", (unsigned long long)g_frame, now_seconds());
        if (g_frame >= uint64_t(g_frame_limit)) {
            report();
            exit_from_game_thread(0);
        }
        g_sound.run_frame(frame_hz);
    }
    void entered(Ctx& c, uint32_t fn) override {
        game_modes_function(c, fn);
        if (fn == g_diff_fn && !g_diff_active) {
            diff_run(c, fn);
            return;
        }
        auto it = g_trace_hits.find(fn);
        if (it == g_trace_hits.end()) return;   // filter collision
        if (++it->second > 3) return;            // full detail only for the first 3
        printf("[trace] fn_%08X lr=%08X\n", fn, c.lr);
        for (int i = 0; i < 32; i++) printf("  r%-2d=%08X%s", i, c.r[i], i % 4 == 3 ? "\n" : "");
        for (int i = 3; i <= 10; i++) {
            uint32_t p = c.r[i];
            if (p < RAM_SIZE - 32 || p >= 0xFF000000) {
                printf("  [r%d]:", i);
                for (int k = 0; k < 8; k++) printf(" %08X", rd32(p + 4 * k));
                printf("\n");
            }
        }
    }
    bool call(Ctx& c, uint32_t addr) override { return game_modes_call(c, addr); }
    void idle(Ctx& c) override { state_point(c); }
    void missing(uint32_t addr, uint32_t from) override {
        // tools/analyze.py adds it to the next build
        if (FILE* f = fopen("out/missing.txt", "a")) {
            fprintf(f, "%08X  # called from ~%08X\n", addr, from);
            fclose(f);
        }
    }
};
LwBoard g_board;

}  // namespace

void set_unseen(bool unseen) {
    g_boot_skip = unseen;
    model3::board_set_fast(unseen);   // (and its idle loops skip ahead; back in view, the pacing goes on from here)
    g_sound.set_dsp_enabled(!unseen);
    g_sound.set_muted(unseen);   // (back: it fades in from silence)
}

void board_setup() {
    model3::BoardConfig config;
    config.step = 15;          // Step 1.5: the MPC105, the 53C810, a 2 MB fixed CROM
    config.cpu_hz = CPU_HZ;
    config.pvr = 0;            // (as this game's board always answered: its code does not ask)
    config.security_text = 0;  // no security chip
    config.frame_hz = GAME_HZ;
    model3::board_init(config, {}, &g_board, "");   // (the ROMs: board_roms(), loaded by main(); the EEPROM: cabinet_memory)
    // The ADC's channels past the two guns read 0
    for (int ch = 4; ch < 8; ch++) model3::board_inputs().adc[ch] = 0;
    g_realtime = false;   // (at full speed, as --headless runs, until cabinet_clock asks for real time)
}

DWORD WINAPI game_thread(LPVOID) {
    printf("Running the boot code from 0xFFF00100...\n");
    model3::board_run();
    printf("The main program returned (unexpected)\n");
    report();
    return 0;
}

// The board is set to Japan (COUNTRY in the EEPROM, not editable in the test
// menu): the subtitles and hints come as Japanese images. Every one also has an
// English version in the ROM, used when the country is not Japan. Only the
// game's language flag sees USA; code that reads the setting directly (boot
// warning, coin defaults) keeps the board's value. With subtitles off the
// CONTINUE hints still show, in English.
uint32_t rt_text_region(uint32_t country) { return country == 0 && g_subtitles != 2 ? 1 : country; }
bool rt_subtitles_off() { return g_subtitles == 0; }

// Callers of fn_0003BE44 (return addresses) that are enemies: the raptor task
// (fn_00053D9C) and the one at 0x61E04. Others project other things (0x4F640:
// a fixed object of the scenery). LW_PROJ_LOG=path logs every call, to find more
static const uint32_t ENEMY_PROJECTIONS[] = {0x00053EB0, 0x00061E04};
static std::vector<EnemyMark> g_marks_building, g_marks;
static std::mutex g_marks_mutex;

void rt_projected(uint32_t lr, uint32_t vec, uint32_t px, uint32_t py) {
    static FILE* log = getenv("LW_PROJ_LOG") ? fopen(getenv("LW_PROJ_LOG"), "w") : nullptr;
    float sx = float(f2d(rd32(px))), sy = float(f2d(rd32(py))), vz = float(f2d(rd32(vec + 8)));
    float k = float(f2d(rd32(ram::FOCAL_LENGTH)));   // the projection's focal length in pixels
    if (log) fprintf(log, "%llu %08X %.1f %.1f %.2f\n", (unsigned long long)g_frame, lr, 248 + sx, 192 - sy, vz);
    if (std::find(std::begin(ENEMY_PROJECTIONS), std::end(ENEMY_PROJECTIONS), lr) == std::end(ENEMY_PROJECTIONS)) return;
    float d = std::fabs(vz);
    if (vz <= 0 || !(d > 0.1f) || !std::isfinite(sx) || !std::isfinite(sy)) return;
    g_marks_building.push_back({248 + sx, 192 - sy, k / d});
}

// The gun's aim in a stage, as fn_0000CBF0 made it from the ADC values (x, y
// at `vec`, in units from the middle of the screen): in a wide 3D view it
// goes where the gun points, also in the side bands beyond the 4:3 screen
// (gun_aim_exact). The game aims its shots and draws its X from there
void rt_gun_aimed(uint32_t vec, uint32_t player) {
    float x, y;
    if (player > 1 || !gun_aim_exact(int(player), x, y)) return;
    wr32(vec, d2fbits(x));
    wr32(vec + 4, d2fbits(y));
}

static void enemy_marks_frame() {   // start of a frame: the last one's list is complete
    std::lock_guard<std::mutex> lock(g_marks_mutex);
    g_marks.swap(g_marks_building);
    g_marks_building.clear();
}

std::vector<EnemyMark> enemy_marks() {
    std::lock_guard<std::mutex> lock(g_marks_mutex);
    return g_marks;
}
