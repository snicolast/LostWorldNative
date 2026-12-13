// The Lost World running inside NicoEngine (live_game.cpp). From version 2 of
// the engine's game API on, the game gives the engine its table
// (nico_game_entry, the engine's api/nico_game_api.h): starting it, holding
// it, its controls, its settings and ending it go through that plain C. What
// the board's adapter reads of the running game, the moments before and after
// each frame is built, is still C++ and is here: the engine's
// model3/live_source.cpp calls these. Compiled by the engine only
// (docs/NICOENGINE.md).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "nico_game_api.h"
#include "source.h"

class R3DSceneBuilder;   // src/video/r3d_scene.h
class TexturePack;       // src/video/texture_pack.h
struct R3DScene;

namespace game {

// Right before each frame of the running game is built by the game's scene
// builder `b`, for a picture `wide` times as wide as the game's screen: the
// game is told how far beyond its own screen the guns reach
void live_before_build(R3DSceneBuilder& b, float wide, nico::Lighting lit);
// Once, when the game starts, to the builder that makes its frames: models of
// the game's own program with pictures of its own, loaded into `pictures`
// (Sega Rally 2's FOREST card)
void live_builder(R3DSceneBuilder& b, TexturePack& pictures);
// Right after it: `scene` is what the builder made of that frame. The game is
// told whether its stage select screen is up, where it reads the guns another way
void live_after_build(const R3DScene& scene);
// Whether the game's skies are to be drawn anew, with clouds fixed to the horizon
// (game_scene.h, DRAWN_SKIES), or left as the cabinet's own pictures: a
// player's choice, as in the game's own program (its SKY setting)
bool live_skies();
// What the game has placed in its world by itself, from a table of its own
// (nico::Live::objects), and its words for a report (nico::Live::report):
// the game held. Empty: none (this game keeps no such table the engine
// knows). `find`: words to look for in the game's RAM (Sega Rally 2's)
std::vector<nico::WorldObject> live_objects();
std::string live_report(const std::vector<uint32_t>& find);

// Where the light guns' force feedback goes at each of the game's frames
// (live_host.cpp): the engine's host while the game runs, nullptr when it
// stops (none: nowhere)
void gun_outputs_to(const NicoHost* host);

}   // namespace game
