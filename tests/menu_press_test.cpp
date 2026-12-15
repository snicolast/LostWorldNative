// src/runtime/menu_press.h: MENU (PLAYER 1 / 2 KEYS, issue 309) does one
// thing a press, with the inputs it shares with the menus (a right button,
// a held key, a gamepad's button), and nothing changes with MENU empty.
// A small model of app.cpp's order in a frame: the window's messages first
// (WM_KEYDOWN, WM_RBUTTONDOWN), then the pads, then the poll's MENU press
#include <cstdio>

#include "menu_press.h"
#include "settings.h"

using menu_press::Does;
using menu_press::Where;

static int failures = 0;

static void check(const char* what, bool ok) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) failures++;
}

// The places a press moves the player between, and the actions it took
struct Model {
    Where where = Where::Game;
    int actions = 0;
    void act(Does d) {
        if (d == Does::Nothing) return;
        actions++;
        if (d == Does::OpenPause) where = Where::Pause;
        else if (d == Does::ClosePause) where = Where::Game;
        else if (d == Does::Back) where = where == Where::Pause ? Where::Game : Where::Pause;   // (a page under the pause menu: back to it)
        else if (d == Does::ResultsToMenu) where = Where::Page;
        // Does::Key: a key's own job (Enter on RESUME: closes the pause menu)
        else if (d == Does::Key && where == Where::Pause) where = Where::Game;
    }
};

// One press of the right button in the menus: the window's right click,
// then the poll's MENU press when the right button is MENU (and held)
static Model right_press(Where from, bool right_is_menu) {
    Model m;
    m.where = from;
    m.act(menu_press::right_click(m.where, right_is_menu));
    if (right_is_menu) m.act(menu_press::press(m.where));
    return m;
}

// One key held for `repeats` of Windows' repeats: in the game its first
// down is MENU's (Esc's way), in the menus key_in_menus decides
static Model key_held(Where from, bool menu_key, int repeats) {
    Model m;
    m.where = from;
    for (int i = 0; i <= repeats; i++) {
        const bool repeat = i > 0;
        if (m.where == Where::Game) {
            if (menu_key && !repeat) m.act(menu_press::press(m.where));   // (else the game's own key)
        } else m.act(menu_press::key_in_menus(m.where, menu_key, repeat));
    }
    return m;
}

// One press of a gamepad's button that the pads take (BACK, START, or the
// pause in the game) and that is, or is not, also a joystick's MENU button
static Model pad_press(Where from, bool also_menu) {
    Model m;
    m.where = from;
    const bool pads_acted = true;
    m.act(from == Where::Game ? Does::OpenPause : Does::Back);   // (the pads' own: pause, or BACK / START = Esc)
    if (also_menu && menu_press::keep_poll_press(pads_acted)) m.act(menu_press::press(m.where));
    return m;
}

int main() {
    // What a MENU press does where
    check("MENU in the game: opens the pause menu", menu_press::press(Where::Game) == Does::OpenPause);
    check("MENU on the results: as Esc there", menu_press::press(Where::Results) == Does::ResultsToMenu);
    check("MENU on the pause menu: closes it", menu_press::press(Where::Pause) == Does::ClosePause);
    check("MENU on another page: nothing", menu_press::press(Where::Page) == Does::Nothing);
    check("MENU in GUN TEST: nothing", menu_press::press(Where::GunTest) == Does::Nothing);
    check("MENU while a row listens: nothing (the row's)", menu_press::press(Where::Listening) == Does::Nothing);

    // Which inputs are a right button
    const int any_right[2] = {nico::KEY_MOUSE_RIGHT, 0};
    const int gun_right[2] = {0, nico::mouse_input("GUN4IR Pro Micro P1", nico::KEY_MOUSE_RIGHT)};
    const int gun_middle[2] = {nico::mouse_input("GUN4IR Pro Micro P1", nico::KEY_MOUSE_MIDDLE), nico::KEY_MOUSE_4};
    const int joystick[2] = {nico::joy_input("GUN4IR Pro Micro", 2), 'M'};
    const int empty[2] = {0, 0};
    check("any mouse's right button: a right button", menu_press::right_is_menu(any_right, 2));
    check("one gun's right button: a right button", gun_right[1] > 0 && menu_press::right_is_menu(gun_right, 2));
    check("a gun's middle, any mouse's 4: not", gun_middle[0] > 0 && !menu_press::right_is_menu(gun_middle, 2));
    check("a joystick's button 2, a key: not", joystick[0] > 0 && !menu_press::right_is_menu(joystick, 2));
    check("MENU empty: no right button", !menu_press::right_is_menu(empty, 2));

    // 1. The right button as MENU, on the pause menu: closed once, not closed
    //    (BACK) and opened again (MENU)
    {
        const Model m = right_press(Where::Pause, true);
        check("right button as MENU on the pause menu: one action", m.actions == 1);
        check("...and the game goes on", m.where == Where::Game);
        const Model page = right_press(Where::Page, true);
        check("right button as MENU on another page: no BACK and MENU (nothing)", page.actions == 0 && page.where == Where::Page);
        check("right click in GUN TEST: nothing", menu_press::right_click(Where::GunTest, true) == Does::Nothing &&
                                                  menu_press::right_click(Where::GunTest, false) == Does::Nothing);
    }

    // 2. A held key that is MENU (Enter): opens the pause menu, its repeats
    //    are not RESUME there
    {
        const Model m = key_held(Where::Game, true, 10);
        check("held Enter as MENU: one action", m.actions == 1);
        check("...and the pause menu stays open", m.where == Where::Pause);
        check("a MENU key repeating on another page: nothing", menu_press::key_in_menus(Where::Page, true, true) == Does::Nothing);
        check("a MENU key's first down on another page: the key's job",
              menu_press::key_in_menus(Where::Page, true, false) == Does::Key);
        check("a MENU key's first down on the pause menu: closes it",
              menu_press::key_in_menus(Where::Pause, true, false) == Does::ClosePause);
        const Model twice = key_held(Where::Game, true, 0);
        Model again = twice;
        again.act(menu_press::key_in_menus(again.where, true, false));   // (let go and pressed again)
        check("MENU key pressed again: closes the pause menu", again.actions == 2 && again.where == Where::Game);
    }

    // 3. A gamepad's BACK / START that is also a joystick's MENU button: one action
    {
        const Model in_game = pad_press(Where::Game, true);
        check("pad START as MENU in the game: paused once", in_game.actions == 1 && in_game.where == Where::Pause);
        const Model paused = pad_press(Where::Pause, true);
        check("pad BACK as MENU on the pause menu: closed once", paused.actions == 1 && paused.where == Where::Game);
        check("a MENU press with no pad button in its poll: kept", menu_press::keep_poll_press(false));
    }

    // MENU empty: the controls as they were
    {
        const Model pause = right_press(Where::Pause, false);
        check("MENU empty, right click on the pause menu: BACK (closes it)", pause.actions == 1 && pause.where == Where::Game);
        check("MENU empty, right click on a page: BACK", menu_press::right_click(Where::Page, false) == Does::Back);
        check("MENU empty, right click while a row listens: nothing", menu_press::right_click(Where::Listening, false) == Does::Nothing);
        check("MENU empty, Enter held in the menus: each repeat is the key's",
              key_held(Where::Page, false, 5).actions == 6);
        check("MENU empty, Enter on the pause menu: the key's (RESUME)",
              menu_press::key_in_menus(Where::Pause, false, false) == Does::Key);
        check("MENU empty, a row listening: the key pressed is the row's, its repeats not",
              menu_press::key_in_menus(Where::Listening, false, false) == Does::Key &&
              menu_press::key_in_menus(Where::Listening, false, true) == Does::Nothing);
        const Model pad = pad_press(Where::Game, false);
        check("MENU empty, pad START in the game: paused", pad.actions == 1 && pad.where == Where::Pause);
    }

    if (failures) printf("%d FAILED\n", failures);
    else printf("all passed\n");
    return failures ? 1 : 0;
}
