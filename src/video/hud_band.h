// Whether the top rows of the screen look like a HUD (the players' scores at
// its two ends, nearly nothing in its middle), so that they can go out to the
// sides of a wide picture; not when they are part of a picture, or when a
// boss's name plate is up between the scores. The one rule of the game's own
// program (src/runtime/frame_prep.cpp) and of its module for NicoEngine
// (src/engine/game_scene.h, bands).
#pragma once
#include <cstdint>

namespace hud_band {

constexpr int W = 496;                        // the screen's width (and a row's pixels)
constexpr int ROWS = 36;                      // the top band's rows looked at
constexpr int LEFT = 160, RIGHT = 336;        // its middle, between the scores

// `pixels`: the layers above the 3D image, W wide and at least ROWS high,
// as the game drew them, before a pack's pictures and letters leave them (a
// pixel counts when it is not see-through). `cells`: where a letter drawn
// anew stands instead of its pixels (TextHD's cells: `cells_x` cells a row,
// `cell_texels` values each, the first one not 0 where there is a letter);
// nullptr when the letters are in `pixels`. A HUD has something in fewer
// than one in twenty pixels of the middle
inline bool looks_like_hud(const uint32_t* pixels, const uint32_t* cells = nullptr, int cells_x = 0, int cell_texels = 0) {
    int middle = 0;
    for (int y = 0; y < ROWS; y++)
        for (int x = LEFT; x < RIGHT; x++)
            middle += (pixels[y * W + x] >> 24) != 0 || (cells && cells[((y / 8) * cells_x + x / 8) * cell_texels] != 0);
    return middle * 20 < ROWS * (RIGHT - LEFT);
}

}   // namespace hud_band
