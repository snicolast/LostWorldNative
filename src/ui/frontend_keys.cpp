// PLAYER 1 KEYS and PLAYER 2 KEYS (Controls): each player's own keys, two for
// each of aiming up, down, left and right, shooting, reloading, the coin and
// START, and for MENU, the pause menu (issue 309: from a light gun's side
// button; the game's own row, not the engine's). Each is a key of the keyboard, a joystick's button (a light gun's in
// gamepad mode: a GUN4IR's START and SELECT) or a mouse's or light gun's
// right, middle, 4 or 5 button: NicoEngine's inputs (its frame/settings.h), which the
// window keeps in save/controls.ini (app.cpp) as Virtua Cop 2 does.
#include "frontend.h"
#include "frontend_style.h"
#include "settings.h"   // NicoEngine's input_label (its frame/)

#include <algorithm>
#include <cwctype>

#include "../common/clock.h"

namespace {

constexpr uint32_t P1_COLOUR = 0xFFF233, P2_COLOUR = 0x33E6FF;   // the game's rings, as GUN TEST's
const wchar_t* const ACTION_LABEL[Frontend::KEY_ROWS] = {L"AIM UP", L"AIM DOWN", L"AIM LEFT", L"AIM RIGHT", L"SHOOT",
                                                         L"RELOAD", L"COIN",     L"START",    L"MENU"};

// The keys that are always something else
struct Kept {
    int vk;
    const wchar_t* what;
};
constexpr Kept KEPT[] = {
    {VK_ESCAPE, L"ESC pauses the game"},       {'1', L"1 is always player 1's START"}, {'2', L"2 is always player 2's START"},
    {'5', L"5 is always player 1's coin"},     {'6', L"6 is always player 2's coin"},  {VK_F2, L"F2 is always TEST"},
    {VK_F3, L"F3 is always SERVICE"},          {VK_F9, L"F9 takes a snapshot"},        {VK_F11, L"F11 switches the full screen"},
    {VK_F12, L"F12 is kept by the game"},      {'C', L"C shows and hides the crosshair"},
};

std::wstring wide(const std::string& s) {   // (the inputs' names are plain ASCII)
    std::wstring out;
    for (unsigned char c : s) out += wchar_t(c);
    return out;
}

std::wstring upper(std::wstring s) {
    for (wchar_t& c : s) c = wchar_t(std::towupper(c));
    return s;
}

}   // namespace

void Frontend::keys_take(int code) {
    if (keys_row_ == KEY_ACTIONS) {   // MENU: not a mouse's right or middle button, which reloads too (Controls::menu_takes)
        const int button = nico::is_mouse_input(code) ? nico::input_button(code) : code;
        if (button == nico::KEY_MOUSE_RIGHT || button == nico::KEY_MOUSE_MIDDLE) {
            keys_note_ = upper(wide(nico::input_label(code))) + L" reloads: for MENU press another (button 4 or 5, a joystick's, a key)";
            dirty_ = true;
            return;   // (still listening)
        }
    }
    // An input is one control's: taken from wherever else it was, and said so
    std::wstring from;
    for (int p = 0; p < 2; p++)
        for (int a = 0; a < KEY_ROWS; a++)
            for (int k = 0; k < 2; k++)
                if (key_at(p, a, k) == code && !(p == keys_player_ && a == keys_row_ && k == keys_col_)) {
                    key_at(p, a, k) = 0;
                    from = std::wstring(p ? L"player 2's " : L"player 1's ") + upper(ACTION_LABEL[a]);
                }
    key_at(keys_player_, keys_row_, keys_col_) = code;
    keys_listen_ = false;
    keys_note_ = from.empty() ? std::wstring() : upper(wide(nico::input_label(code))) + L" was " + from + L": not any more";
    push(Action::KeysChanged);
    dirty_ = true;
}

void Frontend::heard_input(int code) {
    if (listening_keys() && code > 0) keys_take(code);
}

void Frontend::refuse_input(const std::string& why) {
    // (not the click that started the listening)
    if (!listening_keys() || why.empty() || now_seconds() - keys_listen_at_ < 0.4) return;
    keys_note_ = wide(why);
    dirty_ = true;
}

bool Frontend::keys_key(int vk) {
    dirty_ = true;
    if (keys_listen_) {
        if (vk == VK_ESCAPE) {   // as it was
            keys_listen_ = false;
            keys_note_.clear();
            return true;
        }
        for (const Kept& k : KEPT)
            if (k.vk == vk) {
                keys_note_ = std::wstring(k.what) + L": press another";
                return true;
            }
        keys_take(vk);
        return true;
    }
    int& chosen = key_at(keys_player_, keys_row_, keys_col_);
    switch (vk) {
    case VK_UP: case 'W': keys_row_ = (keys_row_ + KEY_ROWS - 1) % KEY_ROWS; break;
    case VK_DOWN: case 'S': keys_row_ = (keys_row_ + 1) % KEY_ROWS; break;
    case VK_LEFT: case 'A': case VK_RIGHT: case 'D': keys_col_ ^= 1; break;
    case VK_RETURN: case VK_SPACE:   // the next key or button pressed is it
        keys_listen_ = true;
        keys_listen_at_ = now_seconds();
        keys_note_.clear();
        break;
    case VK_DELETE:   // none
        if (!chosen) break;
        chosen = 0;
        keys_note_.clear();
        push(Action::KeysChanged);
        break;
    case 'R': {   // none of this player's
        bool any = false;
        for (int a = 0; a < KEY_ROWS; a++)
            for (int c = 0; c < 2; c++) {
                int& k = key_at(keys_player_, a, c);
                any |= k != 0, k = 0;
            }
        keys_note_.clear();
        if (any) push(Action::KeysChanged);
        break;
    }
    case 'Q': case 'E': case VK_TAB: case VK_PRIOR: case VK_NEXT:   // the other player's
        keys_player_ ^= 1;
        keys_note_.clear();
        break;
    case VK_ESCAPE: case VK_BACK: back(); break;
    default: return false;
    }
    return true;
}

void Frontend::keys_hover(POINT p) {
    if (keys_listen_) return;
    for (int i = 0; i < int(keys_cells_.size()); i++)
        if (PtInRect(&keys_cells_[size_t(i)], p) && (i / 2 != keys_row_ || i % 2 != keys_col_)) {
            keys_row_ = i / 2, keys_col_ = i % 2;
            dirty_ = true;
        }
}

void Frontend::keys_click(POINT p) {
    if (PtInRect(&back_rect_, p)) {   // BACK, or CANCEL while it listens
        if (keys_listen_) keys_key(VK_ESCAPE);
        else back();
        return;
    }
    if (keys_listen_) return;   // (a gun's trigger is not a key: refuse_input says so)
    for (int i = 0; i < int(keys_cells_.size()); i++)
        if (PtInRect(&keys_cells_[size_t(i)], p)) {
            keys_row_ = i / 2, keys_col_ = i % 2;
            keys_key(VK_RETURN);
            return;
        }
}

// Each control a row: its name and its two inputs; ENTER (a click) and the
// next key or button pressed changes the one chosen
void Frontend::draw_keys(bool over_game) {
    auto U = [&](float v) { return int(v * u_ + 0.5f); };
    int w = w_, h = h_;
    fill(0, 0, w, h, 0x000000, over_game ? 0.72f : 0.35f);
    bool wide_screen = w / u_ >= 1800;
    int margin = U(wide_screen ? 70.0f : 50.0f);
    const uint32_t col = keys_player_ ? P2_COLOUR : P1_COLOUR;
    text(display(), U(72), keys_player_ ? L"PLAYER 2 KEYS" : L"PLAYER 1 KEYS", margin + U(10), U(36), 0,
         {GOLD_TOP, GOLD_BOTTOM, EDGE, U(4), 1, U(4)});

    int list0 = margin, list1 = std::min(w - margin, list0 + U(1100));
    int y = U(150);
    const std::wstring about = std::wstring(L"Two for each control, besides ") + (keys_player_ ? L"6 and 2" : L"5 and 1") +
                               L" (coin and START), the mouse and the gamepads.  A key, a joystick's button (a light gun "
                               L"in gamepad mode) or a light gun's right, middle, 4 or 5 button (a right or middle one then reloads that gun no more). "
                               L"MENU opens the pause menu and closes it, as ESC does: a gun's side button, for instance.";
    for (const std::wstring& line : wrap(BODY, U(23), about, list1 - list0 - U(20))) {
        text(BODY, U(23), line, margin + U(10), y, 0, {0xD8D1BD, 0xD8D1BD});
        y += U(32);
    }

    // The controls
    int label_w = U(300), gap = U(16);
    int cell_w = std::max(U(120), (list1 - list0 - label_w - gap * 2) / 2);
    int top = std::max(y + U(24), U(250));
    int row_h = std::clamp((h - U(220) - top) / KEY_ROWS, U(40), U(64));
    keys_cells_.clear();
    for (int a = 0; a < KEY_ROWS; a++) {
        int ry = top + a * row_h, rb = ry + row_h - U(6);
        bool row_on = a == keys_row_;
        fill(list0, ry, list1, rb, PANEL, 0.6f);
        if (row_on) hgrad(list0, ry, list1, rb, col, 0.2f, 0.03f);
        fill(list0, ry, list0 + std::max(3, U(5)), rb, col, row_on ? 1.0f : 0.4f);
        int px = std::min(U(28), (rb - ry) * 3 / 5);
        text(ITEM, px, ACTION_LABEL[a], list0 + U(26), ry + (rb - ry - px) / 2 - U(2), 0,
             row_on ? Style{WHITE_TOP, WHITE_BOTTOM, INK, U(2)} : Style{PALE_TOP, PALE_BOTTOM, INK, U(2), 0.9f});
        for (int c = 0; c < 2; c++) {
            int x0 = list0 + label_w + c * (cell_w + gap), x1 = x0 + cell_w;
            int y0 = ry + U(6), y1 = rb - U(6);
            bool on = row_on && c == keys_col_, listen = on && keys_listen_;
            fill(x0, y0, x1, y1, 0x000000, 0.45f);
            frame(x0, y0, x1, y1, std::max(1, on ? U(2.5f) : U(1.5f)), on ? (listen ? AMBER : col) : 0x5A574E, on ? 1.0f : 0.8f);
            const int code = key_at(keys_player_, a, c);
            std::wstring v = listen ? std::wstring(L"PRESS A KEY OR BUTTON") : code ? upper(wide(nico::input_label(code))) : L"NONE";
            int vpx = std::min(U(22), (y1 - y0) * 3 / 5);
            if (measure(ITEM, vpx, v) > cell_w - U(24)) {   // a long device name: as much as fits
                while (v.size() > 1 && measure(ITEM, vpx, v + L"...") > cell_w - U(24)) v.pop_back();
                v += L"...";
            }
            text(ITEM, vpx, v, (x0 + x1) / 2, (y0 + y1 - vpx) / 2 - U(2), 1,
                 listen ? Style{AMBER, AMBER} : code ? Style{WHITE_TOP, WHITE_BOTTOM, INK, U(2)} : Style{DIM, DIM});
            keys_cells_.push_back({x0, y0, x1, y1});
        }
    }

    // What just happened: a key that is always something else, a gun's trigger, an input moved
    int ny = top + KEY_ROWS * row_h + U(14);
    if (!keys_note_.empty())
        for (const std::wstring& line : wrap(BODY, U(22), keys_note_, list1 - list0 - U(20))) {
            text(BODY, U(22), line, list0 + U(10), ny, 0, {0xE8C890, 0xE8C890});
            ny += U(32);
        }

    // Key help
    vgrad(0, h - U(120), w, h, 0x000000, 0.0f, 0.85f);
    int x = U(80), py = h - U(64);
    if (keys_listen_) {
        back_rect_ = prompt(x, py, nullptr, L"ESC", L"CANCEL");
    } else {
        prompt(x, py, L"A", L"ENTER", L"CHANGE");
        prompt(x, py, nullptr, L"DEL", L"NONE");
        prompt(x, py, L"Y", L"R", L"NONE AT ALL");
        prompt(x, py, L"LB", L"Q / E", keys_player_ ? L"PLAYER 1" : L"PLAYER 2");
        back_rect_ = prompt(x, py, L"B", L"ESC", L"BACK");
    }
}
