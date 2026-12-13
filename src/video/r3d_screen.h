// Screen-space heuristics applied to a built scene: geometry the game draws
// over the 3D image that a widescreen window treats differently.
#pragma once
#include "r3d_scene.h"

// Collapses the black cinematic bars the game draws over the scene
void r3d_strip_letterbox(R3DScene& out);
// Marks the 3D HUD elements at the sides of the screen (ammo) so the
// renderer can move them to the edges of a widescreen window. A model goes
// out whole or not at all: `models` are the models drawn in each viewport,
// in the order the viewports were built (R3DSceneBuilder::instances()), so
// this runs before the viewports are sorted by priority
void r3d_anchor_hud(R3DScene& out, const std::vector<std::vector<R3DInstance>>& models);
