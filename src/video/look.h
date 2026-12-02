// How strong NicoEngine's effects are for this game when a player turns
// them on: its calibration (the engine's frame/source.h, nico::Look),
// compiled into the game's own program and into the engine. Written by the
// engine's editor (Game > Calibrate the effects): change it there
#pragma once

namespace look {

// SUN: 1 the strongest (the sun +45%, the shade 40% darker), less keeps detail in the shade
constexpr float SUN = 0.40f;

// SELF_LIT: how bright a self-lit polygon without a shade of its own is drawn: 1 as coloured
constexpr float SELF_LIT = 1.50f;

}   // namespace look
