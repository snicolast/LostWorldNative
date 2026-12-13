// The editor's launch setting on synthetic course transitions.
#include "../src/engine/debug_start.h"
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::printf("FAILED %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main() {
    using namespace lw_debug;
    PlayerInputs player;
    player.start = true;
    uint32_t list[STAGES] = {};
    int writes = 0;
    auto write = [&](uint32_t i, uint32_t stage) { list[i] = stage; ++writes; };
    Start cabinet;
    cabinet.entered(PLAYLIST_INIT, 0, write);
    cabinet.entered(NEXT_STAGE, UINT32_MAX, write);
    cabinet.frame(player, 960, 0, 0, 0);
    CHECK(writes == 0 && player.start && !player.coin);
    for (int stage = 1; stage <= STAGES; ++stage) {
        Start s{stage};
        s.frame(player, 480, 0, 0, 0);
        CHECK(!player.start && !player.coin && !player.trigger);
        s.frame(player, 960, 0, 0, 0);
        CHECK(player.coin && !player.start);
        s.frame(player, 1020, 0, 0, 0);
        CHECK(!player.coin && player.start);
        s.frame(player, 1080, 1, 0xB, 0);
        CHECK(player.trigger && !player.start && !player.coin);
        writes = 0;
        s.entered(NEXT_STAGE, UINT32_MAX, write);
        s.entered(PLAYLIST_INIT, 0, write);
        s.entered(NEXT_STAGE, 4, write);
        CHECK(writes == 0);
        s.entered(NEXT_STAGE, UINT32_MAX, write);
        CHECK(writes == STAGES);
        for (int i = 0; i < STAGES; ++i) CHECK(list[i] == uint32_t((stage - 1 + i) % STAGES));
        s.entered(NEXT_STAGE, 0, write);   // a course that advances twice
        CHECK(list[1] == uint32_t(stage - 1));
        s.frame(player, 1120, 0xC, 0xB, uint8_t(stage - 1));
        CHECK(s.done && !player.trigger && !player.coin && !player.start);
        writes = 0;
        s.entered(NEXT_STAGE, 1, write);
        CHECK(!writes);
    }
    Start fresh{3};
    fresh.entered(PLAYLIST_INIT, 0, write);
    fresh.entered(NEXT_STAGE, UINT32_MAX, write);
    fresh.frame(player, 1000, 0, 0xB, 2);
    CHECK(fresh.done);
    Start timeout{2};
    timeout.frame(player, TIMEOUT, 1, 0, 0);
    CHECK(timeout.done && !player.trigger && !player.start && !player.coin);
    return 0;
}
