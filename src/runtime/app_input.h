// The window's controls (app.cpp): the keyboard, the mice and light guns,
// the gamepads, all turned into the cabinet's inputs (inputs.h) by
// NicoEngine's light gun module (its modules/light_guns.h, the same one the
// engine plays the game with), which reads the mice through the engine's raw
// input (its input/raw_mice.h) and the pads through its SDL3 devices (its
// input/sdl_devices.h). Polled on the window thread, once per picture.
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

#include "light_guns.h"
#include "raw_mice.h"
#include "sdl_devices.h"

struct Options;
struct PlayerAim;

// What the pads send to the menus (any pad)
enum class PadKey { Up, Down, Left, Right, Accept, Back, TabPrev, TabNext, Reset, Start };

struct Controls {
    bool menu_open = false;       // a menu has the controls
    bool block_buttons = false;   // after a menu closes: buttons ignored until released

    // Started once the window is there (the mice are read through it). `raw_input`:
    // Xbox pads through SDL's raw input, which drives the motors in their triggers
    // (--no-trigger-rumble: XInput, which cannot)
    void init(HWND hwnd, bool raw_input);
    void shutdown();
    // WM_INPUT, for the mice read one by one
    void raw_input(HRAWINPUT input) { mice_.on_input(input); }

    // Settings > Controls: the pads' sight speed, gyroscope, vibration (0..3, the
    // triggers' own motors as a percentage of it) and aim assist (0..3)
    void set_pads(int stick_speed, int stick_dead, int stick_response, bool gyro, int gyro_speed, int vibration,
                  int trigger_rumble, int assist);
    // Settings > Controls > Button prompts (0 Auto, 1 Xbox, 2 PlayStation): how
    // the menus show a pad's buttons, NicoEngine's pad_style() (its
    // frame/settings.h). Auto: as the pad last pressed has them
    void set_prompts(int choice) { prompts_ = choice; }
    // PLAYER 1 KEYS and PLAYER 2 KEYS: each player's keys (NicoEngine's
    // nico::gun::Controls::key: a key, a joystick's button, or a mouse's or
    // light gun's right, middle, 4 or 5 button, as its frame/settings.h has them; 0
    // none), and save/controls.ini, the engine's own file for them (Virtua
    // Cop 2's format). 5 / 1, 6 / 2, F2 and F3 work besides them
    using Keys = int[2][nico::gun::Controls::ACTIONS][nico::gun::Controls::KEYS];
    void set_keys(const Keys& keys);
    const Keys& keys() const { return guns_.controls.key; }
    bool load_keys(const char* path);   // false: no such file
    void save_keys(const char* path) const;
    // A key's row listening (PLAYER 1 KEYS): a joystick's button, or a mouse's
    // or light gun's right, middle, 4 or 5 button, pressed since the last poll
    // (0: none); `refused`: a left button was, and why it is not taken
    int heard(std::string& refused);
    // MENU on PLAYER 1 KEYS and PLAYER 2 KEYS (issue 309): each player's two
    // inputs that open the pause menu, and close it again, as Esc does: a
    // light gun's side button, so the menu is reached from the gun. The same
    // inputs as the other rows, kept in save/controls.ini as p1_menu,
    // p1_menu_also, p2_menu, p2_menu_also, but the game's, not the engine's
    // module's: a mouse's right or middle button is never one (it would reload
    // too). take_menu_press: one was pressed since the last call (a mouse's or
    // a joystick's button); is_menu_key: a key of the keyboard that is one, for
    // the window's WM_KEYDOWN
    using MenuButtons = int[2][nico::gun::Controls::KEYS];
    void set_menu_buttons(const MenuButtons& inputs);
    const MenuButtons& menu_buttons() const { return menu_buttons_; }
    bool take_menu_press();
    bool is_menu_key(int vk) const;
    static bool menu_takes(int code);   // whether MENU may have this input

    // A second mouse as player 2's gun (--one-mouse: not), and the guns picked
    // in GUN TEST (device paths, "" none): such a gun is its player's from the
    // moment Windows lists it, without a shot
    void set_guns(bool several_mice, const std::string& gun_p1, const std::string& gun_p2);

    // The gun covers the whole 3D view, also the side bands of a wide one: how
    // far it reaches beyond the 4:3 screen (each new picture, as the window may
    // change)
    void update_aim_reach(HWND hwnd, const Options& opt);
    // Everything, once per picture:
    //   5 = coin, 1 = start, mouse = gun (left button fires, right or middle
    //   reloads; middle not when a player's key is it), 6 / 2 = player 2's
    //   coin and start, F2 = test, F3 = service, and the players' keys.
    //   A second mouse (or a light gun seen as one) is player 2's gun once it
    //   fires during a game. The first pad shares player 1's gun with the
    //   mouse (whichever moved last aims), the others are player 2's; START
    //   joins the game, hands player 1's sight from the mouse to the pad or,
    //   pressed with the sight in hand by a player who plays, pauses; BACK
    //   pauses. C toggles opt.show_crosshair.
    // Returns true when a pad asks for the pause menu
    bool poll(HWND hwnd, Options& opt);
    // The menus' keys from the pads since the last call (while a menu has the controls)
    std::vector<PadKey> take_keys();
    // A pad's fire held (the survival mode's start and results screens)
    bool pad_fires() const;
    // The pads plugged in, by name, and whether one has a gyroscope; true once
    // after a pad came or went
    bool pads_changed(std::wstring& names, bool& gyro);
    // Settings > Controls > Hide idle crosshair: a gun that has not moved (more
    // than a hand's tremble, 1% of the screen) nor fired for that many seconds
    // loses its crosshair until it does. A player who joined by mistake (a light
    // gun's start button) leaves no crosshair standing still on the screen
    bool crosshair_idle(int p, const PlayerAim& aim, const Options& opt);

    // GUN TEST: every mouse Windows lists and what it is doing
    struct Device {
        std::string path;        // the device's path (lower case): what settings.ini keeps
        std::wstring name;       // its product name, or its vendor and product ids
        bool absolute = false;   // reports positions over the screen (light guns, tablets)
        bool has_pos = false;
        POINT pos{};             // client pixels
        bool trigger = false, reload = false;
        unsigned presses = 0;    // left button presses so far
        bool heard = false;      // it has reported something
        bool active = false;     // in the last second
        int player = -1;         // whose gun it is now (0, 1; -1 none)
    };
    std::vector<Device> devices();

private:
    nico::SdlDevices pads_;
    nico::RawMice mice_;
    nico::gun::Shooters guns_;
    nico::InputListener listener_;   // (heard)
    int heard_ = 0;
    MenuButtons menu_buttons_ = {};
    bool menu_down_ = false, menu_pressed_ = false;   // (take_menu_press)
    std::string refused_;
    HWND hwnd_ = nullptr;
    int vibration_ = 2, trigger_rumble_ = 100;
    std::wstring pad_names_;
    bool pad_gyro_ = false, names_told_ = false;
    std::vector<PadKey> keys_;
    struct MenuPad {
        int dir = -1;
        double next_repeat = 0;
        bool pulled[2] = {false, false};   // its triggers, at the last poll
    } menu_pad_[nico::Devices::PADS];
    bool p1_pad_aims_ = false;   // at the last poll, a pad had player 1's sight (not the mouse)
    int prompts_ = 0, last_pad_ = -1;   // set_prompts, and the pad last pressed
    bool c_was_down = false;
    float at_x[2] = {-9, -9}, at_y[2] = {-9, -9};   // crosshair_idle
    double used_at[2] = {};
    uint32_t lives_was[2] = {};

    // Window pixels as the gun points: a fraction of the 4:3 game screen
    // (accounting for the black bars; beyond 0..1 in the side bands of a
    // wider 3D view)
    void to_screen(float px, float py, const Options& opt, float out[2]) const;
    std::vector<nico::Mouse> mice_now(const Options& opt);
    void menu_keys(bool focused);
    void rumble(int pad, float low, float high, int ms, float left, float right, int trigger_ms);
};
