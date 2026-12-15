// MENU (PLAYER 1 / 2 KEYS, issue 309: a light gun's side button): what one
// press of it does, and what the inputs it shares with the menus do then.
// One action for each press (app.cpp asks these; tests/menu_press_test.cpp):
//   - a key that is MENU: its first down is MENU's; its repeats do nothing
//     while the menus show (a held Enter is not RESUME after it paused)
//   - a right button that is MENU (any mouse's or one mouse's): MENU's
//     alone, not BACK in the menus as well (the window's right click)
//   - a gamepad's button that is also a joystick's MENU button: when the
//     pads paused or pressed a menu's button in the same poll, the press was
//     theirs and MENU's of that poll is dropped
// MENU with nothing in it: every key, right click and pad as before.
#pragma once

namespace menu_press {

// Where the press finds the player
enum class Where {
    Game,        // playing (the frontend hidden)
    Results,     // the survival mode's results (the frontend hidden)
    Pause,       // the pause menu
    Page,        // any other page of the menus
    GunTest,     // GUNS > GUN TEST (the right button is a gun's reload there)
    Listening    // a key's row listening (PLAYER 1 / 2 KEYS): every input is that row's
};

enum class Does {
    Nothing,
    OpenPause,      // as Esc in the game
    ClosePause,     // as Esc on the pause menu
    ResultsToMenu,  // as Esc on the survival mode's results
    Back,           // the menus' BACK (Esc)
    Key             // the key's own job (menu_key)
};

// A MENU press: a mouse's or a joystick's button (the poll), or a key's
// first down. As Esc in the game and on the pause menu; nothing on the other
// pages (Esc goes back a page there: the gun's pointer clicks BACK)
Does press(Where where);

// A key going down while the menus show (WM_KEYDOWN). `menu_key`: the key
// is MENU's; `repeat`: Windows repeating it while held
Does key_in_menus(Where where, bool menu_key, bool repeat);

// The window's right click while the menus show. `right_is_menu`: a right
// button (any mouse's, or one mouse's) is in a MENU row
Does right_click(Where where, bool right_is_menu);

// The poll's MENU press, after the pads' menu buttons and pause of the same
// poll. `pads_acted`: the pads paused, or pressed a menu's button (not a
// direction) then
bool keep_poll_press(bool pads_acted);

// Whether one of these inputs (the MENU rows, as controls.ini has them:
// frame/settings.h's codes) is a mouse's right button
bool right_is_menu(const int* inputs, int count);

}  // namespace menu_press
