/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file gui_touch_buttons.c
 *     On-screen buttons for touch screens.
 * @par Purpose:
 *     A touch screen has no keyboard, so a few keys the game cannot do
 *     without (e.g. leaving a finished level) get buttons on the screen,
 *     and a possessed creature gets a virtual joystick.
 * @par Comment:
 *     The drawing code shows the controls; the input code turns touches on
 *     them into keys and mouse buttons.
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "gui_touch_buttons.h"

#include "bflib_datetm.h"
#include "bflib_video.h"
#include "bflib_vidraw.h"
#include "bflib_dernc.h"
#include "custom_sprites.h"
#include "gui_draw.h"
#include "sprites.h"
#include "config_settings.h"
#include "front_input.h"
#include "kfx/renderer/RendererManager.h"
#include "post_inc.h"

#ifdef __cplusplus
extern "C" {
#endif
/******************************************************************************/
/** A control counts as shown for this long after it was last drawn. */
#define TOUCH_BUTTON_SHOWN_MS 250

struct TouchKeyButton {
    TbClockMSec drawn_at;
    TbBool drawn;
    long x;
    long y;
    long width;
    long height;
    TbKeyCode key;
    TbKeyMods mods;
};

TbBool touch_buttons_wanted = false;
TbKeyCode touch_key_button_held = KC_UNASSIGNED;
struct TouchJoystickView touch_joystick_view;
struct TouchJoystickView touch_look_view;
static struct TouchKeyButton touch_key_buttons[TBP_Count];
float touch_landview_pan_x = 0.0f;
float touch_landview_pan_y = 0.0f;
static TbBool touch_landview_drawn = false;
static TbClockMSec touch_landview_drawn_at = 0;
static TbBool touch_possession_drawn = false;
static TbClockMSec touch_possession_drawn_at = 0;
/******************************************************************************/

void draw_touch_key_button_at(enum TouchButtonPlace place, const char *label, TbKeyCode key, TbKeyMods mods,
    const struct TbSpriteSheet *font, TbBool in_game)
{
    if (!touch_buttons_wanted || (font == NULL) || (place < 0) || (place >= TBP_Count))
        return;
    const struct TbSprite *spr = get_button_sprite(GBS_frontend_button_std_c);
    if ((spr == NULL) || (spr->SHeight == 0))
        return;
    // A menu button of the game.
    const long height = 32 * units_per_pixel / 16;
    const int bs_units_per_px = height * 16 / spr->SHeight;
    unsigned short flags = RendererGetDrawFlags();
    RendererSetDrawFlags(0);
    LbTextSetFont(font);
    const long text_w = LbTextStringWidthM(label, units_per_pixel);
    const long text_h = LbTextLineHeight() * units_per_pixel / 16;
    long width = text_w + 64 * bs_units_per_px / 16;
    if (width < 144 * bs_units_per_px / 16)
        width = 144 * bs_units_per_px / 16;
    const long margin = 16 * units_per_pixel / 16;
    const long x = RendererPhysicalWidth() - width - margin;
    long y = margin;
    switch (place)
    {
    case TBP_RightUpper:
        y = RendererPhysicalHeight() / 2 - height - margin;
        break;
    case TBP_RightLower:
        y = RendererPhysicalHeight() / 2 + margin;
        break;
    default:
        break;
    }
    if (in_game)
    {
        // Filled with stone and framed, like the in-game menu windows.
        draw_slab64k(x, y, units_per_pixel, width, height);
    } else
    {
        // The stone texture is only loaded in the game; an opaque dark fill here.
        const TbPixel fill = LbPaletteFindColour(RendererGetActivePalette(), 4, 2, 0);
        LbDrawBox(x, y, width, height, fill);
        draw_bar64k(x, y, bs_units_per_px, width);
    }
    if (touch_key_button_held == key)
    {
        const long lit = 6 * units_per_pixel / 16;
        draw_lit_bar64k(x - lit, y - lit, bs_units_per_px, width + lit);
    }
    LbTextSetWindow(0, 0, RendererPhysicalWidth(), RendererPhysicalHeight());
    LbTextDrawResized(x + (width - text_w) / 2, y + (height - text_h) / 2, units_per_pixel, label);
    RendererSetDrawFlags(flags);

    struct TouchKeyButton *btn = &touch_key_buttons[place];
    btn->drawn = true;
    btn->drawn_at = LbTimerClock();
    // The touch area is a bit larger than the button, for fingers.
    btn->x = x - margin;
    btn->y = y - margin;
    btn->width = width + 2 * margin;
    btn->height = height + 2 * margin;
    btn->key = key;
    btn->mods = mods;
}

void draw_touch_key_button(const char *label, TbKeyCode key, TbKeyMods mods,
    const struct TbSpriteSheet *font, TbBool in_game)
{
    draw_touch_key_button_at(TBP_TopRight, label, key, mods, font, in_game);
}

/** Remembers a key button drawn by other code, for touch_key_button_at(). */
static void touch_key_button_drawn(enum TouchButtonPlace place, long x, long y, long width, long height,
    TbKeyCode key, TbKeyMods mods)
{
    struct TouchKeyButton *btn = &touch_key_buttons[place];
    btn->drawn = true;
    btn->drawn_at = LbTimerClock();
    btn->x = x;
    btn->y = y;
    btn->width = width;
    btn->height = height;
    btn->key = key;
    btn->mods = mods;
}

/** Draws a filled heart of the given width centred on cx,cy, row by row. */
static void draw_touch_heart(long cx, long cy, long size, TbPixel colour)
{
    if (size < 4)
        return;
    // (x^2 + y^2 - 1)^3 - x^2 y^3 <= 0, for x in [-1.2, 1.2], y in [-1, 1.25].
    const long rows = size;
    for (long r = 0; r < rows; r++)
    {
        const float y = 1.25f - 2.4f * (float)r / (float)rows;
        long left = 0;
        long right = -1;
        for (long c = 0; c < size; c++)
        {
            const float x = -1.2f + 2.4f * (float)c / (float)size;
            const float a = x * x + y * y - 1.0f;
            if (a * a * a - x * x * y * y * y <= 0.0f)
            {
                if (right < left)
                    left = c;
                right = c;
            }
        }
        if (right >= left)
            LbDrawBox(cx - size / 2 + left, cy - rows / 2 + r, right - left + 1, 1, colour);
    }
}

/** One side panel button: an empty panel cell with an icon, pressed while held. */
static void draw_touch_panel_button(enum TouchButtonPlace place, long x, long y, int units_per_px,
    const struct GameKey *gkey, TbBool heart)
{
    const struct TbSprite *cell = get_panel_sprite(GPS_rpanel_frame_portrt_empty);
    if ((cell == NULL) || (cell->SWidth == 0))
        return;
    const long w = cell->SWidth * units_per_px / 16;
    const long h = cell->SHeight * units_per_px / 16;
    const TbBool held = (touch_key_button_held == gkey->code);
    LbSpriteDrawResized(x, y, units_per_px, cell);
    // Pressed: the icon sinks a little, as the panel's buttons do.
    const long sink = held ? (2 * units_per_px / 16) : 0;
    if (heart)
    {
        // A heart in the red of the panel's icons, with a dark shadow.
        const TbPixel red = LbPaletteFindColour(RendererGetActivePalette(), 56, 8, 4);
        const TbPixel shade = LbPaletteFindColour(RendererGetActivePalette(), 20, 4, 2);
        const long size = w * 5 / 8;
        const long sh = units_per_px / 16 + 1;
        draw_touch_heart(x + w / 2 + sink + sh, y + h / 2 + sink + sh, size, shade);
        draw_touch_heart(x + w / 2 + sink, y + h / 2 + sink, size, red);
    } else
    {
        // Two bars in the gold of the panel's icons.
        const TbPixel gold = LbPaletteFindColour(RendererGetActivePalette(), 60, 44, 8);
        const TbPixel shade = LbPaletteFindColour(RendererGetActivePalette(), 20, 10, 2);
        const long bar_w = w / 6;
        const long bar_h = h / 2;
        const long gap = w / 8;
        const long bx = x + (w - 2 * bar_w - gap) / 2 + sink;
        const long by = y + (h - bar_h) / 2 + sink;
        const long sh = units_per_px / 16 + 1;
        LbDrawBox(bx + sh, by + sh, bar_w, bar_h, shade);
        LbDrawBox(bx + bar_w + gap + sh, by + sh, bar_w, bar_h, shade);
        LbDrawBox(bx, by, bar_w, bar_h, gold);
        LbDrawBox(bx + bar_w + gap, by, bar_w, bar_h, gold);
    }
    touch_key_button_drawn(place, x, y, w, h, gkey->code, gkey->mods);
}

void draw_touch_panel_buttons(long x, long y, long width, long height, int units_per_px)
{
    if (!touch_buttons_wanted)
        return;
    const struct TbSprite *cell = get_panel_sprite(GPS_rpanel_frame_portrt_empty);
    if ((cell == NULL) || (cell->SHeight == 0))
        return;
    // Smaller than the panel's own cells, and in the upper part of the area:
    // on some screens only the top of it is visible.
    units_per_px = units_per_px * 2 / 3;
    if (units_per_px < 1)
        return;
    long w = cell->SWidth * units_per_px / 16;
    long h = cell->SHeight * units_per_px / 16;
    if (h > height * 3 / 4)
    {
        units_per_px = units_per_px * (height * 3 / 4) / h;
        if (units_per_px < 1)
            return;
        w = cell->SWidth * units_per_px / 16;
        h = cell->SHeight * units_per_px / 16;
    }
    const long gap = w / 2;
    const long bx = x + (width - 2 * w - gap) / 2;
    const long by = y + (height - h) / 2;
    unsigned short flags = RendererGetDrawFlags();
    RendererSetDrawFlags(0);
    draw_touch_panel_button(TBP_PanelHeart, bx, by, units_per_px, &settings.kbkeys[Gkey_ZoomRoomHeart], true);
    draw_touch_panel_button(TBP_PanelPause, bx + w + gap, by, units_per_px, &settings.kbkeys[Gkey_TogglePause], false);
    RendererSetDrawFlags(flags);
}

/** The in-game stone texture, loaded for screens which do not load it. */
static unsigned char touch_slab[GUI_SLAB_DIMENSION * GUI_SLAB_DIMENSION];
static TbBool touch_slab_loaded = false;
/** Largest stone area drawn at once (the button's size). */
#define TOUCH_STONE_MAX (1024 * 256)
static unsigned char touch_stone[TOUCH_STONE_MAX];

/**
 * Draws a box like draw_slab64k() (stone, thick frame) on a screen with its
 * own palette: the stone and the frame sprites go through a colour remap.
 */
static TbBool draw_remapped_slab(long pos_x, long pos_y, int units_per_px, long width, long height, const unsigned char *remap)
{
    if (!touch_slab_loaded)
    {
        touch_slab_loaded = (LbFileLoadAtMax("data/slab0-1.dat", touch_slab, sizeof(touch_slab)) >= (long)sizeof(touch_slab));
        if (!touch_slab_loaded)
            return false;
    }
    if ((width <= 0) || (height <= 0) || (width * height > TOUCH_STONE_MAX))
        return false;
    for (long y = 0; y < height; y++)
    {
        const unsigned char *inp = &touch_slab[GUI_SLAB_DIMENSION * (y % GUI_SLAB_DIMENSION)];
        unsigned char *out = &touch_stone[y * width];
        for (long x = 0; x < width; x++)
        {
            unsigned char c = inp[x % GUI_SLAB_DIMENSION];
            out[x] = (remap != NULL) ? remap[c] : c;
        }
    }
    struct RendererPresentImageDesc desc = {0};
    desc.dst_x = pos_x;    desc.dst_y = pos_y;
    desc.dst_w = width;    desc.dst_h = height;
    desc.src = touch_stone; desc.src_pitch = width;
    desc.src_w = width;    desc.src_h = height;
    desc.format = PRESENT_FORMAT_INDEXED8;
    desc.palette = PRESENT_PALETTE_GAME;
    desc.kind = PRESENT_KIND_COMPOSITE;
    RendererPresentImage(&desc);
    // The thick frame, as in draw_slab64k().
    const struct TbSprite* spr = get_button_sprite(GBS_borders_frame_thck_tl);
    int bs_units_per_spr = calculate_relative_upp(16, units_per_px, spr->SWidth);
    int border_shift = scale_value_for_resolution_with_upp(6, units_per_px);
    for (long i = units_per_px - border_shift; i < width - 2 * border_shift; i += units_per_px)
    {
        LbSpriteDrawResizedRemap(pos_x + i, pos_y - border_shift, bs_units_per_spr, get_button_sprite(GBS_borders_frame_thck_tc), remap);
        LbSpriteDrawResizedRemap(pos_x + i, pos_y + height, bs_units_per_spr, get_button_sprite(GBS_borders_frame_thck_bc), remap);
    }
    for (long i = units_per_px - border_shift; i < height - 2 * border_shift; i += units_per_px)
    {
        LbSpriteDrawResizedRemap(pos_x - border_shift, pos_y + i, bs_units_per_spr, get_button_sprite(GBS_borders_frame_thck_ml), remap);
        LbSpriteDrawResizedRemap(pos_x + width, pos_y + i, bs_units_per_spr, get_button_sprite(GBS_borders_frame_thck_mr), remap);
    }
    LbSpriteDrawResizedRemap(pos_x - border_shift, pos_y - border_shift, bs_units_per_spr, get_button_sprite(GBS_borders_frame_thck_tl), remap);
    LbSpriteDrawResizedRemap(pos_x + width - 2 * border_shift, pos_y - border_shift, bs_units_per_spr, get_button_sprite(GBS_borders_frame_thck_tr), remap);
    LbSpriteDrawResizedRemap(pos_x - border_shift, pos_y + height - 2 * border_shift, bs_units_per_spr, get_button_sprite(GBS_borders_frame_thck_bl), remap);
    LbSpriteDrawResizedRemap(pos_x + width - 2 * border_shift, pos_y + height - 2 * border_shift, bs_units_per_spr, get_button_sprite(GBS_borders_frame_thck_br), remap);
    return true;
}

void draw_touch_key_button_framed(const char *label, TbKeyCode key, TbKeyMods mods,
    const struct TbSpriteSheet *font, const struct TouchButtonLook *look)
{
    if (!touch_buttons_wanted || (font == NULL) || (look == NULL))
        return;
    unsigned short flags = RendererGetDrawFlags();
    RendererSetDrawFlags(0);
    LbTextSetFont(font);
    const long text_w = LbTextStringWidthM(label, units_per_pixel);
    const long text_h = LbTextLineHeight() * units_per_pixel / 16;
    // The same size and place as the in-game button.
    const long height = 32 * units_per_pixel / 16;
    long width = text_w + 64 * units_per_pixel / 16;
    if (width < 144 * units_per_pixel / 16)
        width = 144 * units_per_pixel / 16;
    const long margin = 16 * units_per_pixel / 16;
    const long x = RendererPhysicalWidth() - width - margin;
    const long y = margin;
    if (!draw_remapped_slab(x, y, units_per_pixel, width, height, look->gui_remap))
    {
        const TbPixel fill = LbPaletteFindColour(RendererGetActivePalette(), 4, 2, 0);
        LbDrawBox(x, y, width, height, fill);
    }
    RendererSetDrawFlags(0);
    LbTextSetRemap(look->text_remap);
    LbTextSetWindow(0, 0, RendererPhysicalWidth(), RendererPhysicalHeight());
    LbTextDrawResized(x + (width - text_w) / 2, y + (height - text_h) / 2, units_per_pixel, label);
    LbTextSetRemap(NULL);
    RendererSetDrawFlags(flags);

    struct TouchKeyButton *btn = &touch_key_buttons[TBP_TopRight];
    btn->drawn = true;
    btn->drawn_at = LbTimerClock();
    btn->x = x - margin;
    btn->y = y - margin;
    btn->width = width + 2 * margin;
    btn->height = height + 2 * margin;
    btn->key = key;
    btn->mods = mods;
}

TbBool touch_key_button_at(long mouse_x, long mouse_y, TbKeyCode *key, TbKeyMods *mods)
{
    if (!touch_buttons_wanted)
        return false;
    // Drawing is in screen pixels, the mouse in units of pixel_size.
    const long x = mouse_x * pixel_size;
    const long y = mouse_y * pixel_size;
    const TbClockMSec now = LbTimerClock();
    for (int i = 0; i < TBP_Count; i++)
    {
        const struct TouchKeyButton *btn = &touch_key_buttons[i];
        if (!btn->drawn || (now - btn->drawn_at > TOUCH_BUTTON_SHOWN_MS))
            continue;
        if ((x < btn->x) || (x >= btn->x + btn->width) || (y < btn->y) || (y >= btn->y + btn->height))
            continue;
        *key = btn->key;
        *mods = btn->mods;
        return true;
    }
    return false;
}

/** Draws a translucent filled circle out of horizontal lines. */
static void draw_touch_disc(long cx, long cy, long radius, TbPixel colour)
{
    for (long dy = -radius; dy <= radius; dy++)
    {
        long dx = 0;
        while ((dx + 1) * (dx + 1) + dy * dy <= radius * radius)
            dx++;
        LbDrawBox(cx - dx, cy + dy, 2 * dx + 1, 1, colour);
    }
}

/**
 * Draws a stick: translucent while touched, faint at its home place when not.
 * @param home_x Home centre, in screen pixels.
 */
static void draw_touch_stick(const struct TouchJoystickView *view, long home_x, long home_y, long home_radius)
{
    struct TouchJoystickView joy = *view;
    if (joy.active && (joy.radius > 0))
    {
        RendererSetDrawFlags(Lb_SPRITE_TRANSPAR4);
    } else
    {
        joy.radius = home_radius;
        joy.base_x = joy.knob_x = home_x;
        joy.base_y = joy.knob_y = home_y;
        RendererSetDrawFlags(Lb_SPRITE_TRANSPAR8);
    }
    const unsigned char *pal = RendererGetActivePalette();
    draw_touch_disc(joy.base_x, joy.base_y, joy.radius, LbPaletteFindColour(pal, 20, 16, 8));
    draw_touch_disc(joy.knob_x, joy.knob_y, joy.radius / 2, LbPaletteFindColour(pal, 63, 52, 20));
}

void draw_touch_possession_controls(long left_reserved)
{
    if (!touch_buttons_wanted)
        return;
    touch_possession_drawn = true;
    touch_possession_drawn_at = LbTimerClock();
    const long scr_w = RendererPhysicalWidth();
    const long scr_h = RendererPhysicalHeight();
    const long radius = scr_h * 9 / 100;
    unsigned short flags = RendererGetDrawFlags();
    // Walking: bottom right corner. Looking and attacking: bottom left, next to the panel.
    draw_touch_stick(&touch_joystick_view, scr_w - radius * 5 / 2, scr_h - radius * 5 / 2, radius);
    draw_touch_stick(&touch_look_view, left_reserved + radius * 5 / 2, scr_h - radius * 5 / 2, radius);
    RendererSetDrawFlags(flags);
}

void touch_landview_mark_shown(void)
{
    touch_landview_drawn = true;
    touch_landview_drawn_at = LbTimerClock();
}

TbBool touch_landview_shown(void)
{
    return touch_buttons_wanted && touch_landview_drawn &&
        (LbTimerClock() - touch_landview_drawn_at <= TOUCH_BUTTON_SHOWN_MS);
}

TbBool touch_possession_controls_shown(void)
{
    return touch_buttons_wanted && touch_possession_drawn &&
        (LbTimerClock() - touch_possession_drawn_at <= TOUCH_BUTTON_SHOWN_MS);
}
/******************************************************************************/
#ifdef __cplusplus
}
#endif
