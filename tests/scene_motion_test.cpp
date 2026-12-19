// Real3D scenery in both TLW scene formats, using the engine kit's synthetic
// frame. No image packs or ROM are needed.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "r3d_scene.h"
#include "real3d_memory.h"

uint32_t TexturePack::lookup(uint32_t, R3DTextureRam&) { std::abort(); }

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAILED %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

static void repeat_model(Memory& memory, uint32_t (&words)[42]) {
    for (unsigned i = 0; i < 20; ++i) {
        if (i != 19) words[24] &= ~4u;
        else words[24] |= 4;
        for (unsigned j = 0; j < 42; ++j) memory.poly(MODEL + 42 * i + j, words[j]);
    }
}

static int check_wall() {
    auto memory = test_frame();
    // Eight aligned models of 40 polygons to establish a tracked world.
    // The first quad extends eight units in depth along the camera path.
    memory.poly(MODEL + 11, coord(8));
    memory.poly(MODEL + 15, coord(8));
    uint32_t words[42];
    memcpy(words, memory.pages.at(0x9800)->data() + 4 * MODEL, sizeof(words));
    repeat_model(memory, words);
    R3DSceneBuilder builder;
    builder.set_keep_backs(true);
    R3DScene scene;
    auto build = [&](unsigned frame, float depth) {
        for (unsigned i = 0; i < 8; ++i) {
            const uint32_t node = 0x2000 + i * 0x20;
            memory.cull(node, 0x11);
            memory.cull(node + 3, 0x7fu << 12);
            memory.cullf(node + 4, depth);
            memory.cullf(node + 5, 4.0f * i);
            memory.cull(node + 7, 0x01000000 | MODEL);
            memory.cull(node + 8, i == 7 ? 0 : node + 0x20);
        }
        memory.cull(VIEWPORT + 2, 0x2000);
        builder.build(*memory.state(frame), scene);
    };
    build(12008, 26);
    build(12010, 20);
    CHECK(scene.vertices.size() == 960 && scene.backs.size() == 480);
    CHECK(!scene.viewports.empty() && scene.viewports[0].world && (scene.backs.back().flags & R3D_WORLD));
    const auto &near_edge = scene.vertices[0], &far_edge = scene.vertices[1];
    CHECK(near_edge.pos[2] == -20 && far_edge.pos[2] == -28);
    CHECK(near_edge.prev[2] == -26 && far_edge.prev[2] == -34);
    // One tick, a longer gap and a large cut keep the normal jump guard.
    build(12011, 14);
    CHECK(!scene.vertices.empty() && scene.vertices[0].prev[2] == -14);
    build(12014, 9);
    CHECK(!scene.vertices.empty() && scene.vertices[0].prev[2] == -9);
    build(12016, 2);
    CHECK(!scene.vertices.empty() && scene.vertices[0].prev[2] == -2);
    return 0;
}

static int check_floor(bool keep_backs, model3_mesh::Mode mode) {
    // Eight background models for camera tracking and a ninth panel that
    // changes mesh as it crosses 200 units. Its two meshes have different
    // corners. The front edge of the detailed one comes very close.
    auto memory = test_frame();
    uint32_t words[42];
    memcpy(words, memory.pages.at(0x9800)->data() + 4 * MODEL, sizeof(words));
    std::vector<uint8_t> rom(VROM_WORDS * 4);
    constexpr uint32_t fine = 0x100000, coarse = fine + 64;
    memcpy(rom.data() + 64 * 4, words, sizeof(words));
    words[7] = words[19] = coord(-40);
    words[11] = words[15] = coord(40);
    memcpy(rom.data(), words, sizeof(words));
    repeat_model(memory, words);
    constexpr uint32_t table = 0x600;
    memory.cull(table, 0x01000000 | fine);
    for (int i = 1; i < 4; ++i) memory.cull(table + i, 0x01000000 | coarse);
    memory.cullf(LODS, 1.0f / 200);
    memory.cullf(LODS + 1, 1e6f);
    memory.cullf(LODS + 3, 1e6f);
    R3DSceneBuilder builder;
    builder.set_mesh_mode(mode);
    if (keep_backs) builder.set_keep_backs(true);
    builder.set_vrom(rom.data(), rom.size());
    R3DScene scene;
    auto build = [&](unsigned frame, float depth, float offset = 0) {
        for (unsigned i = 0; i <= 8; ++i) {
            const uint32_t node = 0x2000 + i * 0x20;
            memory.cull(node, i == 8 ? 0x19 : 0x11);
            memory.cull(node + 3, i == 8 ? 0 : 0x7fu << 12);
            memory.cullf(node + 4, depth + (i == 8 ? offset : 0));
            memory.cullf(node + 5, 4.0f * i);
            memory.cull(node + 7, 0x01000000 | (i == 8 ? table : MODEL));
            memory.cull(node + 8, i == 8 ? 0 : node + 0x20);
        }
        memory.cull(VIEWPORT + 2, 0x2000);
        builder.build(*memory.state(frame), scene);
    };
    build(1, 208);
    CHECK(scene.vertices.size() == 966 && scene.vertices[0].pos[2] == -208);
    CHECK(scene.backs.empty() == !keep_backs);
    build(2, 192);
    CHECK(scene.vertices.size() >= 2 && scene.vertices[0].pos[2] == -152 && scene.vertices[0].prev[2] == -168);
    CHECK(scene.vertices[1].pos[2] == -232 && scene.vertices[1].prev[2] == -248);
    if (mode != model3_mesh::Mode::Off) {
        const auto& list = builder.draw_list();
        CHECK(builder.meshes().size() == 2 && list.draws.size() == 9 && list.ram == 8);
        CHECK(!list.fallback && !list.mismatches);
        CHECK(list.checked == (mode == model3_mesh::Mode::Check ? 1u : 0u));
    }
    for (int i = 3; i <= 10; ++i) build(i, float(224 - 16 * i));
    // At depth 64 the near corner used to freeze, stretching the floor.
    CHECK(scene.vertices.size() >= 2 && scene.vertices[0].pos[2] == -24 && scene.vertices[0].prev[2] == -40);
    CHECK(scene.vertices[1].pos[2] == -104 && scene.vertices[1].prev[2] == -120);
    build(11, 48, 80);   // the game recycled this node
    CHECK(!scene.vertices.empty() && scene.vertices[0].prev[2] == scene.vertices[0].pos[2]);
    build(12, 240);      // camera cut
    CHECK(!scene.vertices.empty() && scene.vertices[0].prev[2] == scene.vertices[0].pos[2]);
    build(15, 192);      // stale history across a longer gap
    CHECK(!scene.vertices.empty() && scene.vertices[0].prev[2] == scene.vertices[0].pos[2]);
    // A sudden jump with the same LOD must not drag the close edge back.
    build(16, 64);
    CHECK(!scene.vertices.empty() && scene.vertices[0].prev[2] == scene.vertices[0].pos[2]);
    build(17, 48);
    CHECK(!scene.vertices.empty() && scene.vertices[0].prev[2] == -24);
    // Only the panel uses LOD table 0. The live switch must work both ways.
    memory.cullf(LODS + 6, 1.0f);
    build(18, 48);
    CHECK(scene.vertices.size() == 960);
    builder.set_skip_lod_cull(true);
    build(19, 48);
    CHECK(scene.vertices.size() == 966);
    builder.set_skip_lod_cull(false);
    build(20, 48);
    CHECK(scene.vertices.size() == 960);
    return 0;
}

// Copies move between the two sides of the HUD. The standalone builder
// splits viewports after pairing, while the module marks individual vertices.
static int check_hud_mesh() {
    std::vector<uint8_t> rom(VROM_WORDS * 4);
    auto memory = test_frame(VROM_MODEL, &rom);
    constexpr uint32_t background = VIEWPORT + 0x80;
    memory.cull(VIEWPORT, 1 << 3);
    memory.cull(VIEWPORT + 1, background);
    memory.cull(background + 1, 0x01000000);
    memory.cull(background + 0x14, (496 * 4) | (384 * 4) << 16);
    memory.cull(background + 0x16, MATRICES);
    memory.cull(background + 0x17, LODS);

    // Run the fast matcher against the reference on the same frames.
    auto pairing = [](const char* value) {
#ifdef _WIN32
        return _putenv_s("NICO_R3D_PAIR_COPIES", value);
#else
        return *value ? setenv("NICO_R3D_PAIR_COPIES", value, 1) : unsetenv("NICO_R3D_PAIR_COPIES");
#endif
    };
    CHECK(pairing("0") == 0);
    R3DSceneBuilder direct, check, replay;
    CHECK(pairing("1") == 0);
    CHECK(R3DSceneBuilder{}.fast_copy_pairing());
    CHECK(pairing("unknown") == 0);
    CHECK(!R3DSceneBuilder{}.fast_copy_pairing());
    CHECK(pairing("") == 0);
    R3DSceneBuilder fast_replay;
    CHECK(!replay.fast_copy_pairing() && fast_replay.fast_copy_pairing());
    direct.set_mesh_mode(model3_mesh::Mode::Off);
    check.set_mesh_mode(model3_mesh::Mode::Check);
    replay.set_mesh_mode(model3_mesh::Mode::Replay);
    fast_replay.set_mesh_mode(model3_mesh::Mode::Replay);
    for (auto* builder : {&direct, &check, &replay, &fast_replay}) {
        builder->set_vrom(rom.data(), rom.size());
        builder->set_keep_backs(true);
    }
    for (unsigned f = 1; f <= 4; ++f) {
        memory.cullf(NODE_A + 5, f % 2 ? -16.f : 16.f);
        memory.cullf(NODE_B + 5, f % 2 ? 16.f : -16.f);
        memory.cull(NODE_A + 2, 0x8000 | (f << 7));  // texture offset changes per instance
        const auto state = memory.state(f);
        R3DScene ref;
        direct.build(*state, ref);
        CHECK(ref.vertices.size() == 12 && ref.backs.size() == 6 && direct.meshes().size() == 0);
        for (auto* builder : {&check, &replay, &fast_replay}) {
            R3DScene scene;
            builder->build(*state, scene);
            const auto& list = builder->draw_list();
            CHECK(list.draws.size() == 2 && list.checked == (builder == &check ? 2u : 0u));
            CHECK(!list.mismatches && !list.fallback && !list.ram);
            CHECK(builder->meshes().size() == 1 && builder->meshes().hits() == 2 * f - 1);
            CHECK(list.draws[0].mesh == 0 && list.draws[1].mesh == 0);
            CHECK(list.draws[0].tex_x != list.draws[1].tex_x);
            for (const auto& d : list.draws) {
                CHECK(d.viewport == 0 && d.instance < 2);
                const auto& in = builder->instances()[d.viewport][d.instance];
                CHECK(in.origin[0] == d.matrix[12] && in.key == direct.instances()[0][d.instance].key);
            }
            CHECK(scene.moving == ref.moving && scene.vertices.size() == 12 && scene.backs.size() == 6);
            CHECK(!std::memcmp(scene.vertices.data(), ref.vertices.data(), 12 * sizeof(R3DVertex)));
            CHECK(!std::memcmp(scene.backs.data(), ref.backs.data(), 6 * sizeof(R3DVertex)));
#ifdef NICO_IN_ENGINE
            CHECK(scene.viewports.size() == 2 && scene.viewports[1].build_index == 0);
            CHECK(scene.vertices.front().flags & (f % 2 ? R3D_HUD_RIGHT : R3D_HUD_LEFT));
#else
            CHECK(scene.viewports.size() == 4);
            CHECK(scene.viewports[2].side == -1 && scene.viewports[3].side == 1);
            CHECK(scene.vertices.front().pos[0] < 0 && scene.vertices.back().pos[0] > 0);
#endif
        }
    }
    return 0;
}

// Both scene layouts use triangle history by default and respect launch overrides.
static int check_default(const char* triangles, bool expected) {
#ifdef _WIN32
    CHECK(_putenv_s("NICO_R3D_MESH", "") == 0);
    CHECK(_putenv_s("NICO_R3D_MOTION_TRIANGLES", triangles) == 0);
#else
    CHECK(unsetenv("NICO_R3D_MESH") == 0);
    CHECK((*triangles ? setenv("NICO_R3D_MOTION_TRIANGLES", triangles, 1)
                      : unsetenv("NICO_R3D_MOTION_TRIANGLES")) == 0);
#endif
    std::vector<uint8_t> rom(VROM_WORDS * 4);
    auto memory = test_frame(VROM_MODEL, &rom);
    R3DSceneBuilder builder;
    builder.set_vrom(rom.data(), rom.size());
    R3DScene scene;
    builder.build(*memory.state(120), scene);
    CHECK(builder.indexed_triangles() == expected);
    CHECK(scene.vertices.size() == 12 && builder.meshes().size() == 1 && builder.meshes().hits() == 1);
    CHECK(builder.draw_list().draws.size() == 2 && !builder.draw_list().checked);
    return 0;
}

// TLW carries fog through a forest loop but rejects that jump for motion.
// Exercise both encodings of a newly visible model, including its back faces.
static int check_world_history() {
    auto mode = [](const char* value) {
#ifdef _WIN32
        return _putenv_s("NICO_R3D_WORLD_COMPACT", value);
#else
        return *value ? setenv("NICO_R3D_WORLD_COMPACT", value, 1) : unsetenv("NICO_R3D_WORLD_COMPACT");
#endif
    };
    CHECK(mode("0") == 0);
    R3DWorldTracker reference;
    CHECK(mode("") == 0);
    R3DWorldTracker compact;
    CHECK(mode("1") == 0 && R3DWorldTracker{}.compact_history());
    CHECK(mode("other") == 0 && !R3DWorldTracker{}.compact_history());
    CHECK(!reference.compact_history() && compact.compact_history());
    CHECK(mode("") == 0);

    for (unsigned f = 0; f < 5; ++f) {
        const unsigned count = f == 0 ? 8 : 9;
        std::vector<std::vector<R3DInstance>> lists(1);
        R3DScene a;
        a.frame = 12000 + f;
        a.viewports.resize(1);
        auto& view = a.viewports[0];
        view.opaque_count = view.trans_count = view.back_count = 3 * count;
        view.trans_first = view.opaque_count;
        a.vertices.resize(6 * count);
        a.backs.resize(3 * count);
        for (unsigned i = 0; i < count; ++i) {
            R3DInstance in{};
            in.key = i;
            in.model_end = i % 4;
            in.axes[0] = in.axes[4] = in.axes[8] = 1;
            in.origin[0] = (i == 8 ? 180.f : float(5 * i)) - float(f) - (f >= 3 ? 375.f : 0.f);
            in.origin[2] = -20;
            in.polygons = 40;
            in.opaque[0] = in.trans[0] = in.back[0] = 3 * i;
            in.opaque[1] = in.trans[1] = in.back[1] = 3 * i + 3;
            lists[0].push_back(in);
            for (unsigned j = 3 * i; j < 3 * i + 3; ++j) {
                auto& v = a.vertices[j];
                v.pos[0] = in.origin[0];
                v.pos[1] = -17;
                v.pos[2] = -20;
                v.nrm[1] = 1;
                auto& drop = a.vertices[view.trans_first + j];
                drop.flags = 2u << R3D_SHININESS_SHIFT;
                drop.color = 0x80ffffffu;
            }
        }
        // The booth spans two scenery lists. The same lists also hold trees,
        // and the same texture can appear in unrelated lists.
        lists[0][0].start = 0x96F537;
        lists[0][1].start = 0x96BB4D;
        for (unsigned j = 0; j < 9; ++j) {
            auto& panel = a.vertices[j];
            panel.flags = R3D_TEXTURED;
            panel.tex = j >= 3 && j < 6 ? 0x06F80000 : 0x04A40480;
            a.backs[j] = panel;
            a.backs[j].tex = 0x04A40480;
        }
        R3DScene b = a;
        const bool tracked = reference.track(lists, a);
        CHECK(compact.track(lists, b) == tracked);
        auto marked = [](const R3DVertex& x) {
#ifdef NICO_IN_ENGINE
            return (x.flags & R3D_UNCLIPPED_CASTER) != 0;
#else
            return x.surface == R3D_SURFACE_UNCLIPPED_CASTER;
#endif
        };
        for (const auto* scene : {&a, &b})
            for (unsigned j = 0; j < 9; ++j) {
                CHECK(marked(scene->vertices[j]) == (j < 3));
                CHECK(marked(scene->backs[j]) == (j < 6));
            }
        CHECK(tracked == (f != 0 && f != 3));
        const auto& other = b.viewports[0];
        CHECK(view.world && other.world && view.camera[0] == float(f));
        CHECK(view.ground == -17 && view.ground == other.ground && view.scenery_far == other.scenery_far);
        CHECK(!std::memcmp(view.camera, other.camera, sizeof(view.camera)));
        CHECK(!std::memcmp(view.world_axes, other.world_axes, sizeof(view.world_axes)));
        for (size_t i = 0; i < a.vertices.size(); ++i) CHECK(a.vertices[i].flags == b.vertices[i].flags);
        for (size_t i = 0; i < a.backs.size(); ++i) CHECK(a.backs[i].flags == b.backs[i].flags);
#ifndef NICO_IN_ENGINE
        CHECK(a.vertices.back().flags & R3D_GAME_RAIN);
        if (f == 1) {
            CHECK(a.vertices.back().flags & R3D_APPEARS);
            CHECK((a.backs.back().flags >> R3D_APPEARS_SHIFT) == 63);
        }
#else
        if (f == 1) CHECK((a.backs.back().flags >> R3D_FADE_IN_SHIFT) == 255);
#endif
    }
    return 0;
}

// The standalone and module builders share the same launch defaults.
static int check_scene_switches() {
    const auto set = [](const char* key, const char* value) {
#ifdef _WIN32
        return _putenv_s(key, value);
#else
        return *value ? setenv(key, value, 1) : unsetenv(key);
#endif
    };
    const char* emit = "NICO_R3D_DIRECT_EMIT";
    const char* triples = "NICO_R3D_LINK_TRIPLES";
    const char* fast = "NICO_R3D_FAST_LINKS";
    CHECK(!set(emit, "") && !set(triples, "") && !set(fast, ""));
    R3DSceneBuilder game;
    CHECK(!set(fast, "0"));
    R3DSceneBuilder original;
    CHECK(!set(fast, "unknown"));
    R3DSceneBuilder invalid_fast;
    CHECK(!set(fast, "1"));
    CHECK(!set(emit, "0") && !set(triples, "1"));
    R3DSceneBuilder staged;
    CHECK(!set(emit, "1") && !set(triples, "0"));
    R3DSceneBuilder corners;
    CHECK(!set(emit, "unknown") && !set(triples, "unknown"));
    R3DSceneBuilder invalid;
    CHECK(!set(emit, "") && !set(triples, "") && !set(fast, ""));
    CHECK(game.direct_emit() && game.batch_triangles() && game.fast_links());
    CHECK(original.batch_triangles() && !original.fast_links());
    CHECK(invalid_fast.batch_triangles() && !invalid_fast.fast_links());
    CHECK(staged.fast_links() && !corners.fast_links());
    CHECK(!staged.direct_emit() && staged.batch_triangles());
    CHECK(corners.direct_emit() && !corners.batch_triangles());
    CHECK(!invalid.direct_emit() && !invalid.batch_triangles());
    return 0;
}

int main() {
    if (check_scene_switches()) return 1;
    if (check_default("0", false) || check_default("1", true) ||
        check_default("unknown", false) || check_default("", true)) return 1;
    if (check_wall() || check_hud_mesh()) return 1;
    for (auto mode : {model3_mesh::Mode::Off, model3_mesh::Mode::Check, model3_mesh::Mode::Replay})
        if (check_floor(false, mode) || check_floor(true, mode)) return 1;
    return check_world_history();
}
