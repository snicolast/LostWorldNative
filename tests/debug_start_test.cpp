// A synthetic cabinet consumes the course list exactly as fn_00081364 does.
// No ROM or platform-specific code is needed.
#include "../src/engine/debug_start.h"
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::printf("FAILED %d: %s\n", __LINE__, #x); return 1; } } while (0)

using namespace lw_debug;

struct Cabinet {
    Start launch;
    PlayerInputs player;
    uint32_t list[STAGES] = {0, 1, 2, 3, 4}, index = UINT32_MAX;
    uint8_t current = 0;
    unsigned writes = 0;

    explicit Cabinet(int stage) : launch{stage} {}
    auto writer() {
        return [this](uint32_t i, uint32_t stage) { list[i] = stage; ++writes; };
    }
    void advance(bool hooked) {
        if (hooked) launch.prepare(index, writer());
        current = uint8_t(list[++index]);
    }
    void frame(uint64_t tick, uint32_t select, uint32_t mode = 0xB) {
        launch.frame(player, tick, select, mode, index, current, writer());
    }
};

int main() {
    Cabinet normal(0);
    normal.player.start = true;
    normal.frame(960, 1);
    normal.advance(true);
    CHECK(!normal.writes && normal.player.start && !normal.player.coin);

    for (int stage = 1; stage <= STAGES; ++stage) {
        Cabinet game(stage);
        PlayerInputs& p = game.player;
        game.frame(480, 0, 0);
        CHECK(!p.start && !p.coin && !p.trigger && !game.writes);
        game.frame(960, 0, 1);
        CHECK(p.coin && !p.start);
        game.frame(1020, 0, 1);
        CHECK(!p.coin && p.start);
        // No function notifications. The game rewrites the course while
        // the selector is up. The next vblank must reapply our choice.
        game.frame(1079, 1);
        for (unsigned i = 0; i < STAGES; ++i) game.list[i] = i;
        game.frame(1080, 2);
        CHECK(p.trigger && !p.start && !p.coin);
        game.advance(false);
        CHECK(game.current == stage - 1);
        p.playing = true;
        game.frame(1110, 9);
        CHECK(!game.launch.done);
        game.frame(1120, 0xC);
        CHECK(game.launch.done && !p.trigger && !p.start && !p.coin);
        game.writes = 0;
        p.start = true;
        while (game.index + 1 < STAGES) {
            game.advance(true);
            game.frame(1200, 0xC);
            CHECK(game.current == (stage - 1 + game.index) % STAGES);
        }
        CHECK(!game.writes && p.start);

        // A course prepared and consumed between vblanks. Expert takes
        // more than one entry, even if only the first call is observed.
        Cabinet expert(stage);
        expert.advance(true);
        expert.advance(false);
        expert.advance(false);
        CHECK(expert.current == stage - 1);
        expert.player.playing = true;
        expert.frame(1190, 0xC);
        CHECK(expert.launch.done);
        expert.advance(true);
        CHECK(expert.current == stage % STAGES);
    }

    // A credit starts the tutorial, not the player's game. On a real boot
    // the first route read came at 968 and mode B at 970, before START's
    // first pulse at 1020. The course screen opened 142 frames after START.
    Cabinet tutorial(2);
    tutorial.frame(960, 0, 1);
    CHECK(tutorial.player.coin && !tutorial.player.start);
    tutorial.advance(true);
    CHECK(tutorial.current == 1);
    for (int f = 970; f <= 1020; ++f) {
        tutorial.frame(f, 0, 0xB);
        CHECK(!tutorial.launch.done && !tutorial.player.coin);
        CHECK(tutorial.player.start == (f == 1020));
    }
    tutorial.player.playing = true;
    for (int f = 1021; f < 1163; ++f) {
        tutorial.frame(f, 0, 0xA);
        CHECK(!tutorial.launch.done && !tutorial.player.start && !tutorial.player.coin);
    }
    // The real course replaces the tutorial's list. The choice must still
    // be active when this happens.
    tutorial.index = UINT32_MAX;
    for (unsigned i = 0; i < STAGES; ++i) tutorial.list[i] = i;
    for (int f = 1163; f <= 1170; ++f) tutorial.frame(f, 1);
    CHECK(tutorial.player.trigger && !tutorial.launch.done);
    tutorial.advance(false);
    tutorial.frame(1700, 0xC);
    CHECK(tutorial.launch.done && tutorial.current == 1 && !tutorial.player.trigger);
    tutorial.advance(true);
    CHECK(tutorial.current == 2);

    // Retry START if the tutorial ignored the first press. No extra credit.
    Cabinet retry(2);
    retry.frame(1200, 0, 0xB);
    CHECK(!retry.player.coin && !retry.player.start);
    retry.frame(1260, 0, 0xB);
    CHECK(retry.player.start && !retry.player.coin);

    // A demo can show the chosen stage with the last game's selector value.
    Cabinet demo(2);
    demo.advance(true);
    demo.frame(960, 0xC, 1);
    CHECK(!demo.launch.done && demo.player.coin);
    demo.frame(1020, 0xC, 1);
    CHECK(!demo.launch.done && demo.player.start);
    demo.frame(1080, 0xC);
    CHECK(!demo.launch.done);   // no active player

    // Fresh EEPROM, no route screen. A brief mode B before selection must
    // not hand control back, even if the stage byte already matches.
    Cabinet fresh(2);
    fresh.advance(true);
    fresh.player.playing = true;
    for (int i = 0; i < 59; ++i) fresh.frame(1100 + i, 0);
    CHECK(!fresh.launch.done && !fresh.player.start && !fresh.player.coin);
    fresh.frame(1159, 0);
    CHECK(fresh.launch.done && fresh.current == 1 && fresh.list[1] == 2);

    Cabinet timeout(3);
    timeout.frame(1080, 1);
    CHECK(timeout.player.trigger && timeout.list[0] == 2);
    timeout.frame(TIMEOUT, 1);
    CHECK(timeout.launch.done && !timeout.player.trigger && !timeout.player.start && !timeout.player.coin);
    for (unsigned i = 0; i < STAGES; ++i) CHECK(timeout.list[i] == i);
    return 0;
}
