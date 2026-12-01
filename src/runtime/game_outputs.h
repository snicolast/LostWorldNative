// GUN OUTPUTS: what the game does to the players (a shot, a hit, the lives
// left) for the force-feedback programs of light guns, Hook Of The Reaper and
// QMamehook (which read MAMEHooker's configurations), that fire a GUN4IR's, an
// OpenFIRE's or a Sinden's recoil and rumble. (The old MAMEHooker itself
// listens to Windows messages, not to this.)
//
// This file and game_outputs.cpp are the same in every game of NicoEngine
// (Virtua Cop 2, The Lost World, Star Wars Trilogy): each game's own
// gun_outputs.cpp reads its values from the game's RAM into a Game, every
// vblank, and gives the server the game's name.
//
// It speaks MAME's network outputs, a server on TCP 127.0.0.1:8000 (MAME's
// `-output network`, DemulShooter's "Network Outputs"): lines of text
// "name = value\r".
//   a client connects   "mame_stop = 1\r" "mame_start = <game>\r", then every output's value
//   an output changes   "<name> = <value>\r"
//   the game ends       "mame_stop = 1\r"
// The game's name is the ROM's (MAME's and Supermodel's), and the outputs
// have DemulShooter's names:
//   P1_LmpStart   P2_LmpStart    the cabinet's start lamps
//   P1_CtmRecoil  P2_CtmRecoil   1 for a moment at each bullet fired (holding the trigger too), then 0
//   P1_Life       P2_Life        lives (or shield) left (0 when not playing)
//   P1_Damaged    P2_Damaged     1 for a moment when the player loses a life (or shield)
// The recoil follows the shots the game counts, so the menus and a gun with
// no game fire nothing.
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace gun_outputs {

// What the game shows of its players at a frame
struct Game {
    int status[2] = {0, 0};   // 0 not playing, 1 playing, 2 on its CONTINUE screen
    int lives[2] = {0, 0};
    int shots[2] = {0, 0};    // shots counted in the stage (they only go up; a fall is a new stage)
    bool lamp[2] = {false, false};
};

// The outputs from the game's frames: values, pulses and what changed (no sockets: tests)
class Outputs {
public:
    // A pulse's length in game frames (57.5 a second): recoil on and the pause
    // before the next, so that held trigger's bullets are each one
    // (DemulShooter's 40 ms each, about); a hit
    static constexpr int RECOIL_ON = 3, RECOIL_OFF = 2, DAMAGED_ON = 12;
    static constexpr int QUEUE_MAX = 4;   // bullets still to give recoil for, at most

    Outputs();
    // A game frame: the values follow the game and the pulses move on
    void frame(const Game& g);
    // The menu over the game: pulses off, none waiting (values kept)
    void quiet();
    // A game state put back (survival, the boss fights): the next frame is
    // read afresh, with no shot or hit from the jump
    void rebase();
    // The outputs, in DemulShooter's order
    struct Value {
        const char* name;
        int value;
    };
    const std::vector<Value>& values() const { return out; }
    // The outputs whose value changed since the last call
    std::vector<int> take_changed();

private:
    enum { LMP1, LMP2, RECOIL1, RECOIL2, LIFE1, LIFE2, DAMAGED1, DAMAGED2, COUNT };
    struct Pulse {
        int queued = 0, left = 0;
        bool on = false;
    };
    std::vector<Value> out;
    std::vector<bool> changed;
    Pulse recoil[2], damaged[2];
    int last_shots[2] = {0, 0}, last_lives[2] = {0, 0}, last_status[2] = {0, 0};
    void set(int i, int v);
    void run(Pulse& p, int output, int on, int off);
};

// The server: one for the game, polled from its frames (no thread)
class Server {
public:
    ~Server() { close(); }
    // Listens on 127.0.0.1:port as the game `game` (the ROM's name, sent as
    // "mame_start"); false (and why in `error`) if it cannot, as with MAME or
    // DemulShooter already on the port
    bool open(int port, const std::string& game, std::string& error);
    // "mame_stop" to the clients and the port closed
    void close();
    bool is_open() const { return listener != BAD; }
    // New clients welcomed (mame_start and every value), the outputs `changed` sent to all
    void poll(const Outputs& o, const std::vector<int>& changed);
    int clients() const { return int(conns.size()); }

private:
    static constexpr uintptr_t BAD = ~uintptr_t(0);
    uintptr_t listener = BAD;
    std::string game_name;
    std::vector<uintptr_t> conns;
    bool send_to(uintptr_t s, const std::string& text);
};

// The game's one: the menu's GUN OUTPUTS, --outputs-port / --outputs-log
struct Live {
    Outputs outputs;
    Server server;
    FILE* log = nullptr;   // tests: every change, "frame name = value"
    void frame(const Game& g, uint64_t game_frame);
    void quiet();
    void close();
};

}  // namespace gun_outputs
