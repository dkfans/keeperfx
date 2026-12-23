/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file gui_touch_buttons.h
 *     Header file for gui_touch_buttons.c.
 * @par Purpose:
 *     On-screen buttons for touch screens, standing in for keys.
 * @par Comment:
 *     Just a header file - #defines, typedefs, function prototypes etc.
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#ifndef DK_GUI_TOUCH_BUTTONS_H
#define DK_GUI_TOUCH_BUTTONS_H

#include "bflib_basics.h"
#include "bflib_keybrd.h"
#include "bflib_sprfnt.h"

#ifdef __cplusplus
extern "C" {
#endif
/******************************************************************************/
/** Set by the input code: touches are being used, so the buttons are shown.
 *  A key press or a real mouse hides them again. */
extern TbBool touch_buttons_wanted;
/** Set by the input code: the key of the button a finger holds (drawn lit). */
extern TbKeyCode touch_key_button_held;

/** Where an on-screen key button goes. */
enum TouchButtonPlace {
    TBP_TopRight = 0,
    TBP_RightUpper, /**< right edge, just above the middle */
    TBP_RightLower, /**< right edge, just below the middle */
    TBP_PanelHeart, /**< side panel, below its buttons: go to the dungeon heart */
    TBP_PanelPause, /**< side panel, below its buttons: pause */
    TBP_Count,
};

/** The virtual joystick, in screen pixels; filled in by the input code. */
struct TouchJoystickView {
    TbBool active;
    long base_x;
    long base_y;
    long knob_x;
    long knob_y;
    long radius;
};
extern struct TouchJoystickView touch_joystick_view;
/** The look/attack pad, drawn like the joystick; filled in by the input code. */
extern struct TouchJoystickView touch_look_view;

/**
 * Draws a button which presses a key (KC_MOUSE2: the right mouse button).
 * Call it every frame the button should be there; it goes away when not drawn.
 * @param place Where on the screen.
 * @param label Button text.
 * @param key Key pressed while the button is held.
 * @param mods Modifiers pressed with the key.
 * @param font Font for the label.
 * @param in_game True in the game (stone background), false on front-end screens.
 */
void draw_touch_key_button_at(enum TouchButtonPlace place, const char *label, TbKeyCode key, TbKeyMods mods,
    const struct TbSpriteSheet *font, TbBool in_game);
/** How a key button looks on a front-end screen with its own palette. */
struct TouchButtonLook {
    const unsigned char *gui_remap;  /**< game GUI colours to the screen's palette */
    const unsigned char *text_remap; /**< font colours to the screen's palette */
};

/**
 * Draws a key button in the top right corner like the in-game one (stone,
 * thick frame), recoloured for a front-end screen with its own palette.
 */
void draw_touch_key_button_framed(const char *label, TbKeyCode key, TbKeyMods mods,
    const struct TbSpriteSheet *font, const struct TouchButtonLook *look);
/** Draws a key button in the top right corner, see draw_touch_key_button_at(). */
void draw_touch_key_button(const char *label, TbKeyCode key, TbKeyMods mods,
    const struct TbSpriteSheet *font, TbBool in_game);

/**
 * Draws the side panel's touch buttons (go to the dungeon heart, pause) in
 * the empty area below the panel's buttons, looking like the panel's own
 * buttons. They press the keys bound to those actions.
 * @param x, y, width, height The empty area, in screen pixels.
 * @param units_per_px The side panel's scale.
 */
void draw_touch_panel_buttons(long x, long y, long width, long height, int units_per_px);

/**
 * Returns the key of the button drawn at a mouse position, if any.
 * @return True if there is a button; key and mods are then filled.
 */
TbBool touch_key_button_at(long mouse_x, long mouse_y, TbKeyCode *key, TbKeyMods *mods);

/**
 * Draws the touch controls of a possessed creature (the joystick and the
 * look pad) and tells the input code that they are in use. Call it every
 * frame while possessing.
 * @param left_reserved Width of the side panel on the left, in screen pixels.
 */
void draw_touch_possession_controls(long left_reserved);
/** True while the possession touch controls are drawn. */
TbBool touch_possession_controls_shown(void);

/** Finger drags on the campaign map, in screen pixels, for the map to scroll by. */
extern float touch_landview_pan_x;
extern float touch_landview_pan_y;
/** Called each frame the campaign map is shown: there a drag scrolls the map. */
void touch_landview_mark_shown(void);
/** True while the campaign map is shown. */
TbBool touch_landview_shown(void);
/******************************************************************************/
#ifdef __cplusplus
}
#endif
#endif
