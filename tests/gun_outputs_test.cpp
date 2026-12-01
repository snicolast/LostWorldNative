// GUN OUTPUTS (src/runtime/game_outputs.h): the recoil and the hits from the
// game's values, and the MAME network outputs a client of the server reads (no ROM)
#include "game_outputs.h"

#include <cstdio>
#include <cstring>
#include <string>
#ifdef _WIN32
#define NOMINMAX
#include <winsock2.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

using namespace gun_outputs;

static int failures = 0;
#define CHECK(c)                                               \
    do {                                                       \
        if (!(c)) {                                            \
            printf("FAILED line %d: %s\n", __LINE__, #c);      \
            failures++;                                        \
        }                                                      \
    } while (0)

static int value(const Outputs& o, const char* name) {
    for (const auto& v : o.values())
        if (!strcmp(v.name, name)) return v.value;
    return -99;
}

// The frames in which an output turns on, in `frames` frames of the same game
static int pulses(Outputs& o, const Game& g, const char* name, int frames) {
    int n = 0, was = value(o, name);
    for (int f = 0; f < frames; f++) {
        o.frame(g);
        const int v = value(o, name);
        n += v == 1 && was != 1;
        was = v;
    }
    return n;
}

static void values() {
    Outputs o;
    Game g;
    o.frame(g);
    CHECK(value(o, "P1_CtmRecoil") == 0 && value(o, "P1_Life") == 0);
    CHECK(o.take_changed().size() == 8);   // every output new the first time

    g.status[0] = 1, g.lives[0] = 3;
    CHECK(pulses(o, g, "P1_CtmRecoil", 10) == 0);   // joining: no recoil
    CHECK(value(o, "P1_Life") == 3);

    g.shots[0] = 1;   // a shot: one pulse, RECOIL_ON frames long
    o.frame(g);
    CHECK(value(o, "P1_CtmRecoil") == 1);
    for (int f = 1; f < Outputs::RECOIL_ON; f++) {
        o.frame(g);
        CHECK(value(o, "P1_CtmRecoil") == 1);
    }
    o.frame(g);
    CHECK(value(o, "P1_CtmRecoil") == 0);
    CHECK(pulses(o, g, "P1_CtmRecoil", 20) == 0);

    g.shots[0] = 4;   // three shots in one frame (the trigger held): three pulses
    CHECK(pulses(o, g, "P1_CtmRecoil", 3 * (Outputs::RECOIL_ON + Outputs::RECOIL_OFF) + 2) == 3);
    g.shots[0] = 100;   // a burst: QUEUE_MAX at most
    CHECK(pulses(o, g, "P1_CtmRecoil", 20 * (Outputs::RECOIL_ON + Outputs::RECOIL_OFF)) == Outputs::QUEUE_MAX);
    g.shots[0] = 0;   // the next stage: the count from 0 again, nothing
    CHECK(pulses(o, g, "P1_CtmRecoil", 20) == 0);
    CHECK(value(o, "P2_CtmRecoil") == 0 && value(o, "P2_Life") == 0);

    g.lives[0] = 2;   // a hit
    CHECK(pulses(o, g, "P1_Damaged", Outputs::DAMAGED_ON + 5) == 1);
    CHECK(value(o, "P1_Damaged") == 0 && value(o, "P1_Life") == 2);
    g.lives[0] = 0, g.status[0] = 2;   // the last life: a hit too, then CONTINUE
    o.frame(g);
    CHECK(value(o, "P1_Damaged") == 1 && value(o, "P1_Life") == 0);
    o.quiet();   // the menu: the pulse off at once
    CHECK(value(o, "P1_Damaged") == 0);
    CHECK(pulses(o, g, "P1_Damaged", 20) == 0);

    g.status[0] = 0, g.shots[0] = 3;   // not playing (the attract's demonstration): nothing
    o.frame(g);
    g.shots[0] = 5;
    CHECK(pulses(o, g, "P1_CtmRecoil", 20) == 0);

    g.status[1] = 1, g.lives[1] = 3, g.shots[1] = 0;   // player 2's shot is player 2's
    o.frame(g);
    g.shots[1] = 1;
    CHECK(pulses(o, g, "P2_CtmRecoil", 10) == 1 && value(o, "P1_CtmRecoil") == 0);

    o.rebase();   // a game state put back: its shots and lives are no shot or hit
    g.shots[1] = 40, g.lives[1] = 1;
    CHECK(pulses(o, g, "P2_CtmRecoil", 10) == 0 && pulses(o, g, "P2_Damaged", 10) == 0);
    g.shots[1] = 41;   // and the next shot is one again
    CHECK(pulses(o, g, "P2_CtmRecoil", 10) == 1);

    g.lamp[1] = true;
    o.frame(g);
    CHECK(value(o, "P2_LmpStart") == 1 && value(o, "P1_LmpStart") == 0);
}

#ifdef _WIN32
using Sock = SOCKET;
static void close_socket(Sock s) { closesocket(s); }
#else
using Sock = int;
static void close_socket(Sock s) { close(s); }
#endif

// What the server sent until `until` is in it (or it closed)
static std::string read_until(Sock s, const char* until, Server& server, Outputs& o) {
    std::string got;
    for (int tries = 0; tries < 200 && got.find(until) == std::string::npos; tries++) {
        server.poll(o, o.take_changed());
        fd_set r;
        FD_ZERO(&r);
        FD_SET(s, &r);
        timeval t = {0, 10000};
        if (select(int(s) + 1, &r, nullptr, nullptr, &t) <= 0) continue;
        char buf[1024];
        const auto n = recv(s, buf, sizeof buf, 0);
        if (n <= 0) break;
        got.append(buf, size_t(n));
    }
    return got;
}

static void server() {
#ifdef _WIN32
    WSADATA d;
    WSAStartup(MAKEWORD(2, 2), &d);
#endif
    Server sv;
    Outputs o;
    std::string why;
    int port = 0;
    for (int p = 18000; p < 18100 && !port; p++)
        if (sv.open(p, "testgame", why)) port = p;
    CHECK(port != 0);
    if (!port) return;
    Server second;   // the port taken: said so
    CHECK(!second.open(port, "testgame", why) && why.find("taken") != std::string::npos);

    Game g;
    o.frame(g);
    const Sock c = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(uint16_t(port));
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    CHECK(connect(c, (const sockaddr*)&a, sizeof a) == 0);
    const std::string hello = read_until(c, "P2_Damaged = 0\r", sv, o);
    CHECK(hello.rfind("mame_stop = 1\rmame_start = testgame\rP1_LmpStart = 0\r", 0) == 0);
    CHECK(hello.find("P1_CtmRecoil = 0\r") != std::string::npos);
    CHECK(sv.clients() == 1);

    g.status[0] = 1, g.lives[0] = 3;
    o.frame(g);
    g.shots[0] = 1;
    o.frame(g);
    const std::string shot = read_until(c, "P1_CtmRecoil = 1\r", sv, o);
    CHECK(shot.find("P1_Life = 3\r") != std::string::npos && shot.find("P1_CtmRecoil = 1\r") != std::string::npos);
    CHECK(shot.find("P2_") == std::string::npos);   // only what changed

    sv.close();
    const std::string bye = read_until(c, "mame_stop = 1\r", sv, o);
    CHECK(bye.find("mame_stop = 1\r") != std::string::npos);
    close_socket(c);
}

int main() {
    values();
    server();
    if (failures) {
        printf("%d checks failed\n", failures);
        return 1;
    }
    printf("gun outputs: all checks passed\n");
    return 0;
}
