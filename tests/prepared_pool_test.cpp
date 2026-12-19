// The preparation thread must never recycle a frame held for drawing.
// Simulate a burst of queued frames, then a long stretch with just one on screen.
#include "prepared_pool.h"
#include <cstdio>

struct Frame {
    uint64_t serial = 0;
};

#define CHECK(cond) do { if (!(cond)) { std::printf("FAILED at line %d: %s\n", __LINE__, #cond); return 1; } } while (0)

int main() {
    std::vector<std::shared_ptr<Frame>> pool, waiting;
    uint64_t serial = 0;
    auto take = [&] {
        auto p = take_prepared(pool, ++serial);
        p->serial = serial;
        return p;
    };
    for (int n = 0; n < 16; ++n) waiting.push_back(take());
    CHECK(pool.size() == 16);
    auto shown = waiting.back();
    auto first = waiting.front().get();
    waiting.clear();
    CHECK(take().get() == first);
    while (serial < 120) take();
    CHECK(pool.size() == 16);
    while (serial < 320) {
        auto before = pool.size();
        auto p = take();
        CHECK(p != shown && shown->serial == 16);
        CHECK(pool.size() >= before - 1);
        CHECK(pool.size() == before || serial % 8 == 0);
    }
    CHECK(pool.size() == 6);   // a short burst can reuse the warm frames
    auto a = take();
    auto b = take();
    CHECK(a != b && a != shown && b != shown && pool.size() == 6);
    auto c = take();
    CHECK(c != a && c != b && c != shown && pool.size() == 6);

    // The queue and renderer can retain almost the entire pool. With just
    // two entries available, take one and always keep the other as a spare.
    for (int i = 0; i < 5; ++i) waiting.push_back(take());
    CHECK(pool.size() == 9);
    waiting.pop_back();
    waiting.pop_back();
    auto held_serial = waiting.front()->serial;
    for (int i = 0; i < 256; ++i) take();
    CHECK(pool.size() == 9 && waiting.front()->serial == held_serial);
    waiting.clear();
    for (int i = 0; i < 256; ++i) take();
    CHECK(pool.size() == 6);
    return 0;
}
