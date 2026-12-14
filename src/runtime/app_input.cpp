// The window's controls (app_input.h)
#include "app_input.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>

#include "game_ram.h"
#include "inputs.h"
#include "options.h"
#include "ppc_rt.h"
#include "runtime.h"
#include "survival.h"
#include "../common/clock.h"
#include <render/r3d_renderer.h>

namespace {

constexpr float VIBRATION[4] = {0.0f, 0.5f, 0.85f, 1.0f};   // OFF, LOW, MEDIUM, HIGH
constexpr float TRIGGER_DOWN = 0.35f;                        // a pad's trigger counts as pulled past this

std::wstring wide(const std::string& utf8) {
    if (utf8.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), int(utf8.size()), nullptr, 0);
    std::wstring out(size_t(std::max(n, 0)), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), int(utf8.size()), out.data(), n);
    return out;
}

// The aim assist's targets: a box around each enemy the game placed on
// screen, from the point it stands on up the body, sized with its distance.
// In world units (LW_AIM_BOX=up,half_width,half_height to try others)
std::vector<nico::gun::Target> aim_targets() {
    static float up = 7, half_w = 6, half_h = 5;
    static bool parsed = false;
    if (!parsed) {
        parsed = true;
        if (const char* e = getenv("LW_AIM_BOX")) sscanf(e, "%f,%f,%f", &up, &half_w, &half_h);
    }
    std::vector<nico::gun::Target> out;
    for (const EnemyMark& m : enemy_marks()) {
        const ScreenBox b = enemy_box(m, up, half_w, half_h);
        out.push_back({b.x0, b.y0, b.x1, b.y1});
    }
    return out;
}

}   // namespace

void Controls::init(HWND hwnd, bool raw_input) {
    hwnd_ = hwnd;
    // (the engine asks for raw input; --no-trigger-rumble outranks it)
    if (!raw_input) SDL_SetHintWithPriority(SDL_HINT_JOYSTICK_RAWINPUT, "0", SDL_HINT_OVERRIDE);
    pads_.init();
    mice_.init(hwnd);   // a second mouse can be player 2's gun
    // BACK pauses the game here, as START does for a player who plays: it is no coin
    guns_.controls.pad_coin = -1;
}

void Controls::shutdown() {
    mice_.confine(false);
    pads_.shutdown();
}

void Controls::set_pads(int stick_speed, int stick_dead, int stick_response, bool gyro, int gyro_speed, int vibration,
                        int trigger_rumble, int assist) {
    nico::gun::Controls& c = guns_.controls;
    c.stick_speed = stick_speed, c.gyro = gyro ? 1 : 0, c.gyro_speed = gyro_speed, c.assist = assist;
    c.stick_dead = stick_dead, c.stick_response = stick_response;
    vibration_ = vibration, trigger_rumble_ = trigger_rumble;
}

void Controls::set_guns(bool several_mice, const std::string& gun_p1, const std::string& gun_p2) {
    nico::gun::Controls& c = guns_.controls;
    c.second_mouse = several_mice ? 1 : 0;
    c.gun[0] = several_mice && !gun_p1.empty() ? nico::gun::mouse_key(gun_p1) : 0;
    c.gun[1] = several_mice && !gun_p2.empty() ? nico::gun::mouse_key(gun_p2) : 0;
}

void Controls::set_keys(const Keys& keys) {
    std::copy(&keys[0][0][0], &keys[0][0][0] + sizeof(Keys) / sizeof(int), &guns_.controls.key[0][0][0]);
}

// MENU's rows (issue 309), in controls.ini as the engine's are: "p1_menu", "p1_menu_also"...
static std::string menu_id(int p, int k) { return std::string(p ? "p2_menu" : "p1_menu") + (k ? "_also" : ""); }

bool Controls::menu_takes(int code) {
    // (not a mouse's right or middle button, of any mouse or of one: it reloads too)
    const int button = nico::is_mouse_input(code) ? nico::input_button(code) : code;
    return code > 0 && button != nico::KEY_MOUSE_RIGHT && button != nico::KEY_MOUSE_MIDDLE;
}

void Controls::set_menu_buttons(const MenuButtons& inputs) {
    for (int p = 0; p < 2; p++)
        for (int k = 0; k < nico::gun::Controls::KEYS; k++) menu_buttons_[p][k] = menu_takes(inputs[p][k]) ? inputs[p][k] : 0;
}

bool Controls::load_keys(const char* path) {
    nico::SettingValues values;
    if (!nico::load_controls(path, values)) return false;
    for (const auto& [id, value] : values) {
        bool menu = false;
        for (int p = 0; p < 2; p++)
            for (int k = 0; k < nico::gun::Controls::KEYS; k++)
                if (id == menu_id(p, k)) menu = true, menu_buttons_[p][k] = menu_takes(value) ? value : 0;
        if (!menu) guns_.set(id, value);
    }
    return true;
}

void Controls::save_keys(const char* path) const {
    std::vector<nico::Setting> all = guns_.settings();
    // MENU's rows after each player's START (the file's lines go by the list's order)
    for (int p = 0; p < 2; p++) {
        const std::string after = p ? "p2_start_also" : "p1_start_also";
        auto at = std::find_if(all.begin(), all.end(), [&](const nico::Setting& s) { return s.id == after; });
        const std::string group = at != all.end() ? at->group : std::string(p ? "Player 2 keys" : "Player 1 keys");
        if (at != all.end()) ++at;
        for (int k = 0; k < nico::gun::Controls::KEYS; k++) {
            nico::Setting s;
            s.id = menu_id(p, k), s.group = group, s.label = k ? "Menu, also" : "Menu";
            s.kind = nico::Setting::Kind::Key, s.value = menu_buttons_[p][k], s.initial = 0;
            at = all.insert(at, std::move(s)) + 1;
        }
    }
    nico::SettingValues values;
    for (const nico::Setting& s : all)
        if (nico::in_controls(s)) values[s.id] = s.value;
    if (!nico::save_controls(path, values, all)) printf("[controls] %s could not be written\n", path);
}

bool Controls::is_menu_key(int vk) const {
    if (vk <= 0 || vk > 0xFF || nico::is_mouse_button_key(vk)) return false;   // (a mouse's button: poll's)
    for (const auto& player : menu_buttons_)
        for (const int in : player)
            if (in == vk) return true;
    return false;
}

bool Controls::take_menu_press() {
    const bool pressed = menu_pressed_;
    menu_pressed_ = false;
    return pressed;
}

int Controls::heard(std::string& refused) {
    const int code = heard_;
    refused = refused_;
    heard_ = 0, refused_.clear();
    return code;
}

void Controls::to_screen(float px, float py, const Options& opt, float out[2]) const {
    RECT rc;
    GetClientRect(hwnd_, &rc);
    ScreenLayout lay = compute_layout(float(rc.right), float(rc.bottom), opt.max_aspect);
    out[0] = (px - lay.ox - lay.game_x0 * lay.scale) / (SCREEN_W * lay.scale);
    out[1] = (py - lay.oy) / (SCREEN_H * lay.scale);
}

void Controls::update_aim_reach(HWND hwnd, const Options& opt) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    if (rc.right <= 0 || rc.bottom <= 0) return;
    ScreenLayout lay = compute_layout(float(rc.right), float(rc.bottom), opt.max_aspect);
    g_aim_reach = lay.game_x0 / SCREEN_W;
}

std::vector<nico::Mouse> Controls::mice_now(const Options& opt) {
    std::vector<nico::Mouse> out;
    for (const nico::RawMice::Device& d : mice_.devices()) {
        nico::Mouse m;
        m.id = d.id, m.name = d.name, m.absolute = d.absolute, m.placed = d.placed;
        if (d.placed) to_screen(float(d.at.x), float(d.at.y), opt, m.at);
        m.left = d.left, m.right = d.right, m.middle = d.middle;
        m.x1 = d.x1, m.x2 = d.x2;   // (a player's key may be one gun's button 4 or 5)
        m.presses = d.presses, m.heard = d.heard;
        out.push_back(std::move(m));
    }
    return out;
}

void Controls::rumble(int pad, float low, float high, int ms, float left, float right, int trigger_ms) {
    const float strength = VIBRATION[std::clamp(vibration_, 0, 3)];
    if (strength <= 0) return;
    pads_.rumble(pad, low * strength, high * strength, ms);
    const float triggers = strength * float(std::clamp(trigger_rumble_, 0, 100)) / 100.0f;
    if (triggers > 0 && (left > 0 || right > 0)) pads_.rumble_triggers(pad, left * triggers, right * triggers, trigger_ms);
}

// The menus: the d-pad or the left stick past half way (repeated while held),
// A to accept and B to go back (on a Nintendo pad the A and B it prints),
// BACK to go back too, START, the top face button to reset the tab, L1 / L2
// and R1 / R2 to change it
void Controls::menu_keys(bool focused) {
    const double now = now_seconds();
    for (int i = 0; i < nico::Devices::PADS; i++) {
        const nico::Pad& pad = pads_.pad(i);
        MenuPad& m = menu_pad_[i];
        const bool pulled[2] = {pad.trigger[0] > TRIGGER_DOWN, pad.trigger[1] > TRIGGER_DOWN};
        const bool lt = pulled[0] && !m.pulled[0], rt = pulled[1] && !m.pulled[1];
        m.pulled[0] = pulled[0], m.pulled[1] = pulled[1];
        if (!pad.connected || !focused || !menu_open) {
            m.dir = -1;
            continue;
        }
        const int accept = pad.nintendo ? nico::Pad::East : nico::Pad::South;
        const int back = pad.nintendo ? nico::Pad::South : nico::Pad::East;
        if (pad.pressed[accept]) keys_.push_back(PadKey::Accept);
        if (pad.pressed[back] || pad.pressed[nico::Pad::Back]) keys_.push_back(PadKey::Back);
        if (pad.pressed[nico::Pad::Start]) keys_.push_back(PadKey::Start);
        if (pad.pressed[nico::Pad::North]) keys_.push_back(PadKey::Reset);
        if (pad.pressed[nico::Pad::LeftShoulder] || lt) keys_.push_back(PadKey::TabPrev);
        if (pad.pressed[nico::Pad::RightShoulder] || rt) keys_.push_back(PadKey::TabNext);
        const float lx = pad.stick[0][0], ly = pad.stick[0][1];
        int dir = pad.down[nico::Pad::Up] ? 0 : pad.down[nico::Pad::Down] ? 1 : pad.down[nico::Pad::Left] ? 2 : pad.down[nico::Pad::Right] ? 3 : -1;
        if (dir < 0 && std::max(std::fabs(lx), std::fabs(ly)) > 0.35f) dir = std::fabs(ly) >= std::fabs(lx) ? (ly < 0 ? 0 : 1) : (lx < 0 ? 2 : 3);
        if (dir != m.dir || (dir >= 0 && now >= m.next_repeat)) {
            if (dir >= 0) {
                static const PadKey DIRS[4] = {PadKey::Up, PadKey::Down, PadKey::Left, PadKey::Right};
                keys_.push_back(DIRS[dir]);
                m.next_repeat = now + (dir != m.dir ? 0.4 : 0.11);
            }
            m.dir = dir;
        }
    }
}

std::vector<PadKey> Controls::take_keys() {
    std::vector<PadKey> k;
    k.swap(keys_);
    return k;
}

bool Controls::pad_fires() const {
    const nico::gun::Controls& c = guns_.controls;
    for (int i = 0; i < nico::Devices::PADS; i++) {
        const nico::Pad& pad = pads_.pad(i);
        if (!pad.connected) continue;
        for (int k = 0; k < nico::gun::Controls::ALSO; k++)
            if (pad.amount(c.pad_fire[k]) > TRIGGER_DOWN) return true;
    }
    return false;
}

bool Controls::pads_changed(std::wstring& names, bool& gyro) {
    std::wstring now;
    bool any_gyro = false;
    for (int i = 0; i < nico::Devices::PADS; i++) {
        const nico::Pad& pad = pads_.pad(i);
        if (!pad.connected) continue;
        now += (now.empty() ? L"" : L", ") + wide(pad.name);
        any_gyro = any_gyro || pad.gyro;
    }
    if (names_told_ && now == pad_names_ && any_gyro == pad_gyro_) return false;
    names_told_ = true;
    pad_names_ = now, pad_gyro_ = any_gyro;
    names = now, gyro = any_gyro;
    return true;
}

bool Controls::poll(HWND hwnd, Options& opt) {
    hwnd_ = hwnd;
    const bool focused = GetForegroundWindow() == hwnd;
    pads_.poll(focused);
    {   // what a key's row listening hears (asked each poll: it keeps what each mouse pressed)
        std::string refused;
        const int code = listener_.hear(&pads_, &mice_, &refused);
        if (focused && code) heard_ = code, refused_.clear();
        else if (focused && !refused.empty() && !heard_) refused_ = refused;
    }
    // (the buttons the menus show: as the pad last pressed has them, or as the players chose)
    int first = -1, pressed = -1;
    for (int i = 0; i < nico::Devices::PADS; i++) {
        const nico::Pad& pad = pads_.pad(i);
        if (!pad.connected) continue;
        if (first < 0) first = i;
        for (const bool b : pad.pressed)
            if (b) pressed = i;
    }
    if (pressed >= 0) last_pad_ = pressed;
    else if (last_pad_ < 0 || !pads_.pad(last_pad_).connected) last_pad_ = first;
    nico::set_pad_style(nico::pad_style_of(prompts_, last_pad_ >= 0 && pads_.pad(last_pad_).playstation));
    menu_keys(focused);
    const std::vector<nico::Mouse> mice = mice_now(opt);
    {   // MENU (PLAYER 1 / 2 KEYS): pressed now, not held at the last poll. In
        // the game, behind a menu and on the survival mode's screens alike (app.cpp
        // decides what it does there, as for Esc)
        const std::function<bool(int)> key_down = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
        // (a key of the keyboard comes as the window's WM_KEYDOWN instead, as Esc
        // does, so that a key the menus also use is not taken twice: is_menu_key)
        bool down = false;
        if (focused)
            for (const auto& player : menu_buttons_)
                for (const int in : player)
                    if (in > 0 && !is_menu_key(in)) down = down || nico::input_held(in, key_down, &pads_, &mice);
        if (down && !menu_down_) menu_pressed_ = true;
        menu_down_ = down;
    }
    const bool scripted = !g_auto.events.empty() || survival_owns_inputs() || g_arcade_entry;
    // (the pointer stays in the window while two mice play, or as the players chose)
    mice_.confine(focused && !menu_open && !scripted && guns_.confines());
    // Scripted input (--auto), the survival mode's screens and PLAY > CLASSIC's
    // way to the route selection take over the controls: what the mice did
    // meanwhile is not taken as a shot
    if (scripted) {
        guns_.seen(mice);
        return false;
    }
    if (!focused || menu_open) {   // in the background, or behind a menu: no gun stays held
        guns_.step(nullptr, nullptr, nullptr, &mice, nico::gun::Seen{}, now_seconds());
        if (menu_open) g_inputs.test = g_inputs.service = false;
        for (PlayerInputs& pl : g_inputs.p) {
            pl.trigger = pl.offscreen = false;
            if (menu_open) pl.coin = pl.start = false;
        }
        return false;
    }

    // (the engine's module has the right and middle buttons reload unless a
    // player's key has them: on that gun alone when the key is one gun's)
    const std::function<bool(int)> held = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
    POINT cursor;
    GetCursorPos(&cursor);
    ScreenToClient(hwnd, &cursor);
    float pointer[2];
    to_screen(float(cursor.x), float(cursor.y), opt, pointer);
    const std::vector<nico::gun::Target> targets = aim_targets();
    nico::gun::Seen seen;
    seen.playing[0] = g_inputs.p[0].playing, seen.playing[1] = g_inputs.p[1].playing;
    seen.reach = gun_reach();
    seen.targets = &targets;
    const nico::gun::Guns& d = guns_.step(&held, &pads_, pointer, &mice, seen, now_seconds());

    g_inputs.test = d.test, g_inputs.service = d.service;
    for (int p = 0; p < 2; p++) {
        PlayerInputs& pl = g_inputs.p[p];
        const nico::gun::Guns::Gun& g = d.gun[p];
        pl.coin = d.coin[p], pl.start = d.start[p];
        pl.trigger = g.trigger, pl.offscreen = g.reload;
        if (g.aims) set_player_aim(p, g.x, g.y);
        if (g.join) player_join(p);
    }
    if (block_buttons) {   // the click that closed the menu does not fire
        bool any = false;
        for (PlayerInputs& pl : g_inputs.p) any |= pl.trigger || pl.offscreen;
        if (any) for (PlayerInputs& pl : g_inputs.p) pl.trigger = pl.offscreen = false;
        else block_buttons = false;
    }

    // What a pad feels of its gun: a jolt for each shot and each reload, in
    // the right trigger and the left one where it has motors there. BACK
    // pauses, and so does START pressed by a player who plays, unless the
    // mouse had player 1's sight: then START only hands it to the pad
    bool pause = false;
    for (int i = 0; i < nico::Devices::PADS; i++) {
        const nico::gun::Guns::PadSays& says = d.pad[i];
        if (says.player < 0) continue;
        if (says.fired) rumble(i, 0.5f, 0.85f, 90, 0.0f, 1.0f, 90);
        else if (says.reloaded) rumble(i, 0.6f, 0.2f, 70, 0.8f, 0.0f, 70);
        const nico::Pad& pad = pads_.pad(i);
        if (pad.pressed[nico::Pad::Back]) pause = true;
        if (pad.pressed[nico::Pad::Start] && seen.playing[says.player] && (says.player == 1 || p1_pad_aims_)) pause = true;
    }
    // (the mouse aims where the pointer is; a sight elsewhere is a pad's)
    p1_pad_aims_ = std::fabs(d.gun[0].x - pointer[0]) > 1e-4f || std::fabs(d.gun[0].y - pointer[1]) > 1e-4f;
    // A hit takes a life (game_ram.md): the pads of that player that were
    // used in the last minute shake
    for (int p = 0; p < 2; p++) {
        const uint32_t lives = rd32(p ? ram::P2_LIVES : ram::P1_LIVES);
        if (g_inputs.p[p].playing && lives < lives_was[p])
            for (int i = 0; i < nico::Devices::PADS; i++)
                if (d.pad[i].player == p && d.pad[i].used) rumble(i, 1.0f, 0.9f, 380, 1.0f, 1.0f, 300);
        lives_was[p] = lives;
    }

    // C toggles the extra crosshair
    const bool c_down = held('C');
    if (c_down && !c_was_down) opt.show_crosshair = !opt.show_crosshair;
    c_was_down = c_down;
    return pause;
}

bool Controls::crosshair_idle(int p, const PlayerAim& aim, const Options& opt) {
    double now = now_seconds();
    const PlayerInputs& pl = g_inputs.p[p];
    if (pl.trigger || pl.offscreen || std::fabs(aim.x - at_x[p]) > 0.01f || std::fabs(aim.y - at_y[p]) > 0.01f) {
        at_x[p] = aim.x, at_y[p] = aim.y;
        used_at[p] = now;
    }
    return opt.crosshair_hide > 0 && now - used_at[p] > double(opt.crosshair_hide);
}

std::vector<Controls::Device> Controls::devices() {
    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    std::vector<Device> out;
    const nico::gun::Controls& c = guns_.controls;
    const std::vector<nico::RawMice::Device>& all = mice_.devices();
    // (each one's right and middle buttons reload unless a player's key has them, on that gun: the engine's rule)
    std::vector<nico::Mouse> buttons;
    for (const nico::RawMice::Device& d : all) {
        nico::Mouse m;
        m.id = d.id, m.name = d.name, m.right = d.right, m.middle = d.middle;
        buttons.push_back(std::move(m));
    }
    for (size_t i = 0; i < all.size(); i++) {
        const nico::RawMice::Device& d = all[i];
        Device v;
        v.path = d.id, v.name = wide(d.name), v.absolute = d.absolute;
        v.has_pos = d.placed, v.pos = d.at;
        v.trigger = d.left, v.reload = guns_.reloads(buttons[i], buttons);
        v.presses = d.presses;
        v.heard = d.heard >= 0, v.active = d.heard >= 0 && now - d.heard < 1.0;
        // (a gun picked in GUN TEST is its player's before it fires)
        const int key = nico::gun::mouse_key(d.id);
        v.player = c.second_mouse && c.gun[0] && key == c.gun[0] ? 0 : c.second_mouse && c.gun[1] && key == c.gun[1] ? 1 : guns_.player_of(d.id);
        out.push_back(std::move(v));
    }
    return out;
}
