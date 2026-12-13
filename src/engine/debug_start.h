// The module's one-shot stage selection. Only the board thread advances it.
// The editor owns the menu value, copied here once before launching the board.
#pragma once
#include <cstdint>
#include "inputs.h"

namespace lw_debug {
constexpr int STAGES = 5;
constexpr uint32_t NEXT_STAGE = 0x00081364;  // as in survival.cpp
constexpr uint64_t TIMEOUT = 20000;

void begin(int stage);

struct Start {
    int stage = 0;   // 0 = ordinary cabinet boot, 1..5 = requested stage
    bool prepared = false, done = false;
    unsigned direct_frames = 0;

    // The game reads list[++index]. Expert can skip several entries before
    // play. Cover all of them as Survival does, even if the list is rebuilt
    // and consumed between two vblanks.
    template<class Write>
    void prepare(uint32_t index, Write write) {
        if (!stage || done) return;
        const uint32_t first = index + 1;  // -1 before the first stage
        if (first >= STAGES) return;
        for (uint32_t i = first; i < STAGES; ++i) write(i, uint32_t(stage - 1));
        prepared = true;
    }

    template<class Write>
    void frame(PlayerInputs& p, uint64_t tick, uint32_t select, uint32_t mode, uint32_t index, uint8_t current, Write write) {
        if (!stage || done) return;
        const bool attract = mode == 0 || mode == 1;
        const bool choosing = !attract && select > 0 && select < 0xC;
        // As in boss_maker, keep the choice in RAM before confirming the
        // course. Do not depend on having seen the playlist-init function.
        if (tick >= 900 && tick < TIMEOUT && index == UINT32_MAX && (choosing || mode == 0xB))
            prepare(index, write);

        // The attract can retain 0xC. Conversely a new EEPROM can skip
        // selection entirely. Give the latter a second to open the course
        // screen, as arcade_entry_frame does.
        const bool playing = mode == 0xB && p.playing && index < STAGES && current == stage - 1;
        direct_frames = playing && select == 0 ? direct_frames + 1 : 0;
        done = tick >= TIMEOUT || (playing && (select == 0xC || direct_frames >= 60));
        if (done && prepared) {
            // Hand back a regular route from the entry actually consumed.
            // A timeout before the first read restores the default list.
            const uint32_t first = index + 1;
            for (uint32_t i = first; i < STAGES; ++i)
                write(i, index == UINT32_MAX ? i : (current + i - index) % STAGES);
        }

        const bool press = !done && tick >= 900;
        // The credit alone can enter mode B and load a stage for the
        // tutorial. Keep pressing START until P1 joins or selection opens.
        const bool waiting = attract || (select == 0 && !p.playing);
        auto_coin_start(p, tick, press && waiting, mode != 0xB);
        p.trigger = press && choosing && (select == 1 || select == 2) && tick % 90 < 6;
        p.offscreen = false;
        p.gun_x = p.gun_y = 128;
    }
};
}  // namespace lw_debug
