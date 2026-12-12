// src/video/hud_band.h: when the top rows of the screen look like a HUD (the
// one rule of the game's program and of its module for NicoEngine)
#include <cstdint>
#include <cstdio>
#include <vector>

#include "hud_band.h"
#include "text_hd.h"

static int failures = 0;

static void check(const char* what, bool ok) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) failures++;
}

int main() {
    constexpr int W = hud_band::W, H = 384;
    std::vector<uint32_t> pixels(size_t(W) * H, 0u);
    std::vector<uint32_t> cells(size_t(TextHD::CELLS_X) * TextHD::ROWS * TextHD::CELL_TEXELS, 0u);
    auto hud = [&](bool with_cells) {
        return with_cells ? hud_band::looks_like_hud(pixels.data(), cells.data(), TextHD::CELLS_X, TextHD::CELL_TEXELS)
                          : hud_band::looks_like_hud(pixels.data());
    };

    check("nothing in the top rows: a HUD", hud(false) && hud(true));

    // The scores at the two ends: still a HUD
    for (int y = 4; y < 28; y++)
        for (int x = 0; x < 150; x++) pixels[size_t(y) * W + x] = pixels[size_t(y) * W + W - 1 - x] = 0xFF00FF00u;
    check("the scores at the ends: a HUD", hud(false) && hud(true));

    // A few pixels in the middle (under one in twenty): still a HUD
    for (int i = 0; i < 300; i++) pixels[size_t(10 + i / 150) * W + 170 + i % 150] = 0xFFFFFFFFu;
    check("300 pixels in the middle: a HUD", hud(false));

    // A boss's name plate in the middle, as pixels: not a HUD
    for (int y = 8; y < 24; y++)
        for (int x = 180; x < 320; x++) pixels[size_t(y) * W + x] = 0xFFFFFFFFu;
    check("a name plate in the pixels: not a HUD", !hud(false) && !hud(true));

    // The same plate as letters drawn anew (their cells, not their pixels):
    // a HUD to the pixels alone, not with the cells
    for (int y = 8; y < 24; y++)
        for (int x = 180; x < 320; x++) pixels[size_t(y) * W + x] = 0u;
    for (int cy = 1; cy < 3; cy++)
        for (int cx = 180 / 8; cx < 320 / 8; cx++) cells[size_t(cy * TextHD::CELLS_X + cx) * TextHD::CELL_TEXELS] = 1u;
    check("a name plate in the cells: seen with them", hud(false) && !hud(true));

    // See-through pixels do not count
    for (int y = 0; y < hud_band::ROWS; y++)
        for (int x = hud_band::LEFT; x < hud_band::RIGHT; x++) pixels[size_t(y) * W + x] = 0x00FFFFFFu;
    check("see-through pixels do not count", hud(false));

    printf(failures ? "%d failed\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
