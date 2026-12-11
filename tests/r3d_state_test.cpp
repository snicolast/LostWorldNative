// R3DStateReader (r3d_state.h: NicoEngine's kit, r3d_memory.h), which the
// scene builder reads its frames with, reads the words the frame's pages
// hold, as this game's own reads always did (Plain below): culling RAM low
// and high, polygon RAM, pages the frame does not have, and a frame change
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "r3d_state.h"

static int g_failed = 0;
#define CHECK(cond)                                          \
    do {                                                     \
        if (!(cond)) {                                       \
            printf("FAILED line %d: %s\n", __LINE__, #cond); \
            g_failed++;                                      \
        }                                                    \
    } while (0)

// The plain reads (a map lookup per word), as the frame itself had them
struct Plain {
    const R3DFrameState* f;
    uint32_t read(uint32_t ppc_addr) const {
        auto it = f->pages.find(ppc_addr >> 16);
        if (it == f->pages.end()) return 0;
        uint32_t v;
        memcpy(&v, it->second->data() + (ppc_addr & 0xFFFC), 4);
        return v;   // little-endian device word
    }
    bool cull_valid(uint32_t addr) const {
        addr &= 0xFFFFFF;
        return addr < 0x100000 || (addr >= 0x800000 && addr < 0x840000);
    }
    uint32_t cull(uint32_t addr) const {
        addr &= 0xFFFFFF;
        if (addr >= 0x800000 && addr < 0x840000) return read(0x8E000000 + (addr & 0x3FFFF) * 4);
        if (addr < 0x100000) return read(0x8C000000 + addr * 4);
        return 0;
    }
    float cullf(uint32_t addr) const {
        uint32_t v = cull(addr);
        float x;
        memcpy(&x, &v, 4);
        return x;
    }
    uint32_t poly(uint32_t addr) const { return read(0x98000000 + (addr & 0xFFFFF) * 4); }
};

static uint32_t g_seed = 12345;
static uint32_t next_random() {
    g_seed = g_seed * 1664525u + 1013904223u;
    return g_seed;
}

// A frame with `count` pages of noise spread over the three memories
static R3DFrameState make_frame(int count) {
    R3DFrameState f;
    const uint32_t bases[3] = {0x8C00, 0x8E00, 0x9800};
    for (int i = 0; i < count; i++) {
        uint32_t key = bases[i % 3] + (next_random() % (i % 3 == 1 ? 4 : 64));
        auto page = std::make_shared<R3DPage>();
        for (uint8_t& b : *page) b = uint8_t(next_random());
        f.pages[key] = page;
    }
    return f;
}

int main() {
    R3DFrameState a = make_frame(40), b = make_frame(25);
    R3DStateReader r;
    for (const R3DFrameState* frame : {&a, &b, &a}) {
        r.reset(*frame);
        const Plain plain{frame};
        const Plain* f = &plain;
        for (int i = 0; i < 200000; i++) {
            uint32_t addr;
            switch (next_random() % 4) {
            case 0: addr = next_random() % 0x100000; break;               // culling low
            case 1: addr = 0x800000 + next_random() % 0x40000; break;     // culling high
            case 2: addr = next_random() & 0xFFFFFF; break;               // anywhere (invalid ones read 0)
            default: addr = (next_random() % 0x100000) | 0x5000000; break;   // poly, high bits ignored
            }
            if (next_random() & 1) {
                CHECK(r.cull(addr) == f->cull(addr));
                CHECK(r.cull_valid(addr) == f->cull_valid(addr));
                float x = r.cullf(addr), y = f->cullf(addr);
                CHECK(memcmp(&x, &y, 4) == 0);
            } else {
                CHECK(r.poly(addr) == f->poly(addr));
            }
            if (g_failed > 10) break;
        }
    }
    if (g_failed) {
        printf("%d check(s) failed\n", g_failed);
        return 1;
    }
    printf("r3d_state: the reader agrees with the frame's pages\n");
    return 0;
}
