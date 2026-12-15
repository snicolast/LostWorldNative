#include "menu_press.h"

#include "settings.h"

namespace menu_press {

Does press(Where where) {
    switch (where) {
    case Where::Game: return Does::OpenPause;
    case Where::Results: return Does::ResultsToMenu;
    case Where::Pause: return Does::ClosePause;
    default: return Does::Nothing;
    }
}

Does key_in_menus(Where where, bool menu_key, bool repeat) {
    if (where == Where::Listening) return repeat ? Does::Nothing : Does::Key;   // (the row hears the key pressed, not the one held)
    if (menu_key && repeat) return Does::Nothing;                               // (MENU's own press did its job)
    if (menu_key && where == Where::Pause) return press(where);
    return Does::Key;
}

Does right_click(Where where, bool right_is_menu) {
    if (where == Where::GunTest || where == Where::Listening) return Does::Nothing;
    if (right_is_menu) return Does::Nothing;   // (MENU's: the poll's press)
    return Does::Back;
}

bool keep_poll_press(bool pads_acted) {
    return !pads_acted;
}

bool right_is_menu(const int* inputs, int count) {
    for (int i = 0; i < count; i++) {
        const int in = inputs[i];
        if (in == nico::KEY_MOUSE_RIGHT) return true;
        if (nico::is_mouse_input(in) && nico::input_button(in) == nico::KEY_MOUSE_RIGHT) return true;
    }
    return false;
}

}  // namespace menu_press
