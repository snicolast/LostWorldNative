// GUN OUTPUTS (game_outputs.h): MAME's network outputs for the light guns' force feedback
#include "game_outputs.h"

#include <algorithm>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX   // (windows.h's min and max macros break std::min)
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
using Sock = SOCKET;
static bool bad(Sock s) { return s == INVALID_SOCKET; }
static bool would_block() { return WSAGetLastError() == WSAEWOULDBLOCK; }
static void close_socket(Sock s) { closesocket(s); }
static void no_wait(Sock s) {
    u_long on = 1;
    ioctlsocket(s, FIONBIO, &on);
}
static constexpr int SEND_FLAGS = 0;
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
using Sock = int;
static bool bad(Sock s) { return s < 0; }
static bool would_block() { return errno == EAGAIN || errno == EWOULDBLOCK; }
static void close_socket(Sock s) { ::close(s); }
static void no_wait(Sock s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL) | O_NONBLOCK); }
static constexpr int SEND_FLAGS = MSG_NOSIGNAL;
#endif

namespace gun_outputs {

Outputs::Outputs() {
    static const char* const NAMES[COUNT] = {"P1_LmpStart", "P2_LmpStart", "P1_CtmRecoil", "P2_CtmRecoil",
                                             "P1_Life",     "P2_Life",     "P1_Damaged",   "P2_Damaged"};
    for (const char* n : NAMES) out.push_back({n, 0});
    changed.assign(COUNT, true);
}

void Outputs::set(int i, int v) {
    if (out[i].value != v) {
        out[i].value = v;
        changed[i] = true;
    }
}

// A pulse: on for `on` frames, then off for `off` before the next one waiting
void Outputs::run(Pulse& p, int output, int on, int off) {
    if (p.left > 0 && --p.left > 0) return;
    if (p.on) {
        p.on = false;
        p.left = off;
        set(output, 0);
    } else if (p.queued > 0) {
        p.queued--;
        p.on = true;
        p.left = on;
        set(output, 1);
    }
}

void Outputs::frame(const Game& g) {
    for (int p = 0; p < 2; p++) {
        const bool playing = g.status[p] == 1;
        // A bullet fired: more shots than a frame ago, the player in the game
        // then and now (the count starts again from 0 at each stage)
        if (playing && last_status[p] == 1 && g.shots[p] > last_shots[p])
            recoil[p].queued = std::min(QUEUE_MAX, recoil[p].queued + (g.shots[p] - last_shots[p]));
        // A life lost: the last one too, where the player goes on to CONTINUE in that frame
        if (last_status[p] == 1 && g.status[p] != 0 && last_lives[p] > g.lives[p]) damaged[p].queued = 1;
        last_status[p] = g.status[p], last_shots[p] = g.shots[p], last_lives[p] = g.lives[p];
        set(LIFE1 + p, playing ? g.lives[p] : 0);
        set(LMP1 + p, g.lamp[p] ? 1 : 0);
        run(recoil[p], RECOIL1 + p, RECOIL_ON, RECOIL_OFF);
        run(damaged[p], DAMAGED1 + p, DAMAGED_ON, 0);
    }
}

void Outputs::quiet() {
    for (int p = 0; p < 2; p++) {
        recoil[p] = damaged[p] = Pulse();
        set(RECOIL1 + p, 0);
        set(DAMAGED1 + p, 0);
    }
}

void Outputs::rebase() {
    for (int& s : last_status) s = 0;
}

std::vector<int> Outputs::take_changed() {
    std::vector<int> v;
    for (int i = 0; i < COUNT; i++)
        if (changed[i]) {
            v.push_back(i);
            changed[i] = false;
        }
    return v;
}

static std::string line(const char* name, const std::string& value) { return std::string(name) + " = " + value + "\r"; }

bool Server::open(int port, const std::string& game, std::string& error) {
    close();
    game_name = game;
#ifdef _WIN32
    static bool wsa = false;
    if (!wsa) {
        WSADATA d;
        if (WSAStartup(MAKEWORD(2, 2), &d) != 0) {
            error = "no network (WSAStartup)";
            return false;
        }
        wsa = true;
    }
#endif
    const Sock s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (bad(s)) {
        error = "no socket";
        return false;
    }
#ifdef _WIN32
    BOOL one = TRUE;   // the port for this program alone: no other server taking it over
    setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char*)&one, sizeof one);
#else
    int one = 1;   // the game started again at once: the port free again
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
#endif
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(uint16_t(port));
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);   // this computer only: no firewall question
    if (bind(s, (const sockaddr*)&a, sizeof a) != 0 || listen(s, 4) != 0) {
        close_socket(s);
        error = "port " + std::to_string(port) + " is taken (MAME or DemulShooter running?)";
        return false;
    }
    no_wait(s);
    listener = uintptr_t(s);
    return true;
}

bool Server::send_to(uintptr_t s, const std::string& text) {
    size_t done = 0;
    for (int tries = 0; done < text.size() && tries < 100; tries++) {   // a few lines: the client's buffer takes them
        const auto n = send(Sock(s), text.data() + done, int(text.size() - done), SEND_FLAGS);
        if (n > 0) done += size_t(n);
        else if (!(n < 0 && would_block())) return false;
    }
    return done == text.size();
}

void Server::poll(const Outputs& o, const std::vector<int>& changed) {
    if (!is_open()) return;
    std::string news;
    for (const int i : changed) news += line(o.values()[i].name, std::to_string(o.values()[i].value));
    for (size_t c = 0; c < conns.size();) {
        char buf[256];   // what a client sends is read and dropped; a read of 0: it is gone
        const auto n = recv(Sock(conns[c]), buf, sizeof buf, 0);
        if (n == 0 || (n < 0 && !would_block()) || (!news.empty() && !send_to(conns[c], news))) {
            close_socket(Sock(conns[c]));
            conns.erase(conns.begin() + long(c));
            continue;
        }
        c++;
    }
    for (;;) {   // the new ones: the game's name and every value
        const Sock s = accept(Sock(listener), nullptr, nullptr);
        if (bad(s)) break;
        no_wait(s);
        std::string hello = line("mame_stop", "1") + line("mame_start", game_name);
        for (const auto& v : o.values()) hello += line(v.name, std::to_string(v.value));
        if (send_to(uintptr_t(s), hello)) conns.push_back(uintptr_t(s));
        else close_socket(s);
    }
}

void Server::close() {
    for (const uintptr_t s : conns) {
        send_to(s, line("mame_stop", "1"));
        close_socket(Sock(s));
    }
    conns.clear();
    if (is_open()) close_socket(Sock(listener));
    listener = BAD;
}

void Live::frame(const Game& g, uint64_t game_frame) {
    outputs.frame(g);
    const std::vector<int> changed = outputs.take_changed();
    if (log)
        for (const int i : changed)
            fprintf(log, "%llu %s = %d\n", (unsigned long long)game_frame, outputs.values()[i].name, outputs.values()[i].value);
    server.poll(outputs, changed);
}

void Live::quiet() {
    outputs.quiet();
    server.poll(outputs, outputs.take_changed());
}

void Live::close() {
    server.close();
    if (log) fclose(log);
    log = nullptr;
}

}  // namespace gun_outputs
