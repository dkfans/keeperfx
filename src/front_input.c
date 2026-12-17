/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file front_input.c
 *     Front-end user keyboard and mouse input.
 * @par Purpose:
 *     Reacts on events by creating packets or directly modifying various parameters.
 * @par Comment:
 *     None.
 * @author   Tomasz Lis
 * @date     20 Jan 2009 - 09 Aug 2014
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "observer.h"
#include "front_input.h"

#include "globals.h"
#include "bflib_basics.h"
#include "bflib_planar.h"
#include "bflib_joyst.h"
#include "bflib_video.h"
#include "bflib_keybrd.h"
#include "bflib_mouse.h"
#include "bflib_sprfnt.h"
#include "bflib_datetm.h"
#include "bflib_fileio.h"
#include "net_exchange_common.h"
#include "net_exchange_gameplay.h"
#include "net_game.h"
#include "net_spectator.h"
#include "net_lobby.h"
#include "bflib_inputctrl.h"
#include "bflib_sound.h"
#include "config_sounds.h"
#include "bflib_sndlib.h"
#include "bflib_joyst.h"
#include "kjm_input.h"
#include "frontend.h"
#include "frontmenu_ingame_tabs.h"
#include "frontmenu_ingame_map.h"
#include "frontmenu_ingame_evnt.h"
#include "scrcapt.h"
#include "player_instances.h"
#include "config_players.h"
#include "config_creature.h"
#include "config_terrain.h"
#include "config_trapdoor.h"
#include "creature_instances.h"
#include "creature_states.h"
#include "gui_boxmenu.h"
#include "gui_frontmenu.h"
#include "gui_touch_buttons.h"
#include "gui_frontbtns.h"
#include "gui_tooltips.h"
#include "gui_topmsg.h"
#include "gui_parchment.h"
#include "power_hand.h"
#include "thing_creature.h"
#include "thing_shots.h"
#include "thing_traps.h"
#include "room_workshop.h"
#include "kjm_input.h"
#include "config_settings.h"
#include "config_keeperfx.h"
#include "game_legacy.h"
#include "spdigger_stack.h"
#include "room_graveyard.h"
#include "gui_soundmsgs.h"
#include "creature_states_spdig.h"
#include "room_data.h"
#include "map_blocks.h"
#include "local_camera.h"
#include "local_hand.h"
#include "local_possession.h"
#include "packets.h"
#include "vidmode.h"
#include "replay.h"
#include "replay_rewind.h"
#include "roomspace_input.h"
#include "console_cmd.h"
#include "engine_redraw.h"
#include "timer.h"

#include "keeperfx.hpp"

#include <math.h>
#include "kfx/input/CameraGesture.h"
#include "post_inc.h"

#ifdef __cplusplus
extern "C" {
#endif
/******************************************************************************/

unsigned short const zoom_key_room_order[] =
    {RoK_TREASURE, RoK_LIBRARY, RoK_LAIR, RoK_PRISON,
     RoK_TORTURE, RoK_TRAINING, RoK_DUNGHEART, RoK_WORKSHOP,
     RoK_SCAVENGER, RoK_TEMPLE, RoK_GRAVEYARD, RoK_BARRACKS,
     RoK_GARDEN, RoK_GUARDPOST, RoK_BRIDGE, RoK_ENTRANCE, RoK_NONE,};

// define the current GUI layer as the default
struct GuiLayer gui_layer = {GuiLayer_Default};

static TbBool first_person_see_item_desc = false;

static TbBool move_camera_this_turn;
static unsigned char left_click_modifier_values;

static int32_t my_mouse_x;
static int32_t my_mouse_y;

long old_mx;
long old_my;

enum ZoomToMouseOptions zoom_to_mouse_option = ZoomToMouse_Never;
enum RotateAroundMouseOptions rotate_around_mouse_option = RotateAroundMouse_Never;

const struct GamekeySettings game_key_settings[GAME_KEYS_COUNT] = {
    {"MoveUp",                GUIStr_CtrlUp,                  KC_W, KMod_NONE,               CBtn_LS_UP,               BMV_Visible,        },       // Gkey_MoveUp
    {"MoveDown",              GUIStr_CtrlDown,                KC_S, KMod_NONE,               CBtn_LS_DOWN,             BMV_Visible,        },       // Gkey_MoveDown
    {"MoveLeft",              GUIStr_CtrlLeft,                KC_A, KMod_NONE,               CBtn_LS_LEFT,             BMV_Visible,        },       // Gkey_MoveLeft
    {"MoveRight",             GUIStr_CtrlRight,               KC_D, KMod_NONE,               CBtn_LS_RIGHT,            BMV_Visible,        },       // Gkey_MoveRight
    {"RotateMod",             GUIStr_CtrlRotate,              KC_LCONTROL, KMod_NONE,        CBtn_B,                   BMV_Visible,        },       // Gkey_RotateMod
    {"SpeedMod",              GUIStr_CtrlSpeed,               KC_LSHIFT, KMod_NONE,          CBtn_A,                   BMV_Visible,        },       // Gkey_SpeedMod
    {"RotateCW",              GUIStr_CtrlRotateLeft,          KC_DELETE, KMod_NONE,          CBtn_A|CBtn_DPAD_LEFT,    BMV_Visible,        },       // Gkey_RotateCW
    {"RotateCCW",             GUIStr_CtrlRotateRight,         KC_PGDOWN, KMod_NONE,          CBtn_A|CBtn_DPAD_RIGHT,   BMV_Visible,        },       // Gkey_RotateCCW
    {"ZoomIn",                GUIStr_CtrlZoomIn,              KC_HOME, KMod_NONE,            CBtn_A|CBtn_DPAD_UP,      BMV_Visible,        },       // Gkey_ZoomIn
    {"ZoomOut",               GUIStr_CtrlZoomOut,             KC_END, KMod_NONE,             CBtn_A|CBtn_DPAD_DOWN,    BMV_Visible,        },       // Gkey_ZoomOut
    {"ZoomRoomTreasure",      CpgStr_RoomKind1+0,             KC_T, KMod_NONE,               CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomRoomTreasure
    {"ZoomRoomLibrary",       CpgStr_RoomKind1+1,             KC_L, KMod_NONE,               CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomRoomLibrary
    {"ZoomRoomLair",          CpgStr_RoomKind1+2,             KC_L, KMod_SHIFT,              CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomRoomLair
    {"ZoomRoomPrison",        CpgStr_RoomKind1+3,             KC_P, KMod_SHIFT,              CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomRoomPrison
    {"ZoomRoomTorture",       CpgStr_RoomKind1+4,             KC_T, KMod_ALT,                CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomRoomTorture
    {"ZoomRoomTraining",      CpgStr_RoomKind1+5,             KC_T, KMod_SHIFT,              CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomRoomTraining
    {"ZoomRoomHeart",         CpgStr_RoomKind1+6,             KC_H, KMod_NONE,               CBtn_Y,                   BMV_Visible,        },       // Gkey_ZoomRoomHeart
    {"ZoomRoomWorkshop",      CpgStr_RoomKind1+7,             KC_W, KMod_ALT,                CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomRoomWorkshop
    {"ZoomRoomScavenger",     CpgStr_RoomKind1+8,             KC_S, KMod_ALT,                CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomRoomScavenger
    {"ZoomRoomTemple",        CpgStr_RoomKind1+9,             KC_T, KMod_CONTROL,            CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomRoomTemple
    {"ZoomRoomGraveyard",     CpgStr_RoomKind1+10,            KC_G, KMod_NONE,               CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomRoomGraveyard
    {"ZoomRoomBarracks",      CpgStr_RoomKind1+11,            KC_B, KMod_NONE,               CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomRoomBarracks
    {"ZoomRoomHatchery",      CpgStr_RoomKind1+12,            KC_H, KMod_SHIFT,              CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomRoomHatchery
    {"ZoomRoomGuardPost",     CpgStr_RoomKind1+13,            KC_G, KMod_SHIFT,              CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomRoomGuardPost
    {"ZoomRoomBridge",        CpgStr_RoomKind1+14,            KC_B, KMod_SHIFT,              CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomRoomBridge
    {"ZoomRoomPortal",        CpgStr_RoomKind2,               KC_P, KMod_CONTROL,            CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomRoomPortal
    {"ZoomToFight",           GUIStr_StateFight,              KC_F, KMod_NONE,               CBtn_X,                   BMV_Visible,        },       // Gkey_ZoomToFight
    {"ZoomCrAnnoyed",         GUIStr_StateAnnoyed,            KC_A, KMod_ALT,                CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomCrAnnoyed
    {"CrtrContrlMod",         CpgStr_PowerKind1,              KC_LSHIFT, KMod_NONE,          CBtn_A,                   BMV_Visible,        },       // Gkey_CrtrContrlMod
    {"CrtrQueryMod",          GUIStr_Query,                   KC_Q, KMod_NONE,               CBtn_NONE,                BMV_Visible,        },       // Gkey_CrtrQueryMod
    {"DumpToOldPos",          GUIStr_UndoPickup,              KC_BACK, KMod_NONE,            CBtn_NONE,                BMV_Visible,        },       // Gkey_DumpToOldPos
    {"TogglePause",           GUIStr_Pause,                   KC_P, KMod_NONE,               CBtn_NONE,                BMV_Visible,        },       // Gkey_TogglePause
    {"SwitchToMap",           GUIStr_Map,                     KC_M, KMod_NONE,               CBtn_LEFTSTICK,           BMV_Visible,        },       // Gkey_SwitchToMap
    {"ToggleMessage",         GUIStr_ToggleMessage,           KC_E, KMod_NONE,               CBtn_NONE,                BMV_Visible,        },       // Gkey_ToggleMessage
    {"SnapCamera",            GUIStr_SnapCamera,              KC_MOUSE3, KMod_NONE,          CBtn_NONE,                BMV_Visible,        },       // Gkey_SnapCamera
    {"BestRoomSpace",         GUIStr_BestRoomSpace,           KC_LSHIFT, KMod_NONE,          CBtn_A,                   BMV_Visible,        },       // Gkey_BestRoomSpace
    {"SquareRoomSpace",       GUIStr_SquareRoomSpace,         KC_LCONTROL, KMod_NONE,        CBtn_B,                   BMV_Visible,        },       // Gkey_SquareRoomSpace
    {"RoomSpaceIncSize",      GUIStr_RoomSpaceIncrease,       KC_MOUSEWHEEL_DOWN, KMod_NONE, CBtn_NONE,                BMV_Visible,        },       // Gkey_RoomSpaceIncSize
    {"RoomSpaceDecSize",      GUIStr_RoomSpaceDecrease,       KC_MOUSEWHEEL_UP, KMod_NONE,   CBtn_NONE,                BMV_Visible,        },       // Gkey_RoomSpaceDecSize
    {"SellTrapOnSubtile",     GUIStr_SellTrapOnSubtile,       KC_LALT, KMod_NONE,            CBtn_NONE,                BMV_Visible,        },       // Gkey_SellTrapOnSubtile
    {"TiltUp",                GUIStr_CtrlTiltUp,              KC_PGUP, KMod_SHIFT,           CBtn_NONE,                BMV_Visible,        },       // Gkey_TiltUp
    {"TiltDown",              GUIStr_CtrlTiltDown,            KC_PGDOWN, KMod_SHIFT,         CBtn_NONE,                BMV_Visible,        },       // Gkey_TiltDown
    {"TiltReset",             GUIStr_CtrlTiltReset,           KC_INSERT, KMod_SHIFT,         CBtn_NONE,                BMV_Visible,        },       // Gkey_TiltReset
    {"Ascend",                GUIStr_CtrlAscend,              KC_X, KMod_NONE,               CBtn_NONE,                BMV_Visible,        },       // Gkey_Ascend
    {"Descend",               GUIStr_CtrlDescend,             KC_Z, KMod_NONE,               CBtn_NONE,                BMV_Visible,        },       // Gkey_Descend
    {"ScreenRecord",          GUIStr_ScreenRecord,            KC_M, KMod_SHIFT,              CBtn_NONE,                BMV_Visible,        },       // Gkey_ScreenRecord,
    {"ScreenShot",            GUIStr_ScreenShot,              KC_C, KMod_SHIFT,              CBtn_NONE,                BMV_Visible,        },       // Gkey_ScreenShot,
    {"FrameSkipIncrease",     GUIStr_FrameSkipIncrease,       KC_ADD, KMod_CONTROL,          CBtn_NONE,                BMV_Visible,        },       // Gkey_FrameSkipIncrease,
    {"FrameSkipDecrease",     GUIStr_FrameSkipDecrease,       KC_SUBTRACT, KMod_CONTROL,     CBtn_NONE,                BMV_Visible,        },       // Gkey_FrameSkipDecrease,
    {"ZoomMinimapIn",         GUIStr_ZoomMinimapIn,           KC_ADD, KMod_NONE,             CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomMinimapIn,
    {"ZoomMinimapOut",        GUIStr_ZoomMinimapOut,          KC_SUBTRACT, KMod_NONE,        CBtn_NONE,                BMV_Visible,        },       // Gkey_ZoomMinimapOut,
    {"ToggleGui",             GUIStr_ToggleGui,               KC_TAB, KMod_NONE,             CBtn_NONE,                BMV_Visible,        },       // Gkey_ToggleGui,
    {"ToggleTooltips",        GUIStr_ToggleTooltips,          KC_F8, KMod_NONE,              CBtn_NONE,                BMV_Visible,        },       // Gkey_ToggleTooltips,
    {"ExitGame",              GUIStr_ExitGame,                KC_X,   KMod_ALT,              CBtn_START|CBtn_BACK,     BMV_Visible,        },       // Gkey_ExitGame,
    {"DisablePacketMode",     GUIStr_DisablePacketMode,       KC_T,   KMod_ALT,              CBtn_NONE,                BMV_Visible,        },       // Gkey_DisablePacketMode,
    {"SwitchScreenRes",       GUIStr_SwitchScreenRes,         KC_R,   KMod_ALT,              CBtn_NONE,                BMV_Visible,        },       // Gkey_SwitchScreenRes,
    {"ToggleConsole",         GUIStr_ToggleConsole,           KC_GRAVE, KMod_NONE,           CBtn_NONE,                BMV_Visible,        },       // Gkey_ToggleConsole,
    {"FinishLevel",           GUIStr_FinishLevel,             KC_SPACE, KMod_NONE,           CBtn_BACK,                BMV_Visible,        },       // Gkey_FinishLevel,
    {"ToggleHeroHealthFlower",GUIStr_ToggleHeroHealthFlowers, KC_F, KMod_ALT,                CBtn_NONE,                BMV_Visible,        },       // Gkey_ToggleHeroHealthFlowers,
    {"TeleportLastWorkroom",  GUIStr_TeleportLastWorkroom,    KC_SEMICOLON, KMod_NONE,       CBtn_NONE,                BMV_Visible,        },       // Gkey_TeleportLastWorkroom,
    {"TeleportCallToArms",    GUIStr_TeleportCallToArms,      KC_SLASH, KMod_NONE,           CBtn_NONE,                BMV_Visible,        },       // Gkey_TeleportCallToArms,
    {"TeleportDefault",       GUIStr_TeleportDefault,         KC_COMMA, KMod_NONE,           CBtn_NONE,                BMV_Visible,        },       // Gkey_TeleportDefault,
    {"CheatMenu1",            GUIStr_MnuUnused,               KC_NUMPADENTER, KMod_NONE,     CBtn_NONE,                BMV_Hidden,         },       // Gkey_CheatMenu1,
    {"CheatMenu2",            GUIStr_MnuUnused,               KC_F12, KMod_NONE,             CBtn_NONE,                BMV_Hidden,         },       // Gkey_CheatMenu2,
    {"LVShowAllEnsigns",      GUIStr_MnuUnused,               KC_F11, KMod_CONTROL,          CBtn_NONE,                BMV_Hidden,         },       // Gkey_LVShowAllEnsigns,
    {"LVNextLevel",           GUIStr_MnuUnused,               KC_F10, KMod_CONTROL,          CBtn_NONE,                BMV_Hidden,         },       // Gkey_LVNextLevel,
    {"LVPrevLevel",           GUIStr_MnuUnused,               KC_F9,  KMod_CONTROL,          CBtn_NONE,                BMV_Hidden,         },       // Gkey_LVPrevLevel,
    //TODO these are currently fixed, as controllers can't be reconfigured yet
    {"NextInstance",          GUIStr_NextInstance,            KC_UNASSIGNED, KMod_NONE,      CBtn_RIGHTSHOULDER,       BMV_ControllerOnly, },       // Gkey_NextInstance,
    {"PrevInstance",          GUIStr_PrevInstance,            KC_UNASSIGNED, KMod_NONE,      CBtn_LEFTSHOULDER,        BMV_ControllerOnly, },       // Gkey_PrevInstance,
    {"ButtonSnapLeft",        GUIStr_Keeper,                  KC_UNASSIGNED, KMod_NONE,      CBtn_DPAD_LEFT,           BMV_ControllerOnly, },       // Gkey_ButtonSnapLeft,
    {"ButtonSnapRight",       GUIStr_Keeper,                  KC_UNASSIGNED, KMod_NONE,      CBtn_DPAD_RIGHT,          BMV_ControllerOnly, },       // Gkey_ButtonSnapRight,
    {"ButtonSnapUp",          GUIStr_Keeper,                  KC_UNASSIGNED, KMod_NONE,      CBtn_DPAD_UP,             BMV_ControllerOnly, },       // Gkey_ButtonSnapUp,
    {"ButtonSnapDown",        GUIStr_Keeper,                  KC_UNASSIGNED, KMod_NONE,      CBtn_DPAD_DOWN,           BMV_ControllerOnly, },       // Gkey_ButtonSnapDown,
    {"PauseMenu",             GUIStr_Keeper,                  KC_UNASSIGNED, KMod_NONE,      CBtn_START,               BMV_ControllerOnly, },       // Gkey_PauseMenu,
    {"LeftClick",             GUIStr_Keeper,                  KC_UNASSIGNED, KMod_NONE,      CBtn_R2,                  BMV_ControllerOnly, },       // Gkey_LeftClick,
    {"RightClick",            GUIStr_Keeper,                  KC_UNASSIGNED, KMod_NONE,      CBtn_L2,                  BMV_ControllerOnly, },       // Gkey_RightClick,
    {"MouseUp",               GUIStr_CtrlUp,                  KC_UNASSIGNED, KMod_NONE,      CBtn_RS_UP,               BMV_ControllerOnly, },       // Gkey_MouseUp
    {"MouseDown",             GUIStr_CtrlDown,                KC_UNASSIGNED, KMod_NONE,      CBtn_RS_DOWN,             BMV_ControllerOnly, },       // Gkey_MouseDown
    {"MouseLeft",             GUIStr_CtrlLeft,                KC_UNASSIGNED, KMod_NONE,      CBtn_RS_LEFT,             BMV_ControllerOnly, },       // Gkey_MouseLeft
    {"MouseRight",            GUIStr_CtrlRight,               KC_UNASSIGNED, KMod_NONE,      CBtn_RS_RIGHT,            BMV_ControllerOnly, },       // Gkey_MouseRight
};



/******************************************************************************/
static void get_dungeon_control_nonaction_inputs(void);
static void get_isometric_view_nonaction_inputs(struct Packet* packet);
static void get_dungeon_small_map_placement(long *x, long *y, long *zoom);
static long get_dungeon_small_map_inputs(struct Packet *pckt);
static void get_front_view_nonaction_inputs(struct Packet* pckt);
static void get_creature_control_nonaction_inputs(void);
static short zoom_shortcuts(void);
static short get_bookmark_inputs(void);
static void process_cheat_mode_selection_inputs(void);
/******************************************************************************/
#ifdef __cplusplus
}
#endif
/******************************************************************************/
static void get_movement_inputs(float* out_movement_x, float* out_movement_y, TbBool ignore_mods)
{
    float movement_x = get_game_key_axis_value(Gkey_MoveRight,ignore_mods) - get_game_key_axis_value(Gkey_MoveLeft,ignore_mods);
    float movement_y = get_game_key_axis_value(Gkey_MoveDown, ignore_mods) - get_game_key_axis_value(Gkey_MoveUp, ignore_mods);

    // Handle horizontal movement - just accumulate for local camera
    float move_mag_x = fabsf(movement_x);
    if (move_mag_x > 0.0f) {
        float curved = move_mag_x * move_mag_x;
        *out_movement_x = (movement_x > 0 ? curved : -curved);
    }
    
    // Handle vertical movement - just accumulate for local camera
    float move_mag_y = fabsf(movement_y);
    if (move_mag_y > 0.0f) {
        float curved = move_mag_y * move_mag_y;
        *out_movement_y = (movement_y > 0 ? curved : -curved);
    }
    *out_movement_x = clamp(*out_movement_x, -1.0f, 1.0f);
    *out_movement_y = clamp(*out_movement_y, -1.0f, 1.0f);
}

static long get_current_gui_layer()
{
    return gui_layer.current_gui_layer;
}

static TbBool set_current_gui_layer(long layer_id)
{
    gui_layer.current_gui_layer = layer_id;
    return true;
}

TbBool check_current_gui_layer(long layer_id)
{
    // Check the current gui layer against the one passed as a parameter
    // Also checks if the passed layer_id is the parent of the current gui layer

    // This is just a basic example, GuiLayer objects should be created with parent properties etc etc

    if (gui_layer.current_gui_layer == layer_id)
    {
        return true;
    }
    else
    {
        // check children
        switch (layer_id)
        {
            case GuiLayer_OneClick:
                switch (gui_layer.current_gui_layer)
                {
                    case GuiLayer_OneClickBridgeBuild:
                        return true;
                    default:
                        return false;
                }
                break;
            default:
                return false;
        }
    }
}

static void update_gui_layer(void)
{
    const struct UserState* ustate = get_local_user_state_prediction();
    // Determine the current/correct GUI Layer to use at this moment

    if ( ((ustate->work_state == PSt_Sell) || (ustate->work_state == PSt_BuildRoom) || (ustate->render_roomspace.highlight_mode))  &&
         (is_game_key_pressed(Gkey_BestRoomSpace, false, true) || is_game_key_pressed(Gkey_SquareRoomSpace, false, true)) )
    {
        if (ustate->render_roomspace.one_click_mode_exclusive)
        {
            // Is the user in "one-click bridge building" mode
            set_current_gui_layer(GuiLayer_OneClickBridgeBuild);
        }
        else
        {
            // Is the user in "one-click" mode (i.e. they are in the build/sell player state, and are pressing the square/automagic button)
            set_current_gui_layer(GuiLayer_OneClick);
        }
    }
    else
    {
        // For now this is equivilent to "old input behaviour"
        set_current_gui_layer(GuiLayer_Default);
    }
}

short game_is_busy_doing_gui_string_input(void)
{
  return (input_button != NULL);
}

int is_game_key_pressed(long key_id, TbBool clear_pressed, TbBool ignore_mods)
{
  int result;
  int i;
  if ((key_id < 0) || (key_id >= GAME_KEYS_COUNT))
    return 0;

  int32_t val = settings.kbkeys[key_id].code;

  if (get_current_gui_layer() == GuiLayer_OneClickBridgeBuild)
  {
    if ( ((key_id == Gkey_RotateMod) || (key_id == Gkey_SpeedMod) || (key_id == Gkey_CrtrContrlMod)) && (
         (settings.kbkeys[key_id].code == settings.kbkeys[Gkey_BestRoomSpace].code) ||
         (settings.kbkeys[key_id].code == settings.kbkeys[Gkey_SquareRoomSpace].code) ) )
    {
      return 0;
    }
  }
  if ((key_id == Gkey_RotateMod) || (key_id == Gkey_SpeedMod) || (key_id == Gkey_CrtrContrlMod)
      || (key_id == Gkey_CrtrQueryMod) || (key_id == Gkey_BestRoomSpace) || (key_id == Gkey_SquareRoomSpace)
      || (key_id == Gkey_SellTrapOnSubtile))
  {
      i = settings.kbkeys[key_id].code;
      switch (i)
      {
        case KC_LSHIFT:
        case KC_RSHIFT:
          result = key_modifiers & KMod_SHIFT;
          break;
        case KC_LCONTROL:
        case KC_RCONTROL:
          result = key_modifiers & KMod_CONTROL;
          break;
        case KC_LALT:
        case KC_RALT:
          result = key_modifiers & KMod_ALT;
          break;
        default:
          result = lbKeyOn[i];
          break;
      }
  } else {
      TbKeyMods modifiers = settings.kbkeys[key_id].mods;
      if (ignore_mods) {
          modifiers = KMod_DONTCARE;
      }
      result = is_key_pressed(val, modifiers);

      //hardcoded alternative keys
      if (!result)
      {
            if ((key_id == Gkey_FrameSkipIncrease) && is_key_pressed(KC_EQUALS, KMod_CONTROL))
            {
                result = 1;
                val = KC_EQUALS;
            }
            else if ((key_id == Gkey_FrameSkipDecrease) && is_key_pressed(KC_MINUS, KMod_CONTROL))
            {
                result = 1;
                val = KC_MINUS;
            }
            else if ((key_id == Gkey_CheatMenu1) && is_key_pressed(KC_RETURN, KMod_SHIFT))
            {
                result = 1;
                val = KC_RETURN;
            }
      }
  }
    if (result)
    {
        if (clear_pressed)
            clear_key_pressed(val);
        return result;
    }

    const TbControllerButtons ctrl_buttons_gamekey = settings.kbkeys[key_id].controller_buttons;
    if (ctrl_buttons_gamekey == 0 || controller_button_state == 0)
        return 0;

        
    const TbControllerButtons mod_buttons = CBtn_A|CBtn_B|CBtn_X|CBtn_Y;
    if (ignore_mods || (controller_button_state & mod_buttons) == (ctrl_buttons_gamekey & mod_buttons))
        result = (controller_button_state & ctrl_buttons_gamekey) == ctrl_buttons_gamekey;

    if (result && clear_pressed)
        controller_button_state &= ~ctrl_buttons_gamekey;

  return result;
}

TbControllerButtons get_game_key_controller_buttons(long key_id)
{
    if ((key_id < 0) || (key_id >= GAME_KEYS_COUNT))
        return 0;
    return settings.kbkeys[key_id].controller_buttons;
}

float get_game_key_axis_value(long key_id, TbBool ignore_mods)
{
    if ((key_id == Gkey_MoveRight && is_key_pressed(KC_RIGHT, KMod_DONTCARE)) ||
        (key_id == Gkey_MoveLeft  && is_key_pressed(KC_LEFT, KMod_DONTCARE)) ||
        (key_id == Gkey_MoveDown  && is_key_pressed(KC_DOWN, KMod_DONTCARE)) ||
        (key_id == Gkey_MoveUp    && is_key_pressed(KC_UP, KMod_DONTCARE)) ||
    (is_key_pressed(settings.kbkeys[key_id].code, ignore_mods?KMod_DONTCARE:settings.kbkeys[key_id].mods))) 
    {
            return 1.0f;
    }

    return cbtn_axis_value(get_game_key_controller_buttons(key_id));
}

/**
 *  Reacts on a keystoke by sending text message packets.
 */
static short get_players_message_inputs(void)
{
    struct PlayerInfo* player = get_my_player();
    struct UserState* ustate = get_local_user_state();
    short result = true;

    if (is_key_pressed(KC_RETURN, KMod_NONE)) {
        char text[PLAYER_MP_MESSAGE_LEN];
        memcpy(text, local_state.mp_message_text, PLAYER_MP_MESSAGE_LEN);
        text[PLAYER_MP_MESSAGE_LEN - 1] = '\0';
        MapCoord cursor_x;
        MapCoord cursor_y;
        struct Coord3d pos;
        if ((get_local_view_type() == PVT_DungeonTop) && screen_to_map(get_local_active_camera(), GetMouseX(), GetMouseY(), &pos)) {
            cursor_x = pos.x.val;
            cursor_y = pos.y.val;
        } else {
            console_cmd_default_cursor(player, &cursor_x, &cursor_y);
        }
        if (text[0] != '\0') {
            memcpy(local_state.mp_message_text_last, text, PLAYER_MP_MESSAGE_LEN);
        }
        if (observer_is_active() && text[0] == cmd_char) {
            cmd_exec(PLAYER_NEUTRAL, text + 1, cursor_x, cursor_y, true);
        } else if (replay.load_enable) {
            if (text[0] != '\0') {
                message_add(MsgType_Local, player->id_number, text);
            }
        } else if (!network_is_active() && (text[0] != '\0')) {
            queue_gameplay_chat_message(get_local_user(), text, cursor_x, cursor_y);
        } else if (observer_is_active() && (text[0] != '\0')) {
            send_network_chat_message(get_local_user(), text);
            show_spectator_chat_message(get_local_user(), netstate.users[get_local_user()].spectator_icon, text);
        } else if (!send_gameplay_chat_message(get_local_user(), text, cursor_x, cursor_y)) {
            return result;
        }
        ustate->init_flags &= ~UsrIF_NewMPMessage;
        memset(local_state.mp_message_text, 0, PLAYER_MP_MESSAGE_LEN);
        clear_key_pressed(KC_RETURN);
        LbStopTextInput();
    } else if (is_key_pressed(KC_ESCAPE, KMod_DONTCARE)) {
        set_players_packet_action(player, PckA_PlyrMsgClear, 0, 0, 0, 0);
        ustate->init_flags &= ~UsrIF_NewMPMessage;
        memset(local_state.mp_message_text, 0, PLAYER_MP_MESSAGE_LEN);
        clear_key_pressed(KC_ESCAPE);
        LbStopTextInput();
    } else if (is_key_pressed(KC_TAB, KMod_NONE) && local_state.mp_message_text[0] == cmd_char) {
        if (observer_is_active()) {
            cmd_auto_completion(PLAYER_NEUTRAL, local_state.mp_message_text + 1, PLAYER_MP_MESSAGE_LEN - 1);
        } else {
            cmd_auto_completion(player->id_number, local_state.mp_message_text + 1, PLAYER_MP_MESSAGE_LEN - 1);
        }
        clear_key_pressed(KC_TAB);
    } else if (is_key_pressed(KC_UP, KMod_NONE)) {
        memcpy(local_state.mp_message_text, local_state.mp_message_text_last, PLAYER_MP_MESSAGE_LEN);
        clear_key_pressed(KC_UP);
    } else if (is_key_pressed(KC_BACK,KMod_DONTCARE)){
        int chpos = strlen(local_state.mp_message_text);
        // Skip UTF-8 continuation bytes so the whole last character is removed
        while ((chpos > 0) && ((local_state.mp_message_text[chpos-1] & 0xc0) == 0x80))
            chpos--;
        if (chpos > 0)
            local_state.mp_message_text[chpos-1] = '\0';
        clear_key_pressed(KC_BACK);
    } else {
        result = add_input_text_to_message(local_state.mp_message_text, PLAYER_MP_MESSAGE_LEN, winfont, 450);
    }
    memset(lbKeyPressed, 0, sizeof(lbKeyPressed));
    return result;
}

static void get_interface_inputs(void)
{
    if (game_is_busy_doing_gui_string_input() || (get_local_user_state()->init_flags & UsrIF_NewMPMessage) != 0) {
        return;
    }
    if (!a_menu_window_is_active() && is_game_key_pressed(Gkey_ToggleGui, true, false)) {
        toggle_gui();
        return;
    }
    if (!is_key_pressed(KC_ESCAPE, KMod_DONTCARE)) {
        return;
    }
    clear_key_pressed(KC_ESCAPE);
    if (a_menu_window_is_active()) {
        turn_off_all_window_menus();
    } else if (!local_state.show_gui) {
        set_gui_visible(true);
    } else {
        if (menu_is_active(GMnu_MAIN)) {
            fake_button_click(BID_OPTIONS);
        }
        turn_on_menu(GMnu_OPTIONS);
    }
}

/**
 * Captures the screen to make a gameplay movie or screenshot image.
 * @return Returns true if packet was created, false otherwise.
 */
short get_screen_capture_inputs(void)
{
  if (is_game_key_pressed(Gkey_ScreenRecord, true, false))
  {
      if ((local_system_flags & GSF_CaptureMovie) != 0)
        movie_record_stop();
      else
        movie_record_start();
  }
  if (is_game_key_pressed(Gkey_ScreenShot, true, false))
  {
      set_flag(local_system_flags, GSF_CaptureSShot);
  }
  return false;
}

/**
 * Checks if mouse pointer is currently over a specific button.
 * @param gbtn The button which position is to be verified.
 * @return Returns true it mouse is over the button.
 */
static TbBool check_if_mouse_is_over_button(const struct GuiButton *gbtn)
{
    if ((gbtn->flags & LbBtnF_Visible) == 0)
        return false;
    return check_if_pos_is_over_button(gbtn, GetMouseX(), GetMouseY());
}

static void clip_frame_skip(void)
{
  if (local_state.fast_forward > GAME_FAST_FORWARD_MAX)
    local_state.fast_forward = GAME_FAST_FORWARD_MAX;
  if (local_state.fast_forward < 0)
    local_state.fast_forward = 0;
}

static void change_frameskip(int32_t direction)
{
    if (direction > 0) {
        if (local_state.fast_forward <= 1) {
            local_state.fast_forward = 2;
        } else {
            local_state.fast_forward <<= 1;
        }
    } else if (local_state.fast_forward <= 2) {
        local_state.fast_forward = 0;
    } else {
        local_state.fast_forward >>= 1;
    }
    clip_frame_skip();
    char speed_txt[256];
    if (local_state.fast_forward > 0) {
        snprintf(speed_txt, sizeof(speed_txt), "x%d", local_state.fast_forward);
    } else {
        snprintf(speed_txt, sizeof(speed_txt), "%s", get_string(GUIStr_FastForwardNormal));
    }
    show_onscreen_msg(turns_per_second*(local_state.fast_forward+1), get_string(GUIStr_FastForward), speed_txt);
}

/**
 * Handles game speed control inputs.
 * @return Returns true if packet was created, false otherwise.
 */
static short get_speed_control_inputs(void)
{
  if (network_user_is_spectator(netstate.my_id)) {
      return false;
  }
  if (is_game_key_pressed(Gkey_FrameSkipIncrease, true, false)) {
      change_frameskip(1);
  }
  if (is_game_key_pressed(Gkey_FrameSkipDecrease, true, false)) {
      change_frameskip(-1);
  }
  return false;
}

static void get_snap_camera_inputs(const struct Camera *cam, struct Packet *pckt)
{
    int angle = cam->rotation_angle_x;
    if (cam->view_mode == PVM_FrontView)
    {
        if (key_modifiers & KMod_CONTROL)
        {
            local_state.camera_rotate_cw = true;
            return;
        }
        if (key_modifiers & KMod_SHIFT)
        {
            local_state.camera_rotate_ccw = true;
            return;
        }
        angle = ((angle == ANGLE_NORTH) || (angle == DEGREES_360)) ? ANGLE_SOUTH : ANGLE_NORTH;
    }
    else if (key_modifiers & KMod_CONTROL)
    {
        angle = (angle + DEGREES_45) & -DEGREES_45 & ANGLE_MASK;
    }
    else if (key_modifiers & KMod_SHIFT)
    {
        angle = (angle - 1) & -DEGREES_45 & ANGLE_MASK;
    }
    else if (angle == ANGLE_NORTH || angle == DEGREES_360)
    {
        angle = ANGLE_SOUTH;
    }
    else if (angle == ANGLE_EAST)
    {
        angle = ANGLE_WEST;
    }
    else if (angle == ANGLE_WEST)
    {
        angle = ANGLE_EAST;
    }
    else
    {
        angle = ANGLE_NORTH;
    }
    rotate_local_camera(angle);
}

static TbBool wheel_reserved_by_menu(void)
{
    return menu_is_active(GMnu_RESURRECT_CREATURE) || menu_is_active(GMnu_TRANSFER_CREATURE)
        || menu_is_active(GMnu_LOAD) || menu_is_active(GMnu_SAVE);
}

/** True when trackpad/touch gestures should move the dungeon camera instead of acting as the wheel. */
TbBool camera_gestures_allowed(void)
{
    if ((get_local_view_type() != PVT_DungeonTop) || is_observer_camera_active() || wheel_reserved_by_menu())
        return false;
    // Inputs that get_inputs() does not process now (chat, text entry, map
    // fade, disabled input) and windows that scroll with the wheel.
    const unsigned long blocked_flags = UsrIF_KeyboardInputDisabled | UsrIF_MouseInputDisabled | UsrIF_NewMPMessage;
    if (((get_local_user_state()->init_flags & blocked_flags) != 0) || (get_local_map_fade() != PVT_None)
        || game_is_busy_doing_gui_string_input())
        return false;
    if (menu_is_active(GMnu_ERROR_BOX))
        return false;
    if (menu_is_active(GMnu_TEXT_INFO) && is_game_key_pressed(Gkey_RotateMod, false, true))
        return false;
    return true;
}

/** Applies the trackpad/touch camera gestures collected since the last frame (pan, zoom, rotate). */
static void get_camera_gesture_inputs(struct Packet *pckt)
{
    struct CameraGestureInput gesture;
    if (!camera_gestures_allowed()) {
        camera_gesture_reset();
        return;
    }
    if (!camera_gesture_take(&gesture)) {
        return;
    }
    struct Camera *cam = get_local_active_camera();
    if ((gesture.pan_x != 0) || (gesture.pan_y != 0)) {
        // The renderer draws map units at zoom/65536 screen pixels (rotpers_parallel_3() in
        // engine_render.c), the front view at an eighth of that zoom (draw_frontview_engine());
        // in the isometric view the camera tilt also shortens ground distances towards the
        // horizon. The camera moves against the content.
        int32_t zoom = scale_camera_zoom_to_screen(cam->zoom) / pixel_size;
        if (cam->view_mode == PVM_FrontView) {
            zoom >>= 3;
        }
        if (zoom > 0) {
            const float units_per_pixel = 65536.0f / zoom;
            float tilt = 1.0f;
            if (cam->view_mode != PVM_FrontView) {
                tilt = fabsf((float)LbSinL(cam->rotation_angle_y) / 65536.0f);
                if (tilt < 0.2f) {
                    tilt = 0.2f;
                }
            }
            pan_local_camera((MapCoordDelta)(-gesture.pan_x * units_per_pixel), (MapCoordDelta)(-gesture.pan_y * units_per_pixel / tilt));
        }
    }
    if (gesture.zoom_steps != 0) {
        if ((pckt->control_flags & PCtr_MapCoordsValid) != 0) {
            set_packet_control(pckt, PCtr_ViewZoomPos);
        }
        set_packet_control(pckt, (gesture.zoom_steps > 0) ? PCtr_ViewZoomIn : PCtr_ViewZoomOut);
    }
    if (gesture.rotate != 0) {
        struct Coord3d pivot;
        memset(&pivot, 0, sizeof(pivot));
        if (gesture.has_pivot && screen_to_map(cam, gesture.pivot_x, gesture.pivot_y, &pivot)) {
            turn_local_camera(gesture.rotate, pivot.x.val, pivot.y.val);
        } else {
            turn_local_camera(gesture.rotate, -1, -1);
        }
    }
}

static TbBool cursor_entered_panning_edge(void)
{
    static TbBool cursor_was_at_edge = false;
    TbBool cursor_at_edge = false;
    if (get_local_view_type() == PVT_DungeonTop && IsMouseInsideWindow() && !is_feature_on(Ft_DisableCursorCameraPanning)
        && mouse_edge_panning_allowed) {
        const int32_t edge_scrolling_border = max(4, scale_fixed_DK_value(4));
        const int32_t mouse_x = GetMouseX();
        const int32_t mouse_y = GetMouseY();
        cursor_at_edge = (mouse_x <= edge_scrolling_border) || (mouse_x >= MyScreenWidth - edge_scrolling_border)
         || (mouse_y <= edge_scrolling_border) || (mouse_y >= MyScreenHeight - edge_scrolling_border);
    }
    const TbBool entered_edge = cursor_at_edge && !cursor_was_at_edge;
    cursor_was_at_edge = cursor_at_edge;
    return entered_edge;
}

static TbBool observer_camera_input_pressed(void)
{
    if (cursor_entered_panning_edge()) {
        return true;
    }
    if ((wheel_scrolled_up || wheel_scrolled_down) && !wheel_reserved_by_menu()) {
        return true;
    }
    if ((get_game_key_axis_value(Gkey_MoveLeft, true) != 0.0f) || (get_game_key_axis_value(Gkey_MoveRight, true) != 0.0f)
     || (get_game_key_axis_value(Gkey_MoveUp, true) != 0.0f) || (get_game_key_axis_value(Gkey_MoveDown, true) != 0.0f)) {
        return true;
    }
    const int32_t camera_keys[] = {
        Gkey_RotateCW, Gkey_RotateCCW, Gkey_ZoomIn, Gkey_ZoomOut,
        Gkey_TiltUp, Gkey_TiltDown, Gkey_TiltReset, Gkey_SnapCamera, Gkey_SwitchToMap,
    };
    for (int32_t i = 0; i < sizeof(camera_keys) / sizeof(camera_keys[0]); i++) {
        if (is_game_key_pressed(camera_keys[i], false, false)) {
            return true;
        }
    }
    if (left_button_clicked && local_state.show_gui) {
        long x;
        long y;
        long zoom;
        get_dungeon_small_map_placement(&x, &y, &zoom);
        if (mouse_is_over_panel_map(x, y)) {
            return true;
        }
    }
    return false;
}

static void get_observer_camera_inputs(void)
{
    if (!is_observer_camera_active()) {
        return;
    }
    my_mouse_x = GetMouseX();
    my_mouse_y = GetMouseY();
    struct Camera* camera = get_local_active_camera();
    if (get_local_view_type() == PVT_MapScreen) {
        if (is_game_key_pressed(Gkey_SwitchToMap, true, false)) {
            fade_observer_camera_view(PVT_DungeonTop);
        }
        return;
    }
    if (is_game_key_pressed(Gkey_SwitchToMap, true, false)) {
        fade_observer_camera_view(PVT_MapScreen);
        return;
    }
    struct Packet* fpckt = get_observer_camera_packet();
    struct Coord3d pos;
    if (screen_to_map(camera, my_mouse_x, my_mouse_y, &pos))
        set_players_packet_position(fpckt, pos.x.val, pos.y.val, 0);
    if (zoom_to_mouse_option == ZoomToMouse_Always)
        set_packet_control(fpckt, PCtr_ViewZoomPos);
    if (rotate_around_mouse_option == RotateAroundMouse_Always)
        local_state.camera_rotate_around_cursor = true;
    if (get_dungeon_small_map_inputs(fpckt))
        return;
    if (is_game_key_pressed(Gkey_SnapCamera, true, true)) {
        get_snap_camera_inputs(camera, fpckt);
        return;
    }
    switch (camera->view_mode) {
    case PVM_IsoWibbleView:
    case PVM_IsoStraightView:
        get_isometric_view_nonaction_inputs(fpckt);
        break;
    case PVM_FrontView:
        get_front_view_nonaction_inputs(fpckt);
        break;
    }
}

static short get_packet_load_game_control_inputs(void)
{
    if (a_menu_window_is_active() || (get_local_user_state()->init_flags & UsrIF_NewMPMessage) != 0) {
        return false;
    }
    if (is_game_key_pressed(Gkey_ExitGame, true, false)) {
        if (network_is_active()) {
            LbNetwork_Stop();
        }
        quit_game = 1;
        exit_keeper = 1;
        return true;
    }
    if (is_game_key_pressed(Gkey_DisablePacketMode, true, false)) {
        disable_packet_mode();
        return true;
    }
    if (is_game_key_pressed(Gkey_ToggleConsole, true, false)) {
        debug_display_consolelog = !debug_display_consolelog;
        return true;
    }
    return false;
}

static int32_t get_small_map_inputs(int32_t x, int32_t y, int32_t zoom, struct Packet *pckt)
{
    SYNCDBG(7,"Starting");
    short result = 0;
    int32_t curr_mx = GetMouseX();
    int32_t curr_my = GetMouseY();
    if (!grabbed_small_map) {
        game.small_map_state = 0;
    }
    if ((local_state.show_gui && mouse_is_over_panel_map(x, y))
     || clicked_on_small_map || grabbed_small_map) {
        if (left_button_clicked) {
            clicked_on_small_map = 1;
            left_button_clicked = 0;
            old_mx = curr_mx;
            old_my = curr_my;
        }
        if (do_left_map_click(x, y, curr_mx, curr_my, zoom, pckt)
         || do_right_map_click(x, y, curr_mx, curr_my, zoom, pckt)
         || do_left_map_drag(curr_mx, curr_my, zoom, pckt)) {
            result = 1;
        }
    } else {
        clicked_on_small_map = 0;
    }
    if (grabbed_small_map) {
        TbGraphicsWindow ewnd;
        store_engine_window(&ewnd, 1);
        LbMouseSetPosition(ewnd.x + (ewnd.width >> 1), ewnd.y + (ewnd.height >> 1));
    }
    old_mx = curr_mx;
    old_my = curr_my;
    if (grabbed_small_map) {
        game.small_map_state = 2;
    }
    SYNCDBG(8,"Finished");
    return result;
}

static short get_bookmark_inputs(void)
{
    struct PlayerInfo* player = get_my_player();
    for (int i = 0; i < BOOKMARKS_COUNT; i++) {
        struct Bookmark* bmark = &game.bookmark[i];
        int kcode = KC_1 + i;
        // Store bookmark check
        if (is_key_pressed(kcode, KMod_CONTROL)) {
            clear_key_pressed(kcode);
            struct Camera* camera = get_local_active_camera();
            if (camera != NULL) {
                bmark->x = camera->mappos.x.stl.num;
                bmark->y = camera->mappos.y.stl.num;
                bmark->flags |= 0x01;
                show_onscreen_msg(turns_per_second, "Bookmark %d stored", i + 1);
            }
            return true;
        }
        // Load bookmark check
        if (is_key_pressed(kcode, KMod_SHIFT)) {
            clear_key_pressed(kcode);
            if ((bmark->flags & 0x01) != 0) {
                const MapCoord x = subtile_coord_center(bmark->x);
                const MapCoord y = subtile_coord_center(bmark->y);
                if (observer_is_active()) {
                    enter_observer_camera();
                    set_packet_action(get_observer_camera_packet(), PckA_BookmarkLoad, x, y, 0, 0);
                } else {
                    set_players_packet_action(player, PckA_BookmarkLoad, x, y, 0, 0);
                }
                return true;
            }
        }
    }
    return false;
}

static short zoom_shortcuts(void)
{
    if (is_game_key_pressed(Gkey_ZoomToFight, true, false)) {
        zoom_to_fight(my_player_number);
        return true;
    }
    if (is_game_key_pressed(Gkey_ZoomCrAnnoyed, true, false)) {
        zoom_to_next_annoyed_creature();
        return true;
    }
    for (int i = 0; i <= ZOOM_KEY_ROOMS_COUNT; i++) {
        if (is_game_key_pressed(Gkey_ZoomRoomTreasure + i, true, false)) {
            go_to_my_next_room_of_type(zoom_key_room_order[i]);
            return true;
        }
    }
    return false;
}

static short get_minimap_control_inputs(void)
{
    if (is_game_key_pressed(Gkey_ZoomMinimapOut, true, false)) {
        if (menu_is_active(GMnu_MAIN)) {
            fake_button_click(BID_MAP_ZOOM_OU);
        }
        gui_zoom_out(NULL);
        return true;
    }
    if (is_game_key_pressed(Gkey_ZoomMinimapIn, true, false)) {
        if (menu_is_active(GMnu_MAIN)) {
            fake_button_click(BID_MAP_ZOOM_IN);
        }
        gui_zoom_in(NULL);
        return true;
    }
    return false;
}

/**
 * Handles screen control inputs.
 * @return Returns true if the input was handled, false otherwise.
 */
static short get_screen_control_inputs(void)
{
    if (!is_game_key_pressed(Gkey_SwitchScreenRes, true, false)) {
        return false;
    }
    switch_to_next_video_mode_wrapper();
    return true;
}

static TbBool get_paused_message_inputs(void)
{
    update_paused_message_tooltip();
    if (!left_button_released || !mouse_is_over_paused_message()) {
        return false;
    }
    left_button_released = 0;
    clear_flag(tool_tip_box.flags, TTip_Visible);
    return true;
}

static short get_global_inputs(void)
{
  if (game_is_busy_doing_gui_string_input())
    return false;
  struct PlayerInfo* player = get_my_player();
  unsigned char view_type = get_local_view_type();
  struct UserState* ustate = get_local_user_state();
  if ((ustate->init_flags & UsrIF_NewMPMessage) != 0)
  {
    get_players_message_inputs();
    return true;
  }
  if ((view_type == PVT_DungeonTop || view_type == PVT_CreatureContrl) && (network_is_active() || (game.flags_gui & GGUI_SoloChatEnabled) != 0)) {
      if (is_key_pressed(KC_RETURN,KMod_NONE))
      {
          if (menu_is_active(GMnu_QUIT))
          {
              set_players_packet_action(player, PckA_QuitToMainMenu, 0, 0, 0, 0);
              clear_key_pressed(KC_RETURN);
              return true;
          }
        ustate->init_flags |= UsrIF_NewMPMessage;
        LbStartTextInput();
        clear_key_pressed(KC_RETURN);
        memset(lbKeyPressed, 0, sizeof(lbKeyPressed));
        return true;
      }
  }
  // Code for debugging purposes
  if ( is_key_pressed(KC_D,KMod_ALT) )
  {
    JUSTMSG("REPORT. gameturn is %u, requested fps is %d",get_gameturn(), turns_per_second);
  }

  for (int idx = KC_F1; idx <= KC_F8; idx++)
  {
      if ( is_key_pressed(idx,KMod_CONTROL) )
      {
        set_players_packet_action(player, PckA_PlyrFastMsg, idx-KC_F1, 0, 0, 0);
        clear_key_pressed(idx);
        return true;
      }
  }
  if (!game_is_busy_doing_gui_string_input())
    {

        TbBool toggle_pause = get_paused_message_inputs();
        toggle_pause |= is_game_key_pressed(Gkey_TogglePause, true, false);

        if (is_game_key_pressed(Gkey_PauseMenu, true, false))
        {
            TbBool active_menu_closed = false;
            if ( a_menu_window_is_active() )
            {
                turn_off_all_window_menus();
                active_menu_closed = true;
                clear_key_pressed(KC_ESCAPE);
            }
            if ((game.operation_flags & GOF_Paused)) {
                toggle_pause = true;
                clear_key_pressed(KC_ESCAPE);
            }
            else if (!active_menu_closed) {
                toggle_pause = true;
            }
        }

      if ( toggle_pause )
      {
        long grab_check_flags = (((game.operation_flags & GOF_Paused) == 0) ? MG_OnPauseEnter : MG_OnPauseLeave);// the paused flag is currently set to the current pause state, not the state we are about to enter
        LbGrabMouseCheck(grab_check_flags);
        if (pause_music_when_game_paused())
        {
            // only pause music, rather than pause all audio, because otherwise announcer messages will be lost (it continues to play while muted, it needs a new feature)
            if (((grab_check_flags & MG_OnPauseEnter) != 0)) {
                pause_music();
            } else {
                resume_music();
            }
        }
        if (((grab_check_flags & MG_OnPauseEnter) != 0))
        {
            for (int i = 0; i < PLAYER_NEUTRAL; i++)
            {
                stop_thing_playing_sample(find_players_dungeon_heart(i), 93);
            }
        }
        set_packet_pause_toggle();
        return true;
      }
      else if( flag_is_set(game.operation_flags, GOF_Paused) && flag_is_set(start_params.debug_flags, DFlg_FrameStep) )
      {
        if( is_key_pressed(KC_PERIOD, SDL_KMOD_NONE) )
        {
            game.frame_step = true;
            set_packet_pause_toggle();
            clear_key_pressed(KC_PERIOD);
        }
      }
  }
  if ((game.operation_flags & GOF_Paused) != 0)
      return true;
  if (get_speed_control_inputs())
      return true;
  if (get_minimap_control_inputs())
      return true;
  if (get_screen_control_inputs())
      return true;
  if (get_screen_capture_inputs())
      return true;
  if (player->victory_state != VicS_Undecided && is_game_key_pressed(Gkey_FinishLevel, true, false))
      {
        if ((player->victory_state == VicS_LostLevel) && network_is_active() && (player->id_number == get_net_user_player_number(SERVER_ID)) && network_human_contenders_remain())
        {
            return true;
        }
        if (network_spectator_request_conversion()) {
            return true;
        }
        if ( timer_enabled() )
        {
            update_time();
            struct GameTime GT;
            get_game_time(&GT, get_gameturn(), turns_per_second);
            SYNCMSG("Finished level %d. Total turns taken: %u (%02u:%02u:%02u at %d fps). Real time elapsed: %02u:%02u:%02u:%03u.",
                game.loaded_level_number, get_gameturn(), GT.Hours, GT.Minutes, GT.Seconds, turns_per_second, Timer.Hours, Timer.Minutes, Timer.Seconds, Timer.MSeconds);
        }
        set_players_packet_action(player, PckA_FinishGame, player->victory_state, 0, 0, 0);
        return true;
  }
  if ( is_game_key_pressed(Gkey_DumpToOldPos, true, false) )
  {
      set_players_packet_action(player, PckA_DumpHeldThingToOldPos, 0, 0, 0, 0);
  }
  if (is_game_key_pressed(Gkey_ToggleConsole, true, false)) {
    debug_display_consolelog = !debug_display_consolelog;
  }
  return false;
}

static TbBool get_level_lost_inputs(void)
{
    SYNCDBG(6,"Starting");
    struct PlayerInfo* player = get_my_player();
    unsigned char view_type = get_local_view_type();
    struct Camera* camera = get_local_active_camera();
    struct UserState* ustate = get_local_user_state();
    if ((ustate->init_flags & UsrIF_NewMPMessage) != 0)
    {
      get_players_message_inputs();
      return true;
    }
    if (network_is_active())
    {
      if (is_key_pressed(KC_RETURN,KMod_NONE))
      {
        ustate->init_flags |= UsrIF_NewMPMessage;
        LbStartTextInput();
        clear_key_pressed(KC_RETURN);
        return true;
      }
    }
    if (get_speed_control_inputs())
        return true;
    if (get_minimap_control_inputs())
        return true;
    if (get_screen_control_inputs())
        return true;
    if (get_screen_capture_inputs())
        return true;
    if (is_game_key_pressed(Gkey_FinishLevel, true, false) && !network_spectator_request_conversion()) {
        set_players_packet_action(player, PckA_FinishGame, player->victory_state, 0, 0, 0);
    }
    if (view_type == PVT_MapScreen)
    {
        long mouse_x = GetMouseX();
        long mouse_y = GetMouseY();
        // Position on the parchment map on which we're doing action
        int32_t map_x;
        int32_t map_y;
        TbBool map_valid = point_to_overhead_map(camera, mouse_x / pixel_size, mouse_y / pixel_size, &map_x, &map_y);
        if (is_game_key_pressed(Gkey_SwitchToMap, true, false))
        {
            zoom_from_parchment_map();
        } else
        if ( right_button_released )
        {
            right_button_released = 0;
            zoom_from_parchment_map();
        } else
        if ( left_button_released )
        {
            if  ( map_valid ) {
                MapSubtlCoord stl_x = coord_subtile(map_x);
                MapSubtlCoord stl_y = coord_subtile(map_y);
                set_players_packet_action(player, PckA_ZoomFromMap, stl_x, stl_y, 0, 0);
                left_button_released = 0;
            }
        }
    } else
    if (view_type == PVT_DungeonTop)
    {
      if (is_game_key_pressed(Gkey_SwitchToMap, true, false)) {
        zoom_to_parchment_map();
      }
    }
    TbBool inp_done=false;
    switch (view_type)
    {
      case PVT_DungeonTop:
        inp_done = menu_is_active(GMnu_SPELL_LOST);
        if ( !inp_done )
        {
          if (local_state.show_gui)
          {
            initialise_tab_tags_and_menu(GMnu_SPELL);
            turn_off_all_panel_menus();
            turn_on_menu(GMnu_SPELL_LOST);
          }
        }
        inp_done = get_gui_inputs(1);
        if ( !inp_done )
        {
          if ( (ustate->work_state == PSt_CreatrInfo) || (ustate->work_state == PSt_CreatrInfoAll) )
          {
              set_user_instance(get_local_user(), PI_UnqueryCrtr, 0);
          } else
          {
              int mm_units_per_px;
              {
                  int mnu_num;
                  mnu_num = menu_id_to_number(GMnu_MAIN);
                  struct GuiMenu *gmnu;
                  gmnu = get_active_menu(mnu_num);
                  mm_units_per_px = (gmnu->width * 16 + 140/2) / 140;
                  if (mm_units_per_px < 1)
                      mm_units_per_px = 1;
              }
              long mmzoom;
              if (16/mm_units_per_px < 3)
                  mmzoom = get_local_minimap_zoom() / (3-16/mm_units_per_px);
              else
                  mmzoom = get_local_minimap_zoom();
              inp_done = get_small_map_inputs(local_state.minimap_pos_x*mm_units_per_px/16, local_state.minimap_pos_y*mm_units_per_px/16, mmzoom, get_local_packet());
              if ( !inp_done )
                get_bookmark_inputs();
              get_dungeon_control_nonaction_inputs();
          }
        }
        break;
      case PVT_CreatureContrl:
      {
          struct Thing* thing = thing_get(get_local_user_state()->controlled_thing_idx);
          TRACE_THING(thing);
          if (thing->class_id == TCls_Creature)
          {
              struct CreatureControl* cctrl = creature_control_get_from_thing(thing);
              if ((cctrl->creature_state_flags & TF2_Spectator) == 0)
              {
                  set_players_packet_action(player, PckA_DirectCtrlExit, get_local_user_state()->controlled_thing_idx, 0, 0, 0);
                  inp_done = true;
              }
          } else
        {
          set_players_packet_action(player, PckA_DirectCtrlExit, get_local_user_state()->controlled_thing_idx,0,0,0);
          inp_done = true;
        }
        break;
      }
      case PVT_CreaturePasngr:
        set_players_packet_action(player, PckA_PasngrCtrlExit, get_local_user_state()->controlled_thing_idx,0,0,0);
        break;
      case PVT_MapScreen:
        if (menu_is_active(GMnu_SPELL_LOST))
        {
          if (local_state.show_gui)
            turn_off_menu(GMnu_SPELL_LOST);
        }
        break;
      default:
          break;
    }
    return inp_done;
}

static short get_status_panel_keyboard_action_inputs(void)
{
  const struct UserState* ustate = get_local_user_state_prediction();
  if ( (ustate->work_state == PSt_PlaceTerrain) || (ustate->work_state == PSt_MkDigger) || (ustate->work_state == PSt_MkGoodCreatr) || (ustate->work_state == PSt_MkBadCreatr) )
  {
      return false;
  }
  if (is_key_pressed(KC_1, KMod_NONE))
  {
    clear_key_pressed(KC_1);
    struct GuiButton* gbtn = get_gui_button(BID_QUERY_2);
    if (gbtn != NULL)
    {
        if (flag_is_set(gbtn->flags,(LbBtnF_Visible | LbBtnF_Enabled)))
        {
            if (menu_is_active(GMnu_QUERY))
            {
                gui_switch_players_visible(gbtn);
                fake_button_click(BID_QUERY_2);
            }
            else
            {
                fake_button_click(BID_INFO_TAB);
            }
        }
    }
    else
    {
        fake_button_click(BID_INFO_TAB);
    }
  }
  if (is_key_pressed(KC_2, KMod_NONE))
  {
    clear_key_pressed(KC_2);
    struct GuiButton *gbtn = get_gui_button(BID_ROOM_NXPG);
    if (gbtn != NULL)
    {
        if ((gbtn->flags & (LbBtnF_Visible|LbBtnF_Enabled)) != 0)
        {
            if (menu_is_active(GMnu_ROOM))
            {
                turn_off_menu(GMnu_ROOM);
                turn_on_menu(GMnu_ROOM2);
                fake_button_click(BID_ROOM_NXPG);
            }
            else if (menu_is_active(GMnu_ROOM2))
            {
                turn_off_menu(GMnu_ROOM2);
                turn_on_menu(GMnu_ROOM);
                fake_button_click(BID_ROOM_NXPG);
            }
            else
            {
                fake_button_click(BID_ROOM_TAB);
            }
        }
        else
        {
            fake_button_click(BID_ROOM_TAB);
        }
    }
    else
    {
        fake_button_click(BID_ROOM_TAB);
    }
  }
  if (is_key_pressed(KC_3, KMod_NONE))
  {
    clear_key_pressed(KC_3);
    struct GuiButton *gbtn = get_gui_button(BID_POWER_NXPG);
    if (gbtn != NULL)
    {
        if ((gbtn->flags & (LbBtnF_Visible|LbBtnF_Enabled)) != 0)
        {
            if (menu_is_active(GMnu_SPELL))
            {
                set_menu_mode(GMnu_SPELL2);
                spell_tag = 2;
                fake_button_click(BID_POWER_NXPG);
            }
            else if (menu_is_active(GMnu_SPELL2))
            {
                set_menu_mode(GMnu_SPELL);
                spell_tag = 1;
                fake_button_click(BID_POWER_NXPG);
            }
            else
            {
                fake_button_click(BID_SPELL_TAB);
            }
        }
        else
        {
            fake_button_click(BID_SPELL_TAB);
        }
    }
    else
    {
        fake_button_click(BID_SPELL_TAB);
    }
  }
  if (is_key_pressed(KC_4, KMod_NONE))
  {
    clear_key_pressed(KC_4);
    struct GuiButton *gbtn = get_gui_button(BID_MNFCT_NXPG);
    if (gbtn != NULL)
    {
        if ((gbtn->flags & (LbBtnF_Visible|LbBtnF_Enabled)) != 0)
        {
            if (menu_is_active(GMnu_TRAP))
            {
                turn_off_menu(GMnu_TRAP);
                turn_on_menu(GMnu_TRAP2);
                fake_button_click(BID_MNFCT_NXPG);
            }
            else if (menu_is_active(GMnu_TRAP2))
            {
                turn_off_menu(GMnu_TRAP2);
                turn_on_menu(GMnu_TRAP);
                fake_button_click(BID_MNFCT_NXPG);
            }
            else
            {
                fake_button_click(BID_MNFCT_TAB);
            }
        }
        else
        {
            fake_button_click(BID_MNFCT_TAB);
        }
    }
    else
    {
        fake_button_click(BID_MNFCT_TAB);
    }
  }
  if (is_key_pressed(KC_5, KMod_NONE))
  {
    clear_key_pressed(KC_5);
    fake_button_click(BID_CREATR_TAB);
  }
  
  if(is_game_key_pressed(Gkey_NextInstance, true, false))
  {
    go_to_adjacent_menu_tab(1);
  }
  if(is_game_key_pressed(Gkey_PrevInstance, true, false))
  {
      go_to_adjacent_menu_tab(-1);
  }   

  return false;
}

static TbBool get_dungeon_control_pausable_action_inputs(void)
{
    struct UserState* ustate = get_local_user_state();
    struct PlayerInfo* player = get_my_player();
    struct Camera* camera = get_local_active_camera();
    if (get_players_packet_action(player) != PckA_None)
      return true;

    if (get_bookmark_inputs())
      return true;

    if (is_game_key_pressed(Gkey_ToggleTooltips, true, false))
    {
        toggle_tooltips();
    }
    if (is_game_key_pressed(Gkey_CheatMenu1, true, false))
    {
        if (!close_instance_cheat_menu())
        {
            toggle_main_cheat_menu();
        }
    }

    if (is_game_key_pressed(Gkey_CheatMenu2, true, false))
    {
        if ( (ustate->continue_work_state == PSt_CreatrQuery) || (ustate->continue_work_state == PSt_QueryAll) )
        {
            struct Thing *creatng = thing_get(get_local_user_state()->controlled_thing_idx);
            if (thing_is_creature(creatng))
            {
                if (!close_secondary_cheat_menu()) // Note that we're using "close", not "toggle". Menu can't be opened here.
                {
                    toggle_creature_cheat_menu();
                }
            }
            else
            {
                if (!close_creature_cheat_menu())
                {
                    toggle_secondary_cheat_menu();
                }
            }
        }
        else
        {
            if (!close_creature_cheat_menu()) // Note that we're using "close", not "toggle". Menu can't be opened here.
            {
                toggle_secondary_cheat_menu();
            }
        }
    }
    if (camera->view_mode == PVM_IsoWibbleView || camera->view_mode == PVM_IsoStraightView || camera->view_mode == PVM_FrontView) {
        // Middle mouse camera actions
        if (is_game_key_pressed(Gkey_SnapCamera, true, true)) {
            get_snap_camera_inputs(camera, get_local_packet());
            return true;
        }
    }

    switch (ustate->work_state)
    {
    case PSt_PlaceTerrain:
    case PSt_MkDigger:
    case PSt_MkBadCreatr:
    case PSt_MkGoodCreatr:
    case PSt_KillPlayer:
    case PSt_HeartHealth:
    case PSt_StealRoom:
    case PSt_StealSlab:
    case PSt_ConvertCreatr:
        process_cheat_mode_selection_inputs();
    }
    if (is_game_key_pressed(Gkey_SwitchToMap, true, false))
    {
      if (((game.operation_flags & GOF_Paused) != 0) && network_is_active())
      {
          return true;
      }
      if (game.small_map_state != 2)
      {
          turn_off_all_window_menus();
          zoom_to_parchment_map();
      }
      return true;
    }
    if (is_game_key_pressed(Gkey_ToggleHeroHealthFlowers, true, false))
    {
        toggle_hero_health_flowers();
    }
    return false;
}

static void get_dungeon_small_map_placement(long *x, long *y, long *zoom)
{
    int mm_units_per_px;
    {
        int mnu_num = menu_id_to_number(GMnu_MAIN);
        struct GuiMenu* gmnu = get_active_menu(mnu_num);
        mm_units_per_px = (gmnu->width * 16 + 140 / 2) / 140;
        if (mm_units_per_px < 1)
        {
            mm_units_per_px = 1;
        }
    }
    if (16 / mm_units_per_px < 3)
    {
        *zoom = get_local_minimap_zoom() / scale_value_for_resolution_with_upp(2, mm_units_per_px);
    }
    else
        *zoom = get_local_minimap_zoom();
    *x = local_state.minimap_pos_x * mm_units_per_px / 16;
    *y = local_state.minimap_pos_y * mm_units_per_px / 16;
}

static long get_dungeon_small_map_inputs(struct Packet *pckt)
{
    long x;
    long y;
    long zoom;
    get_dungeon_small_map_placement(&x, &y, &zoom);
    return get_small_map_inputs(x, y, zoom, pckt);
}

static TbBool get_dungeon_control_action_inputs(void)
{
    struct PlayerInfo* player = get_my_player();
    const struct UserState* ustate = get_local_user_state_prediction();
    if (get_players_packet_action(player) != PckA_None)
        return true;
    if (get_dungeon_small_map_inputs(get_local_packet()))
        return 1;

    if (ustate->work_state == PSt_CtrlDungeon)
    {
        if ((ustate->primary_cursor_state == CSt_PickAxe) || (ustate->primary_cursor_state == CSt_PowerHand))
        {
            process_highlight_roomspace_inputs(player->id_number);
        }
    }
    else if (ustate->work_state == PSt_BuildRoom)
    {
        process_build_roomspace_inputs(player->id_number);
    }
    else if (ustate->work_state == PSt_Sell)
    {
        process_sell_roomspace_inputs(player->id_number);
    }

    if (zoom_shortcuts()) {
        return true;
    }
    get_status_panel_keyboard_action_inputs();
    return false;
}

static short get_creature_passenger_action_inputs(void)
{
    struct PlayerInfo* player = get_my_player();
    if (get_players_packet_action(player) != PckA_None)
        return 1;
    if (((game.operation_flags & GOF_Paused) == 0) || ((game.operation_flags & GOF_WorldInfluence) != 0))
        get_gui_inputs(1);
    if (get_local_user_state()->controlled_thing_idx == 0)
        return false;
    struct Thing* thing = thing_get(get_local_user_state()->controlled_thing_idx);
    TRACE_THING(thing);
    if (thing_is_creature(thing))
    {
        if (menu_is_active(GMnu_CREATURE_QUERY1))
        {
          if (wheel_scrolled_down)
          {
            turn_off_menu(GMnu_CREATURE_QUERY1);
            turn_on_menu(GMnu_CREATURE_QUERY2);
            fake_button_click(0);
            update_wheel_scrolled();
          }
          else if (wheel_scrolled_up)
          {
            turn_off_menu(GMnu_CREATURE_QUERY1);
            turn_on_menu(GMnu_CREATURE_QUERY4);
            fake_button_click(0);
            update_wheel_scrolled();
          }
        }
        else if (menu_is_active(GMnu_CREATURE_QUERY2))
        {
          if (wheel_scrolled_down)
          {
            turn_off_menu(GMnu_CREATURE_QUERY2);
            turn_on_menu(GMnu_CREATURE_QUERY3);
            fake_button_click(0);
            update_wheel_scrolled();
          }
          else if (wheel_scrolled_up)
          {
            turn_off_menu(GMnu_CREATURE_QUERY2);
            turn_on_menu(GMnu_CREATURE_QUERY1);
            fake_button_click(0);
            update_wheel_scrolled();
          }
        }
        else if (menu_is_active(GMnu_CREATURE_QUERY3))
        {
          if (wheel_scrolled_down)
          {
            turn_off_menu(GMnu_CREATURE_QUERY3);
            turn_on_menu(GMnu_CREATURE_QUERY4);
            fake_button_click(0);
            update_wheel_scrolled();
          }
          else if (wheel_scrolled_up)
          {
            turn_off_menu(GMnu_CREATURE_QUERY3);
            turn_on_menu(GMnu_CREATURE_QUERY2);
            fake_button_click(0);
            update_wheel_scrolled();
          }
        }
        else if (menu_is_active(GMnu_CREATURE_QUERY4))
        {
          if (wheel_scrolled_down)
          {
            turn_off_menu(GMnu_CREATURE_QUERY4);
            turn_on_menu(GMnu_CREATURE_QUERY1);
            fake_button_click(0);
            update_wheel_scrolled();
          }
          else if (wheel_scrolled_up)
          {
            turn_off_menu(GMnu_CREATURE_QUERY4);
            turn_on_menu(GMnu_CREATURE_QUERY3);
            fake_button_click(0);
            update_wheel_scrolled();
          }
        }
    }
    if (right_button_released)
    {
        set_players_packet_action(player, PckA_PasngrCtrlExit, get_local_user_state()->controlled_thing_idx, 0, 0, 0);
        return true;
    }
    if (!thing_exists(thing) || (get_local_user_state()->controlled_thing_creatrn != thing->creation_turn))
    {
        set_players_packet_action(player, PckA_PasngrCtrlExit, get_local_user_state()->controlled_thing_idx,0,0,0);
        return true;
    }
    return false;
}

static void set_possession_instance(struct PlayerInfo* player, struct Thing* thing, int direction)
{
    const struct CreatureControl* cctrl = get_local_creature_control(thing);

    struct CreatureModelConfig* crconf = creature_stats_get_from_thing(thing);
    int current_pos = 0;
    for (int pos = 0; pos < LEARNED_INSTANCES_COUNT; pos++)
    {
        if (cctrl->active_instance_id == crconf->learned_instance_id[pos])
        {
            current_pos = pos;
            break;
        }
    }

    int final_pos = -1;
    for (int i = 0; i < LEARNED_INSTANCES_COUNT; i++)
    {
        int pos = current_pos + direction * (i + 1);
        
        pos += LEARNED_INSTANCES_COUNT;
        pos %= LEARNED_INSTANCES_COUNT;
        
        if (creature_instance_is_available(thing, crconf->learned_instance_id[pos]))
        {
            int inst_id = crconf->learned_instance_id[pos];
            final_pos = pos;
            set_players_packet_action(player, PckA_CtrlCrtrSetInstnc, inst_id, 1, 0, 0);
            break;
        }
    }

    int8_t count = 0;
    for (int pos = 0; pos < LEARNED_INSTANCES_COUNT; pos++)
    {
        if (creature_instance_is_available(thing, crconf->learned_instance_id[pos]))
        {
            count++;
        }
        if (pos == final_pos)
        {
            break;
        }
    }


    if (menu_is_active(GMnu_CREATURE_QUERY1) && count > 5)
    {
        turn_off_menu(GMnu_CREATURE_QUERY1);
        turn_on_menu(GMnu_CREATURE_QUERY2);
    }
    else if (menu_is_active(GMnu_CREATURE_QUERY2) && count <= 5)
    {
        turn_off_menu(GMnu_CREATURE_QUERY2);
        turn_on_menu(GMnu_CREATURE_QUERY1);
    }
}

static short get_creature_control_action_inputs(void)
{
    SYNCDBG(6,"Starting");
    struct PlayerInfo* player = get_my_player();
    const struct UserState* ustate = get_local_user_state_prediction();
    if (get_players_packet_action(player) != PckA_None)
        return 1;
    if ( ((game.operation_flags & GOF_Paused) == 0) || ((game.operation_flags & GOF_WorldInfluence) != 0))
        get_gui_inputs(1);
    if (is_game_key_pressed(Gkey_CheatMenu1, true, false))
    {
        if (!close_main_cheat_menu()) // Note that we're using "close", not "toggle". Menu can't be opened here.
        {
            toggle_instance_cheat_menu();
        }
    }
    if (is_game_key_pressed(Gkey_CheatMenu2, true, false))
    {
        if (!close_secondary_cheat_menu()) // Note that we're using "close", not "toggle". Menu can't be opened here.
        {
            toggle_creature_cheat_menu();
        }
    }
    if (get_local_user_state()->controlled_thing_idx != 0)
    {
        short make_packet = right_button_released;
        struct Thing* thing = thing_get(get_local_user_state()->controlled_thing_idx);
        if (!make_packet)
        {
            TRACE_THING(thing);
            if ((get_local_user_state()->controlled_thing_creatrn != thing->creation_turn) || (!flag_is_set(thing->alloc_flags, TAlF_Exists)) || (thing->active_state == CrSt_CreatureUnconscious))
            {
                make_packet = true;
            }
        }
        if (make_packet)
        {
            right_button_released = 0;
            if ((player->possession_lock == true) && thing_is_creature(thing))
            {
                play_player_sample(player->id_number, snd_refusal); //refusal
            }
            else
            {
                set_players_packet_action(player, PckA_DirectCtrlExit, get_local_user_state()->controlled_thing_idx, 0, 0, 0);
            }
        }
    }
    // Use the Query/Message keys and mouse wheel to scroll through query pages and go to correct query page when selecting an instance.
    struct Thing* thing = thing_get(get_local_user_state()->controlled_thing_idx);
    if (!thing_is_creature(thing))
    {
        return false;
    }
    if (menu_is_active(GMnu_CREATURE_QUERY1))
    {
      if ( ( (is_key_pressed(KC_7,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD7,KMod_DONTCARE))) && (creature_instance_get_available_id_for_pos(thing,6) > 0) ) ||
           ( (is_key_pressed(KC_8,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD8,KMod_DONTCARE))) && (creature_instance_get_available_id_for_pos(thing,7) > 0) ) ||
           ( (is_key_pressed(KC_9,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD9,KMod_DONTCARE))) && (creature_instance_get_available_id_for_pos(thing,8) > 0) ) ||
           ( (is_key_pressed(KC_0,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD0,KMod_DONTCARE))) && (creature_instance_get_available_id_for_pos(thing,9) > 0) )  )
      {
        turn_off_menu(GMnu_CREATURE_QUERY1);
        turn_on_menu(GMnu_CREATURE_QUERY2);
      }
      if (is_game_key_pressed(Gkey_ToggleMessage, true, false) || wheel_scrolled_down)
      {
        turn_off_menu(GMnu_CREATURE_QUERY1);
        if (creature_instance_get_available_id_for_pos(thing,6) > 0)
        {
            turn_on_menu(GMnu_CREATURE_QUERY2);
        } else
        {
            turn_on_menu(GMnu_CREATURE_QUERY3);
        }
        fake_button_click(0);
        update_wheel_scrolled();
      }
      if (is_game_key_pressed(Gkey_CrtrQueryMod, true, false) || wheel_scrolled_up)
      {
        turn_off_menu(GMnu_CREATURE_QUERY1);
        turn_on_menu(GMnu_CREATURE_QUERY4);
        fake_button_click(0);
        update_wheel_scrolled();
      }
    }
    if (menu_is_active(GMnu_CREATURE_QUERY2))
    {
      if ( ( (is_key_pressed(KC_1,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD1,KMod_DONTCARE))) ) ||
           ( (is_key_pressed(KC_2,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD2,KMod_DONTCARE))) & (creature_instance_get_available_id_for_pos(thing,1) > 0) ) ||
           ( (is_key_pressed(KC_3,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD3,KMod_DONTCARE))) & (creature_instance_get_available_id_for_pos(thing,2) > 0) ) ||
           ( (is_key_pressed(KC_4,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD4,KMod_DONTCARE))) & (creature_instance_get_available_id_for_pos(thing,3) > 0) )  )
      {
        turn_off_menu(GMnu_CREATURE_QUERY2);
        turn_on_menu(GMnu_CREATURE_QUERY1);
      }
      if (is_game_key_pressed(Gkey_ToggleMessage, true, false) || wheel_scrolled_down)
      {
        turn_off_menu(GMnu_CREATURE_QUERY2);
        turn_on_menu(GMnu_CREATURE_QUERY3);
        fake_button_click(0);
        update_wheel_scrolled();
      }
      if (is_game_key_pressed(Gkey_CrtrQueryMod, true, false) || wheel_scrolled_up)
      {
        turn_off_menu(GMnu_CREATURE_QUERY2);
        turn_on_menu(GMnu_CREATURE_QUERY1);
        fake_button_click(0);
        update_wheel_scrolled();
      }
    }
    if (menu_is_active(GMnu_CREATURE_QUERY3))
    {
      if ( ( (is_key_pressed(KC_1,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD1,KMod_DONTCARE))) ) ||
           ( (is_key_pressed(KC_2,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD2,KMod_DONTCARE))) & (creature_instance_get_available_id_for_pos(thing,1) > 0) ) ||
           ( (is_key_pressed(KC_3,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD3,KMod_DONTCARE))) & (creature_instance_get_available_id_for_pos(thing,2) > 0) ) ||
           ( (is_key_pressed(KC_4,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD4,KMod_DONTCARE))) & (creature_instance_get_available_id_for_pos(thing,3) > 0) )  )
      {
        turn_off_menu(GMnu_CREATURE_QUERY3);
        turn_on_menu(GMnu_CREATURE_QUERY1);
      }
      if ( ( (is_key_pressed(KC_7,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD7,KMod_DONTCARE))) & (creature_instance_get_available_id_for_pos(thing,6) > 0) ) ||
           ( (is_key_pressed(KC_8,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD8,KMod_DONTCARE))) & (creature_instance_get_available_id_for_pos(thing,7) > 0) ) ||
           ( (is_key_pressed(KC_9,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD9,KMod_DONTCARE))) & (creature_instance_get_available_id_for_pos(thing,8) > 0) ) ||
           ( (is_key_pressed(KC_0,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD0,KMod_DONTCARE))) & (creature_instance_get_available_id_for_pos(thing,9) > 0) )  )
      {
        turn_off_menu(GMnu_CREATURE_QUERY3);
        turn_on_menu(GMnu_CREATURE_QUERY2);
      }
      if (is_game_key_pressed(Gkey_ToggleMessage, true, false) || wheel_scrolled_down)
      {
        turn_off_menu(GMnu_CREATURE_QUERY3);
        turn_on_menu(GMnu_CREATURE_QUERY4);
        fake_button_click(0);
        update_wheel_scrolled();
      }
      if (is_game_key_pressed(Gkey_CrtrQueryMod, true, false) || wheel_scrolled_up)
      {
        turn_off_menu(GMnu_CREATURE_QUERY3);
        if (creature_instance_get_available_id_for_pos(thing,6) > 0)
        {
            turn_on_menu(GMnu_CREATURE_QUERY2);
        } else
        {
            turn_on_menu(GMnu_CREATURE_QUERY1);
        }
        fake_button_click(0);
        update_wheel_scrolled();
      }
    }
    if (menu_is_active(GMnu_CREATURE_QUERY4))
    {
      if ( ( (is_key_pressed(KC_1,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD1,KMod_DONTCARE))) ) ||
           ( (is_key_pressed(KC_2,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD2,KMod_DONTCARE))) & (creature_instance_get_available_id_for_pos(thing,1) > 0) ) ||
           ( (is_key_pressed(KC_3,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD3,KMod_DONTCARE))) & (creature_instance_get_available_id_for_pos(thing,2) > 0) ) ||
           ( (is_key_pressed(KC_4,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD4,KMod_DONTCARE))) & (creature_instance_get_available_id_for_pos(thing,3) > 0) )  )
      {
        turn_off_menu(GMnu_CREATURE_QUERY4);
        turn_on_menu(GMnu_CREATURE_QUERY1);
      }
      if ( ( (is_key_pressed(KC_7,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD7,KMod_DONTCARE))) & (creature_instance_get_available_id_for_pos(thing,6) > 0) ) ||
           ( (is_key_pressed(KC_8,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD8,KMod_DONTCARE))) & (creature_instance_get_available_id_for_pos(thing,7) > 0) ) ||
           ( (is_key_pressed(KC_9,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD9,KMod_DONTCARE))) & (creature_instance_get_available_id_for_pos(thing,8) > 0) ) ||
           ( (is_key_pressed(KC_0,KMod_DONTCARE) || (is_key_pressed(KC_NUMPAD0,KMod_DONTCARE))) & (creature_instance_get_available_id_for_pos(thing,9) > 0) )  )
      {
        turn_off_menu(GMnu_CREATURE_QUERY4);
        turn_on_menu(GMnu_CREATURE_QUERY2);
      }
      if (is_game_key_pressed(Gkey_ToggleMessage, true, false) || wheel_scrolled_down)
      {
        turn_off_menu(GMnu_CREATURE_QUERY4);
        turn_on_menu(GMnu_CREATURE_QUERY1);
        fake_button_click(0);
        update_wheel_scrolled();
      }
      if (is_game_key_pressed(Gkey_CrtrQueryMod, true, false) || wheel_scrolled_up)
      {
        turn_off_menu(GMnu_CREATURE_QUERY4);
        turn_on_menu(GMnu_CREATURE_QUERY3);
        fake_button_click(0);
        update_wheel_scrolled();
      }
    }

    int numkey = -1;
    for (int32_t keycode=KC_1; keycode <= KC_0; keycode++)
    {
        if (is_key_pressed(keycode,KMod_DONTCARE))
        {
            numkey = keycode-KC_1;
            break;
        }
    }
    if (numkey == -1)
    {
        if (is_key_pressed(KC_NUMPAD1,KMod_DONTCARE))
        {
            clear_key_pressed(KC_NUMPAD1);
            numkey = 0;
        } else
        if (is_key_pressed(KC_NUMPAD2,KMod_DONTCARE))
        {
            clear_key_pressed(KC_NUMPAD2);
            numkey = 1;
        } else
        if (is_key_pressed(KC_NUMPAD3,KMod_DONTCARE))
        {
            clear_key_pressed(KC_NUMPAD3);
            numkey = 2;
        } else
        if (is_key_pressed(KC_NUMPAD4,KMod_DONTCARE))
        {
            clear_key_pressed(KC_NUMPAD4);
            numkey = 3;
        } else
        if (is_key_pressed(KC_NUMPAD5,KMod_DONTCARE))
        {
            clear_key_pressed(KC_NUMPAD5);
            numkey = 4;
        } else
        if (is_key_pressed(KC_NUMPAD6,KMod_DONTCARE))
        {
            clear_key_pressed(KC_NUMPAD6);
            numkey = 5;
        } else
        if (is_key_pressed(KC_NUMPAD7,KMod_DONTCARE))
        {
            clear_key_pressed(KC_NUMPAD7);
            numkey = 6;
        } else
        if (is_key_pressed(KC_NUMPAD8,KMod_DONTCARE))
        {
            clear_key_pressed(KC_NUMPAD8);
            numkey = 7;
        } else
        if (is_key_pressed(KC_NUMPAD9,KMod_DONTCARE))
        {
            clear_key_pressed(KC_NUMPAD9);
            numkey = 8;
        } else
        if (is_key_pressed(KC_NUMPAD0,KMod_DONTCARE))
        {
            clear_key_pressed(KC_NUMPAD0);
            numkey = 9;
        }
    }
        TextStringId StrID = 0;
        for (int i = 0; i <= 15; i++)
        {
            if (is_game_key_pressed(Gkey_ZoomRoomTreasure + i, true, false))
            {
                set_players_packet_action(player, PckA_SwitchTeleportDest, i, 0, 0, 0);
                struct RoomConfigStats* roomst = get_room_kind_stats(zoom_key_room_order[i]);
                StrID = roomst->name_stridx;
            }

        }
        if (is_game_key_pressed(Gkey_ZoomToFight, true, false))
        {
            set_players_packet_action(player, PckA_SwitchTeleportDest, 16, 0, 0, 0);
            StrID = GUIStr_StateFight;
        }
        else if (is_game_key_pressed(Gkey_TeleportLastWorkroom, true, false))
        {
            set_players_packet_action(player, PckA_SwitchTeleportDest, 17, 0, 0, 0);; // Last work room
        }
        else if (is_game_key_pressed(Gkey_TeleportCallToArms, true, false))
        {
            set_players_packet_action(player, PckA_SwitchTeleportDest, 18, 0, 0, 0);; // Call to Arms
            struct PowerConfigStats *powerst = get_power_model_stats(PwrK_CALL2ARMS);
            StrID = powerst->name_stridx;
        }
        else if (is_game_key_pressed(Gkey_TeleportDefault, true, false))
        {
            set_players_packet_action(player, PckA_SwitchTeleportDest, 19, 0, 0, 0); // default behaviour
            StrID = GUIStr_Lair;
        }
        struct Thing* creatng = thing_get(get_local_user_state()->controlled_thing_idx);
        if ( (StrID != 0) && (creature_instance_is_available(creatng, CrInst_TELEPORT)) )
        {
            if (game.active_messages_count > 0)
            {
                clear_messages_from_player(MsgType_CreatureInstance, CrInst_TELEPORT);
            }
            message_add(MsgType_CreatureInstance, CrInst_TELEPORT, get_string(StrID));
        }
        if (is_game_key_pressed(Gkey_CrtrContrlMod, false, false))
        {
            if (!ustate->first_person_dig_claim_mode)
            {
                set_players_packet_action(player, PckA_SetFirstPersonDigMode, true, 0, 0, 0);
            }
        }
        else
        {
            if (ustate->first_person_dig_claim_mode)
            {
                set_players_packet_action(player, PckA_SetFirstPersonDigMode, false, 0, 0, 0);
            }
        }
        if (is_key_pressed(KC_LALT,KMod_DONTCARE))
        {
            if (!ustate->nearest_teleport)
            {
                set_players_packet_action(player, PckA_SetNearestTeleport, true, 0, 0, 0);
            }
        }
        else
        {
            if (ustate->nearest_teleport)
            {
                set_players_packet_action(player, PckA_SetNearestTeleport, false, 0, 0, 0);
            }
        }
        local_state.local_thing_under_hand = 0;
        const struct CreatureControl* cctrl = get_local_creature_control(thing);
        if (cctrl->active_instance_id == CrInst_FIRST_PERSON_DIG)
        {
            if (is_game_key_pressed(Gkey_SellTrapOnSubtile, false, true))
            {
                first_person_see_item_desc = true;
            }
            else
            {
                first_person_see_item_desc = false;
            }
            struct Thing* dragtng = thing_get(cctrl->dragtng_idx);
            if (thing_is_trap_crate(dragtng))
            {
                struct Thing* traptng = controlled_get_trap_to_rearm(thing);
                if (!thing_is_invalid(traptng))
                {
                    local_state.local_thing_under_hand = traptng->index;
                }
            }
            else if (!thing_exists(dragtng))
            {
                struct ShotConfigStats* shotst = get_shot_model_stats(ShM_Dig);
                TbBool diggable_subtile = false;
                MapSubtlCoord stl_x = thing->mappos.x.stl.num;
                MapSubtlCoord stl_y = thing->mappos.y.stl.num;
                for (unsigned char range = 0; range < shotst->health; range++)
                {
                    controlled_continue_looking_excluding_diagonal(thing, &stl_x, &stl_y);
                    diggable_subtile = subtile_is_diggable_for_player(thing->owner, stl_x, stl_y, true);
                    if (diggable_subtile)
                    {
                        break;
                    }
                }
                if (!diggable_subtile)
                {
                    struct Thing* picktng = controlled_get_thing_to_pick_up(thing);
                    if (!thing_is_invalid(picktng))
                    {
                        local_state.local_thing_under_hand = picktng->index;
                        if (first_person_see_item_desc)
                        {
                            display_controlled_pick_up_thing_name(picktng, 1, player->id_number);
                        }
                    }
                }
            }
            if (ustate->selected_fp_thing_pickup != local_state.local_thing_under_hand)
            {
                set_players_packet_action(player, PckA_SelectFPPickup, local_state.local_thing_under_hand, 0, 0, 0);
            }
        }
        if (numkey != -1)
        {
            int num_avail = 0;
            for (int idx = 0; idx < LEARNED_INSTANCES_COUNT; idx++)
            {
                struct Thing* cthing = thing_get(get_local_user_state()->controlled_thing_idx);
                TRACE_THING(cthing);
                struct CreatureModelConfig* crconf = creature_stats_get_from_thing(cthing);
                int inst_id = crconf->learned_instance_id[idx];
                if (creature_instance_is_available(cthing, inst_id))
                {
                    if (numkey == num_avail)
                    {
                        set_players_packet_action(player, PckA_CtrlCrtrSetInstnc, inst_id, 0, 0, 0);
                        break;
                    }
                    num_avail++;
                }
            }
        }
        
        // Next/Previous instance switching
        if (menu_is_active(GMnu_CREATURE_QUERY1) || menu_is_active(GMnu_CREATURE_QUERY2))
        {
            struct Thing* cthing = thing_get(get_local_user_state()->controlled_thing_idx);
                
            if (is_game_key_pressed(Gkey_NextInstance, true, false))
            {
                set_possession_instance(player, cthing, 1);
                
            }
            else if (is_game_key_pressed(Gkey_PrevInstance, true, false))
            {
                set_possession_instance(player, cthing, -1);
            }
        }
    return false;
}

static void set_packet_action_for_thing_under_hand(struct Packet* pckt)
{
    struct PlayerInfo* player = get_my_player();
    const struct UserState* ustate = get_local_user_state_prediction();
    if ((get_local_view_type() != PVT_DungeonTop) || ((pckt->control_flags & PCtr_Gui) != 0) || (pckt->action != PckA_None)) {
        return;
    }
    int32_t cursor_state = (pckt->additional_packet_values & PCAdV_ContextMask) >> 1;
    TbBool hand_released = right_button_released && (ustate->work_state == PSt_CtrlDungeon) && (cursor_state == CSt_PowerHand) && !local_cursor_is_locked();
    if (hand_released && (ustate->num_things_in_hand > 0)) {
        set_packet_action(pckt, PckA_SetHandDropTarget, local_state.local_thing_under_hand, 0, 0, 0);
        return;
    }
    if (local_state.local_thing_under_hand <= 0) {
        return;
    }
    if (hand_released && thing_slappable(thing_get(local_state.local_thing_under_hand), player->id_number)) {
        set_packet_power_on_thing(pckt, PwrK_SLAP, local_state.local_thing_under_hand);
        return;
    }
    if (!left_button_released) {
        return;
    }
    switch (ustate->work_state) {
        case PSt_CtrlDungeon:
            if ((pckt->additional_packet_values & PCAdV_CrtrContrlPressed) != 0) {
                set_packet_power_on_thing(pckt, PwrK_POSSESS, local_state.local_thing_under_hand);
            } else if (((pckt->additional_packet_values & PCAdV_CrtrQueryPressed) == 0) && (cursor_state == CSt_PowerHand)) {
                set_packet_action(pckt, PckA_UsePwrHandPick, local_state.local_thing_under_hand, 0, 0, 0);
            }
            break;
        case PSt_Slap:
            set_packet_power_on_thing(pckt, PwrK_SLAP, local_state.local_thing_under_hand);
            break;
        case PSt_CtrlDirect:
        case PSt_FreeCtrlDirect:
            set_packet_power_on_thing(pckt, PwrK_POSSESS, local_state.local_thing_under_hand);
            break;
        case PST_CastPowerOnTarget:
            set_packet_power_on_thing(pckt, ustate->chosen_power_kind, local_state.local_thing_under_hand);
            break;
    }
}

static void get_packet_control_mouse_clicks(void)
{
    SYNCDBG(8,"Starting");

    if (flag_is_set(game.operation_flags, GOF_Paused))
    {
        return;
    }

    struct PlayerInfo* player = get_my_player();
    struct Packet* pckt = get_local_packet();
    set_packet_action_for_thing_under_hand(pckt);

    // While possessing, the left button attacks. A press that started on a
    // menu (e.g. choosing an ability in the side panel by touch) is for the
    // menu only, not an attack.
    static TbBool left_press_on_menu = false;
    static TbBool left_was_held = false;
    const TbBool possessing = (get_local_view_type() == PVT_CreatureContrl);
    if (left_button_held && !left_was_held)
        left_press_on_menu = possessing && ((local_state.show_gui && (left_button_clicked_x < status_panel_width)) ||
            (point_is_over_gui_menu(left_button_clicked_x, left_button_clicked_y) >= 0));
    left_was_held = left_button_held;
    const TbBool skip_left = left_press_on_menu;
    if (!left_button_held && !left_button_released)
        left_press_on_menu = false;

    if ( left_button_held && !skip_left )
    {
      set_players_packet_control(player, PCtr_LBtnHeld);
    }

    if ( right_button_held )
    {
      set_players_packet_control(player, PCtr_RBtnHeld);
    }

    if ( left_button_clicked && !skip_left )
    {
      set_players_packet_control(player, PCtr_LBtnClick);
    }

    if ( right_button_clicked )
    {
      set_players_packet_control(player, PCtr_RBtnClick);
    }

    if ( left_button_released && !skip_left )
    {
      set_players_packet_control(player, PCtr_LBtnRelease);
    }

    if ( right_button_released)
    {
      set_players_packet_control(player, PCtr_RBtnRelease);
    }
}

static short get_map_action_inputs(void)
{
    struct PlayerInfo* player = get_my_player();
    struct Camera* camera = get_local_active_camera();
    long mouse_x = GetMouseX();
    long mouse_y = GetMouseY();
    // Get map coordinates from mouse position on parchment screen
    int32_t map_x;
    int32_t map_y;
    TbBool map_valid = point_to_overhead_map(camera, mouse_x / pixel_size, mouse_y / pixel_size, &map_x, &map_y);
    if  (map_valid)
    {
        MapSubtlCoord stl_x = coord_subtile(map_x);
        MapSubtlCoord stl_y = coord_subtile(map_y);
        if (left_button_clicked) {
            left_button_clicked = 0;
        }
        if (left_button_released) {
            left_button_released = 0;
            set_players_packet_action(player, PckA_ZoomFromMap, stl_x, stl_y, 0, 0);
            return true;
        }
    }

    if (right_button_clicked) {
        right_button_clicked = 0;
    }
    if (right_button_released) {
        right_button_released = 0;
        zoom_from_parchment_map();
        return true;
    }
    if (get_players_packet_action(player) != PckA_None)
        return true;
    {
      if (is_game_key_pressed(Gkey_ToggleTooltips, true, false))
      {
          toggle_tooltips();
      }
      if (is_game_key_pressed(Gkey_CheatMenu1, true, false))
      {
          toggle_main_cheat_menu();
      }
      if (is_game_key_pressed(Gkey_SwitchToMap, true, false))
      {
          turn_off_all_window_menus();
          zoom_from_parchment_map();
          return true;
      }
      return false;
    }
}

static void get_isometric_or_front_view_mouse_inputs(struct Packet *pckt,int rotate_pressed,TbBool mods_used)
{
    // Reserve the scroll wheel for the resurrect and transfer creature specials, and
    // for the in-game Load/Save menus (there the wheel scrolls the savegame list).
    if (!wheel_reserved_by_menu() && !rotate_pressed && !mods_used)
    {
        // mouse scroll zoom unaffected by frameskip
        if ((pckt->control_flags & PCtr_MapCoordsValid) != 0)
        {
            if (wheel_scrolled_up)
            {
                if (zoom_to_mouse_option == ZoomToMouse_Wheel)
                    set_packet_control(pckt, PCtr_ViewZoomPos);
                set_packet_control(pckt, PCtr_ViewZoomIn);
            }
            if (wheel_scrolled_down)
            {
                if (zoom_to_mouse_option == ZoomToMouse_Wheel)
                    set_packet_control(pckt, PCtr_ViewZoomPos);
                set_packet_control(pckt, PCtr_ViewZoomOut);
            }
        }
        else
        {
            update_query_menu();
        }
    }
    if (menu_is_active(GMnu_BATTLE) && (rotate_pressed))
    {
        if (wheel_scrolled_up)
        {
            gui_previous_battle(0);
        }
        if (wheel_scrolled_down)
        {
            gui_next_battle(0);
        }
    }
    // Only pan the camera as often as normal despite frameskip
    if (! move_camera_this_turn)
        return;
    // Camera Panning : mouse at window edge scrolling feature
    if (!IsMouseInsideWindow())
    {
        return; // don't pan the camera if the mouse has left the window
    }
    if ((is_feature_on(Ft_DisableCursorCameraPanning) == false) && mouse_edge_panning_allowed) {
        int32_t mx = my_mouse_x;
        int32_t my = my_mouse_y;
        int32_t edge_scrolling_border = max(4, scale_fixed_DK_value(4));
        TbBool movement_key_held = false;
        if (mx <= edge_scrolling_border) {
            movement_key_held |= is_game_key_pressed(Gkey_MoveLeft, false, false) || is_key_pressed(KC_LEFT, KMod_DONTCARE);
            local_state.camera_movement_x = -1.0f;
        }
        if (mx >= MyScreenWidth - edge_scrolling_border) {
            movement_key_held |= is_game_key_pressed(Gkey_MoveRight, false, false) || is_key_pressed(KC_RIGHT, KMod_DONTCARE);
            local_state.camera_movement_x = 1.0f;
        }
        if (my <= edge_scrolling_border) {
            movement_key_held |= is_game_key_pressed(Gkey_MoveUp, false, false) || is_key_pressed(KC_UP, KMod_DONTCARE);
            local_state.camera_movement_y = -1.0f;
        }
        if (my >= MyScreenHeight - edge_scrolling_border) {
            movement_key_held |= is_game_key_pressed(Gkey_MoveDown, false, false) || is_key_pressed(KC_DOWN, KMod_DONTCARE);
            local_state.camera_movement_y = 1.0f;
        }
        if (movement_key_held && !rotate_pressed) {
            local_state.camera_speedup_pressed = true;
        }
    }
}

static void get_isometric_view_nonaction_inputs(struct Packet* packet)
{
    int rotate_pressed = is_game_key_pressed(Gkey_RotateMod, false, true);
    int speed_pressed = is_game_key_pressed(Gkey_SpeedMod, false, true);
    if ((get_local_user_state()->init_flags & UsrIF_KeyboardInputDisabled) != 0)
    {
      local_state.camera_speedup_pressed = false;
      return;
    }
    local_state.camera_speedup_pressed = (speed_pressed != 0);
    if (speed_pressed != 0)
        packet->additional_packet_values |= PCAdV_AlternatePressed;
    TbBool no_mods = ((rotate_pressed != 0) || (speed_pressed != 0) || (check_current_gui_layer(GuiLayer_OneClick)));

    get_isometric_or_front_view_mouse_inputs(packet, rotate_pressed, no_mods);
    get_camera_gesture_inputs(packet);
    // Only update the camera as often as normal despite frameskip
    if (move_camera_this_turn)
    {
        static TbBool rotating = false;
        const TbBool set_rotate_pos = ! rotating;
        rotating = false;

        if (rotate_pressed)
        {
            if (is_game_key_pressed(Gkey_MoveLeft, false, no_mods) || is_key_pressed(KC_LEFT, KMod_DONTCARE))
            {
                if (rotate_around_mouse_option == RotateAroundMouse_MovementKeys)
                    local_state.camera_rotate_around_cursor = true;
                local_state.camera_rotate_cw = true;
                rotating = true;
            }
            if (is_game_key_pressed(Gkey_MoveRight, false, no_mods) || is_key_pressed(KC_RIGHT, KMod_DONTCARE))
            {
                if (rotate_around_mouse_option == RotateAroundMouse_MovementKeys)
                    local_state.camera_rotate_around_cursor = true;
                local_state.camera_rotate_ccw = true;
                rotating = true;
            }
            if (is_game_key_pressed(Gkey_MoveUp, false, no_mods) || is_key_pressed(KC_UP, KMod_DONTCARE))
                set_packet_control(packet, PCtr_ViewZoomIn);
            if (is_game_key_pressed(Gkey_MoveDown, false, no_mods) || is_key_pressed(KC_DOWN, KMod_DONTCARE))
                set_packet_control(packet, PCtr_ViewZoomOut);
        } else
        {
            if (is_game_key_pressed(Gkey_RotateCW, false, false))
            {
                if (rotate_around_mouse_option == RotateAroundMouse_RotationKeys)
                    local_state.camera_rotate_around_cursor = true;
                local_state.camera_rotate_cw = true;
                rotating = true;
            }
            if (is_game_key_pressed(Gkey_RotateCCW, false, false))
            {
                if (rotate_around_mouse_option == RotateAroundMouse_RotationKeys)
                    local_state.camera_rotate_around_cursor = true;
                local_state.camera_rotate_ccw = true;
                rotating = true;
            }
            if (is_game_key_pressed(Gkey_ZoomIn, false, false))
                set_packet_control(packet, PCtr_ViewZoomIn);
            if (is_game_key_pressed(Gkey_ZoomOut, false, false))
                set_packet_control(packet, PCtr_ViewZoomOut);
            if (is_game_key_pressed(Gkey_TiltUp, false, false))
                set_packet_control(packet, PCtr_ViewTiltUp);
            if (is_game_key_pressed(Gkey_TiltDown, false, false))
                set_packet_control(packet, PCtr_ViewTiltDown);
            if (is_game_key_pressed(Gkey_TiltReset, false, false))
                set_packet_control(packet, PCtr_ViewTiltReset);

            get_movement_inputs(&local_state.camera_movement_x, &local_state.camera_movement_y, no_mods);
        }
        if (! set_rotate_pos)
            local_state.camera_rotate_around_cursor = false;
    }
}

static void get_overhead_view_nonaction_inputs(void)
{
    SYNCDBG(19,"Starting");
    struct Packet* pckt = get_local_packet();
    int rotate_pressed = is_game_key_pressed(Gkey_RotateMod, false, true);
    int speed_pressed = is_game_key_pressed(Gkey_SpeedMod, false, true);
    local_state.camera_speedup_pressed = false;
    if ((get_local_user_state()->init_flags & UsrIF_KeyboardInputDisabled) == 0)
    {
        local_state.camera_speedup_pressed = (speed_pressed != 0);
        if (speed_pressed)
          pckt->additional_packet_values |= PCAdV_AlternatePressed;
        if (rotate_pressed)
        {
          if ( is_game_key_pressed(Gkey_MoveUp, false, speed_pressed!=0) )
            set_packet_control(pckt, PCtr_ViewZoomIn);
          if ( is_game_key_pressed(Gkey_MoveDown, false, speed_pressed!=0) )
            set_packet_control(pckt, PCtr_ViewZoomOut);
        }
    }
}

static void get_front_view_nonaction_inputs(struct Packet* pckt)
{
    static TbClockMSec last_rotate_left_time = 0;
    static TbClockMSec last_rotate_right_time = 0;
    int rotate_pressed = is_game_key_pressed(Gkey_RotateMod, false, true);
    int speed_pressed = is_game_key_pressed(Gkey_SpeedMod, false, true);
    TbBool no_mods = ((rotate_pressed != 0) || (speed_pressed != 0) || (check_current_gui_layer(GuiLayer_OneClick)));

    if ((get_local_user_state()->init_flags & UsrIF_KeyboardInputDisabled) != 0)
    {
      local_state.camera_speedup_pressed = false;
      return;
    }
    local_state.camera_speedup_pressed = (speed_pressed != 0);
    if (speed_pressed != 0)
      pckt->additional_packet_values |= PCAdV_AlternatePressed;

    get_isometric_or_front_view_mouse_inputs(pckt,rotate_pressed,no_mods);
    get_camera_gesture_inputs(pckt);
    // Only update the camera as often as normal despite frameskip
    if (move_camera_this_turn)
    {
        if (rotate_pressed)
        {
            if (is_game_key_pressed(Gkey_MoveLeft, false, no_mods) || is_key_pressed(KC_LEFT, KMod_DONTCARE))
            {
                if (LbTimerClock() > last_rotate_left_time + 250)
                {
                    local_state.camera_rotate_cw = true;
                    last_rotate_left_time = LbTimerClock();
                }
            }
            if (is_game_key_pressed(Gkey_MoveRight, false, no_mods) || is_key_pressed(KC_RIGHT, KMod_DONTCARE))
            {
                if (LbTimerClock() > last_rotate_right_time + 250)
                {
                    local_state.camera_rotate_ccw = true;
                    last_rotate_right_time = LbTimerClock();
                }
            }
            if (is_game_key_pressed(Gkey_MoveUp, false, no_mods) || is_key_pressed(KC_UP, KMod_DONTCARE))
                set_packet_control(pckt, PCtr_ViewZoomIn);
            if (is_game_key_pressed(Gkey_MoveDown, false, no_mods) || is_key_pressed(KC_DOWN, KMod_DONTCARE))
                set_packet_control(pckt, PCtr_ViewZoomOut);
        }
        else
        {
            if (is_game_key_pressed(Gkey_RotateCW, false, false))
            {
                if (LbTimerClock() > last_rotate_left_time + 250)
                {
                    local_state.camera_rotate_cw = true;
                    last_rotate_left_time = LbTimerClock();
                }
            }
            if (is_game_key_pressed(Gkey_RotateCCW, false, false))
            {
                if (LbTimerClock() > last_rotate_right_time + 250)
                {
                    local_state.camera_rotate_ccw = true;
                    last_rotate_right_time = LbTimerClock();
                }
            }

            get_movement_inputs(&local_state.camera_movement_x, &local_state.camera_movement_y, no_mods);
        }
        if (is_game_key_pressed(Gkey_ZoomIn, false, false))
            set_packet_control(pckt, PCtr_ViewZoomIn);
        if (is_game_key_pressed(Gkey_ZoomOut, false, false))
            set_packet_control(pckt, PCtr_ViewZoomOut);
    }
}

/**
 * Updates given position and context variables.
 * Makes no changes to the Game or Packets.
 */
static TbBool get_player_coords_and_context(struct Coord3d *pos, unsigned char *context)
{
  unsigned long x;
  unsigned long y;
  struct PlayerInfo* player = get_my_player();
  TbBool cursor_locked = local_cursor_is_locked();
  TbBool hand_is_empty = (get_local_user_state_prediction()->num_things_in_hand == 0);
  if ((pointer_x < 0) || (pointer_y < 0)
   || (pointer_x >= local_state.engine_window_width/pixel_size)
   || (pointer_y >= local_state.engine_window_height/pixel_size))
      return false;
  if (top_pointed_at_x <= game.map_subtiles_x)
    x = top_pointed_at_x;
  else
    x = game.map_subtiles_x;
  if (top_pointed_at_y <= game.map_subtiles_y)
    y = top_pointed_at_y;
  else
    y = game.map_subtiles_y;
  unsigned int slb_x = subtile_slab(x);
  unsigned int slb_y = subtile_slab(y);

  struct SlabMap* slb = get_slabmap_block(slb_x, slb_y);
  struct SlabConfigStats* slabst = get_slab_stats(slb);
  if (slab_kind_is_door(slb->kind) && (slabmap_owner(slb) == player->id_number) && (!cursor_locked))
  {
    *context = CSt_DoorKey;
    pos->x.val = (x<<8) + top_pointed_at_frac_x;
    pos->y.val = (y<<8) + top_pointed_at_frac_y;
  } else
  if (!hand_is_empty)
  {
    *context = CSt_PowerHand;
    pos->x.val = (x<<8) + top_pointed_at_frac_x;
    pos->y.val = (y<<8) + top_pointed_at_frac_y;
  } else
  if (!subtile_revealed(x,y,player->id_number))
  {
    *context = CSt_PickAxe;
    pos->x.val = (x<<8) + top_pointed_at_frac_x;
    pos->y.val = (y<<8) + top_pointed_at_frac_y;
  } else
  if (((slb_x >= game.map_tiles_x) || (slb_y >= game.map_tiles_y)) && (!cursor_locked))
  {
    *context = CSt_DefaultArrow;
    pos->x.val = (block_pointed_at_x<<8) + pointed_at_frac_x;
    pos->y.val = (block_pointed_at_y<<8) + pointed_at_frac_y;
  } else
  if (((slabst->block_flags & (SlbAtFlg_Filled|SlbAtFlg_Digable|SlbAtFlg_Valuable)) != 0) || (cursor_locked))
  {
    *context = CSt_PickAxe;
    pos->x.val = (x<<8) + top_pointed_at_frac_x;
    pos->y.val = (y<<8) + top_pointed_at_frac_y;
  } else
  {
    pos->x.val = (block_pointed_at_x<<8) + pointed_at_frac_x;
    pos->y.val = (block_pointed_at_y<<8) + pointed_at_frac_y;
    *context = CSt_PowerHand;
  }
  if ((*context == CSt_PowerHand) && (!cursor_locked))
  {
    struct Thing* thing = get_nearest_thing_for_hand_or_slap(player->id_number, pos->x.val, pos->y.val, true);
    if (!thing_is_invalid(thing)) {
      local_state.local_thing_under_hand = thing->index;
    } else
    if (hand_is_empty)
    {
      *context = CSt_DefaultArrow;
    }
  }
  if (pos->x.val >= (game.map_subtiles_x << 8))
    pos->x.val = (game.map_subtiles_x << 8)-1;
  if (pos->y.val >= (game.map_subtiles_y << 8))
    pos->y.val = (game.map_subtiles_y << 8)-1;
  return true;
}

/**
 * Fill packet structure with non action user input in dungeon view.
 */
static void get_dungeon_control_nonaction_inputs(void)
{
  const struct UserState* ustate = get_local_user_state_prediction();
  struct Coord3d pos;
  my_mouse_x = GetMouseX();
  my_mouse_y = GetMouseY();
  struct Camera* camera = get_local_active_camera();
  struct Packet* pckt = get_local_packet();
  local_state.local_thing_under_hand = 0;
  unset_packet_control(pckt, PCtr_MapCoordsValid);
  if (ustate->work_state == PSt_CtrlDungeon)
  {
      unsigned char context;
      if (get_player_coords_and_context(&pos, &context))
      {
          set_players_packet_position(pckt, pos.x.val, pos.y.val, context);
    }
  } else
  {
    if (screen_to_map(camera, my_mouse_x, my_mouse_y, &pos))
    {
        set_players_packet_position(pckt, pos.x.val, pos.y.val, 0);
        pckt->additional_packet_values &= ~PCAdV_ContextMask; // reset cursor states to 0 (CSt_DefaultArrow)
        switch (ustate->work_state)
        {
            case PSt_KillCreatr:
            case PSt_ConvertCreatr:
            case PSt_LevelCreatureUp:
            case PSt_LevelCreatureDown:
            case PSt_QueryAll:
            case PSt_MkHappy:
            case PSt_MkAngry:
            case PSt_DestroyThing:
            case PSt_CreatrInfoAll:
            {
                local_state.local_thing_under_hand = ustate->thing_under_hand;
                break;
            }
            case PSt_OrderCreatr:
            {
                if ( (get_local_user_state()->controlled_thing_idx == 0) || (ustate->thing_under_hand == get_local_user_state()->controlled_thing_idx) )
                {
                    local_state.local_thing_under_hand = ustate->thing_under_hand;
                }
                break;
            }
            default:
            {
                struct Thing* thing = get_thing_under_hand(get_my_user(), pos.x.val, pos.y.val);
                if (!thing_is_invalid(thing)) {
                    local_state.local_thing_under_hand = thing->index;
                }
                break;
            }
        }
    }
  }
  if (is_game_key_pressed(Gkey_ExitGame, true, false))
  {
    turn_on_menu(GMnu_QUIT);
  }
  if (zoom_to_mouse_option == ZoomToMouse_Always)
      set_packet_control(pckt, PCtr_ViewZoomPos);
  if (rotate_around_mouse_option == RotateAroundMouse_Always)
      local_state.camera_rotate_around_cursor = true;
  if ((get_local_user_state()->init_flags & UsrIF_NewMPMessage) == 0)
  {
      if (get_local_view_type() == PVT_MapScreen)
          get_overhead_view_nonaction_inputs();
      else
      switch (camera->view_mode)
      {
      case PVM_IsoWibbleView:
      case PVM_IsoStraightView:
          get_isometric_view_nonaction_inputs(pckt);
          break;
      case PVM_FrontView:
          get_front_view_nonaction_inputs(pckt);
          break;
      }
  }
}

static void get_map_nonaction_inputs(void)
{
    SYNCDBG(9,"Starting");
    struct Coord3d pos;
    pos.x.val = 0;
    pos.y.val = 0;
    pos.z.val = 0;
    struct Camera* camera = get_local_active_camera();
    TbBool coords_valid = screen_to_map(camera, GetMouseX(), GetMouseY(), &pos);
    set_players_packet_position(get_local_packet(), pos.x.val, pos.y.val, 0);
    struct Packet* pckt = get_local_packet();
    if (coords_valid) {
        set_packet_control(pckt, PCtr_MapCoordsValid);
    } else {
        unset_packet_control(pckt, PCtr_MapCoordsValid);
    }
    if (((game.operation_flags & GOF_Paused) == 0) && (get_local_view_type() == PVT_MapScreen))
    {
        get_overhead_view_nonaction_inputs();
    }
}

static void clear_mouse_button_states(void)
{
    left_button_clicked = 0;
    left_button_released = 0;
    right_button_clicked = 0;
    right_button_released = 0;
}

static TbBool get_observer_camera_click_inputs(void)
{
    TbBool camera_active = is_observer_camera_active();
    if ((!left_button_released && !right_button_released) || (camera_active && game_is_busy_doing_gui())) {
        return false;
    }
    if (mouse_is_over_watched_player_name()) {
        if (right_button_released) {
            observer_cycle_user(-1);
        } else {
            observer_cycle_user(1);
        }
    } else if (!observer_query_input()) {
        if (get_local_view_type() == PVT_MapScreen && left_button_released) {
            int32_t map_x;
            int32_t map_y;
            if (point_to_overhead_map(get_local_active_camera(), GetMouseX() / pixel_size, GetMouseY() / pixel_size, &map_x, &map_y)) {
                detach_observer_camera();
                observer_camera_jump(coord_subtile(map_x), coord_subtile(map_y));
            }
        } else if (camera_active) {
            return_to_player_camera();
        }
    }
    clear_mouse_button_states();
    return true;
}

static short get_observer_inputs(void)
{
    struct UserState *ustate = get_local_user_state();
    observer_update_query();
    if ((ustate->init_flags & UsrIF_NewMPMessage) != 0) {
        get_players_message_inputs();
        return true;
    }
    if (replay.load_enable && get_packet_load_game_control_inputs()) {
        return true;
    }
    if (is_key_pressed(KC_RETURN, KMod_NONE)) {
        ustate->init_flags |= UsrIF_NewMPMessage;
        LbStartTextInput();
        clear_key_pressed(KC_RETURN);
        return true;
    }
    if (!a_menu_window_is_active() && is_game_key_pressed(Gkey_FinishLevel, true, false)) {
        observer_cycle_user(1);
        return true;
    }
    if (!a_menu_window_is_active() && !game_is_busy_doing_gui_string_input() && observer_camera_input_pressed()) {
        detach_observer_camera();
    }
    const unsigned char view_type = get_local_view_type();
    if (view_type == PVT_DungeonTop) {
        if (local_state.show_gui && menu_is_active(GMnu_SPELL_LOST)) {
            initialise_tab_tags_and_menu(GMnu_QUERY);
            turn_off_all_panel_menus();
            turn_on_menu(GMnu_QUERY);
        }
    }
    if (!get_gui_inputs(1) && !a_menu_window_is_active()) {
        if (view_type == PVT_DungeonTop) {
            if (get_bookmark_inputs() || zoom_shortcuts()) {
                return true;
            }
            get_status_panel_keyboard_action_inputs();
        }
        if (clicked_on_small_map || grabbed_small_map) {
            get_observer_camera_inputs();
            return true;
        }
        if (get_observer_camera_click_inputs()) {
            return true;
        }
        get_observer_camera_inputs();
    }
    return true;
}

static short get_packet_load_game_inputs(void)
{
    set_replay_playback_paused(a_menu_window_is_active());
    if (replay_playback_is_paused())
    {
        clear_packets();
    } else
    {
        if (flag_is_set(game.operation_flags, GOF_Paused)) {
            clear_users_button_state();
            process_pause_packet(0, 0);
        }
        clear_flag(game.operation_flags, GOF_Paused);
        replay_rewind_capture();
        load_packets_for_turn(replay.pckt_gameturn);
        replay.pckt_gameturn++;
    }
    gui_process_inputs();
    get_interface_inputs();
    get_observer_inputs();
    if (get_speed_control_inputs())
        return false;
    if (get_screen_control_inputs())
        return false;
    if (get_screen_capture_inputs())
        return false;
    return false;
}

/**
 * Inputs for demo mode. In this mode, the only control keys
 * should take the game back into main menu.
 */
static TbBool get_packet_load_demo_inputs(void)
{
  if (is_key_pressed(KC_SPACE,KMod_DONTCARE) ||
      is_key_pressed(KC_ESCAPE,KMod_DONTCARE) ||
      is_key_pressed(KC_RETURN,KMod_DONTCARE) ||
      (is_game_key_pressed(Gkey_ExitGame, true ,false)) ||
      left_button_clicked)
  {
      clear_key_pressed(KC_SPACE);
      clear_key_pressed(KC_ESCAPE);
      clear_key_pressed(KC_RETURN);
      left_button_clicked = 0;
      quit_game = 1;
      return true;
  }
  return false;
}

static void get_creature_control_nonaction_inputs(void)
{
    if ((get_local_user_state()->init_flags & UsrIF_CreaturePassengerMode) != 0)
    {
        return;
    }
    struct Packet* pckt = get_local_packet();
    long x = GetMouseX();
    long y = GetMouseY();
    struct Thing* thing = thing_get(get_local_user_state()->controlled_thing_idx);
    TRACE_THING(thing);
    TbBool cheat_menu_active = cheat_menu_is_active();
    // With a mouse the cursor is kept in the middle and its offset turns the
    // creature. A touch on the side panel (abilities, query) puts the cursor
    // there instead: that is not looking around, and the cursor must stay
    // put for the panel button to get its click.
    TbBool on_touch_menu = touch_buttons_wanted &&
        ((local_state.show_gui && (x < status_panel_width)) || (point_is_over_gui_menu(x, y) >= 0));
    if (((MyScreenWidth >> 1) != x) || ((MyScreenHeight >> 1) != y))
    {
        if (!cheat_menu_active && !a_menu_window_is_active() && !on_touch_menu)
        {
            LbMouseSetPositionInitial((MyScreenWidth / pixel_size) >> 1, (MyScreenHeight / pixel_size) >> 1);
        }
    }
    pckt->pos_x = 0;
    pckt->pos_y = 0;
    if (!cheat_menu_active && !a_menu_window_is_active() && !on_touch_menu)
    {
        long centerX = MyScreenWidth / 2;
        long centerY = MyScreenHeight / 2;
        long deltaX = x - centerX;
        long deltaY = y - centerY;
        long k;

        // Map to the range -255 to 255
        pckt->pos_x = 255 * deltaX / centerX;
        if (settings.first_person_move_invert) {
            pckt->pos_y = 255 * deltaY / centerY;
        } else {
            pckt->pos_y = -255 * deltaY / centerY;
        }

        long i = settings.first_person_move_sensitivity + 1;
        x = pckt->pos_x;
        y = pckt->pos_y;

        if (i < 6) {
            k = 5 - settings.first_person_move_sensitivity;
            pckt->pos_x = x / k;
            pckt->pos_y = y / k;
        } else if (i > 6) {
            k = settings.first_person_move_sensitivity - 5;
            pckt->pos_x = k * x;
            pckt->pos_y = k * y;
        }

        if (pckt->pos_x < -255) {
            pckt->pos_x = -255;
        } else if (pckt->pos_x > 255) {
            pckt->pos_x = 255;
        }
        if (pckt->pos_y < -255) {
            pckt->pos_y = -255;
        } else if (pckt->pos_y > 255) {
            pckt->pos_y = 255;
        }
    }
    // packet stores creature's absolute facing angle
    look_local_first_person_camera(thing, pckt->pos_x, pckt->pos_y, &pckt->pos_x, &pckt->pos_y);
    // Now do user actions
    if (thing_is_creature(thing))
    {
        if (left_button_clicked)
        {
            left_button_clicked = 0;
            left_button_released = 0;
        }
        if (right_button_clicked)
        {
            right_button_clicked = 0;
            right_button_released = 0;
        }

        struct Packet* packet = get_local_packet();
        static float creature_movement_accum_x = 0.0f;
        static float creature_movement_accum_y = 0.0f;
        float movement_delta_x = 0.0f;
        float movement_delta_y = 0.0f;
        get_movement_inputs(&movement_delta_x, &movement_delta_y, true);
        creature_movement_accum_x += movement_delta_x;
        creature_movement_accum_y += movement_delta_y;

        if (creature_movement_accum_x >= 1.0f) {
            set_packet_control(packet, PCtr_MoveRight);
            creature_movement_accum_x = 0.0f;
        }
        else if (creature_movement_accum_x <= -1.0f) {
            set_packet_control(packet, PCtr_MoveLeft);
            creature_movement_accum_x = 0.0f;
        }

        if (creature_movement_accum_y >= 1.0f) {
            set_packet_control(packet, PCtr_MoveDown);
            creature_movement_accum_y = 0.0f;
        }
        else if (creature_movement_accum_y <= -1.0f) {
            set_packet_control(packet, PCtr_MoveUp);
            creature_movement_accum_y = 0.0f;
        }
        
        if (flag_is_set(thing->movement_flags, TMvF_Flying))
        {
            if (is_game_key_pressed(Gkey_Ascend, false, true))
                set_packet_control(pckt, PCtr_Ascend);
            if (is_game_key_pressed(Gkey_Descend, false, true))
                set_packet_control(pckt, PCtr_Descend);
        }
    }
}

static void get_player_gui_clicks(void)
{
  if ( ((game.operation_flags & GOF_Paused) != 0) && ((game.operation_flags & GOF_WorldInfluence) == 0))
    return;
  struct PlayerInfo *player = get_my_player();
  struct UserState *ustate = get_local_user_state();
  const struct UserState *predicted_ustate = get_local_user_state_prediction();
  switch (get_local_view_type())
  {
  case PVT_CreaturePasngr:
      if (right_button_released)
      {
        struct Thing *thing = thing_get(get_local_user_state()->controlled_thing_idx);
        if (thing->class_id == TCls_Creature)
        {
          if (a_menu_window_is_active())
          {
            game.view_mode_flags &= ~GNFldD_CreaturePasngr;
            ustate->init_flags &= ~UsrIF_CreaturePassengerMode;
            turn_off_all_window_menus();
          } else
          {
            game.view_mode_flags |= GNFldD_CreaturePasngr;
            ustate->init_flags |= UsrIF_CreaturePassengerMode;
            turn_on_menu(GMnu_QUERY);
          }
        }
      }
      break;
  case PVT_CreatureContrl:
  case PVT_MapScreen:
  case PVT_MapFadeIn:
  case PVT_MapFadeOut:
      break;
  default:
      if (right_button_clicked)
      {
          if (right_click_tag_mode_toggle)
          {
              if (predicted_ustate->work_state == PSt_CtrlDungeon)
              {
                  switch (predicted_ustate->primary_cursor_state)
                  {
                      case CSt_PickAxe:
                      {
                          if (!a_menu_window_is_active())
                          {
                              if (!left_button_held)
                              {
                                  long mode = settings.highlight_mode;
                                  mode ^= 1;
                                  set_players_packet_action(player, PckA_RoomspaceHighlightToggle, mode, 1, 0, 0);
                              }
                              else
                              {
                                  set_players_packet_action(player, PckA_SetRoomspaceHighlight, settings.highlight_mode, 1, 0, 0);
                                  right_button_clicked = 0;
                              }
                          }
                      break;
                      }
                      case CSt_PowerHand:
                      {
                         if (predicted_ustate->thing_under_hand == 0)
                         {
                             if (!a_menu_window_is_active())
                             {
                                if (flag_is_set(predicted_ustate->additional_flags, UsrAF_ChosenSubTileIsHigh))
                                {
                                    if (!left_button_held)
                                    {
                                        long mode = settings.highlight_mode;
                                        mode ^= 1;
                                        set_players_packet_action(player, PckA_RoomspaceHighlightToggle, mode, 1, 0, 0);
                                    }
                                    else
                                    {
                                        set_players_packet_action(player, PckA_SetRoomspaceHighlight, settings.highlight_mode, 1, 0, 0);
                                    }
                                    right_button_clicked = 0;
                                }
                             }
                          }
                         break;
                       } 
                  }
              }
          }
        // do NOT do right_button_clicked = 0 here: it breaks dropping creatures!
      }
      if (right_button_released)
      {
        if ((predicted_ustate->work_state != PSt_HoldInHand) || (predicted_ustate->num_things_in_hand == 0)) {
          if ( !turn_off_all_window_menus() )
          {
            if (predicted_ustate->work_state == PSt_CreatrQuery)
            {
              turn_off_query_menus();
              set_players_packet_action(player, PckA_SetPlyrState, PSt_CtrlDungeon, 0, 0, 0);
              right_button_released = 0;
            } else
            if ((predicted_ustate->work_state != PSt_CreatrInfo) && (predicted_ustate->work_state != PSt_CreatrInfoAll) && (predicted_ustate->work_state != PSt_CtrlDungeon))
            {
              set_players_packet_action(player, PckA_SetPlyrState, PSt_CtrlDungeon, 0, 0, 0);
              right_button_released = 0;
            }
          }
        }
      }
      break;
  }

  if ( game_is_busy_doing_gui() )
  {
    set_players_packet_control(player, PCtr_Gui);
  }
}

static TbBool active_menu_functions_while_paused(void)
{
    return (menu_is_active(GMnu_QUIT) || menu_is_active(GMnu_OPTIONS) || menu_is_active(GMnu_LOAD) || menu_is_active(GMnu_SAVE)
         || menu_is_active(GMnu_VIDEO) || menu_is_active(GMnu_SOUND) || menu_is_active(GMnu_ERROR_BOX) || menu_is_active(GMnu_AUTOPILOT));
}

/** Fill packet struct with game action information.
 */
static short get_inputs(void)
{
    move_camera_this_turn = update_local_camera_time();

    if ((game.mode_flags & MFlg_IsDemoMode) != 0)
    {
        SYNCDBG(5,"Starting for demo mode");
        load_packets_for_turn(replay.pckt_gameturn);
        replay.pckt_gameturn++;
        get_packet_load_demo_inputs();
        return false;
    }
    if (replay.load_enable)
    {
        SYNCDBG(5,"Loading packet inputs");
        return get_packet_load_game_inputs();
    }
    struct PlayerInfo* player = get_my_player();
    if (((get_local_user_state()->init_flags & UsrIF_MouseInputDisabled) != 0) || (get_local_map_fade() != PVT_None))
    {
        SYNCDBG(5,"Starting for creature or map fade");
        // Store the creature's facing so possession does not send 0,0 and turn it north.
        struct Thing *thing = thing_get(get_local_user_state()->controlled_thing_idx);
        if ((get_local_view_type() == PVT_CreatureContrl) && thing_exists(thing))
            set_players_packet_position(get_local_packet(), thing->move_angle_xy, thing->move_angle_z, 0);
        else
            set_players_packet_position(get_local_packet(), 0, 0 , 0);
        unset_packet_control(get_local_packet(), PCtr_MapCoordsValid);
        if ((!game_is_busy_doing_gui_string_input()) && ((game.operation_flags & GOF_Paused) != 0))
        {
            if (is_game_key_pressed(Gkey_PauseMenu, true, false) || is_game_key_pressed(Gkey_TogglePause, true, false) || get_paused_message_inputs())
            {
                set_packet_pause_toggle();
            }
            else if( flag_is_set(start_params.debug_flags, DFlg_FrameStep) )
            {
                if( is_key_pressed(KC_PERIOD, SDL_KMOD_NONE) )
                {
                    game.frame_step = true;
                    set_packet_pause_toggle();
                    clear_key_pressed(KC_PERIOD);
                }
            }
        }
        return false;
    }
    SYNCDBG(5,"Starting");
    gui_process_inputs();
    get_interface_inputs();
    if (observer_is_active()) {
        return get_observer_inputs();
    }
    if (player->victory_state == VicS_LostLevel)
    {
        if (!is_active_keeper(player))
        {
            get_level_lost_inputs();
            return true;
        }
        struct Thing* thing = thing_get(get_local_user_state()->controlled_thing_idx);
        TRACE_THING(thing);
        if (!thing_is_creature(thing))
        {
            get_level_lost_inputs();
            return true;
        }
        struct CreatureControl* cctrl = creature_control_get_from_thing(thing);
        if ((cctrl->creature_state_flags & TF2_Spectator) == 0)
        {
            get_level_lost_inputs();
            return true;
        }
    }
    TbBool inp_handled = false;
    if (!flag_is_set(game.operation_flags,GOF_Paused) || active_menu_functions_while_paused() || flag_is_set(game.operation_flags,GOF_WorldInfluence))
        inp_handled = get_gui_inputs(1);
    if (!inp_handled)
        inp_handled = get_global_inputs();
    if (game_is_busy_doing_gui_string_input())
      return false;
    get_screen_capture_inputs();
    unsigned char view_type = get_local_view_type();
    SYNCDBG(7,"Getting inputs for view %d",(int)view_type);
    switch (view_type)
    {
    case PVT_DungeonTop:
        get_dungeon_control_pausable_action_inputs();
        if (!inp_handled)
            inp_handled = get_dungeon_control_action_inputs();
        get_dungeon_control_nonaction_inputs();
        get_player_gui_clicks();
        get_packet_control_mouse_clicks();
        return inp_handled;
    case PVT_CreatureContrl:
        if (!inp_handled)
            inp_handled = get_creature_control_action_inputs();
        get_creature_control_nonaction_inputs();
        get_player_gui_clicks();
        get_packet_control_mouse_clicks();
        return inp_handled;
    case PVT_CreaturePasngr:
        if (!inp_handled)
            inp_handled = get_creature_passenger_action_inputs();
        get_player_gui_clicks();
        get_packet_control_mouse_clicks();
        return inp_handled;
    case PVT_MapScreen:
        inp_handled = get_map_action_inputs();
        get_map_nonaction_inputs();
        get_player_gui_clicks();
        get_packet_control_mouse_clicks();
        // Unset button release events if we're going to do an action; this is to avoid casting
        // spells or doing other actions just after switch from parchment to dungeon view
        if (get_players_packet_action(player) != PckA_None)
            unset_players_packet_control(player, PCtr_LBtnRelease|PCtr_RBtnRelease);
        return inp_handled;
    default:
        SYNCDBG(7,"Default exit");
        return false;
    }
}

void input(void)
{
    SYNCDBG(4,"Starting");

    update_mouse();
    update_key_modifiers();
    update_gui_layer();

    if ((game_is_busy_doing_gui_string_input()) && (lbInkey>0))
    {
      lbKeyOn[lbInkey] = 0;
    }
    struct Packet* pckt = get_local_packet();
    if (is_game_key_pressed(Gkey_CrtrContrlMod, false, false) != 0)
      pckt->additional_packet_values |= PCAdV_CrtrContrlPressed;
    else
      pckt->additional_packet_values &= ~PCAdV_CrtrContrlPressed;
    if (is_game_key_pressed(Gkey_CrtrQueryMod, false, false) != 0)
      pckt->additional_packet_values |= PCAdV_CrtrQueryPressed;
    else
      pckt->additional_packet_values &= ~PCAdV_CrtrQueryPressed;
    if (left_button_clicked) {
        left_click_modifier_values = pckt->additional_packet_values & (PCAdV_CrtrContrlPressed | PCAdV_CrtrQueryPressed);
    }
    if (left_button_held || left_button_released) {
        pckt->additional_packet_values |= left_click_modifier_values;
    }
    if (is_game_key_pressed(Gkey_RotateMod, false, false) != 0)
        pckt->additional_packet_values |= PCAdV_RotatePressed;
    else
        pckt->additional_packet_values &= ~PCAdV_RotatePressed;
    if (menu_is_active(GMnu_OPTIONS) || menu_is_active(GMnu_QUIT) || menu_is_active(GMnu_LOAD) || menu_is_active(GMnu_SAVE)
        || menu_is_active(GMnu_VIDEO) || menu_is_active(GMnu_SOUND) || menu_is_active(GMnu_AUTOPILOT))
        set_packet_control(pckt, PCtr_GameMenuOpen);
    else
        unset_packet_control(pckt, PCtr_GameMenuOpen);
    if (flag_is_set(get_local_user_state()->init_flags, UsrIF_NewMPMessage))
        set_packet_control(pckt, PCtr_ChatOpen);
    else
        unset_packet_control(pckt, PCtr_ChatOpen);
    if (menu_is_active(GMnu_DUNGEON_SPECIAL) || menu_is_active(GMnu_RESURRECT_CREATURE) || menu_is_active(GMnu_TRANSFER_CREATURE))
        set_packet_control(pckt, PCtr_SpecialMenuOpen);
    else
        unset_packet_control(pckt, PCtr_SpecialMenuOpen);

    get_inputs();
    if ((game.mode_flags & MFlg_IsDemoMode) == 0 && !replay.load_enable) {
        update_local_view_prediction(pckt);
    }
    memset(lbKeyPressed, 0, sizeof(lbKeyPressed));

    SYNCDBG(7,"Finished");
}

short get_gui_inputs(short gameplay_on)
{
  static ActiveButtonID over_slider_button = -1;
  SYNCDBG(7,"Starting");
  battle_creature_over = 0;
  gui_room_type_highlighted = -1;
  gui_door_type_highlighted = -1;
  gui_trap_type_highlighted = -1;
  gui_creature_type_highlighted = -1;
  if (gameplay_on) {
      update_creatr_model_activities_list(0);
      maintain_my_battle_list();
  }
  if (!lbDisplay.MLeftButton)
  {
      drag_menu_x = -999;
      drag_menu_y = -999;
      for (int idx = 0; idx < ACTIVE_BUTTONS_COUNT; idx++)
      {
        struct GuiButton *gbtn = &active_buttons[idx];
        if ((gbtn->flags & LbBtnF_Active) && (gbtn->gbtype == LbBtnT_Hotspot))
            gbtn->button_state_left_pressed = 0;
      }
  }
  update_busy_doing_gui_on_menu();

  // On touch screens a tap outside a menu window closes it, as the right button does.
  // The whole touch belongs to closing it: its hold and release must not reach
  // gameplay either (e.g. cast a chosen spell where the finger lifts).
  static TbBool touch_dismissing_menu = false;
  if (touch_dismissing_menu)
  {
      if (!left_button_held && !lbDisplay.MLeftButton)
          touch_dismissing_menu = false;
      left_button_clicked = 0;
      left_button_held = 0;
      left_button_released = 0;
  }
  if (gameplay_on && touch_buttons_wanted && left_button_clicked && a_menu_window_is_active()
      && !game_is_busy_doing_gui_string_input()
      && (point_is_over_gui_menu(GetMouseX(), GetMouseY()) < 0))
  {
      left_button_clicked = 0;
      left_button_held = 0;
      left_button_released = 0;
      touch_dismissing_menu = true;
      if (turn_off_all_window_menus())
          return true;
  }

  // click outside of edit box to end entry
  if (game_is_busy_doing_gui_string_input()
     && (left_button_clicked || right_button_clicked)
     && !(input_button->flags & LbBtnF_NoClickAway)
     && !check_if_mouse_is_over_button(input_button)
  )
  {
      finish_button_area_input();
  }
  
  int fmmenu_idx = first_monopoly_menu();
  int gmbtn_idx = -1;
  ActiveButtonID nx_over_slider_button = -1;
  struct GuiButton *gbtn;
  // Sweep through buttons
  for (int gidx = 0; gidx < ACTIVE_BUTTONS_COUNT; gidx++)
  {
      gbtn = &active_buttons[gidx];
      if ((gbtn->flags & LbBtnF_Active) == 0)
          continue;
      if (!get_active_menu(gbtn->gmenu_idx)->is_turned_on)
          continue;
      Gf_Btn_Callback callback = gbtn->maintain_call;
      if (callback != NULL)
          callback(gbtn);
      if ((gbtn->btype_value & LbBFeF_NoMouseOver) != 0)
          continue;
      // TODO GUI Introduce circular buttons instead of specific condition for pannel map
      if ((menu_id_to_number(GMnu_MAIN) >= 0) && mouse_is_over_panel_map(local_state.minimap_pos_x,local_state.minimap_pos_y))
          continue;
      TbBool dragging = (gbtn->gbtype == LbBtnT_DraggableBtn) && (gbtn->button_state_left_pressed != 0) && (lbDisplay.MLeftButton || left_button_released);
      if ( (check_if_mouse_is_over_button(gbtn) && !game_is_busy_doing_gui_string_input())
        || ((gbtn->gbtype == LbBtnT_Hotspot) && (gbtn->button_state_left_pressed != 0)) || dragging )
      {
          if ((fmmenu_idx == -1) || (gbtn->gmenu_idx == fmmenu_idx))
          {
            gmbtn_idx = gidx;
            gbtn->flags |= LbBtnF_MouseOver;
            busy_doing_gui = 1;
            callback = gbtn->ptover_event;
            if (callback != NULL)
                callback(gbtn);
            if ((gbtn->gbtype == LbBtnT_Hotspot) || dragging) {
                break;
            }
            if (gbtn->gbtype == LbBtnT_HorizSlider)
                nx_over_slider_button = gidx;
          } else
          {
            gbtn->flags &= ~LbBtnF_MouseOver;
          }
      } else
      {
          gbtn->flags &= ~LbBtnF_MouseOver;
      }
      if (gbtn->gbtype == LbBtnT_HorizSlider)
      {
          if (gui_slider_button_mouse_over_slider_tracker(gidx))
          {
              if ( left_button_clicked )
              {
                left_button_clicked = 0;
                nx_over_slider_button = gidx;
                over_slider_button = gidx;
                do_sound_menu_click();
              }
          }
      }
  }  // end for

  // Reset slider button if we were not really over it
  if (over_slider_button != nx_over_slider_button)
      over_slider_button = -1;

  TbBool result = false;
  if (game_is_busy_doing_gui_string_input())
  {
    busy_doing_gui = 1;
    if (get_button_area_input(input_button,input_button->id_num) != 0)
        result = true;
  }
  if ((over_slider_button != -1) && (left_button_released))
  {
      left_button_released = 0;
      if (gmbtn_idx != -1) {
          gbtn = &active_buttons[gmbtn_idx];
          gbtn->button_state_left_pressed = 0;
      }
      over_slider_button = -1;
      do_sound_menu_click();
  }
  clear_flag(tool_tip_box.flags, TTip_Visible);
  gui_button_tooltip_update(gmbtn_idx);
  if (gui_slider_button_inputs(over_slider_button))
      return true;
  result |= gui_button_click_inputs(gmbtn_idx);
  gui_clear_buttons_not_over_mouse(gmbtn_idx);
  result |= gui_button_release_inputs(gmbtn_idx);
  if (gameplay_on && observer_is_active() && a_menu_window_is_active()
   && !game_is_busy_doing_gui() && (left_button_released || right_button_released)) {
      turn_off_all_window_menus();
      clear_mouse_button_states();
      result = true;
  }
  input_gameplay_tooltips(gameplay_on);
  SYNCDBG(8,"Finished");
  return result;
}

static void process_cheat_mode_selection_inputs(void)
{
    struct PlayerInfo *player = get_my_player();
    const struct UserState* ustate = get_local_user_state_prediction();
    unsigned char new_value;
    struct CreatureModelConfig* crconf;
    // player selection
    if (ustate->work_state == PSt_PlaceTerrain)
    {
        if (slab_kind_has_no_ownership(ustate->cheatselection.chosen_terrain_kind))
        {
            goto INPUTS;
        }
    }
    if (is_key_pressed(KC_NUMPAD0, KMod_DONTCARE))
    {
        new_value = PLAYER0;
        set_players_packet_action(player, PckA_CheatSwitchPlayer, new_value, 0, 0, 0);
        clear_key_pressed(KC_NUMPAD0);
    }
    else if (is_key_pressed(KC_NUMPAD1, KMod_DONTCARE))
    {
        new_value = PLAYER1;
        set_players_packet_action(player, PckA_CheatSwitchPlayer, new_value, 0, 0, 0);
        clear_key_pressed(KC_NUMPAD1);
    }
    else if (is_key_pressed(KC_NUMPAD2, KMod_DONTCARE))
    {
        new_value = PLAYER2;
        set_players_packet_action(player, PckA_CheatSwitchPlayer, new_value, 0, 0, 0);
        clear_key_pressed(KC_NUMPAD2);
    }
    else if (is_key_pressed(KC_NUMPAD3, KMod_DONTCARE))
    {
        new_value = PLAYER3;
        set_players_packet_action(player, PckA_CheatSwitchPlayer, new_value, 0, 0, 0);
        clear_key_pressed(KC_NUMPAD3);
    }
    else if (is_key_pressed(KC_NUMPAD4, KMod_DONTCARE))
    {
        new_value = PLAYER4;
        set_players_packet_action(player, PckA_CheatSwitchPlayer, new_value, 0, 0, 0);
        clear_key_pressed(KC_NUMPAD4);
    }
    else if (is_key_pressed(KC_NUMPAD5, KMod_DONTCARE))
    {
        new_value = PLAYER5;
        set_players_packet_action(player, PckA_CheatSwitchPlayer, new_value, 0, 0, 0);
        clear_key_pressed(KC_NUMPAD5);
    }
    else if (is_key_pressed(KC_NUMPAD6, KMod_DONTCARE))
    {
        new_value = PLAYER6;
        set_players_packet_action(player, PckA_CheatSwitchPlayer, new_value, 0, 0, 0);
        clear_key_pressed(KC_NUMPAD6);
    }
    else if (is_key_pressed(KC_NUMPAD7, KMod_DONTCARE))
    {
        new_value = PLAYER_GOOD;
        set_players_packet_action(player, PckA_CheatSwitchPlayer, new_value, 0, 0, 0);
        clear_key_pressed(KC_NUMPAD7);
    }
    else if (is_key_pressed(KC_NUMPAD8, KMod_DONTCARE))
    {
        new_value = PLAYER_NEUTRAL;
        set_players_packet_action(player, PckA_CheatSwitchPlayer, new_value, 0, 0, 0);
        clear_key_pressed(KC_NUMPAD8);
    }

    INPUTS:
    // state-specific inputs
    switch (ustate->work_state)
    {
        case PSt_MkBadCreatr:
        case PSt_MkGoodCreatr:
        case PSt_MkDigger:
        {
            if (is_key_pressed(KC_1, KMod_NONE))
            {
                new_value = 0;
                set_players_packet_action(player, PckA_CheatSwitchExperience, new_value, 0, 0, 0);
                clear_key_pressed(KC_1);
            }
            else if (is_key_pressed(KC_2, KMod_NONE))
            {
                new_value = 1;
                set_players_packet_action(player, PckA_CheatSwitchExperience, new_value, 0, 0, 0);
                clear_key_pressed(KC_2);
            }
            else if (is_key_pressed(KC_3, KMod_NONE))
            {
                new_value = 2;
                set_players_packet_action(player, PckA_CheatSwitchExperience, new_value, 0, 0, 0);
                clear_key_pressed(KC_3);
            }
            else if (is_key_pressed(KC_4, KMod_NONE))
            {
                new_value = 3;
                set_players_packet_action(player, PckA_CheatSwitchExperience, new_value, 0, 0, 0);
                clear_key_pressed(KC_4);
            }
            else if (is_key_pressed(KC_5, KMod_NONE))
            {
                new_value = 4;
                set_players_packet_action(player, PckA_CheatSwitchExperience, new_value, 0, 0, 0);
                clear_key_pressed(KC_5);
            }
            else if (is_key_pressed(KC_6, KMod_NONE))
            {
                new_value = 5;
                set_players_packet_action(player, PckA_CheatSwitchExperience, new_value, 0, 0, 0);
                clear_key_pressed(KC_6);
            }
            else if (is_key_pressed(KC_7, KMod_NONE))
            {
                new_value = 6;
                set_players_packet_action(player, PckA_CheatSwitchExperience, new_value, 0, 0, 0);
                clear_key_pressed(KC_7);
            }
            else if (is_key_pressed(KC_8, KMod_NONE))
            {
                new_value = 7;
                set_players_packet_action(player, PckA_CheatSwitchExperience, new_value, 0, 0, 0);
                clear_key_pressed(KC_8);
            }
            else if (is_key_pressed(KC_9, KMod_NONE))
            {
                new_value = 8;
                set_players_packet_action(player, PckA_CheatSwitchExperience, new_value, 0, 0, 0);
                clear_key_pressed(KC_9);
            }
            else if (is_key_pressed(KC_0, KMod_NONE))
            {
                new_value = 9;
                set_players_packet_action(player, PckA_CheatSwitchExperience, new_value, 0, 0, 0);
                clear_key_pressed(KC_0);
            }
            else if (is_key_pressed(KC_EQUALS, KMod_DONTCARE))
            {

                new_value = ustate->cheatselection.chosen_experience_level;
                if (new_value < 9)
                {
                    new_value++;
                    set_players_packet_action(player, PckA_CheatSwitchExperience, new_value, 0, 0, 0);
                }
                clear_key_pressed(KC_EQUALS);
            }
            else if (is_key_pressed(KC_MINUS, KMod_DONTCARE))
            {
                new_value = ustate->cheatselection.chosen_experience_level;
                if (new_value > 0)
                {
                    new_value--;
                    set_players_packet_action(player, PckA_CheatSwitchExperience, new_value, 0, 0, 0);
                }
                clear_key_pressed(KC_MINUS);
            }
            else if (is_key_pressed(KC_LSHIFT, KMod_DONTCARE))
            {
                if (ustate->work_state == PSt_MkGoodCreatr)
                {
                    new_value = ustate->cheatselection.chosen_hero_kind;
                    do
                    {
                        new_value++;
                        if (new_value >= game.conf.crtr_conf.model_count)
                        {
                            new_value = 0;
                            break;
                        }
                        crconf = creature_stats_get(new_value);
                    }
                    while ( ((crconf->model_flags & CMF_IsEvil) != 0) || ((crconf->model_flags & CMF_IsSpectator) != 0) );
                    set_players_packet_action(player, PckA_CheatSwitchHero, new_value, 0, 0, 0);
                }
                else if (ustate->work_state == PSt_MkBadCreatr)
                {
                    new_value = ustate->cheatselection.chosen_creature_kind;
                    do
                    {
                        new_value++;
                        if (new_value >= game.conf.crtr_conf.model_count)
                        {
                            new_value = 0;
                            break;
                        }
                        crconf = creature_stats_get(new_value);
                    }
                    while ( ((crconf->model_flags & CMF_IsEvil) == 0) || ((crconf->model_flags & CMF_IsSpectator) != 0) );
                    set_players_packet_action(player, PckA_CheatSwitchCreature, new_value, 0, 0, 0);
                }
                clear_key_pressed(KC_LSHIFT);
            }
            else if (is_key_pressed(KC_LCONTROL, KMod_DONTCARE))
            {
                if (ustate->work_state == PSt_MkGoodCreatr)
                {
                    new_value = ustate->cheatselection.chosen_hero_kind;
                    do
                    {
                        if (new_value == 0)
                        {
                            new_value = game.conf.crtr_conf.model_count - 1;
                        }
                        else
                        {
                           new_value--;
                           if (new_value == 0)
                           {
                               break;
                           }
                        }
                        crconf = creature_stats_get(new_value);
                    }
                    while ( ((crconf->model_flags & CMF_IsEvil) != 0) || ((crconf->model_flags & CMF_IsSpectator) != 0) );
                    set_players_packet_action(player, PckA_CheatSwitchHero, new_value, 0, 0, 0);
                }
                else if (ustate->work_state == PSt_MkBadCreatr)
                {
                    new_value = ustate->cheatselection.chosen_creature_kind;
                    do
                    {
                        if (new_value == 0)
                        {
                            new_value = game.conf.crtr_conf.model_count - 1;
                        }
                        else
                        {
                            new_value--;
                            if (new_value == 0)
                            {
                                break;
                            }
                        }
                        crconf = creature_stats_get(new_value);
                    }
                    while ( ((crconf->model_flags & CMF_IsEvil) == 0) || ((crconf->model_flags & CMF_IsSpectator) != 0) );
                    set_players_packet_action(player, PckA_CheatSwitchCreature, new_value, 0, 0, 0);
                }
                clear_key_pressed(KC_LCONTROL);
            }
            break;
        }
        case PSt_PlaceTerrain:
        {
            new_value = ustate->cheatselection.chosen_terrain_kind;
            if (is_key_pressed(KC_0, KMod_NONE))
            {
                new_value = SlbT_ROCK;
                set_players_packet_action(player, PckA_CheatSwitchTerrain, new_value, 0, 0, 0);
                clear_key_pressed(KC_0);
            }
            else if (is_key_pressed(KC_1, KMod_NONE))
            {
                new_value = SlbT_GOLD;
                set_players_packet_action(player, PckA_CheatSwitchTerrain, new_value, 0, 0, 0);
                clear_key_pressed(KC_1);
            }
            else if (is_key_pressed(KC_2, KMod_NONE))
            {
                new_value = SlbT_GEMS;
                set_players_packet_action(player, PckA_CheatSwitchTerrain, new_value, 0, 0, 0);
                clear_key_pressed(KC_2);
            }
            else if (is_key_pressed(KC_3, KMod_NONE))
            {
                new_value = SlbT_EARTH;
                set_players_packet_action(player, PckA_CheatSwitchTerrain, new_value, 0, 0, 0);
                clear_key_pressed(KC_3);
            }
            else if (is_key_pressed(KC_4, KMod_NONE))
            {
                new_value = SlbT_TORCHDIRT;
                set_players_packet_action(player, PckA_CheatSwitchTerrain, new_value, 0, 0, 0);
                clear_key_pressed(KC_4);
            }
            else if (is_key_pressed(KC_5, KMod_NONE))
            {
                new_value = SlbT_PATH;
                set_players_packet_action(player, PckA_CheatSwitchTerrain, new_value, 0, 0, 0);
                clear_key_pressed(KC_5);
            }
            else if (is_key_pressed(KC_6, KMod_NONE))
            {
                new_value = SlbT_CLAIMED;
                set_players_packet_action(player, PckA_CheatSwitchTerrain, new_value, 0, 0, 0);
                clear_key_pressed(KC_6);
            }
            else if (is_key_pressed(KC_7, KMod_NONE))
            {
                new_value = SlbT_LAVA;
                set_players_packet_action(player, PckA_CheatSwitchTerrain, new_value, 0, 0, 0);
                clear_key_pressed(KC_7);
            }
            else if (is_key_pressed(KC_8, KMod_NONE))
            {
                new_value = SlbT_WATER;
                set_players_packet_action(player, PckA_CheatSwitchTerrain, new_value, 0, 0, 0);
                clear_key_pressed(KC_8);
            }
            else if (is_key_pressed(KC_9, KMod_NONE))
            {
                new_value = rand() % (5) + 4;
                set_players_packet_action(player, PckA_CheatSwitchTerrain, new_value, 0, 0, 0);
                clear_key_pressed(KC_9);
            }
            else if (is_key_pressed(KC_MINUS, KMod_NONE))
            {
                new_value = SlbT_DAMAGEDWALL;
                set_players_packet_action(player, PckA_CheatSwitchTerrain, new_value, 0, 0, 0);
                clear_key_pressed(KC_MINUS);
            }
            else if (is_key_pressed(KC_EQUALS, KMod_NONE))
            {
                new_value = SlbT_SLAB50;
                set_players_packet_action(player, PckA_CheatSwitchTerrain, new_value, 0, 0, 0);
                clear_key_pressed(KC_EQUALS);
            }
            else if (is_key_pressed(KC_LSHIFT, KMod_DONTCARE))
            {
                new_value++;
                if (new_value >= game.conf.slab_conf.slab_types_count)
                {
                    new_value = SlbT_ROCK;
                }
                set_players_packet_action(player, PckA_CheatSwitchTerrain, new_value, 0, 0, 0);
                clear_key_pressed(KC_LSHIFT);
            }
            else if (is_key_pressed(KC_LCONTROL, KMod_DONTCARE))
            {
                if (new_value == SlbT_ROCK)
                {
                    new_value = game.conf.slab_conf.slab_types_count - 1;
                }
                else
                {
                    new_value--;
                }
                set_players_packet_action(player, PckA_CheatSwitchTerrain, new_value, 0, 0, 0);
                clear_key_pressed(KC_LCONTROL);
            }
            if ( (ustate->cheatselection.chosen_terrain_kind >= SlbT_WALLDRAPE) && (ustate->cheatselection.chosen_terrain_kind <= SlbT_WALLPAIRSHR) )
            {
                if (is_key_pressed(KC_LALT, KMod_DONTCARE))
                {
                    struct Coord3d pos;
                    if (screen_to_map(get_local_active_camera(), GetMouseX(), GetMouseY(), &pos))
                    {
                        MapSlabCoord slb_x = subtile_slab(pos.x.stl.num);
                        MapSlabCoord slb_y = subtile_slab(pos.y.stl.num);
                        struct SlabMap* slb = get_slabmap_block(slb_x, slb_y);
                        PlayerNumber id;
                        if ( (slb->kind == SlbT_CLAIMED) || ( (slb->kind >= SlbT_WALLDRAPE) && (slb->kind <= SlbT_DAMAGEDWALL) ) )
                        {
                            id = slabmap_owner(slb);
                        }
                        else
                        {
                            id = ustate->cheatselection.chosen_player;
                        }
                        new_value = choose_pretty_type(id, slb_x, slb_y);
                        set_players_packet_action(player, PckA_CheatSwitchTerrain, new_value, 0, 0, 0);
                    }
                    clear_key_pressed(KC_LALT);
                }
            }
            break;
        }
        default:
        {
            break;
        }
    }
}

TbBool process_cheat_heart_health_inputs(HitPoints *value, HitPoints max_health)
{
   HitPoints new_health = *value;
   if ( (is_key_pressed(KC_ADD, KMod_ALT)) || (is_key_pressed(KC_EQUALS, KMod_SHIFT)) || (is_key_pressed(KC_EQUALS, KMod_NONE)) )
   {
        if (new_health < max_health)
        {
            new_health++;
            *value = new_health;
            clear_key_pressed(KC_ADD);
            clear_key_pressed(KC_EQUALS);
            return true;
        }
    }
    else if ( (is_key_pressed(KC_PERIOD, KMod_SHIFT)) || (is_key_pressed(KC_PERIOD, KMod_NONE)) )
    {
        new_health += 100;
        *value = new_health;
        clear_key_pressed(KC_PERIOD);
        return true;
    }
    else if ( (is_key_pressed(KC_COMMA, KMod_SHIFT)) || (is_key_pressed(KC_COMMA, KMod_NONE)) )
    {
        new_health -= 100;
        *value = new_health;
        clear_key_pressed(KC_COMMA);
        return true;
    }
    else if ( (is_key_pressed(KC_SUBTRACT, KMod_ALT)) || (is_key_pressed(KC_MINUS, KMod_NONE)) )
    {
        new_health--;
        *value = new_health;
        clear_key_pressed(KC_SUBTRACT);
        clear_key_pressed(KC_MINUS);
        return true;
    }
    return false;
}



/******************************************************************************/
