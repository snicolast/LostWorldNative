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
#include <model3/scene/r3d_scene_profile.h>
#include "r3d_world.h"
#include <model3/scene/viewport_pass.h>
#include "copy_pairing.h"
#include "vertex_motion.h"
#include <model3/scene/r3d_draw_list.h>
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
    R3DSceneBuilder() {
        motion_.prefer_triangle_index();
        copies_.prefer_fast();
        direct_emit_.prefer_enabled();
        motion_.prefer_batch_triangles();
        motion_.prefer_fast_links();
    }
    bool fast_copy_pairing() const { return copies_.fast(); }
    bool direct_emit() const { return direct_emit_.enabled(); }
    bool batch_triangles() const { return motion_.batch_triangles(); }
    bool fast_links() const { return batch_triangles() && motion_.fast_links(); }
    bool indexed_triangles() const { return motion_.indexed_triangles(); }
    void set_vrom(const uint8_t* data, size_t size) {
        meshes_.bind(data, size);
        draws_.begin(0);
        prev_ = {};
    }
    void set_mesh_mode(model3_mesh::Mode mode) { mesh_options_ = {mode, mode != model3_mesh::Mode::Off}; }
    const model3_mesh::Cache& meshes() const { return meshes_; }
    const model3_mesh::DrawList& draw_list() const { return draws_; }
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
    R3DScene* out_ = nullptr;
    std::vector<R3DVertex> opaque_, trans_, backs_;
    uint32_t matrix_base_ = 0, lod_base_ = 0;
    uint32_t color_table_ = 0x400;
    Mat coord_sys_{};
    model3_mesh::Corners prev_{};
    model3_mesh::Options mesh_options_ = model3_mesh::environment_options(model3_mesh::Mode::Replay);
    model3_mesh::Cache meshes_;
    model3_mesh::DrawList draws_;
    model3_mesh::SceneProfile profile_;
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
    model3_motion::CopyPairing<R3DInstance> copies_;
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
    model3_motion::VertexMotion motion_;
    model3::BuilderOption direct_emit_{"NICO_R3D_DIRECT_EMIT"};
};
