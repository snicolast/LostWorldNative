#include "r3d_screen.h"

#include <algorithm>
#include <cstring>

// The cutscene letterbox is two flat black quads drawn in an overlay viewport
// (higher priority than the scene) across the top and bottom of the screen.
// They are collapsed to nothing so the scene shows through, which also lets the
// widescreen view use the whole window height.
// Screen bounding box of a triangle in native pixels: x0, y0, x1, y1
static bool screen_bbox(const R3DViewport& v, const R3DVertex* tri, float* b) {
    b[0] = b[1] = 1e9f;
    b[2] = b[3] = -1e9f;
    const float* m = v.proj;
    for (int k = 0; k < 3; k++) {
        const float* p = tri[k].pos;
        float cw = m[3] * p[0] + m[7] * p[1] + m[11] * p[2] + m[15];
        if (cw <= 1e-6f) return false;
        float sx = v.x + ((m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12]) / cw + 1) / 2 * v.w;
        float sy = v.y + ((m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13]) / cw + 1) / 2 * v.h;
        b[0] = std::min(b[0], sx), b[2] = std::max(b[2], sx), b[1] = std::min(b[1], sy), b[3] = std::max(b[3], sy);
    }
    return true;
}

// The ammo counter is 3D geometry in an overlay viewport, drawn inside the
// left (or right) margin of the 4:3 screen. Those triangles are tagged so the
// renderer moves them out to the edges of a widescreen view. The gun sight
// lives in the same viewport but much closer to the camera (z = 1), and must
// stay where the gun points, so near geometry is left alone.
//
// A model goes out only as a whole: one with any triangle outside the bands
// (or near the camera) stays where it is. The words that fly over the scene
// (SUCCESS!) are in the same viewport, and a letter turning near a side had
// its triangles inside the band moved out alone, split from the rest of it.
namespace {
enum : uint8_t { TO_STAY = 0, TO_LEFT = 1, TO_RIGHT = 2, TOO_NEAR = 3, NOT_SEEN = 4 };

// Where each triangle of one of a viewport's lists would go by itself
void sides_of(const R3DViewport& v, const R3DVertex* list, uint32_t count, std::vector<uint8_t>& to) {
    const float band = 72.0f;   // native pixels from each side of the 4:3 screen
    to.assign(count / 3, TO_STAY);
    for (uint32_t t = 0; t < count / 3; t++) {
        const R3DVertex* tri = list + t * 3;
        float b[4];
        if (-tri[0].pos[2] < 10.0f) to[t] = TOO_NEAR;
        else if (!screen_bbox(v, tri, b)) to[t] = NOT_SEEN;
        else to[t] = b[2] < v.x + band ? TO_LEFT : b[0] > v.x + v.w - band ? TO_RIGHT : TO_STAY;
    }
}

// The same, a model at a time: a model with a triangle that stays (or is
// near) keeps all of them; a triangle of no model goes by itself
void whole_models(const std::vector<R3DInstance>& models, std::vector<uint8_t> (&to)[3]) {
    for (const R3DInstance& m : models) {
        const uint32_t* range[3] = {m.opaque, m.trans, m.back};
        bool stays = false;
        for (int pass = 0; pass < 3 && !stays; pass++)
            for (uint32_t t = range[pass][0] / 3; t < range[pass][1] / 3 && t < to[pass].size(); t++)
                if (to[pass][t] == TO_STAY || to[pass][t] == TOO_NEAR) { stays = true; break; }
        for (int pass = 0; pass < 3; pass++)
            for (uint32_t t = range[pass][0] / 3; stays && t < range[pass][1] / 3 && t < to[pass].size(); t++) to[pass][t] = TO_STAY;
    }
    for (int pass = 0; pass < 3; pass++)
        for (uint8_t& t : to[pass])
            if (t != TO_LEFT && t != TO_RIGHT) t = TO_STAY;
}

const std::vector<R3DInstance>& models_of(const std::vector<std::vector<R3DInstance>>& models, size_t viewport) {
    static const std::vector<R3DInstance> none;
    return viewport < models.size() ? models[viewport] : none;
}

int lowest_priority(const R3DScene& out) {
    int lowest = out.viewports.front().priority;
    for (const R3DViewport& v : out.viewports) lowest = std::min(lowest, v.priority);
    return lowest;
}
}  // namespace

#ifndef NICO_IN_ENGINE
// The renderer moves a viewport with the side of the screen it is given
// (R3DViewport::side), not single vertices: the triangles at each side
// go into a viewport of their own, a copy of this one, right after it. They
// keep their order among themselves; within the viewport's lists the ones
// that stay come first.
void r3d_anchor_hud(R3DScene& out, const std::vector<std::vector<R3DInstance>>& models) {
    if (out.viewports.empty()) return;
    const int scene_priority = lowest_priority(out);
    std::vector<R3DViewport> result;
    result.reserve(out.viewports.size() + 2);
    std::vector<R3DVertex> part[3];   // staying, left, right
    std::vector<uint8_t> to[3];
    for (size_t i = 0; i < out.viewports.size(); i++) {
        const R3DViewport& v = out.viewports[i];
        result.push_back(v);
        if (v.priority == scene_priority) continue;
        const size_t at = result.size() - 1;
        R3DViewport sides[2] = {v, v};
        sides[0].side = -1, sides[1].side = 1;
        for (R3DViewport& s : sides) s.opaque_count = s.trans_count = s.back_count = 0;
        // (... and the kept back faces, R3DScene::backs)
        bool fits[3];
        for (int pass = 0; pass < 3; pass++) {
            uint32_t first = pass == 2 ? v.back_first : pass ? v.trans_first : v.opaque_first;
            uint32_t count = pass == 2 ? v.back_count : pass ? v.trans_count : v.opaque_count;
            std::vector<R3DVertex>& list = pass == 2 ? out.backs : out.vertices;
            fits[pass] = first + count <= list.size();
            if (fits[pass]) sides_of(v, list.data() + first, count, to[pass]);
            else to[pass].clear();
        }
        whole_models(models_of(models, i), to);
        for (int pass = 0; pass < 3; pass++) {
            if (!fits[pass]) continue;
            uint32_t first = pass == 2 ? v.back_first : pass ? v.trans_first : v.opaque_first;
            uint32_t count = pass == 2 ? v.back_count : pass ? v.trans_count : v.opaque_count;
            std::vector<R3DVertex>& list = pass == 2 ? out.backs : out.vertices;
            for (auto& p : part) p.clear();
            for (uint32_t t = 0; t + 2 < count; t += 3) {
                const R3DVertex* tri = &list[first + t];
                part[to[pass][t / 3]].insert(part[to[pass][t / 3]].end(), tri, tri + 3);
            }
            if (part[1].empty() && part[2].empty()) continue;
            uint32_t next = first;
            for (int k = 0; k < 3; k++) {
                std::copy(part[k].begin(), part[k].end(), list.begin() + next);
                const uint32_t n = uint32_t(part[k].size());
                R3DViewport& w = k ? sides[k - 1] : result[at];
                (pass == 2 ? w.back_first : pass ? w.trans_first : w.opaque_first) = next;
                (pass == 2 ? w.back_count : pass ? w.trans_count : w.opaque_count) = n;
                next += n;
            }
        }
        for (const R3DViewport& s : sides)
            if (s.opaque_count || s.trans_count) result.push_back(s);
    }
    out.viewports = std::move(result);
}
#else
// For NicoEngine's Model 3 adapter (src/engine/adapter_scene.h): each
// triangle's vertices marked with its side, the viewports as they were
void r3d_anchor_hud(R3DScene& out, const std::vector<std::vector<R3DInstance>>& models) {
    if (out.viewports.empty()) return;
    const int scene_priority = lowest_priority(out);
    std::vector<uint8_t> to[3];
    for (size_t i = 0; i < out.viewports.size(); i++) {
        const R3DViewport& v = out.viewports[i];
        if (v.priority == scene_priority) continue;
        // (... and the kept back faces, R3DScene::backs)
        for (int pass = 0; pass < 3; pass++) {
            uint32_t first = pass == 2 ? v.back_first : pass ? v.trans_first : v.opaque_first;
            uint32_t count = pass == 2 ? v.back_count : pass ? v.trans_count : v.opaque_count;
            const std::vector<R3DVertex>& list = pass == 2 ? out.backs : out.vertices;
            if (first + count <= list.size()) sides_of(v, list.data() + first, count, to[pass]);
            else to[pass].clear();
        }
        whole_models(models_of(models, i), to);
        for (int pass = 0; pass < 3; pass++) {
            uint32_t first = pass == 2 ? v.back_first : pass ? v.trans_first : v.opaque_first;
            std::vector<R3DVertex>& list = pass == 2 ? out.backs : out.vertices;
            for (size_t t = 0; t < to[pass].size(); t++) {
                const uint32_t flag = to[pass][t] == TO_LEFT ? R3D_HUD_LEFT : to[pass][t] == TO_RIGHT ? R3D_HUD_RIGHT : 0;
                for (int k = 0; k < 3; k++) list[first + t * 3 + k].flags |= flag;
            }
        }
    }
}
#endif   // NICO_IN_ENGINE

void r3d_strip_letterbox(R3DScene& out) {
    if (out.viewports.empty()) return;
    int scene_priority = out.viewports.front().priority;
    for (const R3DViewport& v : out.viewports) {
        if (v.priority == scene_priority) continue;
        // (... and the kept back faces of the bars, R3DScene::backs)
        for (int pass = 0; pass < 2; pass++) {
            uint32_t first = pass ? v.back_first : v.opaque_first, count = pass ? v.back_count : v.opaque_count;
            std::vector<R3DVertex>& list = pass ? out.backs : out.vertices;
            for (uint32_t t = 0; t + 2 < count && first + t + 2 < list.size(); t += 3) {
                R3DVertex* tri = &list[first + t];
                if ((tri[0].color & 0xFFFFFF) != 0 || (tri[0].flags & R3D_TEXTURED)) continue;
                float b[4];
                if (!screen_bbox(v, tri, b)) continue;
                float x0 = b[0], y0 = b[1], x1 = b[2], y1 = b[3];
                bool wide = x1 - x0 >= 0.9f * v.w;
                bool band = y1 - y0 < 0.5f * v.h;   // full-screen fades are kept
                bool edge = y0 <= v.y + 1 || y1 >= v.y + v.h - 1;
                if (!(wide && band && edge)) continue;
                for (int k = 1; k < 3; k++) memcpy(tri[k].pos, tri[0].pos, sizeof(tri[0].pos));
            }
        }
    }
}
