// The module's one-shot stage selection. Only the board thread advances it.
// The editor owns the menu value, copied here once before launching the board.
#pragma once
#include <cstdint>
#include "inputs.h"

namespace lw_debug {
constexpr int STAGES = 5;
constexpr uint32_t PLAYLIST_INIT = 0x000812DC, NEXT_STAGE = 0x00081364;  // as in survival.cpp
constexpr uint64_t TIMEOUT = 20000;

void begin(int stage);

struct Start {
    int stage = 0;   // 0 = ordinary cabinet boot, 1..5 = requested stage
    bool armed = false, selected = false, done = false;

    // Only intercept the first course. Some courses advance more than once
    // before play. Rotate the remaining list at each advance so that the
    // player can carry on normally after the chosen stage.
    template<class Write>
    void entered(uint32_t fn, uint32_t index, Write write) {
        if (!stage || done) return;
        if (fn == PLAYLIST_INIT) {
            armed = true;
            return;
        }
        if (fn != NEXT_STAGE || !armed) return;
        const uint32_t first = index + 1;   // initial index is -1
        if (first >= STAGES) return;
        for (uint32_t i = first; i < STAGES; ++i)
            write(i, (stage - 1 + i - first) % STAGES);
        selected = true;
    }

    void frame(PlayerInputs& p, uint64_t tick, uint32_t select, uint32_t mode, uint8_t current) {
        if (!stage || done) return;
        // A fresh EEPROM can go straight into play without course selection.
        bool playing = select == 0xC || (select == 0 && mode == 0xB);
        done = tick >= TIMEOUT || (selected && playing && current == stage - 1);
        bool press = !done && tick >= 900 && !playing;
        auto_coin_start(p, tick, press && select == 0 && !p.playing);
        p.trigger = press && (select == 1 || select == 2) && tick % 90 < 6;
        p.offscreen = false;
        p.gun_x = p.gun_y = 128;
    }
};
}  // namespace lw_debug
