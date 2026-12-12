// What this game's hooks in its recompiled program call (tools/model3_game.py:
// the code the engine's recompiler puts around a few of the game's
// instructions and functions).
// NicoEngine's kit's ppc_rt.h includes it; they are runtime.cpp's.
#pragma once
#include <cstdint>

uint32_t rt_text_region(uint32_t country);    // country seen by the text-language choice
bool rt_subtitles_off();                      // subtitles of the voice lines hidden
void rt_projected(uint32_t lr, uint32_t vec, uint32_t px, uint32_t py);   // fn_0003BE44 returned (aim assist)
void rt_gun_aimed(uint32_t vec, uint32_t player);   // fn_0000CBF0 made the aim (wide 3D view: beyond 4:3)
