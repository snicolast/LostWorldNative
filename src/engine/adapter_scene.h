// The scene as NicoEngine's Model 3 adapter reads it (the engine's
// model3/real3d_frame.cpp): the form The Lost World's own renderer drew its
// frames in, before the game took the engine's renderer and that renderer's
// scene (its render/r3d_scene.h). The builder (src/video/r3d_scene.h) fills
// this one where the engine compiles it (NICO_IN_ENGINE), and what differs
// between the two is said there, in r3d_screen.cpp and in r3d_world.cpp:
// - a HUD's elements at the sides of the screen are vertices marked
//   R3D_HUD_LEFT / _RIGHT, not viewports of their own;
// - a viewport says its node and its list of models (`build_index`);
// - scenery that has just appeared in the distance says how much in the top
//   8 bits (R3D_FADE_IN_SHIFT), and the game's own rain has no mark
//   (game_scene.h, rain).
// Compiled by the engine only, never by the game's build. It goes when the
// adapter reads the renderer's scene.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

struct R3DVertex {
    float pos[3];     // view space
    float nrm[3];     // view space (divided by model scale)
    float uv[2];      // normalised over the texture rectangle
    uint32_t color;   // RGBA8 (R in the low byte), alpha includes LOD fade
    uint32_t tex;     // x:11 | y:11 (page folded in) | wcode:3 | hcode:3 | format:4
    uint32_t flags;   // R3D_* below
    float shade;      // fixed shading value
    float fog;        // per-polygon fog intensity
    float spec;       // specular coefficient
    uint32_t replace; // texture pack slot (0 = original texture)
    float prev[3];    // view-space position in the previous frame (interpolation)
};
static_assert(sizeof(R3DVertex) == 72, "vertex layout is shared with the shaders");

enum : uint32_t {
    R3D_TEXTURED = 1 << 0,
    R3D_ALPHA_TEST = 1 << 1,
    R3D_MIRROR_U = 1 << 2,
    R3D_MIRROR_V = 1 << 3,
    R3D_SMOOTH_U = 1 << 4,
    R3D_SMOOTH_V = 1 << 5,
    R3D_LUMINOUS = 1 << 6,
    R3D_FIXED_SHADE = 1 << 7,
    R3D_SPECULAR = 1 << 8,
    R3D_TEX_ALPHA = 1 << 9,
    R3D_SHININESS_SHIFT = 10,   // 2 bits
    R3D_INVERT_RGB = 1 << 12,
    R3D_TRANSLATOR = 1 << 13,
    R3D_HUD_LEFT = 1 << 14,    // widescreen: HUD element moved to the left edge
    R3D_HUD_RIGHT = 1 << 15,   // ... or to the right edge
    R3D_WORLD = 1 << 16,       // part of the game world (the atmosphere applies)
    R3D_RAIN = 1 << 17,        // (a drop of the rain the game's own renderer drew: no frame has it)
    R3D_ACTOR = 1 << 18,       // a model of the world turned its own way: dinosaurs, people, vehicles (rim light)
    R3D_LAYERED = 1 << 19,     // a decal on another surface (the polygon's "layered" bit): drawn a little in front of it
    R3D_UNCLIPPED_CASTER = 1 << 20,   // game_scene.h maps this to the surface rule
    R3D_FADE_IN_SHIFT = 24,    // 8 bits: scenery that just appeared in the distance, still
                               // dissolved into the backdrop (255 = fully; distance haze)
};

struct R3DViewport {
    int priority = 0;
    float x = 0, y = 0, w = 496, h = 384;   // native pixels, origin top-left
    float proj[16];                          // column-major, Vulkan clip space, reverse Z
    float sun[3] = {0, 0, 0};
    float sun_intensity = 0, ambient = 0;
    float fog_color[3] = {0, 0, 0};
    float fog_density = 0, fog_start = 0, fog_ambient = 0;
    // Scroll fog (spec 7.4): the fog colour laid over the viewport before the
    // 3D image, so it veils the 2D layers behind; scroll attenuation and
    // spotlight-on-fog strength only decide whether it is drawn
    float scroll_fog = 0, scroll_attenuation = 0, fog_attenuation = 0;
    float spot_fog_color[3] = {0, 0, 0};
    // Spotlight (spec 7.1): extra light in an ellipse around a point of the
    // screen, like a torch (the night at the trailer). Centre and radii as
    // view-direction slopes (x / -z, y / -z) of this viewport's own projection,
    // so the lobe keeps its place in the scene when the picture is widened
    float spot_color[3] = {0, 0, 0};
    float spot_center[2] = {0, 0}, spot_radius[2] = {1, 1};
    float spot_start = 0, spot_extent = 0;
    uint32_t opaque_first = 0, opaque_count = 0;
    uint32_t trans_first = 0, trans_count = 0;
    // Its polygons the back-face test left out (R3DScene::backs), when the
    // builder keeps them (R3DSceneBuilder::set_keep_backs)
    uint32_t back_first = 0, back_count = 0;
    // Atmosphere: the viewport showing the game world gets its orientation
    // and a camera position tracked from the scenery (track_world)
    bool world = false;
    float world_axes[9] = {};   // world x, y (up), z axes in view space
    float camera[3] = {};       // camera position in the tracked world frame
    float ground = 0;           // world height of the ground around the camera
    float scenery_far = 0;      // distance of the farthest scenery (most of it is nearer)
    uint32_t node = 0;          // culling RAM address of the viewport node (debugging)
    uint32_t build_index = 0;   // its list in R3DSceneBuilder::instances() (NicoEngine reads it)
};

struct R3DScene {
    std::vector<R3DVertex> vertices;
    std::vector<R3DViewport> viewports;   // sorted by priority, then list order
    // The one-sided polygons the back-face test left out, viewport by
    // viewport (R3DViewport::back_first), their normals turned to the side
    // they are seen from: solid ones, and see-through ones less than whole in
    // alpha. Empty unless the builder keeps them (set_keep_backs)
    std::vector<R3DVertex> backs;
    uint64_t frame = 0;
    size_t polygons = 0;
    size_t moving = 0;   // vertices whose position changed since the previous frame
};
