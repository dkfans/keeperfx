/******************************************************************************/
// Bullfrog Engine Emulation Library - for use to remake classic games like
// Syndicate Wars, Magic Carpet or Dungeon Keeper.
/******************************************************************************/
/** @file bflib_inputctrl.c
 *     Input devices control and polling.
 * @par Purpose:
 *     Routines for accepting and processing of events from mouse,
 *     keyboard and joypad.
 * @par Comment:
 *     None.
 * @author   Tomasz Lis
 * @date     16 Mar 2009 - 12 Oct 2010
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#include "pre_inc.h"
#include <math.h>
#include <map>
#include "bflib_inputctrl.h"
#include "bflib_basics.h"
#include "bflib_keybrd.h"
#include "bflib_mouse.h"
#include "bflib_joyst.h"
#include "bflib_video.h"
#include "kfx/platform/WindowSystemSDL.h"
#include "bflib_planar.h"
#include "bflib_sndlib.h"
#include "bflib_mshandler.hpp"
#include "frontmenu_ingame_tabs.h"
#include "config_keeperfx.h"
#include "config_settings.h"
#include "front_input.h"
#include "game_legacy.h"
#include "keeperfx.hpp"
#include <SDL3/SDL.h>
#include "kfx/renderer/RendererManager.h" // RendererPhysicalWidth
#include "kfx/input/TouchMouse.h"
#include "kfx/input/CameraGesture.h"
#if KFX_TRACKPAD_GESTURES
#include "kfx/platform/PlatformMacOSGestures.h"
#endif
#include "kjm_input.h" // GetMouseX
#include "gui_touch_buttons.h"
#include "gui_frontmenu.h"
#include "frontend.h" // status_panel_width
#include "player_data.h"
#include "post_inc.h"

using namespace std;

#ifdef __cplusplus
extern "C" {
#endif
/******************************************************************************/
volatile int lbUserQuit = 0;

unsigned char last_used_input_device = 0;
#if KFX_TOUCH_MOUSE_BUTTONS
TbBool mouse_edge_panning_allowed = false;
#else
TbBool mouse_edge_panning_allowed = true;
#endif

static TbBool isMouseActive = true;
static TbBool isMouseActivated = false;
static TbBool firstTimeMouseInit = true;

static char lbTextInputBuffer[256];
static int lbTextInputLength = 0;

std::map<int, TbKeyCode> keymap_sdl_to_bf;

//defined here instead of bflib_joyst.h to avoid making header depend on SDL
void JEvent(const SDL_Event *ev);
/******************************************************************************/

/**
 * Converts an SDL mouse button event type and the corresponding mouse button to a Win32 API message.
 * @param eventType SDL event type.
 * @param button SDL button definition.
 * @return
 */
static unsigned int mouse_button_actions_mapping(int eventType, const SDL_MouseButtonEvent * button)
{
    if (eventType == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        switch (button->button)  {
        case SDL_BUTTON_LEFT: return MActn_LBUTTONDOWN;
        case SDL_BUTTON_MIDDLE: return MActn_MBUTTONDOWN;
        case SDL_BUTTON_RIGHT: return MActn_RBUTTONDOWN;
        }
    }
    else if (eventType == SDL_EVENT_MOUSE_BUTTON_UP) {
        switch (button->button) {
        case SDL_BUTTON_LEFT: return MActn_LBUTTONUP;
        case SDL_BUTTON_MIDDLE: return MActn_MBUTTONUP;
        case SDL_BUTTON_RIGHT: return MActn_RBUTTONUP;
        }
    }
    WARNMSG("Unidentified event, type %d button %d",(int)eventType,(int)button->button);
    return MActn_NONE;
}

void init_inputcontrol(void)
{
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_A, KC_A));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_B, KC_B));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_C, KC_C));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_D, KC_D));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_E, KC_E));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_F, KC_F));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_G, KC_G));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_H, KC_H));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_I, KC_I));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_J, KC_J));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_K, KC_K));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_L, KC_L));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_M, KC_M));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_N, KC_N));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_O, KC_O));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_P, KC_P));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_Q, KC_Q));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_R, KC_R));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_S, KC_S));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_T, KC_T));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_U, KC_U));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_V, KC_V));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_W, KC_W));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_X, KC_X));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_Y, KC_Y));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_Z, KC_Z));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_F1, KC_F1));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_F2, KC_F2));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_F3, KC_F3));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_F4, KC_F4));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_F5, KC_F5));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_F6, KC_F6));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_F7, KC_F7));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_F8, KC_F8));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_F9, KC_F9));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_F10, KC_F10));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_F11, KC_F11));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_F12, KC_F12));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_F13, KC_F13));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_F14, KC_F14));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_F15, KC_F15));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_BACKSPACE, KC_BACK));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_TAB, KC_TAB));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_CLEAR, KC_UNASSIGNED));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_RETURN, KC_RETURN));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_PAUSE, KC_PAUSE));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_ESCAPE, KC_ESCAPE));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_SPACE, KC_SPACE));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_EXCLAIM, KC_UNASSIGNED));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_DBLAPOSTROPHE, KC_UNASSIGNED));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_HASH, KC_UNASSIGNED));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_DOLLAR, KC_UNASSIGNED));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_AMPERSAND, KC_UNASSIGNED));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_APOSTROPHE, KC_APOSTROPHE));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_LEFTPAREN, KC_UNASSIGNED));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_RIGHTPAREN, KC_UNASSIGNED));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_ASTERISK, KC_UNASSIGNED));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_PLUS, KC_ADD));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_COMMA, KC_COMMA));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_MINUS, KC_MINUS));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_PERIOD, KC_PERIOD));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_SLASH, KC_SLASH));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_0, KC_0));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_1, KC_1));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_2, KC_2));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_3, KC_3));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_4, KC_4));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_5, KC_5));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_6, KC_6));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_7, KC_7));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_8, KC_8));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_9, KC_9));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_COLON, KC_COLON));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_SEMICOLON, KC_SEMICOLON));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_LESS, KC_UNASSIGNED));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_EQUALS, KC_EQUALS));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_GREATER, KC_UNASSIGNED));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_QUESTION, KC_UNASSIGNED));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_AT, KC_AT));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_LEFTBRACKET, KC_LBRACKET));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_BACKSLASH, KC_BACKSLASH));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_RIGHTBRACKET, KC_RBRACKET));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_CARET, KC_UNASSIGNED));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_UNDERSCORE, KC_UNDERLINE));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_GRAVE, KC_GRAVE));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(178, KC_GRAVE));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_DELETE, KC_DELETE));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_KP_0, KC_NUMPAD0));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_KP_1, KC_NUMPAD1));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_KP_2, KC_NUMPAD2));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_KP_3, KC_NUMPAD3));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_KP_4, KC_NUMPAD4));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_KP_5, KC_NUMPAD5));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_KP_6, KC_NUMPAD6));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_KP_7, KC_NUMPAD7));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_KP_8, KC_NUMPAD8));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_KP_9, KC_NUMPAD9));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_KP_PERIOD, KC_DECIMAL));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_KP_DIVIDE, KC_DIVIDE));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_KP_MULTIPLY, KC_MULTIPLY));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_KP_MINUS, KC_SUBTRACT));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_KP_PLUS, KC_ADD));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_KP_ENTER, KC_NUMPADENTER));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_KP_EQUALS, KC_NUMPADEQUALS));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_UP, KC_UP));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_DOWN, KC_DOWN));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_RIGHT, KC_RIGHT));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_LEFT, KC_LEFT));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_INSERT, KC_INSERT));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_HOME, KC_HOME));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_END, KC_END));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_PAGEUP, KC_PGUP));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_PAGEDOWN, KC_PGDOWN));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_NUMLOCKCLEAR, KC_NUMLOCK));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_CAPSLOCK, KC_CAPITAL));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_SCROLLLOCK, KC_SCROLL));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_RSHIFT, KC_RSHIFT));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_LSHIFT, KC_LSHIFT));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_RCTRL, KC_RCONTROL));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_LCTRL, KC_LCONTROL));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_RALT, KC_RALT));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_LALT, KC_LALT));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_LGUI, KC_LWIN));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_RGUI, KC_RWIN));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_MODE, KC_UNASSIGNED));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_HELP, KC_UNASSIGNED));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_PRINTSCREEN, KC_UNASSIGNED));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_SYSREQ, KC_SYSRQ));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_MENU, KC_APPS));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_POWER, KC_POWER));
    keymap_sdl_to_bf.insert(pair<int, TbKeyCode>(SDLK_UNDO, KC_UNASSIGNED));

    init_controller_input();
    LbStopTextInput();
}

static unsigned int keyboard_keys_mapping(const SDL_KeyboardEvent * key)
{
    /*
    key->keysym.scancode;         < hardware specific scancode
    key->key;         < SDL virtual keysym
    key->keysym.unicode;         < translated character
    */
    int keycode = key->key;
    std::map<int, TbKeyCode>::iterator iter;

    iter = keymap_sdl_to_bf.find(keycode);
    if (iter != keymap_sdl_to_bf.end())
    {
        return iter->second;
    }

    return KC_UNASSIGNED;
}

static TbKeyMods keyboard_mods_mapping(const SDL_KeyboardEvent * key)
{
    TbKeyMods keymod = KMod_NONE;
    switch (key->key)
    {
    // Pressing only a modifier will not treat the key as modifier.
    // If that happens, don't care, so that keyboard control won't try to fix anything.
    case SDLK_RSHIFT:
    case SDLK_LSHIFT:
    case SDLK_RCTRL:
    case SDLK_LCTRL:
    case SDLK_RALT:
    case SDLK_LALT:
    case SDLK_LGUI:
    case SDLK_RGUI:
        keymod = KMod_DONTCARE;
        break;
    // If pressed any other key, mind the modifiers, to allow keyboard control fixes.
    default:
        if ((key->mod & SDL_KMOD_CTRL) != 0)
            keymod |= KMod_CONTROL;
        if ((key->mod & SDL_KMOD_SHIFT) != 0)
            keymod |= KMod_SHIFT;
        if ((key->mod & SDL_KMOD_ALT) != 0)
            keymod |= KMod_ALT;
        break;
    }
    return keymod;
}

TbBool LbIsFrozenOrPaused(void)
{
    return ((freeze_game_on_focus_lost() && !LbIsActive()) || ((game.operation_flags & GOF_Paused) != 0));
}

#if KFX_TOUCH_MOUSE_BUTTONS
/* Touch-only platforms: the cursor and the mouse buttons come from the finger
 * events through kfx::TouchMouse (two fingers: right button or camera).
 * SDL's own touch-to-mouse emulation is ignored: it only knows the left
 * button, and its first motion of a touch carries no relative movement, so
 * the game cursor would not jump to the finger. */
static kfx::TouchMouse touchMouse;
static float touchPrimaryX = 0.0f;
static float touchPrimaryY = 0.0f;
/* A tap presses and releases a button within one event. With a mouse at
 * least one frame passes in between, and some code relies on that (e.g.
 * leaving a possessed creature: a click in the same frame as the release
 * clears the release). So a release that follows a press before the game
 * has read the press waits until it has (update_mouse() clears the latch). */
static bool touchLeftUpPending = false;
static bool touchRightUpPending = false;

/* A finger on an on-screen key button holds its key instead of a mouse button. */
static bool touchKeyHeld = false;
static SDL_FingerID touchKeyFinger = 0;
static TbKeyCode touchKey = KC_UNASSIGNED;
static TbKeyMods touchKeyMods = KMod_NONE;
static Uint64 touchKeyDownTime = 0;

/* Key releases of buttons that were let go. Like a tap, a quick press lasts
 * until the game has read it (it clears lbKeyOn[]) or, for keys that are
 * only polled, at least TouchKeyMinHoldMs; screens that do not read input
 * every poll (e.g. while the frontend draws) still see the press. */
#define TOUCH_KEY_UPS_MAX 4
static const Uint64 TouchKeyMinHoldMs = 100;
struct TouchKeyUp {
    TbKeyCode key;
    Uint64 down_time;
};
static struct TouchKeyUp touchKeyUps[TOUCH_KEY_UPS_MAX];
static int touchKeyUpCount = 0;

static void touch_key_up_queue(TbKeyCode key, Uint64 down_time)
{
    if (touchKeyUpCount >= TOUCH_KEY_UPS_MAX)
    {
        // Full: release the oldest now.
        keyboardControl(KActn_KEYUP, touchKeyUps[0].key, KMod_NONE, 0);
        memmove(&touchKeyUps[0], &touchKeyUps[1], sizeof(touchKeyUps[0]) * (TOUCH_KEY_UPS_MAX - 1));
        touchKeyUpCount--;
    }
    touchKeyUps[touchKeyUpCount].key = key;
    touchKeyUps[touchKeyUpCount].down_time = down_time;
    touchKeyUpCount++;
}

/** A new press of a key that still waits for its release keeps it down. */
static void touch_key_up_forget(TbKeyCode key)
{
    int n = 0;
    for (int i = 0; i < touchKeyUpCount; i++)
    {
        if (touchKeyUps[i].key != key)
            touchKeyUps[n++] = touchKeyUps[i];
    }
    touchKeyUpCount = n;
}

/** Set when a pending left release belongs to a tap whose cursor the game may have moved. */
static bool touchLeftUpAtFinger = false;
static void touch_move_cursor(float wx, float wy);

static void touch_release_pending_buttons(void)
{
    struct TbPoint delta = {0, 0};
    const Uint64 now = SDL_GetTicks();
    int n = 0;
    for (int i = 0; i < touchKeyUpCount; i++)
    {
        const struct TouchKeyUp *up = &touchKeyUps[i];
        if ((lbKeyOn[up->key] == 0) || (now - up->down_time >= TouchKeyMinHoldMs))
            keyboardControl(KActn_KEYUP, up->key, KMod_NONE, 0);
        else
            touchKeyUps[n++] = *up;
    }
    touchKeyUpCount = n;
    if (touchLeftUpPending && !lbDisplay.LeftButton)
    {
        touchLeftUpPending = false;
        // Menu buttons act on release over them. While possessing, the game
        // has moved the cursor back to the middle since the press.
        if (touchLeftUpAtFinger)
            touch_move_cursor(touchPrimaryX, touchPrimaryY);
        mouseControl(MActn_LBUTTONUP, &delta);
    }
    if (touchRightUpPending && !lbDisplay.RightButton)
    {
        touchRightUpPending = false;
        mouseControl(MActn_RBUTTONUP, &delta);
    }
}

/** Moves the game cursor to a window position (absolute, unlike mouse motion). */
static void touch_move_cursor(float wx, float wy)
{
    int game_x = 0, game_y = 0;
    GetSDLWindowSystem()->WindowToGame(wx, wy, &game_x, &game_y);
    struct TbPoint delta;
    delta.x = game_x + lbDisplay.MouseWindowX - lbDisplay.MMouseX;
    delta.y = game_y + lbDisplay.MouseWindowY - lbDisplay.MMouseY;
    if ((delta.x != 0) || (delta.y != 0))
        mouseControl(MActn_MOUSEMOVE, &delta);
}

static bool touch_possession_controls_active(void);

static void touch_apply_actions(const kfx::TouchMouseActions &actions)
{
    struct TbPoint delta = {0, 0};
    // While possessing, the right button leaves the creature: a two-finger
    // touch must not do that by accident, only the Exit button does.
    const bool no_right = touch_possession_controls_active();
    for (int i = 0; i < actions.count; i++)
    {
        // (A release of a press made before possessing still goes through.)
        if (no_right && (actions.items[i] == kfx::TouchMouseAction::RightDown ||
                         (actions.items[i] == kfx::TouchMouseAction::RightUp && !lbDisplay.MRightButton)))
            continue;
        switch (actions.items[i])
        {
        case kfx::TouchMouseAction::LeftDown:
            // A tap presses the button when the finger lifts. While possessing,
            // the game recenters the cursor every frame, so put it back under
            // the finger first (e.g. on a creature ability in the panel).
            if (no_right)
                touch_move_cursor(touchPrimaryX, touchPrimaryY);
            touchLeftUpPending = false;
            mouseControl(MActn_LBUTTONDOWN, &delta);
            break;
        case kfx::TouchMouseAction::LeftUp:
            if (lbDisplay.LeftButton)
            {
                touchLeftUpPending = true; // the press has not been read yet
                touchLeftUpAtFinger = no_right;
            } else
            {
                if (no_right)
                    touch_move_cursor(touchPrimaryX, touchPrimaryY);
                mouseControl(MActn_LBUTTONUP, &delta);
            }
            break;
        case kfx::TouchMouseAction::RightDown:
            touchRightUpPending = false;
            mouseControl(MActn_RBUTTONDOWN, &delta);
            break;
        case kfx::TouchMouseAction::RightUp:
            if (lbDisplay.RightButton)
                touchRightUpPending = true;
            else
                mouseControl(MActn_RBUTTONUP, &delta);
            break;
        case kfx::TouchMouseAction::ReleaseMotion:
            touch_move_cursor(touchPrimaryX, touchPrimaryY);
            break;
        }
    }
    // Finger gestures on the dungeon view: pan, pinch and twist move the camera.
    const kfx::TouchCameraDelta &cam = actions.camera;
    if (cam.active && camera_gestures_allowed())
    {
        WindowSystemSDL *ws = GetSDLWindowSystem();
        float scale_x = 1.0f, scale_y = 1.0f;
        ws->GetCursorScale(&scale_x, &scale_y);
        int center_x = 0, center_y = 0;
        ws->WindowToGame(cam.center_x, cam.center_y, &center_x, &center_y);
        // Zoom and rotation pivot on the map point under the cursor (the
        // zoom packet and screen_to_map() use the renderer's cursor hit), so
        // the cursor goes to the middle between the fingers.
        if ((cam.scale != 1.0f) || (cam.rotate != 0.0f))
            touch_move_cursor(cam.center_x, cam.center_y);
        camera_gesture_add_pan(cam.pan_x * scale_x, cam.pan_y * scale_y);
        if (cam.scale != 1.0f)
            camera_gesture_add_zoom(cam.scale, center_x, center_y);
        if (cam.rotate != 0.0f)
            camera_gesture_add_rotate(cam.rotate, center_x, center_y);
    }
}

/* Possessing a creature: a first-person game. On the right half of the
 * screen a finger is a joystick (the movement keys), on the left half it
 * looks around (like moving the mouse) and a tap attacks (left click);
 * holding it still keeps attacking. Touches on menus (the creature panel)
 * work as everywhere else. */
struct TouchPossessionFinger {
    bool active = false;
    SDL_FingerID id = 0;
    float start_x = 0.0f, start_y = 0.0f;
    float x = 0.0f, y = 0.0f;
};
static TouchPossessionFinger touchStick;  // movement joystick
static TouchPossessionFinger touchLook;   // look around and attack
static float touchStickRadius = 1.0f;
static bool touchMoveKeyDown[4] = {false, false, false, false}; // Gkey_MoveUp, Down, Left, Right
static uint64_t touchLookDownMs = 0;
static bool touchLookMoved = false;
static bool touchLookFiring = false;
static float touchLookFracX = 0.0f, touchLookFracY = 0.0f;
/** Joystick size, as a part of the window height. */
static constexpr float TouchStickRadiusPart = 0.09f;
/** Joystick dead zone, as a part of its radius. */
static constexpr float TouchStickDeadZone = 0.35f;
/** A look finger moved less than this (points) is a tap. */
static constexpr float TouchLookTapMove = 12.0f;
/** A look finger held still this long keeps attacking. */
static constexpr uint64_t TouchLookHoldMs = 300;

static void touch_set_move_key(int dir, bool down)
{
    if (touchMoveKeyDown[dir] == down)
        return;
    touchMoveKeyDown[dir] = down;
    TbKeyCode code = settings.kbkeys[Gkey_MoveUp + dir].code;
    keyboardControl(down ? KActn_KEYDOWN : KActn_KEYUP, code, KMod_DONTCARE, 0);
}

/** Window position to screen pixels (as used for drawing). */
static void touch_window_to_screen(float wx, float wy, long *sx, long *sy)
{
    int game_x = 0, game_y = 0;
    GetSDLWindowSystem()->WindowToGame(wx, wy, &game_x, &game_y);
    *sx = (game_x + lbDisplay.MouseWindowX) * pixel_size;
    *sy = (game_y + lbDisplay.MouseWindowY) * pixel_size;
}

/** Tells the drawing code where a stick and its finger are. */
static void touch_update_stick_view(struct TouchJoystickView *view, const TouchPossessionFinger &f)
{
    float dx = f.x - f.start_x;
    float dy = f.y - f.start_y;
    const float len = sqrtf(dx * dx + dy * dy);
    if (len > touchStickRadius)
    {
        dx *= touchStickRadius / len;
        dy *= touchStickRadius / len;
    }
    touch_window_to_screen(f.start_x, f.start_y, &view->base_x, &view->base_y);
    touch_window_to_screen(f.start_x + dx, f.start_y + dy, &view->knob_x, &view->knob_y);
    float scale_x = 1.0f, scale_y = 1.0f;
    GetSDLWindowSystem()->GetCursorScale(&scale_x, &scale_y);
    view->radius = (long)(touchStickRadius * scale_x * pixel_size);
    view->active = true;
}

static void touch_update_stick(void)
{
    float dx = touchStick.x - touchStick.start_x;
    float dy = touchStick.y - touchStick.start_y;
    const float len = sqrtf(dx * dx + dy * dy);
    if (len > touchStickRadius)
    {
        dx *= touchStickRadius / len;
        dy *= touchStickRadius / len;
    }
    const float dead = touchStickRadius * TouchStickDeadZone;
    touch_set_move_key(0, dy < -dead);
    touch_set_move_key(1, dy > dead);
    touch_set_move_key(2, dx < -dead);
    touch_set_move_key(3, dx > dead);
    touch_update_stick_view(&touch_joystick_view, touchStick);
}

static void touch_release_stick(void)
{
    touchStick.active = false;
    for (int dir = 0; dir < 4; dir++)
        touch_set_move_key(dir, false);
    touch_joystick_view.active = false;
}

static void touch_release_look(void)
{
    if (touchLook.active && touchLookFiring)
    {
        struct TbPoint delta = {0, 0};
        if (lbDisplay.LeftButton)
        {
            touchLeftUpPending = true;
            touchLeftUpAtFinger = false;
        } else
            mouseControl(MActn_LBUTTONUP, &delta);
    }
    touchLook.active = false;
    touchLookFiring = false;
    touch_look_view.active = false;
}

/** Looks around: moves the cursor like a mouse (the game recenters it each frame). */
static void touch_look_move(float dx, float dy)
{
    float scale_x = 1.0f, scale_y = 1.0f;
    GetSDLWindowSystem()->GetCursorScale(&scale_x, &scale_y);
    touchLookFracX += dx * scale_x;
    touchLookFracY += dy * scale_y;
    struct TbPoint delta;
    delta.x = (int)touchLookFracX;
    delta.y = (int)touchLookFracY;
    touchLookFracX -= delta.x;
    touchLookFracY -= delta.y;
    if ((delta.x != 0) || (delta.y != 0))
        mouseControl(MActn_MOUSEMOVE, &delta);
}

/** Called each poll: a still look finger starts attacking; leaving possession releases everything. */
static void touch_update_possession(uint64_t now_ms)
{
    if (!touch_possession_controls_shown())
    {
        if (touchStick.active || touch_joystick_view.active)
            touch_release_stick();
        if (touchLook.active || touch_look_view.active)
            touch_release_look();
        return;
    }
    if (touchLook.active && !touchLookMoved && !touchLookFiring && (now_ms - touchLookDownMs >= TouchLookHoldMs))
    {
        struct TbPoint delta = {0, 0};
        touchLookFiring = true;
        touchLeftUpPending = false;
        mouseControl(MActn_LBUTTONDOWN, &delta);
    }
}

static bool touch_possession_controls_active(void)
{
    return touch_possession_controls_shown();
}

/** @return True if the finger is used by the possession controls. */
static bool touch_possession_finger(const SDL_TouchFingerEvent *finger, float x, float y, int win_w, int win_h)
{
    switch (finger->type)
    {
    case SDL_EVENT_FINGER_DOWN:
    {
        long sx = 0, sy = 0;
        touch_window_to_screen(x, y, &sx, &sy);
        if ((local_state.show_gui && (sx < status_panel_width)) || (point_is_over_gui_menu(sx, sy) >= 0))
            return false; // the side panel (creature abilities) and other menus
        TouchPossessionFinger &f = (x >= win_w * 0.5f) ? touchStick : touchLook;
        if (f.active)
            return true; // one finger per side; others are ignored
        f.active = true;
        f.id = finger->fingerID;
        f.start_x = f.x = x;
        f.start_y = f.y = y;
        if (&f == &touchStick)
        {
            touchStickRadius = win_h * TouchStickRadiusPart;
            touch_update_stick();
        } else
        {
            touchStickRadius = win_h * TouchStickRadiusPart;
            touch_update_stick_view(&touch_look_view, touchLook);
            // The game turns the creature by the cursor's offset from the
            // middle; after a touch on the panel the cursor was left there.
            LbMouseSetPositionInitial((RendererPhysicalWidth() / pixel_size) / 2, (RendererPhysicalHeight() / pixel_size) / 2);
            touchLookDownMs = SDL_GetTicks();
            touchLookMoved = false;
            touchLookFiring = false;
            touchLookFracX = touchLookFracY = 0.0f;
        }
        return true;
    }
    case SDL_EVENT_FINGER_MOTION:
        if (touchStick.active && finger->fingerID == touchStick.id)
        {
            touchStick.x = x;
            touchStick.y = y;
            touch_update_stick();
            return true;
        }
        if (touchLook.active && finger->fingerID == touchLook.id)
        {
            if (!touchLookMoved && (fabsf(x - touchLook.start_x) > TouchLookTapMove || fabsf(y - touchLook.start_y) > TouchLookTapMove))
            {
                touchLookMoved = true;
                // Do not lose the movement made before it counted as a drag.
                touch_look_move(x - touchLook.start_x, y - touchLook.start_y);
            } else
            if (touchLookMoved)
            {
                touch_look_move(x - touchLook.x, y - touchLook.y);
            }
            touchLook.x = x;
            touchLook.y = y;
            touch_update_stick_view(&touch_look_view, touchLook);
            return true;
        }
        return false;
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        if (touchStick.active && finger->fingerID == touchStick.id)
        {
            touch_release_stick();
            return true;
        }
        if (touchLook.active && finger->fingerID == touchLook.id)
        {
            if (!touchLookMoved && !touchLookFiring && finger->type == SDL_EVENT_FINGER_UP)
            {
                // A tap: one left click (attack).
                struct TbPoint delta = {0, 0};
                mouseControl(MActn_LBUTTONDOWN, &delta);
                touchLeftUpPending = true;
                touchLeftUpAtFinger = false;
            }
            touch_release_look();
            return true;
        }
        return false;
    default:
        return false;
    }
}

/* Campaign map: one finger drags the map; a tap without moving clicks
 * (e.g. a level flag). A drag never clicks, so it cannot start a level. */
static TouchPossessionFinger touchMapFinger;
static bool touchMapDragging = false;
/** A map finger moved more than this (points) drags the map. */
static constexpr float TouchMapDragMove = 10.0f;

/** @return True if the finger is used for the campaign map. */
static bool touch_landview_finger(const SDL_TouchFingerEvent *finger, float x, float y)
{
    switch (finger->type)
    {
    case SDL_EVENT_FINGER_DOWN:
        if (touchMapFinger.active)
            return true; // one finger only
        touchMapFinger.active = true;
        touchMapFinger.id = finger->fingerID;
        touchMapFinger.start_x = touchMapFinger.x = x;
        touchMapFinger.start_y = touchMapFinger.y = y;
        touchMapDragging = false;
        touch_move_cursor(x, y); // highlights what is under the finger
        return true;
    case SDL_EVENT_FINGER_MOTION:
        if (!touchMapFinger.active || finger->fingerID != touchMapFinger.id)
            return true;
        if (!touchMapDragging && (fabsf(x - touchMapFinger.start_x) > TouchMapDragMove || fabsf(y - touchMapFinger.start_y) > TouchMapDragMove))
        {
            touchMapDragging = true;
            touchMapFinger.x = touchMapFinger.start_x;
            touchMapFinger.y = touchMapFinger.start_y;
        }
        if (touchMapDragging)
        {
            float scale_x = 1.0f, scale_y = 1.0f;
            GetSDLWindowSystem()->GetCursorScale(&scale_x, &scale_y);
            touch_landview_pan_x += (x - touchMapFinger.x) * scale_x * pixel_size;
            touch_landview_pan_y += (y - touchMapFinger.y) * scale_y * pixel_size;
            touchMapFinger.x = x;
            touchMapFinger.y = y;
        }
        return true;
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        if (!touchMapFinger.active || finger->fingerID != touchMapFinger.id)
            return true;
        touchMapFinger.active = false;
        if (!touchMapDragging && finger->type == SDL_EVENT_FINGER_UP)
        {
            struct TbPoint delta = {0, 0};
            touch_move_cursor(touchMapFinger.start_x, touchMapFinger.start_y);
            mouseControl(MActn_LBUTTONDOWN, &delta);
            touchLeftUpPending = true;
            touchLeftUpAtFinger = false;
        }
        return true;
    default:
        return true;
    }
}

static void touch_finger_event(const SDL_TouchFingerEvent *finger)
{
    // Touches generated by a mouse or a pen: those devices have real buttons.
    if (finger->touchID == SDL_MOUSE_TOUCHID || finger->touchID == SDL_PEN_TOUCHID)
        return;
    // Finger positions are normalized to the window.
    int win_w = 1, win_h = 1;
    SDL_Window *window = SDL_GetWindowFromID(finger->windowID);
    if (window != NULL)
        SDL_GetWindowSize(window, &win_w, &win_h);
    const float x = finger->x * win_w;
    const float y = finger->y * win_h;
    const bool primary = touchMouse.IsPrimary(finger->fingerID);
    last_used_input_device = ID_Keyboard_Mouse;
    touch_buttons_wanted = true;
    mouse_edge_panning_allowed = false;
    const bool possession = touch_possession_controls_shown();
    if (touchKeyHeld && (finger->fingerID == touchKeyFinger || !possession))
    {
        // Other fingers are ignored while a key button is held (but not when
        // possessing: e.g. flying up while walking).
        if (finger->fingerID == touchKeyFinger &&
            (finger->type == SDL_EVENT_FINGER_UP || finger->type == SDL_EVENT_FINGER_CANCELED))
        {
            touchKeyHeld = false;
            touch_key_button_held = KC_UNASSIGNED;
            if (touchKey == KC_MOUSE2)
                touchRightUpPending = true; // released once the press was read
            else
                touch_key_up_queue(touchKey, touchKeyDownTime);
        }
        return;
    }
    if (finger->type == SDL_EVENT_FINGER_DOWN && window != NULL && SDL_HasScreenKeyboardSupport() &&
        SDL_TextInputActive(window) && !SDL_ScreenKeyboardShown(window))
    {
        // The game is waiting for text (e.g. a name for the high score table)
        // but the on-screen keyboard was hidden: a touch brings it back.
        SDL_StopTextInput(window);
        SDL_StartTextInput(window);
    }
    // Not while a finger drags the campaign map: its release must reach the map.
    if (finger->type == SDL_EVENT_FINGER_DOWN && !touchKeyHeld && !touchMapFinger.active &&
        (possession || !touchMouse.HasAnyFinger()))
    {
        int game_x = 0, game_y = 0;
        GetSDLWindowSystem()->WindowToGame(x, y, &game_x, &game_y);
        if (touch_key_button_at(game_x + lbDisplay.MouseWindowX, game_y + lbDisplay.MouseWindowY, &touchKey, &touchKeyMods))
        {
            touchKeyHeld = true;
            touch_key_button_held = touchKey;
            touchKeyFinger = finger->fingerID;
            touchKeyDownTime = SDL_GetTicks();
            if (touchKey == KC_MOUSE2)
            {
                // A button standing in for the right mouse button.
                struct TbPoint delta = {0, 0};
                touchRightUpPending = false;
                mouseControl(MActn_RBUTTONDOWN, &delta);
            } else
            {
                touch_key_up_forget(touchKey);
                keyboardControl(KActn_KEYDOWN, touchKey, touchKeyMods, 0);
            }
            return;
        }
    }
    if (possession && touch_possession_finger(finger, x, y, win_w, win_h))
        return;
    if ((touchMapFinger.active || touch_landview_shown()) && !touchMouse.HasAnyFinger() &&
        touch_landview_finger(finger, x, y))
        return;
    switch (finger->type)
    {
    case SDL_EVENT_FINGER_DOWN:
    {
        // On the dungeon view (not on the side panel or a menu) one finger
        // moves the camera and two fingers moving together tag an area.
        // With a room, trap or door chosen, or in sell mode, a one-finger
        // drag acts like the held left button instead.
        bool camera_touch = false;
        bool drag_left = false;
        if (!touchMouse.HasAnyFinger() && camera_gestures_allowed())
        {
            long sx = 0, sy = 0;
            touch_window_to_screen(x, y, &sx, &sy);
            camera_touch = !(local_state.show_gui && (sx < status_panel_width)) && (point_is_over_gui_menu(sx, sy) < 0);
            const PlayerState work_state = get_user_state_prediction(get_my_user())->work_state;
            drag_left = (work_state == PSt_BuildRoom) || (work_state == PSt_PlaceTrap) ||
                (work_state == PSt_PlaceDoor) || (work_state == PSt_Sell);
        }
        kfx::TouchMouseActions actions = touchMouse.FingerDown(finger->fingerID, x, y, SDL_GetTicks(), camera_touch, drag_left);
        if (touchMouse.IsPrimary(finger->fingerID))
        {
            // A new primary finger: the cursor jumps to it.
            touchPrimaryX = x;
            touchPrimaryY = y;
            touch_move_cursor(x, y);
        }
        touch_apply_actions(actions);
        break;
    }
    case SDL_EVENT_FINGER_MOTION:
        if (primary)
        {
            touchPrimaryX = x;
            touchPrimaryY = y;
        }
        touch_apply_actions(touchMouse.FingerMove(finger->fingerID, x, y));
        // While the finger's role is undecided the cursor stays where it went down.
        if (primary && !touchMouse.HoldsMotion())
            touch_move_cursor(x, y);
        break;
    case SDL_EVENT_FINGER_UP:
        if (primary)
        {
            touchPrimaryX = x;
            touchPrimaryY = y;
        }
        touch_apply_actions(touchMouse.FingerUp(finger->fingerID));
        break;
    case SDL_EVENT_FINGER_CANCELED:
        touch_apply_actions(touchMouse.Cancel());
        break;
    default:
        break;
    }
}
#endif // KFX_TOUCH_MOUSE_BUTTONS

#if KFX_TRACKPAD_GESTURES
/* macOS trackpad: two-finger scrolling pans the dungeon camera, pinching
 * zooms, twisting two fingers rotates. A mouse wheel keeps zooming.
 * SDL has no device flag for this; a trackpad is recognised by its events:
 * precise scrolling arrives as fractional wheel values (SDL divides the
 * pixel deltas by 10) and only trackpads send pinch events. Rotation is not
 * forwarded by SDL; PlatformMacOSGestures.mm collects it. */
static Uint64 trackpadPreciseScrollTime = 0;

static bool trackpad_wheel_event(const SDL_MouseWheelEvent *wheel)
{
    const Uint64 now = SDL_GetTicks();
    const bool fractional = (wheel->x != SDL_floorf(wheel->x)) || (wheel->y != SDL_floorf(wheel->y));
    if (fractional)
        trackpadPreciseScrollTime = now;
    // Momentum scrolling continues after the fingers lift; keep treating the
    // stream as precise until it pauses.
    if ((trackpadPreciseScrollTime == 0) || (now - trackpadPreciseScrollTime > 250))
        return false;
    // Whole-valued deltas inside a recognised stream keep it on this path.
    trackpadPreciseScrollTime = now;
    if (camera_gestures_allowed())
    {
        float scale_x = 1.0f, scale_y = 1.0f;
        GetSDLWindowSystem()->GetCursorScale(&scale_x, &scale_y);
        camera_gesture_add_pan(-wheel->x * 10.0f * scale_x, wheel->y * 10.0f * scale_y);
        return true;
    }
    // Menus and lists: one wheel step per whole scroll tick, not per event.
    struct TbPoint delta = {0, 0};
    for (int i = 0; i < abs(wheel->integer_y); i++)
        mouseControl((wheel->integer_y > 0) ? MActn_WHEELMOVEUP : MActn_WHEELMOVEDOWN, &delta);
    return true;
}

/** Applies the trackpad rotation collected by the NSEvent monitor (SDL does not forward it). */
static void trackpad_take_rotation(void)
{
    const float degrees = macos_gestures_take_rotation();
    if ((degrees != 0.0f) && camera_gestures_allowed())
        camera_gesture_add_rotate(degrees * SDL_PI_F / 180.0f, GetMouseX(), GetMouseY());
}
#endif // KFX_TRACKPAD_GESTURES

static TbKeyCode mousebutton_to_keycode(const Uint8 *button)
{
    if (button == NULL || *button < 1 || *button > 9)
        return KC_UNASSIGNED;
    return (KC_MOUSE1 + 1 - *button);
}

static void process_event(const SDL_Event *ev)
{
    struct TbPoint mouseDelta;
    int x;
    SYNCDBG(10, "Starting");

    if (ev->type >= SDL_EVENT_WINDOW_FIRST && ev->type <= SDL_EVENT_WINDOW_LAST)
        GetSDLWindowSystem()->HandleWindowEvent(ev);

    switch (ev->type)
    {
    case SDL_EVENT_KEY_DOWN:
        x = keyboard_keys_mapping(&ev->key);
        if (x != KC_UNASSIGNED)
        {
            keyboardControl(KActn_KEYDOWN,x,keyboard_mods_mapping(&ev->key), ev->key.key);
        }
        last_used_input_device = ID_Keyboard_Mouse;
#if KFX_TOUCH_MOUSE_BUTTONS
        touch_buttons_wanted = false; // there is a keyboard
#endif
        break;

    case SDL_EVENT_KEY_UP:
        x = keyboard_keys_mapping(&ev->key);
        if (x != KC_UNASSIGNED)
        {
            keyboardControl(KActn_KEYUP,x,keyboard_mods_mapping(&ev->key), ev->key.key);
        }
        last_used_input_device = ID_Keyboard_Mouse;
        break;

    case SDL_EVENT_MOUSE_MOTION:
#if KFX_TOUCH_MOUSE_BUTTONS
        // The cursor for touches is moved from the finger events below.
        if (ev->motion.which == SDL_TOUCH_MOUSEID)
            break;
        touch_buttons_wanted = false; // there is a mouse
        mouse_edge_panning_allowed = true;
#endif
        if (!isMouseActive)
        {
          return;
        }
        if (!lbMouseGrabbed && !GetSDLWindowSystem()->IsCursorInWindow())
        {
          break;
        }
        static int frac_x = 0, frac_y = 0;
        static bool s_recenter_pending = false;
        if (lbMouseGrabbed && lbDisplay.MouseMoveRatio > 0)
        {
            // Warp-based relative motion (Wine-safe).
            if (s_recenter_pending)
            {
                s_recenter_pending = false;
                break;
            }
            int dx = ev->motion.xrel * lbDisplay.MouseMoveRatio + frac_x;
            int dy = ev->motion.yrel * lbDisplay.MouseMoveRatio + frac_y;

            mouseDelta.x = (dx + 128) >> 8;
            mouseDelta.y = (dy + 128) >> 8;

            frac_x = dx - (mouseDelta.x * 256);
            frac_y = dy - (mouseDelta.y * 256);

            IWindowSystem* ws = GetSDLWindowSystem();
            int win_w = 0, win_h = 0;
            ws->GetWindowSize(&win_w, &win_h);
            const int margin = 48;
            if (win_w > 2 * margin && win_h > 2 * margin &&
                (ev->motion.x <= margin || ev->motion.x >= win_w - margin ||
                 ev->motion.y <= margin || ev->motion.y >= win_h - margin))
            {
                ws->RecenterCursor();
                s_recenter_pending = true;
            }
        }
        else
        {
            // The game frame may be scaled inside the window; keep the game cursor
            // following the OS cursor, carrying sub-pixel remainders.
            static float rel_x = 0.0f, rel_y = 0.0f;
            float scale_x = 1.0f, scale_y = 1.0f;
            GetSDLWindowSystem()->GetCursorScale(&scale_x, &scale_y);
            rel_x += ev->motion.xrel * scale_x;
            rel_y += ev->motion.yrel * scale_y;
            mouseDelta.x = (long)rel_x;
            mouseDelta.y = (long)rel_y;
            rel_x -= mouseDelta.x;
            rel_y -= mouseDelta.y;
            if (isMouseActivated)
            {
                isMouseActivated = 0;
                int game_x = (int)ev->motion.x;
                int game_y = (int)ev->motion.y;
                GetSDLWindowSystem()->GetCursorPosition(&game_x, &game_y);
                rel_x = 0.0f;
                rel_y = 0.0f;
                pointerHandler.SetMousePosition(game_x + lbDisplay.MouseWindowY, game_y + lbDisplay.MouseWindowY);
                mouseDelta.x = 0;
                mouseDelta.y = 0;
                frac_x = 0;
                frac_y = 0;
            }
        }
        mouseControl(MActn_MOUSEMOVE, &mouseDelta);
        break;

    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        last_used_input_device = ID_Keyboard_Mouse;
#if KFX_TOUCH_MOUSE_BUTTONS
        // Buttons for touches come from the finger events below.
        if (ev->button.which == SDL_TOUCH_MOUSEID)
            break;
#endif

        if(ev->button.button == SDL_BUTTON_LEFT || ev->button.button == SDL_BUTTON_RIGHT || ev->button.button == SDL_BUTTON_MIDDLE)
        {
            if (!isMouseActive)
            {
            return;
            }
            mouseDelta.x = 0;
            mouseDelta.y = 0;
            mouseControl(mouse_button_actions_mapping(ev->type, &ev->button), &mouseDelta);
        }
        else
        {
            x = mousebutton_to_keycode(&ev->button.button);
            if (x != KC_UNASSIGNED)
            {
                if (ev->type == SDL_EVENT_MOUSE_BUTTON_DOWN)
                {
                    lbKeyOn[x] = 1;
                    lbInkey = x;
                }
                else
                    lbKeyOn[x] = 0;
            }
        }
        break;

    case SDL_EVENT_MOUSE_WHEEL:
        last_used_input_device = ID_Keyboard_Mouse;
#if KFX_TRACKPAD_GESTURES
        if (trackpad_wheel_event(&ev->wheel))
            break;
#endif
        mouseDelta.x = 0;
        mouseDelta.y = 0;
        mouseControl(ev->wheel.y > 0 ? MActn_WHEELMOVEUP : MActn_WHEELMOVEDOWN, &mouseDelta);
        break;

#if KFX_TRACKPAD_GESTURES
#if SDL_VERSION_ATLEAST(3, 4, 0)
    case SDL_EVENT_PINCH_UPDATE:
        if (camera_gestures_allowed())
            camera_gesture_add_zoom(ev->pinch.scale, GetMouseX(), GetMouseY());
        break;
#endif
#endif

#if KFX_TOUCH_MOUSE_BUTTONS
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        touch_finger_event(&ev->tfinger);
        break;
#endif

    case SDL_EVENT_TEXT_INPUT:
        if (SDL_TextInputActive(GetSDLWindowSystem()->GetSDLWindow()))
        {
            int len = strlen(ev->text.text);
            int freeSpace = sizeof(lbTextInputBuffer) - lbTextInputLength - 1;
            if (freeSpace > 0)
            {
                if (len > freeSpace)
                    len = freeSpace;
                memcpy(lbTextInputBuffer + lbTextInputLength, ev->text.text, len);
                lbTextInputLength += len;
                lbTextInputBuffer[lbTextInputLength] = '\0';
            }
        }
        break;

    // top-level event type (SDL_EVENT_WINDOW_*).
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
    {
        GetSDLWindowSystem()->OnFocusGained();
        isMouseActive = true;
        isMouseActivated = true;
        LbGrabMouseCheck(MG_OnFocusGained);
        if (mute_audio_on_focus_lost())
        {
            if (!SoundDisabled)
            {
                set_music_volume(settings.music_volume);
                SetSoundMasterVolume(settings.sound_volume);
                if (!LbIsFrozenOrPaused() && !freeze_game_on_focus_lost()) //otherwise music is resumed already in the else
                {
                    resume_music();
                }
            }
        }
        else
        {
            if (freeze_game_on_focus_lost() && !LbIsFrozenOrPaused())
            {
                resume_music();
            }
        }
        redetect_screen_refresh_rate_for_draw();
        break;
    }
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    {
        GetSDLWindowSystem()->OnFocusLost();
        isMouseActive = false;
        isMouseActivated = false;
        LbGrabMouseCheck(MG_OnFocusLost);
        if (freeze_game_on_focus_lost())
        {
            pause_music();
        }
        if (mute_audio_on_focus_lost())
        {
            mute_audio(true);
        }
        break;
    }
    case SDL_EVENT_WINDOW_MOUSE_ENTER:
    {
        if (GetSDLWindowSystem()->IsAppActive())
        {
            isMouseActive = true;
            isMouseActivated = true;
        }
        break;
    }
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
    {
        isMouseActive = false;
        break;
    }
    case SDL_EVENT_WINDOW_MOVED:
    {
        redetect_screen_refresh_rate_for_draw();
        break;
    }
    /* case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: {
         // todo (allow window to be freely scaled): add window resize function that does what is needed, and call this new function from window init function too
    } */
    case SDL_EVENT_WINDOW_RESIZED:
        break;

    case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
        LbSetMouseGrab(lbMouseGrabbed);
        break;

    case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
        LbSetMouseGrab(lbMouseGrabbed);
        break;

    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
    case SDL_EVENT_JOYSTICK_ADDED:
    case SDL_EVENT_JOYSTICK_REMOVED:    
    case SDL_EVENT_JOYSTICK_AXIS_MOTION:
    case SDL_EVENT_JOYSTICK_BALL_MOTION:
    case SDL_EVENT_JOYSTICK_HAT_MOTION:
    case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
    case SDL_EVENT_JOYSTICK_BUTTON_UP:
        last_used_input_device = ID_Controller;
        JEvent(ev);
        break;

    case SDL_EVENT_QUIT:
        lbUserQuit = 1;
        break;
    }
}

/******************************************************************************/
TbBool LbPollInputs(void)
{
    SDL_Event ev;
    //process events until event queue is empty
#if KFX_TOUCH_MOUSE_BUTTONS
    touch_release_pending_buttons();
#endif
    while (SDL_PollEvent(&ev)) {
        process_event(&ev);
    }
#if KFX_TRACKPAD_GESTURES
    trackpad_take_rotation();
#endif
#if KFX_TOUCH_MOUSE_BUTTONS
    touch_apply_actions(touchMouse.Update(SDL_GetTicks()));
    touch_update_possession(SDL_GetTicks());
#endif
    // Gestures collected while the camera may not move (a menu opened, chat,
    // another view) are dropped rather than applied later.
    if (!camera_gestures_allowed())
        camera_gesture_reset();

    return (lbUserQuit < 1);
}

TbBool LbIsActive(void)
{
  // On error, let's assume the window is active.
    if (!lbScreenInitialised)
        return true;

    return GetSDLWindowSystem()->IsAppActive();
}

TbBool LbIsMouseActive(void)
{
    return isMouseActive;
}

void LbMouseCheckPosition(TbBool grab_state_changed)
{
    if (!GetSDLWindowSystem()->IsAppActive())
    {
        if (IsMouseInsideWindow())
        {
            LbMoveHostCursorToGameCursor(); // release host mouse
        }
    }
    else // app has focus
    {
        if (lbMouseGrabbed)
        {
            if (grab_state_changed || firstTimeMouseInit) // if start grab, move cursor appropriately
            {
                firstTimeMouseInit = false;
                if (IsMouseInsideWindow())
                {
                    LbMoveGameCursorToHostCursor();
                }
                else
                {
                    LbMouseSetPosition(RendererPhysicalWidth()/2, lbDisplay.PhysicalScreenHeight/2);
                }
            }
        }
        else
        {
            if (firstTimeMouseInit) // if start no-grab, move cursor appropriately
            {
                firstTimeMouseInit = false;
                if (IsMouseInsideWindow() && GetSDLWindowSystem()->IsAppActive())
                {
                    LbMoveGameCursorToHostCursor();
                }
            }
            else if (grab_state_changed) // if release grab, move cursor appropriately
            {
                if (IsMouseInsideWindow() && GetSDLWindowSystem()->IsAppActive())
                {
                    LbMoveHostCursorToGameCursor();
                }
            }
        }
    }
}

void LbSetMouseGrab(TbBool grab_mouse)
{
    IWindowSystem* ws = GetSDLWindowSystem();
    if (!ws->HasOSCursor()) // consoles will have no OS cursor to grab or hide
        return;
    TbBool previousGrabState = lbMouseGrabbed;
    lbMouseGrabbed = grab_mouse;
    ws->SetUseRelativeMouse(use_relative_mouse_mode());
    if (lbMouseGrabbed)
    {
        LbMouseCheckPosition((previousGrabState != lbMouseGrabbed));
        ws->SetCursorGrab(true);
    }
    else
    {
        ws->SetCursorGrab(false);
        LbMouseCheckPosition((previousGrabState != lbMouseGrabbed));
    }
}

static void LbClearTextInput(void)
{
    lbTextInputLength = 0;
    lbTextInputBuffer[0] = '\0';
}

int LbGetTextInput(char *dst, int maxChars)
{
    if ((dst == NULL) || (maxChars <= 0) || (lbTextInputLength <= 0))
        return 0;
    int count = lbTextInputLength;
    if (count >= maxChars)
        count = maxChars - 1;
    memcpy(dst, lbTextInputBuffer, count);
    dst[count] = '\0';
    LbClearTextInput();
    return count;
}

TbBool LbIsTextInputActive(void)
{
    return SDL_TextInputActive(GetSDLWindowSystem()->GetSDLWindow());
}

void LbStartTextInput(void)
{
    LbClearTextInput();
    SDL_Window* window = GetSDLWindowSystem()->GetSDLWindow();
    if (!SDL_TextInputActive(window))
        SDL_StartTextInput(window);
}

void LbStopTextInput(void)
{
    SDL_Window* window = GetSDLWindowSystem()->GetSDLWindow();
    if (SDL_TextInputActive(window))
        SDL_StopTextInput(window);
    LbClearTextInput();
}

void LbGrabMouseInit(void)
{
    LbGrabMouseCheck(MG_InitMouse);
}

void LbGrabMouseCheck(long grab_event)
{
    TbBool paused = ((game.operation_flags & GOF_Paused) != 0);
    TbBool possession_mode = (get_user_view_type(get_my_user()) == PVT_CreatureContrl) && ((game.view_mode_flags & GNFldD_CreaturePasngr) == 0);
    TbBool grab_cursor = lbMouseGrabbed;
    // ASSUMPTION: SDL3 auto-suspends/resumes relative mode on focus; grab is driven
    // by game intent only, never forced off by focus loss.
    {
        if (!replay.load_enable)
        {
            switch (grab_event)
            {
            case MG_OnPauseEnter:
                if (unlock_cursor_when_game_paused() && lbMouseGrabbed)
                {
                    grab_cursor = false;
                }
                break;
            case MG_OnPauseLeave:
                if ((unlock_cursor_when_game_paused() && lbMouseGrab) || (!lbMouseGrab && lock_cursor_in_possession() && possession_mode && unlock_cursor_when_game_paused()))
                {
                    grab_cursor = true;
                }
                break;
            case MG_OnPossessionEnter:
                if (lock_cursor_in_possession() && !lbMouseGrabbed)
                {
                    grab_cursor = true;
                }
                break;
            case MG_OnPossessionLeave:
                if (lock_cursor_in_possession() && !lbMouseGrab)
                {
                    grab_cursor = false;
                }
                break;
            case MG_InitMouse:
                    grab_cursor = true;
                break;
            case MG_OnFocusGained:
                grab_cursor = lbMouseGrab;
                if (paused && unlock_cursor_when_game_paused())
                {
                    grab_cursor = false;
                }
                if (!paused && possession_mode && lock_cursor_in_possession() && !lbMouseGrab)
                {
                    grab_cursor = true;
                }
                break;
            default:
                break;
            }
        }
        else
        {
            grab_cursor = lbMouseGrab; // keep the default grab state if the player is viewing a saved packet
        }
    }
    LbSetMouseGrab(grab_cursor);
}

/******************************************************************************/
#ifdef __cplusplus
}
#endif
