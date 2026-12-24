/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file config_settings.c
 *     List of language-specific strings support.
 * @par Purpose:
 *     Support of configuration files for game strings.
 * @par Comment:
 *     None.
 * @author   Tomasz Lis
 * @date     19 Nov 2011 - 01 Aug 2012
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#include "kfx_memory.h"
#include "pre_inc.h"
#include "config_settings.h"
#include "kfx/display/DisplaySettings.h"
#include "globals.h"
#include "sounds.h"
#include "bflib_basics.h"
#include "bflib_fileio.h"
#include "bflib_dernc.h"
#include "bflib_keybrd.h"
#include "bflib_video.h"
#include "bflib_joyst.h"
#include "frontmenu_options.h"
#include "config.h"
#include "config_compp.h"
#include "front_network.h"
#include "front_input.h"
#include "engine_camera.h"
#include "game_merge.h"
#include "vidmode.h"
#include "value_util.h"
#include <ctype.h>
#include "post_inc.h"

#ifdef __cplusplus
extern "C" {
#endif
/******************************************************************************/
unsigned char i_can_see_levels[] = {30, 45, 60, 254,};
struct GameSettings settings;
static struct GameSettings settings_saved;
static struct ConfigInfo net_config_saved;
static struct ConfigInfo skirmish_config_saved;
/******************************************************************************/

static const struct { unsigned char code; const char *name; } keycode_table[] = {
    { KC_UNASSIGNED,       "UNASSIGNED" },
    { KC_ESCAPE,           "ESCAPE" },
    { KC_1,                "1" },
    { KC_2,                "2" },
    { KC_3,                "3" },
    { KC_4,                "4" },
    { KC_5,                "5" },
    { KC_6,                "6" },
    { KC_7,                "7" },
    { KC_8,                "8" },
    { KC_9,                "9" },
    { KC_0,                "0" },
    { KC_MINUS,            "MINUS" },
    { KC_EQUALS,           "EQUALS" },
    { KC_BACK,             "BACK" },
    { KC_TAB,              "TAB" },
    { KC_Q,                "Q" },
    { KC_W,                "W" },
    { KC_E,                "E" },
    { KC_R,                "R" },
    { KC_T,                "T" },
    { KC_Y,                "Y" },
    { KC_U,                "U" },
    { KC_I,                "I" },
    { KC_O,                "O" },
    { KC_P,                "P" },
    { KC_LBRACKET,         "LBRACKET" },
    { KC_RBRACKET,         "RBRACKET" },
    { KC_RETURN,           "RETURN" },
    { KC_LCONTROL,         "LCONTROL" },
    { KC_A,                "A" },
    { KC_S,                "S" },
    { KC_D,                "D" },
    { KC_F,                "F" },
    { KC_G,                "G" },
    { KC_H,                "H" },
    { KC_J,                "J" },
    { KC_K,                "K" },
    { KC_L,                "L" },
    { KC_SEMICOLON,        "SEMICOLON" },
    { KC_APOSTROPHE,       "APOSTROPHE" },
    { KC_GRAVE,            "GRAVE" },
    { KC_LSHIFT,           "LSHIFT" },
    { KC_BACKSLASH,        "BACKSLASH" },
    { KC_Z,                "Z" },
    { KC_X,                "X" },
    { KC_C,                "C" },
    { KC_V,                "V" },
    { KC_B,                "B" },
    { KC_N,                "N" },
    { KC_M,                "M" },
    { KC_COMMA,            "COMMA" },
    { KC_PERIOD,           "PERIOD" },
    { KC_SLASH,            "SLASH" },
    { KC_RSHIFT,           "RSHIFT" },
    { KC_MULTIPLY,         "MULTIPLY" },
    { KC_LALT,             "LALT" },
    { KC_SPACE,            "SPACE" },
    { KC_CAPITAL,          "CAPITAL" },
    { KC_F1,               "F1" },
    { KC_F2,               "F2" },
    { KC_F3,               "F3" },
    { KC_F4,               "F4" },
    { KC_F5,               "F5" },
    { KC_F6,               "F6" },
    { KC_F7,               "F7" },
    { KC_F8,               "F8" },
    { KC_F9,               "F9" },
    { KC_F10,              "F10" },
    { KC_NUMLOCK,          "NUMLOCK" },
    { KC_SCROLL,           "SCROLL" },
    { KC_NUMPAD7,          "NUMPAD7" },
    { KC_NUMPAD8,          "NUMPAD8" },
    { KC_NUMPAD9,          "NUMPAD9" },
    { KC_SUBTRACT,         "SUBTRACT" },
    { KC_NUMPAD4,          "NUMPAD4" },
    { KC_NUMPAD5,          "NUMPAD5" },
    { KC_NUMPAD6,          "NUMPAD6" },
    { KC_ADD,              "ADD" },
    { KC_NUMPAD1,          "NUMPAD1" },
    { KC_NUMPAD2,          "NUMPAD2" },
    { KC_NUMPAD3,          "NUMPAD3" },
    { KC_NUMPAD0,          "NUMPAD0" },
    { KC_DECIMAL,          "DECIMAL" },
    { KC_F11,              "F11" },
    { KC_F12,              "F12" },
    { KC_NUMPADENTER,      "NUMPADENTER" },
    { KC_RCONTROL,         "RCONTROL" },
    { KC_DIVIDE,           "DIVIDE" },
    { KC_RALT,             "RALT" },
    { KC_HOME,             "HOME" },
    { KC_UP,               "UP" },
    { KC_PGUP,             "PGUP" },
    { KC_LEFT,             "LEFT" },
    { KC_RIGHT,            "RIGHT" },
    { KC_END,              "END" },
    { KC_DOWN,             "DOWN" },
    { KC_PGDOWN,           "PGDOWN" },
    { KC_INSERT,           "INSERT" },
    { KC_DELETE,           "DELETE" },
    { KC_MOUSE9,           "MOUSE9" },
    { KC_MOUSE8,           "MOUSE8" },
    { KC_MOUSE7,           "MOUSE7" },
    { KC_MOUSE6,           "MOUSE6" },
    { KC_MOUSE5,           "MOUSE5" },
    { KC_MOUSE4,           "MOUSE4" },
    { KC_MOUSE3,           "MOUSE3" },
    { KC_MOUSE2,           "MOUSE2" },
    { KC_MOUSE1,           "MOUSE1" },
    { KC_MOUSEWHEEL_DOWN,  "MOUSEWHEEL_DOWN" },
    { KC_MOUSEWHEEL_UP,    "MOUSEWHEEL_UP" },
    { KC_MOUSEWHEEL_LEFT,  "MOUSEWHEEL_LEFT" },
    { KC_MOUSEWHEEL_RIGHT, "MOUSEWHEEL_RIGHT" },
};
#define KEYCODE_TABLE_SIZE ((int)(sizeof(keycode_table)/sizeof(keycode_table[0])))

static const struct { TbControllerButtons button; const char *name; } controller_button_table[] = {
    { CBtn_A,              "A" },
    { CBtn_B,              "B" },
    { CBtn_X,              "X" },
    { CBtn_Y,              "Y" },
    { CBtn_BACK,           "BACK" },
    { CBtn_START,          "START" },
    { CBtn_LEFTSTICK,      "LEFTSTICK" },
    { CBtn_RIGHTSTICK,     "RIGHTSTICK" },
    { CBtn_LEFTSHOULDER,   "LEFTSHOULDER" },
    { CBtn_RIGHTSHOULDER,  "RIGHTSHOULDER" },
    { CBtn_DPAD_UP,        "DPAD_UP" },
    { CBtn_DPAD_DOWN,      "DPAD_DOWN" },
    { CBtn_DPAD_LEFT,      "DPAD_LEFT" },
    { CBtn_DPAD_RIGHT,     "DPAD_RIGHT" },
    { CBtn_MISC1,          "MISC1" },
    { CBtn_PADDLE1,        "PADDLE1" },
    { CBtn_PADDLE2,        "PADDLE2" },
    { CBtn_PADDLE3,        "PADDLE3" },
    { CBtn_PADDLE4,        "PADDLE4" },
    { CBtn_TOUCHPAD,       "TOUCHPAD" },
    { CBtn_L2,             "L2" },
    { CBtn_R2,             "R2" },
    { CBtn_LS_UP,          "LS_UP" },
    { CBtn_LS_DOWN,        "LS_DOWN" },
    { CBtn_LS_LEFT,        "LS_LEFT" },
    { CBtn_LS_RIGHT,       "LS_RIGHT" },
    { CBtn_RS_UP,          "RS_UP" },
    { CBtn_RS_DOWN,        "RS_DOWN" },
    { CBtn_RS_LEFT,        "RS_LEFT" },
    { CBtn_RS_RIGHT,       "RS_RIGHT" },
};
#define CONTROLLER_BUTTON_TABLE_SIZE ((int)(sizeof(controller_button_table)/sizeof(controller_button_table[0])))

static const char *keycode_to_name(unsigned char code)
{
    for (int i = 0; i < KEYCODE_TABLE_SIZE; i++)
        if (keycode_table[i].code == code)
            return keycode_table[i].name;
    return "UNASSIGNED";
}

static unsigned char name_to_keycode(const char *name)
{
    for (int i = 0; i < KEYCODE_TABLE_SIZE; i++)
        if (strcmp(keycode_table[i].name, name) == 0)
            return keycode_table[i].code;
    return KC_UNASSIGNED;
}

static void kmod_to_name(unsigned char mods, char *buf, size_t buflen)
{
    int len = 0;
    unsigned char flags = mods & (KMod_SHIFT | KMod_CONTROL | KMod_ALT);

    if (buflen == 0)
        return;

    if (flags == KMod_NONE)
    {
        snprintf(buf, buflen, "NONE");
        return;
    }

    buf[0] = '\0';
    if ((flags & KMod_SHIFT) != 0)
        len += snprintf(buf + len, buflen - len, "%sSHIFT", (len > 0) ? "|" : "");
    if ((flags & KMod_CONTROL) != 0)
        len += snprintf(buf + len, buflen - len, "%sCTRL", (len > 0) ? "|" : "");
    if ((flags & KMod_ALT) != 0)
        snprintf(buf + len, buflen - len, "%sALT", (len > 0) ? "|" : "");
}

static unsigned char name_to_kmod(const char *name)
{
    unsigned char mods = KMod_NONE;
    char token[16];
    int token_len = 0;

    if (name == NULL)
        return mods;

    for (const char *p = name;; p++)
    {
        unsigned char c = (unsigned char)(*p);
        TbBool token_end = (c == '\0' || c == '|' || c == '+' || c == ',' || isspace(c));

        if (!token_end)
        {
            if (token_len < (int)sizeof(token) - 1)
                token[token_len++] = (char)toupper(c);
            continue;
        }

        if (token_len > 0)
        {
            token[token_len] = '\0';
            if (strcmp(token, "SHIFT") == 0)
                mods |= KMod_SHIFT;
            else if (strcmp(token, "CTRL") == 0)
                mods |= KMod_CONTROL;
            else if (strcmp(token, "ALT") == 0)
                mods |= KMod_ALT;
            token_len = 0;
        }

        if (c == '\0')
            break;
    }

    return mods;
}

static void controller_buttons_to_name(TbControllerButtons buttons, char *buf, size_t buflen)
{
    size_t len = 0;

    if (buflen == 0)
        return;

    if (buttons == CBtn_NONE)
    {
        snprintf(buf, buflen, "NONE");
        return;
    }

    buf[0] = '\0';
    for (int i = 0; i < CONTROLLER_BUTTON_TABLE_SIZE; i++)
    {
        int written;

        if ((buttons & controller_button_table[i].button) == 0)
            continue;

        if (len >= buflen)
            break;

        written = snprintf(buf + len, buflen - len, "%s%s", (len > 0) ? "|" : "", controller_button_table[i].name);
        if (written < 0)
            break;
        if ((size_t)written >= buflen - len)
        {
            len = buflen;
            break;
        }
        len += (size_t)written;
    }

    if (len == 0)
        snprintf(buf, buflen, "NONE");
}

static TbControllerButtons name_to_controller_buttons(const char *name)
{
    TbControllerButtons buttons = CBtn_NONE;
    char token[32];
    int token_len = 0;

    if (name == NULL)
        return buttons;

    for (const char *p = name;; p++)
    {
        unsigned char c = (unsigned char)(*p);
        TbBool token_end = (c == '\0' || c == '|' || c == '+' || c == ',' || isspace(c));

        if (!token_end)
        {
            if (token_len < (int)sizeof(token) - 1)
                token[token_len++] = (char)toupper(c);
            continue;
        }

        if (token_len > 0)
        {
            token[token_len] = '\0';
            if (strcmp(token, "NONE") != 0)
            {
                for (int i = 0; i < CONTROLLER_BUTTON_TABLE_SIZE; i++)
                {
                    if (strcmp(token, controller_button_table[i].name) == 0)
                    {
                        buttons |= controller_button_table[i].button;
                        break;
                    }
                }
            }
            token_len = 0;
        }

        if (c == '\0')
            break;
    }

    return buttons;
}

static void escape_toml_string(char *dst, size_t dst_size, const char *src)
{
    size_t len = 0;
    for (; *src != '\0' && len + 2 < dst_size; src++) {
        if ((unsigned char)*src < ' ' || *src == 0x7F) {
            continue;
        }
        if (*src == '"' || *src == '\\') {
            dst[len++] = '\\';
        }
        dst[len++] = *src;
    }
    dst[len] = '\0';
}

#ifdef __cplusplus
}
#endif
/******************************************************************************/
void setup_default_settings(void)
{
    settings.video_detail_level            = 0;
    settings.video_shadows                 = 4;
    settings.view_distance                 = 3;
    settings.video_rotate_mode             = 0;
    settings.video_textures                = 1;
    settings.video_cluedo_mode             = 0;
    settings.sound_volume                  = 127;
    settings.music_volume                  = 90;
    settings.movie_volume                  = 127;
    settings.roomflags_on                  = 1;
    settings.gamma_correction              = 0;
    settings.display_resolution_index      = 0;
    settings.tooltips_on                   = true;
    settings.first_person_move_invert      = 0;
    settings.first_person_move_sensitivity = 6;
    settings.minimap_zoom                  = 256;
    settings.isometric_view_zoom_level     = 8192;
    settings.frontview_zoom_level          = FRONTVIEW_CAMERA_ZOOM_MAX;
    settings.mentor_volume                 = 127;
    settings.isometric_tilt                = CAMERA_TILT_DEFAULT;
    settings.highlight_mode                = false;
    settings.computer_assistant_kind       = DEFAULT_COMPUTER_ASSIST;
    settings.reconnect_token               = 0;
    net_config_info                        = default_net_config_info;
    skirmish_config_info                   = default_skirmish_config_info;

    for (int i = 0; i < GAME_KEYS_COUNT; i++)
    {
        settings.kbkeys[i].code = game_key_settings[i].default_code;
        settings.kbkeys[i].mods = game_key_settings[i].default_mods;
        settings.kbkeys[i].controller_buttons = game_key_settings[i].default_controller_buttons;
    }
}

TbBool load_settings(void)
{
    SYNCDBG(6,"Starting");
    setup_default_settings();

    char *fname = prepare_file_path(FGrp_Save, "settings.toml");
    VALUE root;
    if (!load_toml_file(fname, &root, CnfLd_IgnoreErrors))
    {
        save_settings();
        settings_saved = settings;
        net_config_saved = net_config_info;
        skirmish_config_saved = skirmish_config_info;
        return false;
    }

    VALUE *vsec;
    VALUE *val;

    /* [video] */
    vsec = value_dict_get(&root, "video");
    if (vsec)
    {
        val = value_dict_get(vsec, "detail_level");
        if (val && value_type(val) == VALUE_INT32) settings.video_detail_level = (unsigned char)value_int32(val);
        val = value_dict_get(vsec, "shadows");
        if (val && value_type(val) == VALUE_INT32) settings.video_shadows = (unsigned char)value_int32(val);
        val = value_dict_get(vsec, "view_distance");
        if (val && value_type(val) == VALUE_INT32) settings.view_distance = (unsigned char)value_int32(val);
        val = value_dict_get(vsec, "rotate_mode");
        if (val && value_type(val) == VALUE_INT32) settings.video_rotate_mode = (unsigned char)value_int32(val);
        val = value_dict_get(vsec, "textures");
        if (val && value_type(val) == VALUE_INT32) settings.video_textures = (unsigned char)value_int32(val);
        val = value_dict_get(vsec, "cluedo_mode");
        if (val && value_type(val) == VALUE_INT32) settings.video_cluedo_mode = (unsigned char)value_int32(val);
        val = value_dict_get(vsec, "gamma_correction");
        if (val && value_type(val) == VALUE_INT32) settings.gamma_correction = (unsigned short)value_int32(val);
        val = value_dict_get(vsec, "roomflags_on");
        if (val && value_type(val) == VALUE_INT32) settings.roomflags_on = (unsigned char)value_int32(val);
        val = value_dict_get(vsec, "display_resolution_index");
        if (!val) val = value_dict_get(vsec, "switching_vidmodes_index");
        if (val && value_type(val) == VALUE_INT32) settings.display_resolution_index = value_int32(val);
    }

    /* [audio] */
    vsec = value_dict_get(&root, "audio");
    if (vsec)
    {
        val = value_dict_get(vsec, "sound_volume");
        if (val && value_type(val) == VALUE_INT32) settings.sound_volume = (unsigned char)value_int32(val);
        val = value_dict_get(vsec, "music_volume");
        if (val && value_type(val) == VALUE_INT32) settings.music_volume = (unsigned char)value_int32(val);
        val = value_dict_get(vsec, "movie_volume");
        if (val && value_type(val) == VALUE_INT32) settings.movie_volume = (unsigned char)value_int32(val);
        val = value_dict_get(vsec, "mentor_volume");
        if (val && value_type(val) == VALUE_INT32) settings.mentor_volume = (long)value_int32(val);
    }

    /* [display] */
    vsec = value_dict_get(&root, "display");
    if (vsec)
    {
        val = value_dict_get(vsec, "minimap_zoom");
        if (val && value_type(val) == VALUE_INT32) settings.minimap_zoom = (unsigned int)value_int32(val);
        val = value_dict_get(vsec, "isometric_view_zoom_level");
        if (val && value_type(val) == VALUE_INT32) settings.isometric_view_zoom_level = (unsigned long)value_int32(val);
        val = value_dict_get(vsec, "frontview_zoom_level");
        if (val && value_type(val) == VALUE_INT32) settings.frontview_zoom_level = (unsigned long)value_int32(val);
        val = value_dict_get(vsec, "isometric_tilt");
        if (val && value_type(val) == VALUE_INT32) settings.isometric_tilt = value_int32(val);
        val = value_dict_get(vsec, "tooltips_on");
        if (val) settings.tooltips_on = (TbBool)value_coerce_bool(val);
        val = value_dict_get(vsec, "highlight_mode");
        if (val) settings.highlight_mode = (TbBool)value_coerce_bool(val);
    }

    /* [gameplay] */
    vsec = value_dict_get(&root, "gameplay");
    if (vsec)
    {
        val = value_dict_get(vsec, "first_person_move_invert");
        if (val && value_type(val) == VALUE_INT32) settings.first_person_move_invert = (unsigned char)value_int32(val);
        val = value_dict_get(vsec, "first_person_move_sensitivity");
        if (val && value_type(val) == VALUE_INT32) settings.first_person_move_sensitivity = (unsigned char)value_int32(val);
        val = value_dict_get(vsec, "computer_assistant_kind");
        if (val && value_type(val) == VALUE_INT32) settings.computer_assistant_kind = (uint8_t)clamp(value_int32(val), 0, COMPUTER_ASSIST_TYPES_COUNT);
    }

    /* [keys] */
    vsec = value_dict_get(&root, "keys");
    if (vsec)
    {
        for (int i = 0; i < GAME_KEYS_COUNT; i++)
        {
            val = value_dict_get(vsec, game_key_settings[i].toml_name);
            if (val && value_type(val) == VALUE_DICT)
            {
                VALUE *vcode = value_dict_get(val, "code");
                VALUE *vmods = value_dict_get(val, "mods");
                VALUE *vcontroller_buttons = value_dict_get(val, "controller_buttons");
                if (vcode && value_type(vcode) == VALUE_STRING)
                    settings.kbkeys[i].code = name_to_keycode(value_string(vcode));
                if (vmods && value_type(vmods) == VALUE_STRING)
                    settings.kbkeys[i].mods = name_to_kmod(value_string(vmods));
                if (vcontroller_buttons)
                {
                    if (value_type(vcontroller_buttons) == VALUE_STRING)
                        settings.kbkeys[i].controller_buttons = name_to_controller_buttons(value_string(vcontroller_buttons));
                    else if (value_type(vcontroller_buttons) == VALUE_INT32)
                        settings.kbkeys[i].controller_buttons = (TbControllerButtons)(unsigned int)value_int32(vcontroller_buttons);
                }
            }
        }
    }

    /* [network] */
    vsec = value_dict_get(&root, "network");
    if (vsec)
    {
        val = value_dict_get(vsec, "player_name");
        if (val && value_type(val) == VALUE_STRING) snprintf(net_config_info.net_player_name, sizeof(net_config_info.net_player_name), "%s", value_string(val));
        val = value_dict_get(vsec, "lobby_name");
        if (val && value_type(val) == VALUE_STRING) snprintf(net_config_info.net_lobby_name, sizeof(net_config_info.net_lobby_name), "%s", value_string(val));
        val = value_dict_get(vsec, "max_players");
        if (val && value_type(val) == VALUE_INT32) net_config_info.max_players = (uint8_t)clamp(value_int32(val), MIN_NET_USERS, MAX_NET_USERS);
        val = value_dict_get(vsec, "spectators_enabled");
        if (val) net_config_info.spectators_enabled = value_coerce_bool(val);
        val = value_dict_get(vsec, "spectator_chat");
        if (val) net_config_info.spectator_chat = value_coerce_bool(val);
        val = value_dict_get(vsec, "computer_players");
        if (val) net_config_info.computer_players = value_coerce_bool(val);
        val = value_dict_get(vsec, "cheats_enabled");
        if (val) net_config_info.cheats_enabled = value_coerce_bool(val);
        val = value_dict_get(vsec, "computer_assistant");
        if (val) net_config_info.computer_assistant = value_coerce_bool(val);
        val = value_dict_get(vsec, "reconnect_token");
        if (val && value_type(val) == VALUE_STRING) settings.reconnect_token = strtoull(value_string(val), NULL, 16);
    }

    vsec = value_dict_get(&root, "skirmish");
    if (vsec) {
        val = value_dict_get(vsec, "max_players");
        if (val && value_type(val) == VALUE_INT32) skirmish_config_info.max_players = (uint8_t)clamp(value_int32(val), MIN_NET_USERS, MAX_NET_USERS);
    }

    value_fini(&root);

    // sanity checks
    settings.video_shadows = clamp(settings.video_shadows, 0, 3);
    settings.view_distance = clamp(settings.view_distance, 0, 3);
    settings.video_rotate_mode = clamp(settings.video_rotate_mode, 0, 2);
    settings.video_textures = clamp(settings.video_textures, 0, 1);
    settings.video_cluedo_mode = clamp(settings.video_cluedo_mode, 0, 1);
    settings.mentor_volume = clamp(settings.mentor_volume, 0, FULL_LOUDNESS);
    settings.gamma_correction = clamp(settings.gamma_correction, 0, GAMMA_LEVELS_COUNT);
    if (settings.display_resolution_index < 0) settings.display_resolution_index = 0;
    DisplaySettings_SetListPosition(settings.display_resolution_index);
    settings.minimap_zoom = clamp(settings.minimap_zoom, 256, 2048);
    settings.isometric_view_zoom_level = clamp(settings.isometric_view_zoom_level, CAMERA_ZOOM_MIN, CAMERA_ZOOM_MAX);
    settings.frontview_zoom_level = clamp(settings.frontview_zoom_level, FRONTVIEW_CAMERA_ZOOM_MIN, FRONTVIEW_CAMERA_ZOOM_MAX);
    settings.isometric_tilt = clamp(settings.isometric_tilt, CAMERA_TILT_MIN, CAMERA_TILT_MAX);
    settings.highlight_mode = clamp(settings.highlight_mode, false, true);
    settings_saved = settings;
    net_config_saved = net_config_info;
    skirmish_config_saved = skirmish_config_info;
    return true;
}

short save_settings(void)
{
    if (memcmp(&settings, &settings_saved, sizeof(settings)) == 0 && memcmp(&net_config_info, &net_config_saved, sizeof(net_config_info)) == 0
     && memcmp(&skirmish_config_info, &skirmish_config_saved, sizeof(skirmish_config_info)) == 0)
        return true;

    char *fname = prepare_file_path(FGrp_Save, "settings.toml");

    char *buf = (char *)malloc(16384);
    if (!buf) return false;
    int len = 0;
    int maxlen = 16384;
#define TOSAVE(...) len += snprintf(buf + len, maxlen - len, __VA_ARGS__)

    TOSAVE("# This file gets written by the game automatically.\n");
    TOSAVE("# Do not edit manually unless you know what you're doing.\n");
    TOSAVE("[video]\n");
    TOSAVE("detail_level = %d\n", (int)settings.video_detail_level);
    TOSAVE("shadows = %d\n", (int)settings.video_shadows);
    TOSAVE("view_distance = %d\n", (int)settings.view_distance);
    TOSAVE("rotate_mode = %d\n", (int)settings.video_rotate_mode);
    TOSAVE("textures = %d\n", (int)settings.video_textures);
    TOSAVE("cluedo_mode = %d\n", (int)settings.video_cluedo_mode);
    TOSAVE("gamma_correction = %d\n", (int)settings.gamma_correction);
    TOSAVE("roomflags_on = %d\n", (int)settings.roomflags_on);
    TOSAVE("display_resolution_index = %d\n", settings.display_resolution_index);
    TOSAVE("\n[audio]\n");
    TOSAVE("sound_volume = %d\n", (int)settings.sound_volume);
    TOSAVE("music_volume = %d\n", (int)settings.music_volume);
    TOSAVE("movie_volume = %d\n", (int)settings.movie_volume);
    TOSAVE("mentor_volume = %ld\n", settings.mentor_volume);
    TOSAVE("\n[display]\n");
    TOSAVE("minimap_zoom = %u\n", settings.minimap_zoom);
    TOSAVE("isometric_view_zoom_level = %lu\n", settings.isometric_view_zoom_level);
    TOSAVE("frontview_zoom_level = %lu\n", settings.frontview_zoom_level);
    TOSAVE("isometric_tilt = %d\n", settings.isometric_tilt);
    TOSAVE("tooltips_on = %s\n", settings.tooltips_on ? "true" : "false");
    TOSAVE("highlight_mode = %s\n", settings.highlight_mode ? "true" : "false");
    TOSAVE("\n[gameplay]\n");
    TOSAVE("first_person_move_invert = %d\n", (int)settings.first_person_move_invert);
    TOSAVE("first_person_move_sensitivity = %d\n", (int)settings.first_person_move_sensitivity);
    TOSAVE("computer_assistant_kind = %d\n", (int)settings.computer_assistant_kind);
    TOSAVE("\n[keys]\n");
    for (int i = 0; i < GAME_KEYS_COUNT; i++)
    {
        char mods_buf[32];
        char controller_buttons_buf[512];
        kmod_to_name(settings.kbkeys[i].mods, mods_buf, sizeof(mods_buf));
        controller_buttons_to_name(settings.kbkeys[i].controller_buttons, controller_buttons_buf, sizeof(controller_buttons_buf));
        TOSAVE("%s = { code = \"%s\", mods = \"%s\", controller_buttons = \"%s\" }\n",
            game_key_settings[i].toml_name,
            keycode_to_name(settings.kbkeys[i].code),
            mods_buf,
            controller_buttons_buf);
    }
    char player_name[2 * sizeof(net_config_info.net_player_name)];
    char lobby_name[2 * sizeof(net_config_info.net_lobby_name)];
    escape_toml_string(player_name, sizeof(player_name), net_config_info.net_player_name);
    escape_toml_string(lobby_name, sizeof(lobby_name), net_config_info.net_lobby_name);
    TOSAVE("\n[network]\n");
    TOSAVE("player_name = \"%s\"\n", player_name);
    TOSAVE("lobby_name = \"%s\"\n", lobby_name);
    TOSAVE("max_players = %d\n", (int)net_config_info.max_players);
    TOSAVE("spectators_enabled = %d\n", (int)net_config_info.spectators_enabled);
    TOSAVE("spectator_chat = %d\n", (int)net_config_info.spectator_chat);
    TOSAVE("computer_players = %d\n", (int)net_config_info.computer_players);
    TOSAVE("cheats_enabled = %d\n", (int)net_config_info.cheats_enabled);
    TOSAVE("computer_assistant = %d\n", (int)net_config_info.computer_assistant);
    TOSAVE("reconnect_token = \"%016llx\"\n", (unsigned long long)settings.reconnect_token);
    TOSAVE("\n[skirmish]\n");
    TOSAVE("max_players = %d\n", (int)skirmish_config_info.max_players);
#undef TOSAVE

    LbFileSaveAt(fname, buf, len);
    free(buf);
    settings_saved = settings;
    net_config_saved = net_config_info;
    skirmish_config_saved = skirmish_config_info;
    return true;
}

int get_max_i_can_see_from_settings(void)
{
    return i_can_see_levels[settings.view_distance % 4];
}
/******************************************************************************/
