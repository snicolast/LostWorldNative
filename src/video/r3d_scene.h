// Walks the Real3D scene graph of one frame and produces GPU-ready geometry:
// vertices already transformed to view space (GL convention: camera looks
// down -Z, Y up), grouped by viewport and pass. See docs/real3d_spec.md
// sections 2-5.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "r3d_state.h"
#include "r3d_world.h"
#include "rigid_motion.h"
#include "texture_pack.h"

#ifndef NICO_IN_ENGINE
// The scene is the renderer's, NicoEngine's (its render/r3d_scene.h): the
// vertex, the viewport and the scene this builder fills, and the R3D_* marks.
// Of its own:
// - a HUD's elements at the sides of the screen are viewports of their own
//   with a `side` (r3d_anchor_hud);
// - scenery that has just appeared in the distance is marked R3D_APPEARS,
//   how much in 6 bits, and the game's own rain R3D_GAME_RAIN (r3d_world.cpp).
#include <render/r3d_scene.h>
#else
// Compiled by NicoEngine for its Model 3 adapter (docs/NICOENGINE.md), which
// reads a game's frames in the form this game's own renderer drew them in
#include "../engine/adapter_scene.h"
#endif

class R3DSceneBuilder {
public:
    void set_vrom(const uint8_t* data, size_t size) { vrom_ = data; vrom_words_ = size / 4; }
    void build(const R3DFrameState& state, R3DScene& out);
    // Removes the black cinematic bars the game draws over the scene
    void set_remove_letterbox(bool remove) { remove_letterbox_ = remove; }
    // Marks the 3D HUD elements at the sides of the screen (ammo) so the
    // renderer can move them to the edges of a widescreen window
    void set_hud_edges(bool edges) { hud_edges_ = edges; }
    void set_skip_lod_cull(bool skip) { skip_lod_cull_ = skip; }
    // Keeps the polygons the back-face test leaves out (R3DScene::backs).
    // The game's own picture never draws them: NicoEngine's adapter does
    // (the far side of every model, for its traced shadows), and would
    // otherwise build every frame a second time to find them
    void set_keep_backs(bool keep) { keep_backs_ = keep; }
    // Replacement textures (nullptr = none)
    void set_texture_pack(TexturePack* pack, R3DTextureRam* ram) {
        pack_ = pack;
        texture_ram_ = ram;
    }
    // The models drawn by the last build, per viewport in build order (R3DViewport::build_index).
    // Unused by the game itself: NicoEngine's adapter reads them (its model3/real3d_frame.cpp)
    const std::vector<std::vector<R3DInstance>>& instances() const { return viewport_instances_; }

private:
    struct Mat {
        float m[16];   // column-major
    };
    struct Attribs {
        int tex_x = 0, tex_y = 0, page = 0;
        float model_scale = 1, alpha = 1;
        bool no_cull = false;
    };
    struct PrevVertex {
        float pos[3] = {0, 0, 0};
        float nrm[3] = {0, 0, 0};
        float shade = 0;
        uint16_t u = 0, v = 0;
    };

    void viewport(uint32_t addr, int depth);
    void node(uint32_t addr, const Mat& m, Attribs a, int depth);
    void node_ptr(uint32_t ptr, const Mat& m, const Attribs& a, int depth);
    void pointer_list(uint32_t addr, const Mat& m, const Attribs& a, int depth);
    void model(uint32_t addr, const Mat& m, const Attribs& a, uint32_t lod = 0);
    uint32_t model_word(uint32_t addr);
    Mat matrix(uint32_t index);
    void link_previous(R3DScene& out, bool tracked);
    uint32_t instance_key(uint32_t model_addr);
    void apply_texture_pack(R3DScene& out);

    R3DStateReader s_;   // the frame being built, its pages as flat tables
    const uint8_t* vrom_ = nullptr;
    size_t vrom_words_ = 0;
    R3DScene* out_ = nullptr;
    std::vector<R3DVertex> opaque_, trans_, backs_;
    uint32_t matrix_base_ = 0, lod_base_ = 0;
    uint32_t color_table_ = 0x400;
    Mat coord_sys_{};
    PrevVertex prev_[4];
    std::unordered_set<uint32_t> visited_viewports_;
    bool remove_letterbox_ = true;
    // Interpolation: every vertex gets a key (scene path + model instance +
    // polygon + corner) to find where it was in the previous frame
    std::vector<uint64_t> keys_, opaque_keys_, trans_keys_;
    // ... and every kept back face's (R3DScene::backs), the same keys: a
    // polygon that turns round between frames is found where it was
    std::vector<uint64_t> back_keys_, backs_keys_;
    bool keep_backs_ = false;
    bool skip_lod_cull_ = false;
    // Key -> first vertex with that key: an open-addressing table kept from
    // frame to frame (a new std::unordered_map of every vertex each frame
    // was most of the scene build's time)
    struct KeyIndex {
        static constexpr uint32_t EMPTY = ~0u;
        std::vector<uint64_t> keys;
        std::vector<uint32_t> vertex;   // EMPTY: free slot
        uint32_t mask = 0;
        void reset(size_t count);   // empty, with room for `count` keys
        void insert(uint64_t key, uint32_t v);   // the first vertex with a key stays
        uint32_t find(uint64_t key) const;       // EMPTY if absent
    };
    KeyIndex index_, prev_index_;                    // this frame's, the previous frame's
    std::vector<std::array<float, 3>> prev_positions_;   // the previous frame's vertices
    struct PrevInstance {
        uint32_t key, path;
        float origin[3];
    };
    std::vector<PrevInstance> prev_instances_;   // for pairing identical copies by place
    void pair_copies();
    // pair_copies' tables, kept from frame to frame (cleared, their buckets stay)
    std::unordered_map<uint32_t, std::vector<R3DInstance*>> copies_now_;
    std::unordered_map<uint32_t, std::vector<const PrevInstance*>> copies_before_;
    std::unordered_map<uint32_t, uint32_t> rekey_;
    std::unordered_map<uint32_t, std::array<float, 9>> prev_axes_, axes_;   // model instance -> its axes last frame, this frame
    std::unordered_set<uint32_t> spinning_;   // instances that turned a lot since the previous frame
    std::unordered_map<uint32_t, uint32_t> instance_count_;
    uint32_t node_key_ = 0, viewport_key_ = 0;
    bool hud_edges_ = true;
    TexturePack* pack_ = nullptr;
    R3DTextureRam* texture_ram_ = nullptr;
    std::unordered_map<uint32_t, uint32_t> frame_slots_;   // texture word -> slot, this frame

    // Models drawn in each viewport, for the interpolation (copies of a model
    // are paired by place) and the world tracking
    std::vector<R3DInstance> instances_;                         // viewport being built
    std::vector<std::vector<R3DInstance>> viewport_instances_;   // per viewport, in build order
    R3DWorldTracker world_;
    model3_motion::RigidMotion motion_;
};
