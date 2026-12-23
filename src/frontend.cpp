/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file frontend.cpp
 *     Frontend menu implementation for Dungeon Keeper.
 * @par Purpose:
 *     Functions to display and maintain the game menu.
 * @par Comment:
 *     None.
 * @author   Tomasz Lis
 * @date     10 Nov 2008 - 21 Apr 2010
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "observer.h"
#include "kfx/renderer/RendererManager.h"
#include "frontend.h"

#include <string.h>
#include "bflib_basics.h"
#include "globals.h"

#include "bflib_guibtns.h"
#include "bflib_sprite.h"
#include "bflib_sprfnt.h"
#include "bflib_dernc.h"
#include "bflib_datetm.h"
#include "bflib_keybrd.h"
#include "bflib_inputctrl.h"
#include "bflib_sndlib.h"
#include "bflib_mouse.h"
#include "bflib_vidraw.h"
#include "bflib_fileio.h"
#include "bflib_filelst.h"
#include "bflib_sound.h"
#include "net_lobby.h"
#include "config.h"
#include "config_strings.h"
#include "config_campaigns.h"
#include "config_creature.h"
#include "config_terrain.h"
#include "config_magic.h"
#include "config_spritecolors.h"
#include "scrcapt.h"
#include "gui_draw.h"
#include "kjm_input.h"
#include "gui_touch_buttons.h"
#include "vidmode.h"
#include "front_simple.h"
#include "front_input.h"
#include "front_fmvids.h"
#include "game_saves.h"
#include "kfx/save/SaveManager.h"
#include "engine_render.h"
#include "engine_redraw.h"
#include "front_landview.h"
#include "front_credits.h"
#include "front_torture.h"
#include "front_highscore.h"
#include "front_lvlstats.h"
#include "front_easter.h"
#include "front_network.h"
#include "net_game.h"
#include "frontmenu_net.h"
#include "frontmenu_options.h"
#include "frontmenu_specials.h"
#include "frontmenu_saves.h"
#include "frontmenu_select.h"
#include "frontmenu_ingame_tabs.h"
#include "frontmenu_ingame_evnt.h"
#include "frontmenu_ingame_opts.h"
#include "lvl_filesdk1.h"
#include "thing_stats.h"
#include "thing_traps.h"
#include "power_hand.h"
#include "magic_powers.h"
#include "player_instances.h"
#include "local_camera.h"
#include "player_utils.h"
#include "config_players.h"
#include "roomspace_input.h"
#include "gui_frontmenu.h"
#include "gui_frontbtns.h"
#include "gui_soundmsgs.h"
#include "vidfade.h"
#include "config_settings.h"
#include "config_strings.h"
#include "game_legacy.h"
#include "keeperfx.hpp"
#include "custom_sprites.h"
#include "sprites.h"
#include "moonphase.h"
#include "config_keeperfx.h"
#include "post_inc.h"

#ifdef __cplusplus
extern "C" {
#endif

/******************************************************************************/
static TbBool frontend_error_pending = false;
static int32_t frontend_error_scroll_line = 0;
static int32_t frontend_error_max_scroll_line = 0;
char gui_message_text[TEXT_BUFFER_LENGTH];
static char gui_message_header[TEXT_BUFFER_LENGTH];
static char gui_message_header_name[NET_USER_NAME_SIZE];
static char path_string[178];
MenuID vid_change_query_menu = GMnu_CREATURE_QUERY1;
TbBool right_click_tag_mode_toggle = false;
unsigned char default_tag_mode = 1;

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif
#if defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
#define KFX_MOBILE_APP 1
#else
#define KFX_MOBILE_APP 0
#endif

struct GuiButtonInit frontend_main_menu_buttons[] = {
  { LbBtnT_NormalBtn,  BID_MENU_TITLE, 0, 0, NULL,               NULL,        NULL,                 0, 999,  26, 999,  26, 371, 46, frontend_draw_large_menu_button,  0, GUIStr_Empty,  0,       {1},            0, NULL },
  { LbBtnT_NormalBtn,  BID_DEFAULT, 0, 0, frontend_start_new_game,NULL,frontend_over_button,     3, 999,  92, 999,  92, 371, 46, frontend_draw_campaign_menu_button,  0, GUIStr_Empty,  0,       {2},            0, frontend_campaign_menu_button_maintain },
  { LbBtnT_NormalBtn,  BID_DEFAULT, 0, 0, frontend_load_continue_game,NULL,frontend_over_button, 0, 999, 138, 999, 138, 371, 46, frontend_draw_large_menu_button,  0, GUIStr_Empty,  0,       {8},            0, frontend_continue_game_maintain },
  { LbBtnT_NormalBtn,  BID_DEFAULT, 0, 0, frontend_load_mappacks,NULL,frontend_over_button,     34, 999, 184, 999, 184, 371, 46, frontend_draw_large_menu_button,  0, GUIStr_Empty,  0,     {106},            0, frontend_mappacks_maintain },
  { LbBtnT_NormalBtn,  BID_DEFAULT, 0, 0, frontend_change_state,NULL, frontend_over_button,    2, 999, 230,   999, 230, 371, 46, frontend_draw_large_menu_button,  0, GUIStr_Empty,  0,       {3},            0, frontend_main_menu_load_game_maintain },
  { LbBtnT_NormalBtn,  BID_DEFAULT, 0, 0, frontend_netservice_change_state,NULL, frontend_over_button,4,999,276,999,276,371, 46, frontend_draw_large_menu_button,  0, GUIStr_Empty,  0,       {4},            0, frontend_main_menu_netservice_maintain },
  { LbBtnT_NormalBtn,  BID_DEFAULT, 0, 0, frontend_change_state,NULL, frontend_over_button,   27, 999, 322,   999, 322, 371, 46, frontend_draw_large_menu_button,  0, GUIStr_Empty,  0,      {97},            0, NULL },
  { LbBtnT_NormalBtn,  BID_DEFAULT, 0, 0, frontend_ldcampaign_change_state,NULL, frontend_over_button,18,999,368,999,368,371,46, frontend_draw_large_menu_button,  0, GUIStr_Empty,  0,     {104},            0, frontend_main_menu_highscores_maintain },
#if !KFX_MOBILE_APP
  // Quit. Phone and tablet apps are not quit from inside (iOS and Android
  // close them from the system app switcher).
  { LbBtnT_NormalBtn,  BID_DEFAULT, 0, 0, frontend_change_state,NULL, frontend_over_button,      9, 999, 414, 999, 414, 371, 46, frontend_draw_large_menu_button,  0, GUIStr_Empty,  0,       {5},            0, NULL },
#endif
  { LbBtnT_NormalBtn,  BID_DEFAULT, 0, 0, NULL,               NULL,        NULL,                 0, 0,   455, 0,   455, 371, 46, frontend_draw_product_version,    0, GUIStr_Empty,  0,       {0},            0, NULL },
  {-1,  BID_DEFAULT, 0, 0, NULL,               NULL,        NULL,                 0,   0,   0,   0,   0,   0,  0, NULL,                             0, GUIStr_Empty,  0,       {0},            0, NULL },
};

struct GuiButtonInit frontend_statistics_buttons[] = {
  { LbBtnT_NormalBtn,  BID_MENU_TITLE, 0, 0, NULL,               NULL,        NULL,                 0, 999,  30, 999,  30,371, 46, frontend_draw_large_menu_button,   0, GUIStr_Empty,  0,      {84},            0, NULL },
  { LbBtnT_NormalBtn,  BID_DEFAULT, 0, 0, NULL,               NULL,        NULL,                 0, 999,  90, 999,  90,450,162, frontstats_draw_main_stats,        0, GUIStr_Empty,  0,       {0},            0, NULL },
  { LbBtnT_NormalBtn,  BID_DEFAULT, 0, 0, NULL,               NULL,        NULL,                 0, 999, 260, 999, 260,450,136, frontstats_draw_scrolling_stats,   0, GUIStr_Empty,  0,       {0},            0, NULL },
  { LbBtnT_NormalBtn,  BID_DEFAULT, 0, 0, frontstats_leave,NULL,frontend_over_button,           18, 999, 404, 999, 404,371, 46, frontend_draw_large_menu_button,   0, GUIStr_Empty,  0,      {83},            0, NULL },
  {-1,  BID_DEFAULT, 0, 0, NULL,               NULL,        NULL,                 0,   0,   0,   0,   0,  0,  0, NULL,                              0, GUIStr_Empty,  0,       {0},            0, NULL },
};

struct GuiButtonInit frontend_high_score_score_buttons[] = {
  { LbBtnT_NormalBtn,  BID_MENU_TITLE, 0, 0, NULL,               NULL,        NULL,                 0, 999,  30, 999,  30,495, 46, frontend_draw_vlarge_menu_button,  0, GUIStr_Empty,  0,      {85},            0, NULL },
  { LbBtnT_NormalBtn,  BID_DEFAULT,    0, 0, NULL,               NULL,        NULL,               0,  145, 72, 145, 72,220, 26, frontend_draw_highscores_scroll_box_tab,      0, GUIStr_Empty,  0,      {28},            0, NULL},
  { LbBtnT_NormalBtn,  BID_DEFAULT,    0, 0, NULL,               NULL,        NULL,               0, 120, 73, 120, 73,400, 26, frontend_draw_high_scores_mappack,0, GUIStr_Empty,  0,      {32},            0, NULL},
  { LbBtnT_NormalBtn,  BID_DEFAULT,    0, 0, NULL,               NULL,        NULL,                 0, 80,  97, 80,  97,450,286, frontend_draw_high_score_table,    0, GUIStr_Empty,  0,       {0},            0, NULL },
  { LbBtnT_HoldableBtn,BID_DEFAULT,    0, 0, highscore_scroll_up,NULL,frontend_over_button,  0, 530, 96, 530, 96, 26, 14, frontend_draw_slider_button,       0, GUIStr_Empty,  0,      {17},            0, frontend_highscore_scroll_up_maintain},
  { LbBtnT_HoldableBtn,BID_DEFAULT,    0, 0, highscore_scroll_down,NULL,frontend_over_button,0, 530, 374, 530, 374, 26, 14, frontend_draw_slider_button,       0, GUIStr_Empty,  0,      {18},            0, frontend_highscore_scroll_down_maintain},
  { LbBtnT_DraggableBtn,BID_DEFAULT,    0, 0, highscore_scroll,NULL,NULL,              0, 533, 112, 533, 112, 20,260, frontend_draw_highscores_scroll_tab,   0, GUIStr_Empty,  0,      {40},            0, frontend_highscore_scroll_tab_maintain},
  { LbBtnT_NormalBtn,  BID_DEFAULT,    0, 0, frontend_quit_high_score_table,NULL,frontend_over_button,3,999,404, 999, 404,371, 46, frontend_draw_large_menu_button,   0, GUIStr_Empty,  0,      {83},            0, frontend_maintain_high_score_ok_button },
  {-1,  BID_DEFAULT, 0, 0, NULL,               NULL,        NULL,                 0,   0,   0,   0,   0,  0,  0, NULL,                              0, GUIStr_Empty,  0,       {0},            0, NULL },
};

struct GuiButtonInit frontend_error_box_buttons[] = {
  { LbBtnT_NormalBtn,  BID_DEFAULT, 0, 0, NULL,               NULL,        NULL,                 0, FRONTEND_ERROR_BOX_X, FRONTEND_ERROR_HEADER_Y, FRONTEND_ERROR_BOX_X, FRONTEND_ERROR_HEADER_Y, FRONTEND_ERROR_HEADER_WIDTH, LOBBY_HEADER_HEIGHT, frontend_draw_error_text_header, 0, GUIStr_Empty, 0, {.str = gui_message_header}, 0, NULL},
  { LbBtnT_NormalBtn,  BID_DEFAULT, 0, 0, NULL,               NULL,        NULL,                 0, 999, FRONTEND_ERROR_BOX_Y, 999, FRONTEND_ERROR_BOX_Y, FRONTEND_ERROR_BOX_WIDTH, FRONTEND_ERROR_BOX_HEIGHT, frontend_draw_error_text_box, 0, GUIStr_Empty, 0, {.str = gui_message_text}, 0, frontend_maintain_error_text_box},
  { LbBtnT_HoldableBtn, BID_DEFAULT, 0, 0, frontend_error_text_scroll_up, NULL, frontend_over_button, ERROR_BOX_ARROW_UP, FRONTEND_ERROR_SCROLL_X, FRONTEND_ERROR_ARROW_UP_Y, FRONTEND_ERROR_SCROLL_X, FRONTEND_ERROR_ARROW_UP_Y, FRONTEND_ERROR_SCROLL_WIDTH, FRONTEND_ERROR_ARROW_HEIGHT, frontend_draw_slider_button, 0, GUIStr_Empty, 0, {17}, 0, frontend_maintain_error_text_scroll},
  { LbBtnT_HoldableBtn, BID_DEFAULT, 0, 0, frontend_error_text_scroll_down, NULL, frontend_over_button, ERROR_BOX_ARROW_DOWN, FRONTEND_ERROR_SCROLL_X, FRONTEND_ERROR_ARROW_DOWN_Y, FRONTEND_ERROR_SCROLL_X, FRONTEND_ERROR_ARROW_DOWN_Y, FRONTEND_ERROR_SCROLL_WIDTH, FRONTEND_ERROR_ARROW_HEIGHT, frontend_draw_slider_button, 0, GUIStr_Empty, 0, {18}, 0, frontend_maintain_error_text_scroll},
  { LbBtnT_DraggableBtn, BID_DEFAULT, 0, 0, frontend_error_text_scroll_drag, NULL, NULL, 0, FRONTEND_ERROR_TAB_X, FRONTEND_ERROR_TAB_Y, FRONTEND_ERROR_TAB_X, FRONTEND_ERROR_TAB_Y, FRONTEND_ERROR_TAB_WIDTH, FRONTEND_ERROR_TAB_HEIGHT, frontend_draw_error_text_scroll_tab, 0, GUIStr_Empty, 0, {40}, 0, frontend_maintain_error_text_scroll},
  { LbBtnT_NormalBtn,  BID_DEFAULT, 0, 0, frontend_close_error_box,NULL,frontend_over_button,  0, 999, FRONTEND_ERROR_OK_Y, 999, FRONTEND_ERROR_OK_Y,247, FRONTEND_ERROR_OK_HEIGHT, frontend_draw_small_menu_button,   0, GUIStr_Empty,  0,      {83},            0, NULL },
  {-1,  BID_DEFAULT, 0, 0, NULL,               NULL,        NULL,                 0,   0,   0,   0,   0,  0,  0, NULL,                              0, GUIStr_Empty,  0,       {0},            0, NULL },
};


struct GuiMenu frontend_main_menu =
 { GMnu_FEMAIN,             0, 1, frontend_main_menu_buttons, POS_SCRCTR,POS_SCRCTR, 640, 480, NULL, 0, NULL,    NULL,                    0, 0, 0,};
struct GuiMenu frontend_statistics_menu =
 { GMnu_FESTATISTICS,       0, 1, frontend_statistics_buttons,POS_SCRCTR,POS_SCRCTR, 640, 480, NULL, 0, NULL,    NULL,                    0, 0, 0,};
struct GuiMenu frontend_high_score_table_menu =
 { GMnu_FEHIGH_SCORE_TABLE, 0, 1, frontend_high_score_score_buttons,POS_SCRCTR,POS_SCRCTR, 640, 480, NULL, 0, NULL,NULL,                  0, 0, 0,};
struct GuiMenu frontend_error_box = // Error box has no background defined - the buttons drawing adds it
 { GMnu_FEERROR_BOX,        0, 1, frontend_error_box_buttons,POS_SCRCTR,POS_SCRCTR, FRONTEND_ERROR_MENU_WIDTH, FRONTEND_ERROR_MENU_HEIGHT, NULL,                        0, NULL,    NULL,                    0, 1, 0,};

// Note: update size in .h file when changing this array.
struct GuiMenu *menu_list[] = {
    NULL,
    &main_menu,
    &room_menu,
    &spell_menu,
    &trap_menu,
    &creature_menu,
    &event_menu,
    &query_menu,
    &options_menu,
    &instance_menu,
    &quit_menu,//10
    &load_menu,
    &save_menu,
    &video_menu,
    &sound_menu,
    &error_box,
    &text_info_menu,
    &hold_audience_menu,
    &frontend_main_menu,
    &frontend_load_menu,
    &frontend_net_service_menu,//20
    &frontend_net_session_menu,
    &frontend_net_start_menu,
    NULL, // Modem
    NULL, // Serial
    &frontend_statistics_menu,
    &frontend_high_score_table_menu,
    &dungeon_special_menu,
    &resurrect_creature_menu,
    &transfer_creature_menu,
    &armageddon_menu,//30
    &creature_query_menu1,
    &creature_query_menu3,
    &creature_query_menu4,
    &battle_menu,
    &creature_query_menu2,
    &frontend_define_keys_menu,
    &autopilot_menu,
    &spell_lost_menu,
    &frontend_option_menu,
    &frontend_select_level_menu,//40
    &frontend_select_campaign_menu,
    &frontend_error_box,
    NULL,
    &frontend_select_mappack_menu,
    &message_box,
    &spell_menu2,
    &room_menu2,
    &trap_menu2,
    &frontend_skirmish_lobby_menu,
    NULL,
};

/** Array used for mapping buttons to text messages.
 *  Index in this array is accepted as value of button 'content' property.
 *  If adding entries here, you should also update FRONTEND_BUTTON_INFO_COUNT.
 */
struct FrontEndButtonData frontend_button_info[FRONTEND_BUTTON_INFO_COUNT] = {
    {0,   0}, // [0]
    {GUIStr_MnuMainMenu, 0},
    {GUIStr_MnuStartNewGame, 1},
    {GUIStr_MnuLoadGame, 1},
    {GUIStr_MnuMultiplayer, 1},
    {GUIStr_MnuQuit, 1},
    {GUIStr_MnuReturnToMain, 1},
    {GUIStr_MnuLoadGame, 0},
    {GUIStr_MnuContinueGame, 1},
    {GUIStr_MnuPlayIntro, 1},
    {GUIStr_NetServiceMenu, 0}, // [10]
    {GUIStr_NetSessionMenu, 0},
    {GUIStr_MnuOnlineLobbies, 0}, // [12]
    {GUIStr_NetJoinGame, 1}, // [13]
    {GUIStr_NetCreateGame, 1}, // [14]
    {GUIStr_NetStartGame, 1}, // [15]
    {GUIStr_MnuCancel, 1}, // [16]
    {GUIStr_Empty, 1}, // [17]
    {GUIStr_Empty, 1}, // [18]
    {GUIStr_NetName, 1}, // [19]
    {GUIStr_Empty, 1}, // [20]
    {GUIStr_Empty, 1}, // [21]
    {GUIStr_MnuLevel, 1}, // [22]
    {GUIStr_Empty, 1}, // [23]
    {GUIStr_Empty, 1}, // [24]
    {GUIStr_Empty, 1}, // [25]
    {GUIStr_Empty, 1}, // [26]
    {GUIStr_Empty, 1}, // [27]
    {GUIStr_Empty, 1}, // [28]
    {GUIStr_NetSessions, 2}, // [29]
    {GUIStr_MnuGames, 2}, // [30]
    {GUIStr_MnuPlayers, 2},
    {GUIStr_MnuLevels, 2},
    {GUIStr_NetServices, 2},
    {GUIStr_NetMessages, 2},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1}, // [40]
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1}, // [50]
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_NetModemMenu, 0},
    {GUIStr_NetSerialMenu, 0},
    {GUIStr_NetComPort, 2},
    {GUIStr_NetSpeed, 2},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1}, // [60]
    {GUIStr_NetIrq, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_NetInit, 1},
    {GUIStr_NetHangup, 1},
    {GUIStr_NetDial, 1},
    {GUIStr_NetAnswer, 1},
    {GUIStr_Empty, 1}, // [70]
    {GUIStr_NetPhoneNumber, 1},
    {GUIStr_NetContinue, 1},
    {GUIStr_NetContinue, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1}, // [80]
    {GUIStr_Empty, 1},
    {GUIStr_Credits, 1},
    {GUIStr_MnuOk, 1},
    {GUIStr_MnuStatistics, 0},
    {GUIStr_MnuHighScoreTable, 0},
    {GUIStr_TeamChooseGame, 0},
    {GUIStr_TeamGameType, 2},
    {GUIStr_NetStart, 1},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1}, // [90]
    {GUIStr_Empty, 1},
    {GUIStr_DefineKeys, 0},
    {GUIStr_Empty, 1},
    {GUIStr_Empty, 1},
    {GUIStr_DefineKeys, 1},
    {GUIStr_MnuOptions, 0},
    {GUIStr_MnuOptions, 1},
    {GUIStr_MnuRetToOptions, 1},
    {GUIStr_MnuSoundOptions, 2},
    {GUIStr_MouseOptions, 2}, // [100]
    {GUIStr_Sensitivity, 1},
    {GUIStr_MnuInvertMouse, 1},
    {GUIStr_MnuComputer, 1},
    {GUIStr_MnuHighScoreTable, 1},
    {GUIStr_Empty, 0},
    {GUIStr_MnuFreePlayLevels, 1},
    {GUIStr_MnuFreePlayLevels, 0},
    {GUIStr_MnuLandSelection, 0}, // [108]
    {GUIStr_MnuCampaigns, 2}, // [109]
    {GUIStr_MnuAddComputer, 1}, // [110]
    {GUIStr_MnuReturnToFreePlay, 1},
    {GUIStr_MnuMapPacks, 2},
    {GUIStr_NetServiceSkirmish, 0},
    {GUIStr_MnuReturnToLobby, 1},
    {GUIStr_MnuContinueCampaign, 1}, // [115]
    {GUIStr_MnuStartNewGame, 1},
    {GUIStr_NetSettings, 2},
};

// bttn_sprite, tooltip_stridx, msg_stridx, lifespan_turns, turns_between_events, replace_event_kind_button;
struct EventTypeInfo event_button_info[] = {
  {GPS_message_rpanel_msg_exclam_act,     GUIStr_Empty,                       GUIStr_Empty,                      1,   1, EvKind_Nothing},
  {GPS_message_rpanel_msg_exclam2_act,    GUIStr_EventDnHeartAttackedDesc,    GUIStr_EventHeartAttacked,       300, 250, EvKind_Nothing},
  {GPS_message_rpanel_msg_battle_act,     GUIStr_EventFightDesc,              GUIStr_EventFight,                -1,   0, EvKind_FriendlyFight},
  {GPS_message_rpanel_msg_questn_act,     GUIStr_EventObjective,              GUIStr_Empty,                     -1,   0, EvKind_Objective},
  {GPS_message_rpanel_msg_exclam_act,     GUIStr_EventBreachDesc,             GUIStr_EventBreach,              300,   0, EvKind_Nothing},
  {GPS_message_rpanel_msg_room_act,       GUIStr_EventNewRoomResrchDesc,      GUIStr_EventNewRoomResearched,  1200,   0, EvKind_Nothing},
  {GPS_message_rpanel_msg_creatr_act,     GUIStr_EventNewCreatureDesc,        GUIStr_EventNewCreature,        1200,   0, EvKind_Nothing},
  {GPS_message_rpanel_msg_spell_act,      GUIStr_EventNewSpellResrchDesc,     GUIStr_EventNewSpellResearched, 1200,   0, EvKind_Nothing},
  {GPS_message_rpanel_msg_manufct_act,    GUIStr_EventNewTrapDesc,            GUIStr_EventNewTrap,            1200,   0, EvKind_Nothing},
  {GPS_message_rpanel_msg_manufct_act,    GUIStr_EventNewDoorDesc,            GUIStr_EventNewDoor,            1200,   0, EvKind_Nothing},
  {GPS_message_rpanel_msg_exclam_act,     GUIStr_EventCreatrScavngDesc,       GUIStr_EventScavengingDetected, 1200,   0, EvKind_Nothing}, // EvKind_CreatrScavenged
  {GPS_message_rpanel_msg_inforb_act,     GUIStr_EventTreasrRoomFullDesc,     GUIStr_EventTreasureRoomFull,   1200, 500, EvKind_Nothing},
  {GPS_message_rpanel_msg_payday_act,     GUIStr_EventCreaturePaydayDesc,     GUIStr_EventCreaturePayday,     1200,   0, EvKind_Nothing},
  {GPS_message_rpanel_msg_inforb_act,     GUIStr_EventAreaDiscoveredDesc,     GUIStr_EventAreaDiscovered,     1200,   0, EvKind_Nothing},
  {GPS_message_rpanel_msg_inforb_act,     GUIStr_EventSpellPickedUpDesc,      GUIStr_EventNewSpellPickedUp,   1200,   0, EvKind_Nothing},
  {GPS_message_rpanel_msg_inforb_act,     GUIStr_EventRoomTakenOverDesc,      GUIStr_EventNewRoomTakenOver,   1200,   0, EvKind_Nothing},
  {GPS_message_rpanel_msg_exclam_act,     GUIStr_EventCreatrAnnoyedDesc,      GUIStr_EventCreatureAnnoyed,    1200,   0, EvKind_Nothing},
  {GPS_message_rpanel_msg_exclam_act,     GUIStr_EventNoMoreLivingSetDesc,    GUIStr_EventNoMoreLivingSpace,  1200, 500, EvKind_Nothing},
  {GPS_message_rpanel_msg_alarm_act,      GUIStr_EventAlarmTriggeredDesc,     GUIStr_EventAlarmTriggered,      300, 200, EvKind_Nothing},
  {GPS_message_rpanel_msg_exclam_act,     GUIStr_EventRoomUnderAttackDesc,    GUIStr_EventRoomUnderAttack,     300, 250, EvKind_Nothing},
  {GPS_message_rpanel_msg_exclam_act,     GUIStr_EventNeedTreasrRoomDesc,     GUIStr_EventTreasureRoomNeeded,  300, 500, EvKind_Nothing}, // EvKind_NeedTreasureRoom
  {GPS_message_rpanel_msg_inforg_act,     GUIStr_EventInformationDesc,        GUIStr_Empty,                   1200,   0, EvKind_Nothing},
  {GPS_message_rpanel_msg_exclam_act,     GUIStr_EventRoomLostDesc,           GUIStr_EventRoomLost,           1200,   0, EvKind_Nothing},
  {GPS_message_rpanel_msg_exclam_act,     GUIStr_EventCreaturesHungryDesc,    GUIStr_EventCreaturesHungry,     300, 500, EvKind_Nothing},
  {GPS_message_rpanel_msg_inforb_act,     GUIStr_EventTrapCrateFoundDesc,     GUIStr_EventTrapCrateFound,      300,   0, EvKind_Nothing},
  {GPS_message_rpanel_msg_inforb_act,     GUIStr_EventDoorCrateFoundDesc,     GUIStr_EventDoorCrateFound,      300,   0, EvKind_Nothing}, // EvKind_DoorCrateFound
  {GPS_message_rpanel_msg_bonusbox_act,   GUIStr_EventDnSpecialFoundDesc,     GUIStr_EventDnSpecialFound,      300,   0, EvKind_Nothing},
  {GPS_message_rpanel_msg_inforg_act,     GUIStr_EventInformationDesc,        GUIStr_Empty,                   1200,   0, EvKind_Nothing},
  {GPS_message_rpanel_msg_battle_act,     GUIStr_EventFightDesc,              GUIStr_EventFight,                -1,   0, EvKind_EnemyFight},
  {GPS_message_rpanel_msg_exclam_act,     GUIStr_EventWorkRoomUnreachblDesc,  GUIStr_EventWorkRoomUnreachbl,  1200, 500, EvKind_Nothing}, // EvKind_WorkRoomUnreachable
  {GPS_message_rpanel_msg_exclam_act,     GUIStr_EventStorgRoomUnreachblDesc, GUIStr_EventStorgRoomUnreachbl, 1200, 500, EvKind_Nothing}, // EvKind_StorageRoomUnreachable
  {0,                                     GUIStr_Empty,                       GUIStr_Empty,                     50,  10, EvKind_Nothing}, // EvKind_PrisonerStarving
  {0,                                     GUIStr_Empty,                       GUIStr_Empty,                   1200,  50, EvKind_Nothing}, // EvKind_TorturedHurt
  {0,                                     GUIStr_Empty,                       GUIStr_Empty,                   1200,  50, EvKind_Nothing}, // EvKind_EnemyDoor
  {GPS_message_rpanel_msg_inforb_act,     GUIStr_EventSecretDoorDiscovDesc,   GUIStr_EventSecretDoorDiscovered,300, 200, EvKind_Nothing},
  {GPS_message_rpanel_msg_exclam_act,     GUIStr_EventSecretDoorSpottedDesc,  GUIStr_EventSecretDoorSpotted,   300, 200, EvKind_Nothing},
};

#if (BFDEBUG_LEVEL > 0)
// Declarations for font testing screen (debug version only)
struct TbSpriteSheet *testfont[TESTFONTS_COUNT];
unsigned char *testfont_palette[3];
long num_chars_in_font = 128;
#endif

int status_panel_width = 140;
// struct MsgBoxInfo MsgBox;

char info_tag;
char room_tag;
char spell_tag;
char trap_tag;
char creature_tag;
char input_string[8][SAVE_TEXTNAME_LEN + 1];
char gui_error_text[256];
long net_service_scroll_offset;
long net_number_of_services;
long net_comport_index_active;
long net_speed_index_active;
long net_number_of_players;
long net_number_of_enum_players;
long net_level_highlighted;
struct NetMessage net_message[NET_MESSAGES_COUNT];
long net_number_of_messages;
long net_message_scroll_offset;
long net_session_index_active_id;
long net_session_scroll_offset;
long net_player_scroll_offset;
struct GuiButton active_buttons[ACTIVE_BUTTONS_COUNT];
long frontend_mouse_over_button_start_time;
short old_menu_mouse_x;
short old_menu_mouse_y;
unsigned char menu_ids[3];
unsigned char new_objective;
int frontend_menu_state;
/** Menu the player was in when they started loading a saved game. */
static FrontendMenuState load_game_menu_state = FeSt_FELOAD_GAME;
static TbBool load_game_failed = false;
/** Scroll offset (px) for the in-game error box's message, when it's too tall
 *  for the box; see gui_area_error_message. */
static int32_t error_box_scroll_y = 0;

static int32_t error_box_overflow = 0;
static int32_t error_box_visible_height = 0;
static int32_t error_box_line_step = 0;
static TbClockMSec holdable_button_repeat_time = 0;

#define HOLDABLE_BUTTON_REPEAT_MS 50

/** Height in px of one line of error message text, before it is scaled. */
#define ERROR_BOX_TEXT_LINE_HEIGHT 18
#define ERROR_BOX_TRACK_WIDTH_DIVISOR 3
#define ERROR_BOX_MIN_THUMB_DIVISOR 6
/** Palette lookup of the scrollbar thumb colour. */
#define ERROR_BOX_THUMB_RED 13
#define ERROR_BOX_THUMB_GREEN 9
#define ERROR_BOX_THUMB_BLUE 5
int skip_high_score_screen;
int load_game_scroll_offset;
unsigned char video_gamma_correction;

// *** SPRITES ***
struct TbSpriteSheet * font_sprites = NULL;
struct TbSpriteSheet * frontend_font[FRONTEND_FONTS_COUNT] = {};
struct TbSpriteSheet * button_sprites = NULL;
struct TbSpriteSheet * winfont = NULL;
unsigned long playing_bad_descriptive_speech;
unsigned long playing_good_descriptive_speech;
long scrolling_index;
float scrolling_offset;
long packet_left_button_double_clicked[6];
long packet_left_button_click_space_count[6];
int32_t frontend_alliances;
char busy_doing_gui;
long gui_last_left_button_pressed_id;
long gui_last_right_button_pressed_id;
int fe_computer_players;
long old_mouse_over_button;
long frontend_mouse_over_button;


static int32_t last_mouse_x;
static int32_t last_mouse_y;

/******************************************************************************/
short menu_is_active(short idx)
{
  return (menu_id_to_number(idx) >= 0);
}

TbBool a_menu_window_is_active(void)
{
  if (no_of_active_menus <= 0)
    return false;
  int i;
  int k;
  for (i=0; i<no_of_active_menus; i++)
  {
      k = menu_stack[i];
      if (!is_toggleable_menu(k))
        return true;
  }
  return false;
}

int frontend_font_char_width(int fnt_idx,char c)
{
    int i;
    i = (unsigned short)c - 31;
    if (i >= 0) {
        return get_sprite(frontend_font[fnt_idx], i)->SWidth;
    }
    return 0;
}

int frontend_font_string_width(int fnt_idx, const char *str)
{
    LbTextSetFont(frontend_font[fnt_idx]);
    return LbTextStringWidth(str);
}



void add_message(long plyr_idx, char *msg)
{
    struct NetMessage *nmsg;
    long i;
    long k;
    i = net_number_of_messages;
    if (i >= NET_MESSAGES_COUNT)
    {
      for (k=0; k < (NET_MESSAGES_COUNT-1); k++)
      {
        memcpy(&net_message[k], &net_message[k+1], sizeof(struct NetMessage));
      }
      i = NET_MESSAGES_COUNT-1;
    }
    nmsg = &net_message[i];
    nmsg->plyr_idx = plyr_idx;
    nmsg->connection_id = net_user_info[plyr_idx].connection_id;
    snprintf(nmsg->text, NET_MESSAGE_LEN, "%s: %s", net_user_info[plyr_idx].name, msg);
    i++;
    net_number_of_messages = i;
    if (net_message_scroll_offset + frontend_messages_items_visible < i) {
        net_message_scroll_offset = i - frontend_messages_items_visible;
    }
}

/**
 * Makes error box with message from GUI strings collection.
 *
 * @param msg_idx
 */
void create_error_box(TextStringId msg_idx)
{
    if (!replay.load_enable)
    {
        //change the length into  when gui_error_text will not be exported
        snprintf(gui_error_text, sizeof(gui_error_text), "%s", get_string(msg_idx));
        error_box_scroll_y = 0;
        turn_on_menu(GMnu_ERROR_BOX);
    }
}

void gui_close_error_box(struct GuiButton *gbtn)
{
    turn_off_menu(GMnu_ERROR_BOX);
}

static int error_message_padding(const struct GuiButton *gbtn)
{
    return (gbtn->height * ERROR_BOX_INSET_PADDING + ERROR_BOX_INSET_HEIGHT / 2) / ERROR_BOX_INSET_HEIGHT;
}

static int32_t error_message_inner_height(const struct GuiButton *gbtn)
{
    return gbtn->height - 2 * error_message_padding(gbtn);
}

/** Sets the font and the text-drawing window for the error box message inset, and returns the
 *  text scale. The frontend fonts are not loaded in a running game, so this uses the in-game font. */
static int error_message_prepare(struct GuiButton *gbtn)
{
    const int pad = error_message_padding(gbtn);
    LbTextSetFont(winfont);
    LbTextSetJustifyWindow(gbtn->scr_pos_x + pad, gbtn->scr_pos_y + pad, gbtn->width - 2 * pad);
    LbTextSetClipWindow(gbtn->scr_pos_x + pad, gbtn->scr_pos_y + pad, gbtn->width - 2 * pad, error_message_inner_height(gbtn));
    const int line_height = LbTextLineHeight();
    return (line_height > 0) ? (units_per_pixel * ERROR_BOX_TEXT_LINE_HEIGHT / line_height) : units_per_pixel;
}

/** How many pixels of the wrapped message don't fit in the inset (0 if it all fits). */
static int32_t error_message_overflow(struct GuiButton *gbtn, int text_units_per_px)
{
    int32_t overflow = text_string_height(text_units_per_px, gbtn->content.str) - error_message_inner_height(gbtn);
    return (overflow > 0) ? overflow : 0;
}

static void error_message_scroll_by(int32_t delta)
{
    error_box_scroll_y += delta;
    if (error_box_scroll_y > error_box_overflow)
        error_box_scroll_y = error_box_overflow;
    if (error_box_scroll_y < 0)
        error_box_scroll_y = 0;
}

/** Tracks how far the error box message overflows its inset and scrolls it with the
 *  mouse wheel; otherwise keeps it reset so a shorter message that follows a
 *  scrolled one always starts at the top. */
void maintain_error_message(struct GuiButton *gbtn)
{
    const int text_units_per_px = error_message_prepare(gbtn);
    error_box_overflow = error_message_overflow(gbtn, text_units_per_px);
    error_box_visible_height = error_message_inner_height(gbtn);
    error_box_line_step = LbTextLineHeight() * text_units_per_px / 16;
    if (error_box_overflow <= 0)
    {
        error_box_scroll_y = 0;
        return;
    }
    if (wheel_scrolled_up)
        error_message_scroll_by(-error_box_line_step);
    if (wheel_scrolled_down)
        error_message_scroll_by(error_box_line_step);
    error_message_scroll_by(0);
}

/** Draws the in-game error box's message in a dark inset, word-wrapped and centred;
 *  text too tall for the inset is clipped and scrolled with the scrollbar beside it
 *  (see maintain_error_message) instead of spilling out of the box. */
void gui_area_error_message(struct GuiButton *gbtn)
{
    if ((gbtn->flags & LbBtnF_Enabled) == 0)
        return;
    const unsigned short flg_mem = RendererGetDrawFlags();
    RendererSetDrawFlags(Lb_SPRITE_TRANSPAR4);
    LbDrawBox(gbtn->scr_pos_x, gbtn->scr_pos_y, gbtn->width, gbtn->height, 0);
    const int text_units_per_px = error_message_prepare(gbtn);
    const int32_t overflow = error_message_overflow(gbtn, text_units_per_px);
    RendererSetDrawFlags(Lb_TEXT_HALIGN_CENTER);
    int32_t y = (overflow > 0) ? -error_box_scroll_y
        : (error_message_inner_height(gbtn) - text_string_height(text_units_per_px, gbtn->content.str)) / 2;
    LbTextDrawResized(0, y, text_units_per_px, gbtn->content.str);
    RendererSetDrawFlags(flg_mem);
}

void gui_error_message_scroll_up(struct GuiButton *gbtn)
{
    error_message_scroll_by(-error_box_line_step);
}

void gui_error_message_scroll_down(struct GuiButton *gbtn)
{
    error_message_scroll_by(error_box_line_step);
}

void maintain_error_message_scroll(struct GuiButton *gbtn)
{
    const TbBool overflows = (error_box_overflow > 0);
    const int arrow = gbtn->btype_value & LbBFeF_IntValueMask;
    if (arrow == ERROR_BOX_ARROW_UP)
        gbtn->flags ^= (gbtn->flags ^ LbBtnF_Enabled * (overflows && (error_box_scroll_y > 0))) & LbBtnF_Enabled;
    else if (arrow == ERROR_BOX_ARROW_DOWN)
        gbtn->flags ^= (gbtn->flags ^ LbBtnF_Enabled * (overflows && (error_box_scroll_y < error_box_overflow))) & LbBtnF_Enabled;
}

static int32_t error_box_thumb_height(struct GuiButton *gbtn)
{
    int32_t thumb_h = gbtn->height * error_box_visible_height / (error_box_visible_height + error_box_overflow);
    if (thumb_h < gbtn->height / ERROR_BOX_MIN_THUMB_DIVISOR) {
        thumb_h = gbtn->height / ERROR_BOX_MIN_THUMB_DIVISOR;
    }
    return thumb_h;
}

void gui_error_message_scroll_drag(struct GuiButton *gbtn)
{
    if (error_box_overflow <= 0) {
        return;
    }
    const int32_t thumb_h = error_box_thumb_height(gbtn);
    const int32_t travel = gbtn->height - thumb_h;
    if (travel <= 0) {
        return;
    }
    error_box_scroll_y = (GetMouseY() - gbtn->scr_pos_y - thumb_h / 2) * error_box_overflow / travel;
    error_message_scroll_by(0);
}

void gui_area_error_scrollbar(struct GuiButton *gbtn)
{
    const unsigned short flg_mem = RendererGetDrawFlags();
    const int track_w = gbtn->width / ERROR_BOX_TRACK_WIDTH_DIVISOR;
    const int track_x = gbtn->scr_pos_x + (gbtn->width - track_w) / 2;
    RendererSetDrawFlags(Lb_SPRITE_TRANSPAR4);
    LbDrawBox(track_x, gbtn->scr_pos_y, track_w, gbtn->height, 0);
    if (error_box_overflow > 0)
    {
        const int32_t thumb_h = error_box_thumb_height(gbtn);
        const int32_t thumb_y = gbtn->scr_pos_y + (gbtn->height - thumb_h) * error_box_scroll_y / error_box_overflow;
        RendererSetDrawFlags(Lb_SPRITE_TRANSPAR8);
        LbDrawBox(track_x, thumb_y, track_w, thumb_h, colours[ERROR_BOX_THUMB_RED][ERROR_BOX_THUMB_GREEN][ERROR_BOX_THUMB_BLUE]);
    }
    RendererSetDrawFlags(flg_mem);
}


void create_message_box(const char *title, const char *line1, const char *line2, const char *line3, const char* line4, const char* line5)
{
    memset(&MsgBox,0, sizeof(MsgBox));
    snprintf(MsgBox.title, sizeof(MsgBox.title), "%s", title);
    snprintf(MsgBox.line1, sizeof(MsgBox.line1), "%s", line1);
    snprintf(MsgBox.line2, sizeof(MsgBox.line2), "%s", line2);
    snprintf(MsgBox.line3, sizeof(MsgBox.line3), "%s", line3);
    snprintf(MsgBox.line4, sizeof(MsgBox.line4), "%s", line4);
    snprintf(MsgBox.line5, sizeof(MsgBox.line5), "%s", line5);
    turn_on_menu(GMnu_MSG_BOX);
}

short game_is_busy_doing_gui(void)
{
    if (battle_creature_over > 0) {
        return true;
    }
    if (local_cursor_is_locked()) {
        return false;
    }
    if (!busy_doing_gui) {
        return false;
    }
    return true;
}

// force finish text entry
// (if text field is empty, reverts as though esc was pressed.)
void finish_button_area_input(void)
{
    if (input_button == NULL)
        return;
    TbKeyCode prev_key = lbInkey;
    lbInkey = KC_RETURN;
    get_button_area_input(input_button, input_button->id_num);
    if (input_button != NULL)
    {
        lbInkey = KC_ESCAPE;
        get_button_area_input(input_button, input_button->id_num);
    }
    lbInkey = prev_key;
}

TbBool get_button_area_input(struct GuiButton *gbtn, int modifiers)
{
    if (input_button == NULL)
    {
        if (LbIsTextInputActive())
            LbStopTextInput();
        return false;
    }

    char *str;
    TbKeyCode key;
    str = gbtn->content.str;
    key = lbInkey;
    if (key == KC_RETURN)
    {
        if ((str[0] != '\0') || (modifiers == -3))
        {
            gbtn->button_state_left_pressed = 0;
            if (gbtn->click_event != NULL) {
                gbtn->click_event(gbtn);
            }
            input_button = 0;
            LbStopTextInput();
            if ((gbtn->flags & LbBtnF_Clickable) != 0)
            {
                struct GuiMenu *gmnu;
                gmnu = get_active_menu(gbtn->gmenu_idx);
                gmnu->visual_state = 3;
                remove_from_menu_stack(gmnu->ident);
            }
        }
    } else
    if (key == KC_ESCAPE)
    { // Stop the input, revert the string to what it was before
        snprintf(str, gbtn->maxval, "%s", backup_input_field);
        input_button = 0;
        input_field_pos = 0;
        LbStopTextInput();
    } else
    if (key == KC_BACK)
    { // Delete the last char
        if (input_field_pos > 0) {
            input_field_pos--;
            LbLocTextStringDelete(str, input_field_pos, 1);
        }
    } else
    if (key == KC_DELETE)
    { // Delete the next char
        if (input_field_pos < LbLocTextStringLength(str)) {
            LbLocTextStringDelete(str, input_field_pos, 1);
        }
    } else
    if ((key == KC_HOME) || (key == KC_PGUP))
    { // move to first char
        input_field_pos = 0;
    } else
    if ((key == KC_END) || (key == KC_PGDOWN))
    { // move to last char
        input_field_pos = LbLocTextStringLength(str);
    } else
    if (key == KC_LEFT)
    { // move one char left
        if (input_field_pos > 0)
            input_field_pos--;
    } else
    if (key == KC_RIGHT)
    { // move one char right
        if (input_field_pos < LbLocTextStringLength(str))
            input_field_pos++;
    } else
    if (LbLocTextStringSize(str) < gbtn->maxval)
    {
        char insert_text[64] = "";
        if (add_input_text_to_message(insert_text, sizeof(insert_text), winfont, gbtn->width))
        {
            if (insert_text[0] != '\0')
            {
                if (LbLocTextStringInsert(str, insert_text, input_field_pos, gbtn->maxval) != NULL) {
                    input_field_pos += LbLocTextStringLength(insert_text);
                }
            }
        }
    }
    clear_key_pressed(key);
    return true;
}

void maintain_loadsave(struct GuiButton *gbtn)
{
    if (!network_is_active())
        gbtn->flags |= LbBtnF_Enabled;
    else
        gbtn->flags &= ~LbBtnF_Enabled;
}

void maintain_zoom_to_event(struct GuiButton *gbtn)
{
    struct Event *event;
    if (my_visible_event_idx)
    {
      event = &(game.event[my_visible_event_idx]);
      if ((event->mappos_x != 0) || (event->mappos_y != 0))
      {
        gbtn->flags |= LbBtnF_Enabled;
        return;
      }
    }
    gbtn->flags &= ~LbBtnF_Enabled;
}

void maintain_scroll_up(struct GuiButton *gbtn)
{
    struct TextScrollWindow * scrollwnd = (struct TextScrollWindow *)gbtn->content.ptr;
    gbtn->flags ^= (gbtn->flags ^ LbBtnF_Enabled * (scrollwnd->start_y < 0)) & LbBtnF_Enabled;

    if (!check_current_gui_layer(GuiLayer_OneClick))
    {
        if (wheel_scrolled_up && (is_game_key_pressed(Gkey_RotateMod, false, true) || mouse_is_over_menu(GMnu_TEXT_INFO)) )
        {
            scrollwnd->action = 1;
            fake_button_click(BID_OBJ_SCRL_UP);
        }
    }
}

void maintain_scroll_down(struct GuiButton *gbtn)
{
    struct TextScrollWindow * scrollwnd = (struct TextScrollWindow *)gbtn->content.ptr;
    gbtn->flags ^= (gbtn->flags ^ LbBtnF_Enabled * (scrollwnd->window_height - scrollwnd->text_height + 2 < scrollwnd->start_y)) & LbBtnF_Enabled;

    if (!check_current_gui_layer(GuiLayer_OneClick))
    {
        if (wheel_scrolled_down && (is_game_key_pressed(Gkey_RotateMod, false, true) || mouse_is_over_menu(GMnu_TEXT_INFO)))
        {
            fake_button_click(BID_OBJ_SCRL_DWN);
            scrollwnd->action = 2;
        }
    }
}

void maintain_battle_up (struct GuiButton* gbtn)
{
    gbtn->flags ^= (gbtn->flags ^ LbBtnF_Enabled * (count_active_battles(my_player_number) > 3)) & LbBtnF_Enabled;

    if (!check_current_gui_layer(GuiLayer_OneClick))
    {
        if (wheel_scrolled_up && (is_game_key_pressed(Gkey_RotateMod, false, true) || mouse_is_over_menu(GMnu_BATTLE)))
        {
            gui_previous_battle(0);
            fake_button_click(BID_OBJ_SCRL_UP);
        }
    }
}

void maintain_battle_down(struct GuiButton* gbtn)
{
    gbtn->flags ^= (gbtn->flags ^ LbBtnF_Enabled * (count_active_battles(my_player_number) > 3)) & LbBtnF_Enabled;

    if (!check_current_gui_layer(GuiLayer_OneClick))
    {
        if (wheel_scrolled_down && (is_game_key_pressed(Gkey_RotateMod, false, true) || mouse_is_over_menu(GMnu_BATTLE)))
        {
            gui_next_battle(0);
            fake_button_click(BID_OBJ_SCRL_DWN);
        }
    }

}

void frontend_continue_game_maintain(struct GuiButton *gbtn)
{
    if (continue_game_option_available != 0)
        gbtn->flags |= LbBtnF_Enabled;
    else
        gbtn->flags &= ~LbBtnF_Enabled;
}

void frontend_main_menu_load_game_maintain(struct GuiButton *gbtn)
{
    if (SaveManager_SavedGamesCount() > 0)
        gbtn->flags |= LbBtnF_Enabled;
    else
        gbtn->flags &= ~LbBtnF_Enabled;
}

void frontend_mappacks_maintain(struct GuiButton *gbtn)
{
    if (mappacks_list.items_num > 0)
        gbtn->flags |= LbBtnF_Enabled;
    else
        gbtn->flags &= ~LbBtnF_Enabled;
}

void frontend_main_menu_netservice_maintain(struct GuiButton *gbtn)
{
    gbtn->flags |= LbBtnF_Enabled;
}

void frontend_main_menu_highscores_maintain(struct GuiButton *gbtn)
{
    gbtn->flags |= LbBtnF_Enabled;
}

int32_t frontend_alliance_flag(int32_t seat1, int32_t seat2)
{
    int32_t low_seat = min(seat1, seat2);
    int32_t high_seat = max(seat1, seat2);
    return 1 << (high_seat * (high_seat - 1) / 2 + low_seat);
}

TbResult frontend_load_data(void)
{
    char *fname;
    TbResult ret;
    long len;
    // TODO: There is no "frontend_unload_data", find a better spot for this
    free_spritesheet(&frontend_sprite);
    ret = Lb_SUCCESS;
    frontend_background = (unsigned char *)game.map;
#ifdef SPRITE_FORMAT_V2
    fname = prepare_file_fmtpath(FGrp_LoData,"front-%d.raw",64);
#else
    fname = prepare_file_path(FGrp_LoData,"front.raw");
#endif
    len = LbFileLoadAt(fname, frontend_background);
    if (len < 307200) {
        ret = Lb_FAIL;
    }
    if (len > sizeof(game.map)) {
        WARNLOG("Reused memory area exceeded for frontend background.");
    }
    char dat_fname[2048];
    char tab_fname[2048];
#ifdef SPRITE_FORMAT_V2
    strcpy(dat_fname, prepare_file_fmtpath(FGrp_LoData,"frontbit-%d.dat",64));
    strcpy(tab_fname, prepare_file_fmtpath(FGrp_LoData,"frontbit-%d.tab",64));
#else
    strcpy(dat_fname, prepare_file_path(FGrp_LoData,"frontbit.dat"));
    strcpy(tab_fname, prepare_file_path(FGrp_LoData,"frontbit.tab"));
 #endif
    frontend_sprite = load_spritesheet(dat_fname, tab_fname);
    if (!frontend_sprite) {
        ERRORLOG("Cannot load frontend sprites.");
        return Lb_FAIL;
    }
    return ret;
}

void activate_room_build_mode(RoomKind rkind, TextStringId tooltip_id)
{
    struct PlayerInfo *player = get_my_player();
    set_players_packet_action(player, PckA_SetPlyrState, PSt_BuildRoom, rkind, 0, 0);
    struct RoomConfigStats *roomst;
    roomst = get_room_kind_stats(rkind);
    game.chosen_room_kind = rkind;
    game.chosen_room_spridx = roomst->bigsym_sprite_idx;
    game.chosen_room_tooltip = tooltip_id;
}

long player_state_to_packet(PlayerState work_state, PowerKind pwkind, TbBool already_in)
{
    switch (work_state)
    {
    case PSt_CallToArms:
        if (already_in)
            return PckA_PwrCTADis;
        else
            return PckA_SetPlyrState;
    case PSt_SightOfEvil:
        if (already_in)
            return PckA_PwrSOEDis;
        else
            return PckA_SetPlyrState;
    case PSt_CtrlDirect:
    case PSt_FreeCtrlDirect:
    case PSt_CreateDigger:
    case PSt_CastPowerOnSubtile:
    case PST_CastPowerOnTarget:
        return PckA_SetPlyrState;
    case PST_CastGenericLevelPower:
        return PckA_GenericLevelPower;
    case PSt_None:
        switch (pwkind)
        {
        case PwrK_OBEY:
            return PckA_UsePwrObey;
        case PwrK_HOLDAUDNC:
            return PckA_HoldAudience;
        case PwrK_ARMAGEDDON:
            return PckA_UsePwrArmageddon;
        default:
            break;
        }
        return PckA_None;
    default:
        return PckA_None;
    }
}

TbBool set_players_packet_change_spell(struct PlayerInfo *player,PowerKind pwkind)
{
    const struct UserState* ustate = get_user_state_prediction(get_my_user());
    if (power_is_instinctive(game.chosen_spell_type) && (game.chosen_spell_type != 0))
        return false;
    const struct PowerConfigStats *powerst;
    powerst = get_power_model_stats(pwkind);
    TbBool already_in;
    already_in = (powerst->work_state != PSt_None) && (ustate->work_state == powerst->work_state);
    int pcktype;
    pcktype = player_state_to_packet(powerst->work_state, pwkind, already_in);
    if (pcktype != PckA_None)
    {
        set_players_packet_action(player, pcktype, powerst->work_state, pwkind, 0, 0);
        if (!already_in) {
            play_non_3d_sample(powerst->select_sample_idx);
        }
    }
    return true;
}

TbBool is_special_power(PowerKind pwkind)
{
    return ((pwkind == PwrK_HOLDAUDNC) || (pwkind == PwrK_ARMAGEDDON));
}

/**
 * Sets a new chosen special spell (Armageddon or Hold Audience).
 */
void choose_special_spell(PowerKind pwkind, TextStringId tooltip_id)
{
    struct Dungeon *dungeon;
    const struct PowerConfigStats *powerst;

    if (!is_special_power(pwkind)) {
        WARNLOG("Bad power kind");
        return;
    }

    dungeon = get_players_num_dungeon(my_player_number);
    set_chosen_power(pwkind, tooltip_id);
    powerst = get_power_model_stats(pwkind);

    if (dungeon->total_money_owned >= powerst->cost[0]) {
        play_non_3d_sample_no_overlap(powerst->select_sample_idx); // Play the spell speech
        switch (pwkind)
        {
        case PwrK_ARMAGEDDON:
            turn_on_menu(GMnu_ARMAGEDDON);
            break;
        case PwrK_HOLDAUDNC:
            turn_on_menu(GMnu_HOLD_AUDIENCE);
            break;
        }
    }
}

/**
 * Sets a new chosen spell.
 * Fills packet with the previous spell disable action.
 */
void choose_spell(PowerKind pwkind, TextStringId tooltip_id)
{
    struct PlayerInfo *player;

    pwkind = pwkind % game.conf.magic_conf.power_types_count;

    if (is_special_power(pwkind)) {
        choose_special_spell(pwkind, tooltip_id);
        return;
    }

    player = get_my_player();

    // Disable previous spell
    if (!set_players_packet_change_spell(player, pwkind)) {
        WARNLOG("Inconsistency when switching spell %d to %d",
            (int)game.chosen_spell_type, (int)pwkind);
    }

    set_chosen_power(pwkind, tooltip_id);
}

void frontend_draw_scroll_tab(struct GuiButton *gbtn, long scroll_offset, long first_elem, long last_elem)
{
    const struct TbSprite *spr;
    long i;
    long k;
    long n;
    int units_per_px;
    units_per_px = simple_frontend_sprite_width_units_per_px(gbtn, GFS_slider_indicator_std, 100);
    spr = get_frontend_sprite(GFS_slider_indicator_std);
    i = last_elem - first_elem;
    k = gbtn->height - spr->SHeight * units_per_px / 16;
    if (i <= 1)
        n = 0;
    else
        n = (scroll_offset * (k << 8) / (i - 1)) >> 8;
    LbSpriteDrawResized(gbtn->scr_pos_x, n+gbtn->scr_pos_y, units_per_px, spr);
}

long frontend_scroll_tab_to_offset(struct GuiButton *gbtn, long scr_pos, long first_elem, long last_elem)
{
    long elem_num;
    elem_num = last_elem - first_elem;
    if (elem_num < 1) {
        return 0;
    }
    long bar_pos;
    bar_pos = scr_pos - gbtn->scr_pos_y;
    if (bar_pos < 0) bar_pos = 0;
    if (bar_pos >= gbtn->height) bar_pos = gbtn->height-1;
    long scroll_offset;
    scroll_offset = bar_pos * elem_num / gbtn->height;
    return scroll_offset;
}

void gui_quit_game(struct GuiButton *gbtn)
{
    if (replay.load_enable)
    {
        turn_off_all_menus();
        quit_game = 1;
        return;
    }
    struct PlayerInfo *player = get_my_player();
    set_players_packet_action(player, PckA_QuitToMainMenu, 0, 0, 0, 0);
}

void draw_slider64k(long scr_x, long scr_y, int units_per_px, long width)
{
    draw_bar64k(scr_x, scr_y, units_per_px, width);
    // Inner size
    ScreenCoord x = scr_x;
    ScreenCoord y = scr_y;
    TbBool low_res = (MyScreenHeight < 400);
    if (low_res)
    {
        x -= 16;
        y -= 5;
    }
    int base_x = x + 32*units_per_px/16;
    int base_y = y + 10*units_per_px/16;
    int base_w = width - 64*units_per_px/16;
    int end_x = base_x + base_w - 64*units_per_px/16;
    if (low_res)
    {
        end_x += 32;
    }
    int cur_x = base_x;
    int cur_y = base_y;
    // int end_x = base_x + base_w - 64*units_per_px/16;
    const struct TbSprite *spr = get_button_sprite(GBS_borders_bar_std_l);
    LbSpriteDrawResized(cur_x, cur_y, units_per_px, spr);
    cur_x += spr->SWidth*units_per_px/16;
    spr = get_button_sprite(GBS_borders_bar_std_c);
    while (cur_x < end_x)
    {
        LbSpriteDrawResized(cur_x, cur_y, units_per_px, spr);
        cur_x += spr->SWidth*units_per_px/16;
    }
    cur_x = end_x;
    LbSpriteDrawResized(cur_x, cur_y, units_per_px, spr);
    cur_x += spr->SWidth*units_per_px/16;
    spr = get_button_sprite(GBS_borders_bar_std_r);
    LbSpriteDrawResized(cur_x, cur_y, units_per_px, spr);
}

void gui_area_slider(struct GuiButton *gbtn)
{
    if ((gbtn->flags & LbBtnF_Enabled) == 0) {
        return;
    }
    int units_per_px = (gbtn->height*16 + 30/2) / 30;
    int bs_units_per_px = simple_button_sprite_height_units_per_px(gbtn, GBS_frontend_button_std_c, 100);
    int bar_width = gbtn->width;
    if (MyScreenHeight < 400)
    {
        bar_width += 32;
    }
    draw_slider64k(gbtn->scr_pos_x, gbtn->scr_pos_y, bs_units_per_px, bar_width);
    int shift_x = (gbtn->width - 64*units_per_px/16) * gbtn->slide_val >> 8;
    const struct TbSprite *spr;
    if (gbtn->flags != 0) {
        spr = get_button_sprite(GBS_guisymbols_jewel_on);
    } else {
        spr = get_button_sprite(GBS_guisymbols_jewel_off);
    }
    LbSpriteDrawResized(gbtn->scr_pos_x + shift_x + 24*units_per_px/16, gbtn->scr_pos_y + 6*units_per_px/16, bs_units_per_px, spr);
}


void frontend_draw_icon(struct GuiButton *gbtn)
{
    int units_per_px;
    units_per_px = simple_frontend_sprite_width_units_per_px(gbtn, gbtn->sprite_idx, 100);
    const struct TbSprite *spr = get_frontend_sprite(gbtn->sprite_idx);
    LbSpriteDrawResized(gbtn->scr_pos_x, gbtn->scr_pos_y, units_per_px, spr);
}

void frontend_draw_slider(struct GuiButton *gbtn)
{
    if ((gbtn->flags & LbBtnF_Enabled) == 0) {
        return;
    }
    const int fs_units_per_px = simple_frontend_sprite_height_units_per_px(gbtn, GFS_slider_horiz_c, 100);
    const float scale = float(fs_units_per_px) / 16;

    const auto left_sprite = get_frontend_sprite(GFS_slider_horiz_l); // 40 units wide
    LbSpriteDrawResized(gbtn->scr_pos_x, gbtn->scr_pos_y, fs_units_per_px, left_sprite);

    // Draw center sprite draw as many times as necessary
    const auto center_sprite = get_frontend_sprite(GFS_slider_horiz_c); // 110 units wide
    const int right_sprite_x = (gbtn->scr_pos_x + gbtn->width) - (40 * scale);
    for (int x = gbtn->scr_pos_x + (40 * scale); x < right_sprite_x; x += (110 * scale))
    {
        LbSpriteDrawResized(x, gbtn->scr_pos_y, fs_units_per_px, center_sprite);
    }

    const auto right_sprite = get_frontend_sprite(GFS_slider_horiz_r); // 40 units wide
    LbSpriteDrawResized(right_sprite_x, gbtn->scr_pos_y, fs_units_per_px, right_sprite);

    const int knob_position = gbtn->slide_val * (gbtn->width - int(64 * scale)) >> 8;
    const auto knob_sprite = (gbtn->button_state_left_pressed != 0) ?
        get_frontend_sprite(GFS_slider_indicator_act) : get_frontend_sprite(GFS_slider_indicator_std);
    LbSpriteDrawResized(
        (gbtn->scr_pos_x + knob_position + (24 * scale)),
        (gbtn->scr_pos_y + (3 * scale)),
        fs_units_per_px,
        knob_sprite
    );
}

void frontend_draw_small_slider(struct GuiButton *gbtn)
{
    if ((gbtn->flags & LbBtnF_Enabled) == 0) {
        return;
    }
    int fs_units_per_px;
    fs_units_per_px = simple_frontend_sprite_height_units_per_px(gbtn, GFS_slider_horiz_c, 100);
    int scr_x;
    int scr_y;
    scr_x = gbtn->scr_pos_x;
    scr_y = gbtn->scr_pos_y;
    const struct TbSprite *spr;
    spr = get_frontend_sprite(GFS_slider_horiz_l);
    LbSpriteDrawResized(scr_x, scr_y, fs_units_per_px, spr);
    scr_x += spr->SWidth * fs_units_per_px / 16;
    spr = get_frontend_sprite(GFS_slider_horiz_c);
    LbSpriteDrawResized(scr_x, scr_y, fs_units_per_px, spr);
    scr_x += spr->SWidth * fs_units_per_px / 16;
    spr = get_frontend_sprite(GFS_slider_horiz_r);
    LbSpriteDrawResized(scr_x, scr_y, fs_units_per_px, spr);
    int val;
    val = gbtn->slide_val * (gbtn->width - 64*fs_units_per_px/16) >> 8;
    if (gbtn->button_state_left_pressed != 0) {
        spr = get_frontend_sprite(GFS_slider_indicator_act);
    } else {
        spr = get_frontend_sprite(GFS_slider_indicator_std);
    }
    LbSpriteDrawResized((gbtn->scr_pos_x + val + 24*fs_units_per_px/16), (gbtn->scr_pos_y + 3*fs_units_per_px/16), fs_units_per_px, spr);
}

void gui_area_text(struct GuiButton *gbtn)
{
    if ((gbtn->flags & LbBtnF_Enabled) == 0) {
        return;
    }
    int bs_units_per_px = simple_button_sprite_height_units_per_px(gbtn, GBS_frontend_button_std_c, 94);
    int width = gbtn->width;
    TbBool low_res = (MyScreenHeight < 400);
    if (low_res)
    {
        width += 32;
    }
    switch (gbtn->sprite_idx)
    {
    case 1:
        if ( gbtn->button_state_left_pressed || gbtn->button_state_right_pressed )
        {
            draw_bar64k(gbtn->scr_pos_x, gbtn->scr_pos_y, bs_units_per_px, width);
            int lit_width = gbtn->width + 6*units_per_pixel/16;
            if (low_res)
            {
                lit_width += 32;
            }
            draw_lit_bar64k(gbtn->scr_pos_x - 6*units_per_pixel/16, gbtn->scr_pos_y - 6*units_per_pixel/16, bs_units_per_px, lit_width);
        }
        else
        {
            draw_bar64k(gbtn->scr_pos_x, gbtn->scr_pos_y, bs_units_per_px, width);
        }
        break;
    case 2:
        draw_bar64k(gbtn->scr_pos_x, gbtn->scr_pos_y, bs_units_per_px, width);
        break;
    }
    if ((gbtn->tooltip_stridx != GUIStr_Empty) && (gbtn->tooltip_stridx != -GUIStr_Empty))
    {
        if (gbtn->tooltip_stridx > 0)
            snprintf(gui_textbuf,sizeof(gui_textbuf), "%s", get_string(gbtn->tooltip_stridx));
        else
            snprintf(gui_textbuf,sizeof(gui_textbuf), "%s", get_string(-gbtn->tooltip_stridx));
        draw_button_string(gbtn, (gbtn->width*32 + 16)/gbtn->height, gui_textbuf);
    } else
    if (gbtn->content.str != NULL)
    {
        snprintf(gui_textbuf,sizeof(gui_textbuf), "%s", gbtn->content.str);
        // Since this button can have various width, but its height is always 32,
        // unscaled width is deduced based on height scale
        draw_button_string(gbtn, (gbtn->width*32 + 16)/gbtn->height, gui_textbuf);
    }
}

void frontend_init_options_menu(struct GuiMenu *gmnu)
{
    get_gui_button_init(gmnu, BID_MUSIC_VOL)->content.lval = make_audio_slider_linear(settings.music_volume);
    get_gui_button_init(gmnu, BID_SOUND_VOL)->content.lval = make_audio_slider_linear(settings.sound_volume);
    get_gui_button_init(gmnu, BID_MENTOR_VOL)->content.lval = make_audio_slider_linear(settings.mentor_volume);
    get_gui_button_init(gmnu, BID_MOUSE_MUL)->content.lval = settings.first_person_move_sensitivity;
    if (!is_campaign_loaded())
    {
        if (!change_campaign(CampgnT_Default,""))
        {
            ERRORLOG("Unable to load campaign");
        }
    }
}

void frontend_set_player_number(long plr_num)
{
    struct PlayerInfo *player;
    my_player_number = plr_num;
    player = get_my_player();
    player->id_number = plr_num;
    setup_engine_window(0, 0, MyScreenWidth, MyScreenHeight);
}

const char *frontend_button_caption_text(const struct GuiButton *gbtn)
{
    int32_t index = gbtn->content.lval;
    if (index < 0 || index >= FRONTEND_BUTTON_INFO_COUNT) {
        return get_string(GUIStr_Empty);
    }
    return get_string(frontend_button_info[index].capstr_idx);
}

int frontend_button_caption_font(const struct GuiButton *gbtn, long mouse_over_btn_idx)
{
    unsigned long febtn_idx;
    int font_idx;
    febtn_idx = gbtn->content.lval;
    if (febtn_idx < FRONTEND_BUTTON_INFO_COUNT)
        font_idx = frontend_button_info[febtn_idx].font_index;
    else
        font_idx = 3;
    if ((febtn_idx != 0) && (mouse_over_btn_idx == febtn_idx))
        font_idx = 2;
    return font_idx;
}

void frontend_draw_text(struct GuiButton *gbtn)
{
    RendererSetDrawFlags(Lb_TEXT_HALIGN_LEFT);
    int font_idx;
    if ((gbtn->flags & LbBtnF_Enabled) == 0)
        font_idx = 3;
    else
        font_idx = frontend_button_caption_font(gbtn, frontend_mouse_over_button);
    LbTextSetFont(frontend_font[font_idx]);
    int tx_units_per_px;
    tx_units_per_px = gbtn->height * 16 / LbTextLineHeight();
    LbTextSetWindow(gbtn->scr_pos_x, gbtn->scr_pos_y, gbtn->width, gbtn->height);
    LbTextDrawResized(0, 0, tx_units_per_px, frontend_button_caption_text(gbtn));
    RendererSetDrawFlags(0);
}

void frontend_change_state(struct GuiButton *gbtn)
{
    frontend_set_state(gbtn->btype_value & LbBFeF_IntValueMask);
}

void frontend_draw_enter_text(struct GuiButton *gbtn)
{
    int font_idx;
    font_idx = 1;
    if (gbtn == input_button) {
        font_idx = 2;
    } else
    if ((gbtn->flags & LbBtnF_Enabled) == 0) {
        font_idx = 3;
    } else
    if ((gbtn->content.str != NULL) && ((gbtn->btype_value & LbBFeF_IntValueMask) == frontend_mouse_over_button)) {
        font_idx = 2;
    }
    char *srctext;
    srctext = gbtn->content.str;
    char text[2048];
    // Prepare text buffer
    TbBool print_with_cursor = 0;
    if (gbtn == input_button)
    {
        if ((LbTimerClock() / 200 & 1) != 0)
            print_with_cursor = 1;
    }
    snprintf(text, sizeof(text), "%s%s", srctext, print_with_cursor?"_":"");
    LbTextSetFont(frontend_font[font_idx]);
    RendererSetDrawFlags(0);
    int tx_units_per_px;
    tx_units_per_px = gbtn->height * 16 / LbTextLineHeight();
    LbTextSetWindow(gbtn->scr_pos_x, gbtn->scr_pos_y, gbtn->width, gbtn->height);
    LbTextDrawResized(0, 0, tx_units_per_px, text);
}

void frontend_draw_small_menu_button(struct GuiButton *gbtn)
{
    const char *text;
    text = frontend_button_caption_text(gbtn);
    frontend_draw_button(gbtn, 0, text, Lb_TEXT_HALIGN_CENTER);
}

void frontend_toggle_computer_players(struct GuiButton *gbtn)
{
    struct ScreenPacket *nspck;
    nspck = &net_screen_packet[my_player_number];
    if (screen_packet_action(nspck) == NetAct_None)
    {
        screen_packet_set_action(nspck, NetAct_SetComputerPlayers);
        nspck->action_par1 = (fe_computer_players == 0);
        net_config_info.computer_players = nspck->action_par1;
        save_settings();
    }
}

void set_packet_start(struct GuiButton *gbtn)
{
    struct ScreenPacket *nspck;
    nspck = &net_screen_packet[my_player_number];
    if (screen_packet_action(nspck) == NetAct_None)
        screen_packet_set_action(nspck, NetAct_OpenLandView);
}

/**
 * Draws scrolling text within given screen rectangle, maintaining the scroll state.
 * Unlike gui_area_scroll_window(), this needs no GuiButton, so it can be used to place
 * a scrolling text box anywhere - including screens which have no menu behind them.
 * Text colouring flags of the renderer are left as the caller set them, so the caller
 * may e.g. combine it with Lb_TEXT_ONE_COLOR to stay independent of the active palette.
 */
void draw_scrolling_text_at(long pos_x, long pos_y, long width, long height, struct TextScrollWindow *scrollwnd, const char *text)
{
  unsigned short flg_mem;
  long text_height;
  long area_height;
  flg_mem = RendererGetDrawFlags();
  RendererAddDrawFlags(Lb_TEXT_HALIGN_CENTER);
  LbTextSetWindow(pos_x, pos_y, width, height);
  area_height = height;
  scrollwnd->window_height = area_height;
  text_height = scrollwnd->text_height;
  int tx_units_per_px;
  if (dbc_initialized && dbc_enabled)
  {
      tx_units_per_px = scale_value_by_horizontal_resolution((MyScreenWidth >= 640) ? 16 : 32);
  }
  else
  {
      tx_units_per_px = scale_ui_value_lofi(16);
  }
  if (text_height == 0)
  {
      text_height = text_string_height(tx_units_per_px, text);
      SYNCDBG(18,"Computed message height %ld for \"%s\"",text_height,text);
      scrollwnd->text_height = text_height;
  }
  SYNCDBG(18,"Message h=%ld Area h=%ld",text_height,area_height);
  // If the text is smaller that the area we have for it - just place it at center
  if (text_height <= area_height)
  {
    scrollwnd->start_y = (area_height - text_height) / 2;
  } else
  // Otherwise - we must take scrollbars into account
  {
    // Maintain scrolling actions
    switch ( scrollwnd->action )
    {
    case 1:
      scrollwnd->start_y += 12*units_per_pixel/16;
      break;
    case 2:
      scrollwnd->start_y -= 12*units_per_pixel/16;
      break;
    case 3:
      scrollwnd->start_y += area_height;
      break;
    case 4:
    case 5:
      scrollwnd->start_y -= area_height;
      break;
    }
    if (scrollwnd->action == 5)
    {
      if (scrollwnd->start_y < -text_height)
      {
        scrollwnd->start_y = 0;
      }
    } else
    if (scrollwnd->action != 0)
    {
      if (scrollwnd->start_y < height-text_height)
      {
        scrollwnd->start_y = height-text_height;
      } else
      if (scrollwnd->start_y > 0)
      {
        scrollwnd->start_y = 0;
      }
    }
    scrollwnd->action = 0;
  }
  // Finally, draw the text
  LbTextDrawResized(0, scrollwnd->start_y, tx_units_per_px, text);
  // And restore default drawing options
  LbTextSetWindow(0, 0, MyScreenHeight, MyScreenWidth);
  RendererSetDrawFlags(flg_mem);
}

void draw_scrolling_button_string(struct GuiButton *gbtn, const char *text)
{
  struct TextScrollWindow* scrollwnd = (struct TextScrollWindow *)gbtn->content.ptr;
  if (scrollwnd == NULL)
  {
      ERRORLOG("Cannot have a TEXT_SCROLLING box type without a pointer to a TextScrollWindow");
      return;
  }
  unsigned short flg_mem = RendererGetDrawFlags();
  RendererClearDrawFlags(Lb_TEXT_ONE_COLOR);
  draw_scrolling_text_at(gbtn->scr_pos_x, gbtn->scr_pos_y, gbtn->width, gbtn->height, scrollwnd, text);
  RendererSetDrawFlags(flg_mem);
}

/** Touch screens: a finger dragged over the text scrolls it (the cursor follows the finger). */
static void touch_drag_scroll_text(struct GuiButton *gbtn, struct TextScrollWindow *scrollwnd)
{
    static long last_y = 0;
    static TbBool dragging = false;
    const TbBool started_here = (left_button_held_x >= gbtn->scr_pos_x) && (left_button_held_x < gbtn->scr_pos_x + gbtn->width)
        && (left_button_held_y >= gbtn->scr_pos_y) && (left_button_held_y < gbtn->scr_pos_y + gbtn->height);
    if (!touch_buttons_wanted || !lbDisplay.MLeftButton || !started_here)
    {
        dragging = false;
        return;
    }
    const long mouse_y = GetMouseY();
    if (dragging && (scrollwnd->text_height > scrollwnd->window_height))
    {
        scrollwnd->start_y += mouse_y - last_y;
        if (scrollwnd->start_y < scrollwnd->window_height - scrollwnd->text_height)
            scrollwnd->start_y = scrollwnd->window_height - scrollwnd->text_height;
        if (scrollwnd->start_y > 0)
            scrollwnd->start_y = 0;
    }
    dragging = true;
    last_y = mouse_y;
}

void gui_area_scroll_window(struct GuiButton *gbtn)
{
    struct TextScrollWindow *scrollwnd;
    if ((gbtn->flags & LbBtnF_Enabled) == 0) {
        return;
    }
    scrollwnd = (struct TextScrollWindow *)gbtn->content.ptr;
    if (scrollwnd == NULL) {
        ERRORLOG("Button doesn't point to a TextScrollWindow data item");
        return;
    }
    touch_drag_scroll_text(gbtn, scrollwnd);
    draw_scrolling_button_string(gbtn, scrollwnd->text);
}

void gui_go_to_event(struct GuiButton *gbtn)
{
    if (my_visible_event_idx) {
        struct Event *event = &game.event[my_visible_event_idx];
        move_local_camera_to_position(event->mappos_x, event->mappos_y);
    }
}

void gui_close_objective(struct GuiButton *gbtn)
{
    turn_off_event_box_if_necessary(my_player_number, my_visible_event_idx);
}

void gui_scroll_text_up(struct GuiButton *gbtn)
{
    struct TextScrollWindow *scroll_window;
    scroll_window = (struct TextScrollWindow *)gbtn->content.ptr;
    scroll_window->action = 1;
}

void gui_scroll_text_down(struct GuiButton *gbtn)
{
    struct TextScrollWindow *scroll_window;
    scroll_window = (struct TextScrollWindow *)gbtn->content.ptr;
    scroll_window->action = 2;
}

/**
 * Changes state based on a parameter inside GuiButton.
 * But first, loads the default campaign if no campaign is loaded yet.
 */
void frontend_ldcampaign_change_state(struct GuiButton *gbtn)
{
  if (!is_campaign_loaded())
  {
    if (!change_campaign(CampgnT_Default,""))
      return;
  }
  frontend_change_state(gbtn);
}

/**
 * Changes state based on a parameter inside GuiButton.
 * But first, loads the default campaign if no campaign is loaded,
 * or the loaded one has no MP maps.
 */
void frontend_netservice_change_state(struct GuiButton *gbtn)
{
    TbBool set_cmpg;
    set_cmpg = false;
    if (!is_campaign_loaded())
    {
        set_cmpg = true;
    } else
    if (campaign.multi_levels_count < 1)
    {
        set_cmpg = true;
    }
    if (set_cmpg)
    {
        if (!change_campaign(CampgnT_MultiplayerMappack,""))
          return;
    }
    frontend_change_state(gbtn);
}

TbBool frontend_start_new_campaign(const char *cmpgn_fname)
{
    struct PlayerInfo *player;
    int i;
    SYNCDBG(7,"Starting");
    memset(&intralvl, 0, sizeof(struct IntralevelData));
    clear_custom_intralevel_data();
    if (!change_campaign(CampgnT_Campaign, cmpgn_fname))
        return false;
    set_continue_level_number(first_singleplayer_level());
    for (i=0; i < PLAYERS_COUNT; i++)
    {
        player = get_player(i);
        player->display_flags &= ~PlaF6_PlyrHasQuit;
    }
    player = get_my_player();
    clear_transfered_creatures();
    calculate_moon_phase(false,false);
    hide_all_bonus_levels(player);
    update_extra_levels_visibility();
    return true;
}

void frontend_draw_campaign_menu_button(struct GuiButton *gbtn)
{
    const char *text;
    if (campaigns_list.items_num == 1)
        text = frontend_button_caption_text(gbtn);
    else
        text = get_string(GUIStr_MnuCampaign);
    frontend_draw_button(gbtn, 1, text, Lb_TEXT_HALIGN_CENTER);
}

void frontend_campaign_menu_button_maintain(struct GuiButton *gbtn)
{
    if (campaigns_list.items_num > 0)
        gbtn->flags |= LbBtnF_Enabled;
    else
        gbtn->flags &= ~LbBtnF_Enabled;
}

void frontend_start_new_game(struct GuiButton *gbtn)
{
    const char *cmpgn_fname;
    SYNCDBG(6,"Clicked");
    // Check if we can just start the game without campaign selection screen
    if (campaigns_list.items_num < 1)
      return;
    else
    if (campaigns_list.items_num == 1)
      cmpgn_fname = campaigns_list.items[0].fname;
    else
      cmpgn_fname = NULL;
    if (cmpgn_fname != NULL)
    { // If there's only one campaign, then start it
      if (!frontend_start_new_campaign(cmpgn_fname))
      {
        ERRORLOG("Unable to start new campaign");
        return;
      }
      frontend_set_state(FeSt_CAMPAIGN_INTRO);
    } else
    { // If there's more campaigns, go to selection screen
      frontend_set_state(FeSt_CAMPAIGN_SELECT);
    }
}

void frontend_load_mappacks(struct GuiButton *gbtn)
{
    const char *cmpgn_fname;
    SYNCDBG(6,"Clicked");
    // Check if we can show some levels without showing the map pack selection screen
    if (mappacks_list.items_num < 1)
      cmpgn_fname = "";
    else
    if (mappacks_list.items_num == 1)
      cmpgn_fname = mappacks_list.items[0].fname;
    else
      cmpgn_fname = NULL;
    if (cmpgn_fname != NULL)
    { // If there's only one map pack, then just show the levels
      if (!change_campaign(CampgnT_Mappack, cmpgn_fname))
      {
        ERRORLOG("Unable to load map pack list");
        return;
      }
      frontend_set_state(FeSt_LEVEL_SELECT);
    } else
    { // If there's more map packs, go to selection screen
      frontend_set_state(FeSt_MAPPACK_SELECT);
    }
}

short frontend_save_continue_game(short allow_lvnum_grow)
{
    struct PlayerInfo *player;
    struct Dungeon *dungeon;
    unsigned short victory_state;
    short flg_mem;
    LevelNumber lvnum;
    struct UserState *ustate = get_user_state(get_local_user());
    lvnum = get_loaded_level_number();
    SYNCDBG(6,"Starting");
    player = get_my_player();
    dungeon = get_players_dungeon(player);
    // Do not allow current level to grow if it wasn't just beaten
    if (get_loaded_level_number() != get_continue_level_number()) {
        allow_lvnum_grow = false;
    }
    // Save some of the data from clearing
    victory_state = player->victory_state;
    GameTurn play_turns = game.play_gameturn;
    memcpy(scratch, &dungeon->lvstats, sizeof(struct LevelStats));
    flg_mem = ((ustate->additional_flags & UsrAF_UnlockedLordTorture) != 0);
    // clear all data
    clear_game_for_save();
    // Restore saved data
    player->victory_state = victory_state;
    memcpy(&dungeon->lvstats, scratch, sizeof(struct LevelStats));
    set_flag_value(ustate->additional_flags, UsrAF_UnlockedLordTorture, flg_mem);
    TbBool won = (player->victory_state == VicS_WonLevel);
    
    // If we win a mappack file, 'Continue Game' button should not return to that map
    // (Instead of deleting continue file, maybe record the mappack itself as the place to return to?)
    if (won && is_freeplay_level(lvnum) && !network_is_active() && !replay.load_enable
     && (play_turns >= 30 * start_params.num_fps /* prevent broken maps from deleting a perfectly good continue */))
        SaveManager_DeleteContinueLink();
        
    // Only save progress if not a free play level, not a multiplayer level and not in packet mode
    if (network_is_active()
     || ((game.operation_flags & GOF_SingleLevel) != 0)
     || (replay.load_enable)
     || (is_freeplay_level(lvnum))
     || (is_multiplayer_level(lvnum)))
        return false;
    
    // Select the continue level (move the campaign forward)
    if (allow_lvnum_grow && won) {
        SYNCDBG(7,"Progressing the campaign");
        move_campaign_to_next_level();
    }
    return SaveManager_SaveLevelProgress(lvnum, player->victory_state);
}

void frontend_load_continue_game(struct GuiButton *gbtn)
{
    switch (SaveManager_LoadContinue())
    {
    case CntT_SavedGame:
        frontend_set_state(FeSt_LOAD_GAME);
        break;
    case CntT_CampaignProgress:
        frontend_set_state(FeSt_LAND_VIEW);
        break;
    default:
        continue_game_option_available = 0;
        break;
    }
}

void frontend_load_game_maintain(struct GuiButton *gbtn)
{
    int32_t game_index=load_game_scroll_offset+(gbtn->content.lval)-45;
    if (game_index < SaveManager_SavedGamesCount())
        gbtn->flags |= LbBtnF_Enabled;
    else
        gbtn->flags &= ~LbBtnF_Enabled;
}

struct ObserverButtonCallback {
    Gf_Btn_Callback callback;
    TbBool camera_only;
};

static const struct ObserverButtonCallback observer_button_callbacks[] = {
    {gui_set_menu_mode, false}, {gui_set_page, false},
    {gui_go_to_map, false}, {gui_scroll_activity_up, false}, {gui_scroll_activity_down, false},
    {gui_switch_players_visible, false},
    {gui_go_to_next_creature, false}, {gui_go_to_next_creature_activity, false},
    {gui_go_to_next_wanderer, false}, {gui_go_to_next_worker, false}, {gui_go_to_next_fighter, false},
    {gui_go_to_next_room, false}, {gui_go_to_next_trap, false}, {gui_go_to_next_door, false},
    {gui_go_to_next_spell, false}, {gui_go_to_person_in_battle, false},
    {gui_zoom_in, true}, {gui_zoom_out, true}, {gui_set_query, true}, {gui_open_event, true}, {gui_kill_event, true},
    {gui_query_next_creature_of_owner, true}, {gui_query_next_creature_of_owner_and_model, true},
};
#define OBSERVER_BUTTON_CALLBACK_COUNT (sizeof(observer_button_callbacks) / sizeof(observer_button_callbacks[0]))

static TbBool observer_panel_button_blocked(const struct GuiButton *gbtn, Gf_Btn_Callback callback)
{
    if (!observer_is_active() || !is_toggleable_menu(get_active_menu(gbtn->gmenu_idx)->ident)) {
        return false;
    }
    if (callback == NULL && gbtn->gbtype == LbBtnT_NormalBtn && gbtn->parent_menu != NULL) {
        return false;
    }
    for (size_t i = 0; i < OBSERVER_BUTTON_CALLBACK_COUNT; i++) {
        const struct ObserverButtonCallback *allowed = &observer_button_callbacks[i];
        if (allowed->callback == callback && (!allowed->camera_only || is_observer_camera_active())) {
            return false;
        }
    }
    return true;
}

void do_button_click_actions(struct GuiButton *gbtn, unsigned char *s, Gf_Btn_Callback callback)
{
    if (observer_panel_button_blocked(gbtn, callback)) {
        return;
    }
    SYNCDBG(9,"Starting for button type %d",(int)gbtn->gbtype);
    if (gbtn->gbtype == LbBtnT_RadioBtn)
    {
        //TODO: pointers comparison should be avoided
        if (s == &gbtn->button_state_right_pressed)
            return;
    }
    if ((gbtn->flags & LbBtnF_Enabled) != 0)
    {
        switch (gbtn->gbtype)
        {
        case LbBtnT_NormalBtn:
        case LbBtnT_ToggleBtn:
        case LbBtnT_EditBox:
        case LbBtnT_Hotspot:
            *s = 1;
            break;
        case LbBtnT_RadioBtn:
            if ((gbtn->content.ptr != NULL) && (!*s))
            {
                unsigned char *rbstate;
                rbstate = (unsigned char *)gbtn->content.ptr;
                do_sound_button_click(gbtn);
                struct GuiMenu *amnu;
                amnu = get_active_menu(gbtn->gmenu_idx);
                clear_radio_buttons(amnu);
                *rbstate = 1;
                *s = 1;
                update_radio_button_data(amnu);
            }
            if (callback != NULL) {
                callback(gbtn);
            }
            break;
        }
    }
}

void do_button_press_actions(struct GuiButton *gbtn, unsigned char *s, Gf_Btn_Callback callback)
{
    if (observer_panel_button_blocked(gbtn, callback)) {
        return;
    }
    SYNCDBG(9,"Starting for button type %d",(int)gbtn->gbtype);
    if (gbtn->gbtype == LbBtnT_RadioBtn)
    {
        //TODO: pointers comparison should be avoided
        if (s == &gbtn->button_state_right_pressed)
            return;
    }
    if ((gbtn->flags & LbBtnF_Enabled) != 0)
    {
        switch (gbtn->gbtype)
        {
        case LbBtnT_HoldableBtn:
            if (*s == 0) {
                holdable_button_repeat_time = LbTimerClock() + HOLDABLE_BUTTON_REPEAT_MS;
                *s = 1;
            } else if ((callback != NULL) && (LbTimerClock() >= holdable_button_repeat_time)) {
                holdable_button_repeat_time = LbTimerClock() + HOLDABLE_BUTTON_REPEAT_MS;
                callback(gbtn);
            }
            break;
        case LbBtnT_DraggableBtn:
            *s = 1;
            if (callback != NULL) {
                callback(gbtn);
            }
            break;
        case LbBtnT_Hotspot:
            if (callback != NULL) {
                callback(gbtn);
            }
            break;
        case LbBtnT_NormalBtn:
        case LbBtnT_ToggleBtn:
        case LbBtnT_EditBox:
        case LbBtnT_RadioBtn:
            break;
        }
    }
}

static void autofill_savegame_name(struct GuiButton *gbtn)
{
    int max_len = gbtn->maxval;
    if ((max_len <= 0) || (max_len > SAVE_TEXTNAME_LEN))
        max_len = SAVE_TEXTNAME_LEN;
        
    const char* lv_name = NULL;
    LevelNumber lvnum = get_loaded_level_number();
    struct LevelInformation* lvinfo = get_level_info(lvnum);
    if (lvinfo != NULL)
    {
      if (lvinfo->name_stridx > 0)
          lv_name = get_string(lvinfo->name_stridx);
      else
          lv_name = lvinfo->name;
    } else
      lv_name = level_name;
    

    if (gbtn->content.str != NULL)
        memset(gbtn->content.str, 0, max_len);


    struct TbDate curr_date;
    struct TbTime curr_time;
    char datetime_buf[12];
    if (LbDateTime(&curr_date, &curr_time) >= Lb_OK)
    {
        unsigned int year2 = (unsigned int)(curr_date.Year % 100);
        snprintf(datetime_buf, sizeof(datetime_buf), "%02u%02u%02u-%02u%02u",
            year2, (unsigned int)curr_date.Month, (unsigned int)curr_date.Day,
            (unsigned int)curr_time.Hour, (unsigned int)curr_time.Minute);
    }

    size_t lv_name_len = 0;
    if ((lv_name != NULL) && (lv_name[0] != '\0'))
        lv_name_len = strnlen(lv_name, (size_t)max_len - strlen(datetime_buf) - 1);

    snprintf(gbtn->content.str, max_len, "%.*s-%s", (int)lv_name_len, lv_name, datetime_buf);
    
    gbtn->content.str[max_len - 1] = '\0';

    gbtn->button_state_left_pressed = 0;
    (gbtn->click_event)(gbtn);
    if ((gbtn->flags & LbBtnF_Clickable) != 0)
    {
        struct GuiMenu *gmnu = get_active_menu(gbtn->gmenu_idx);
        gmnu->visual_state = 3;
        remove_from_menu_stack(gmnu->ident);
    }
}

void do_button_release_actions(struct GuiButton *gbtn, unsigned char *s, Gf_Btn_Callback callback)
{
    if (observer_panel_button_blocked(gbtn, callback)) {
        *s = 0;
        return;
    }
  SYNCDBG(17,"Starting");
  int i;
  struct GuiMenu *gmnu;
  switch ( gbtn->gbtype )
  {
  case LbBtnT_NormalBtn:
  case LbBtnT_HoldableBtn:
  case LbBtnT_DraggableBtn:
      if ((*s != 0) && (callback != NULL))
      {
          do_sound_button_click(gbtn);
          callback(gbtn);
      }
      *s = 0;
      break;
  case LbBtnT_ToggleBtn:
      i = *(unsigned char *)gbtn->content.ptr;
      i++;
      if (i > gbtn->maxval)
          i = 0;
      *(unsigned char *)gbtn->content.ptr = i;
      if ((*s != 0) && (callback != NULL))
      {
          do_sound_button_click(gbtn);
          callback(gbtn);
      }
      *s = 0;
      break;
  case LbBtnT_RadioBtn:
      //TODO: pointers comparison should be avoided
      if (s == &gbtn->button_state_right_pressed)
        return;
      break;
  case LbBtnT_EditBox:
      if ((last_used_input_device == ID_Controller)  && (gbtn->content.str != NULL) && menu_is_active(GMnu_SAVE))
      {
            autofill_savegame_name(gbtn);
            break;
      }
      input_button = gbtn;
      LbStartTextInput();
      setup_input_field(input_button, get_string(GUIStr_MnuUnused));
      break;
  default:
      break;
  }

  if (s == &gbtn->button_state_left_pressed)
  {
    gmnu = get_active_menu(gbtn->gmenu_idx);
    if (gbtn->parent_menu != NULL)
      create_menu(gbtn->parent_menu);
    if ((gbtn->flags & LbBtnF_Clickable) && (gbtn->gbtype != LbBtnT_EditBox))
    {
      if (callback == NULL)
        do_sound_menu_click();
      gmnu->visual_state = 3;
    }
  }
  SYNCDBG(17,"Finished");
}

/**
 * Returns if the menu is toggleable. If it's not, then it is always
 * visible until it's deleted.
 */
short is_toggleable_menu(short mnu_idx)
{
  switch (mnu_idx)
  {
  case GMnu_MAIN:
  case GMnu_ROOM:
  case GMnu_ROOM2:
  case GMnu_SPELL:
  case GMnu_SPELL2:
  case GMnu_TRAP:
  case GMnu_TRAP2:
  case GMnu_CREATURE:
  case GMnu_EVENT:
  case GMnu_QUERY:
      return true;
  case GMnu_TEXT_INFO:
  case GMnu_DUNGEON_SPECIAL:
  case GMnu_CREATURE_QUERY1:
  case GMnu_CREATURE_QUERY2:
  case GMnu_CREATURE_QUERY3:
  case GMnu_CREATURE_QUERY4:
  case GMnu_BATTLE:
  case GMnu_SPELL_LOST:
      return true;
  case GMnu_OPTIONS:
  case GMnu_INSTANCE:
  case GMnu_QUIT:
  case GMnu_LOAD:
  case GMnu_SAVE:
  case GMnu_VIDEO:
  case GMnu_SOUND:
  case GMnu_ERROR_BOX:
  case GMnu_HOLD_AUDIENCE:
  case GMnu_FEMAIN:
  case GMnu_FELOAD:
  case GMnu_FENET_SERVICE:
  case GMnu_FENET_SESSION:
  case GMnu_FENET_START:
  case GMnu_FESTATISTICS:
  case GMnu_FEHIGH_SCORE_TABLE:
  case GMnu_RESURRECT_CREATURE:
  case GMnu_TRANSFER_CREATURE:
  case GMnu_ARMAGEDDON:
  case GMnu_FEDEFINE_KEYS:
  case GMnu_AUTOPILOT:
  case GMnu_FEOPTION:
  case GMnu_FELEVEL_SELECT:
  case GMnu_MAPPACK_SELECT:
  case GMnu_FECAMPAIGN_SELECT:
  case GMnu_FEERROR_BOX:
  case GMnu_SKIRMISH_LOBBY:
      return false;
  default:
      return true;
  }
}

int create_button(struct GuiMenu *gmnu, struct GuiButtonInit *gbinit, int units_per_px)
{
    struct GuiButton *gbtn;
    int gidx;
    long i;
    gidx = guibutton_get_unused_slot();
    if (gidx == -1) {
        // No free buttons
        return -1;
    }
    gbtn = &active_buttons[gidx];
    gbtn->flags |= LbBtnF_Active;
    struct GuiMenu *gmnuinit;
    gmnuinit = gmnu->menu_init;
    gbtn->gmenu_idx = gmnu->number;
    gbtn->gbtype = gbinit->gbtype;
    gbtn->id_num = gbinit->id_num;
    gbtn->flags ^= (gbtn->flags ^ LbBtnF_Clickable * (gbinit->button_flags & 0xff)) & LbBtnF_Clickable;
    gbtn->flags ^= (gbtn->flags ^ LbBtnF_NoClickAway * ((gbinit->button_flags >> 1) & 1)) & LbBtnF_NoClickAway;
    gbtn->click_event = gbinit->click_event;
    gbtn->rclick_event = gbinit->rclick_event;
    gbtn->ptover_event = gbinit->ptover_event;
    gbtn->btype_value = gbinit->btype_value;
    gbtn->width = (gbinit->width * units_per_px + 8) / 16;
    gbtn->height = (gbinit->height * units_per_px + 8) / 16;
    gbtn->draw_call = gbinit->draw_call;
    gbtn->sprite_idx = get_player_colored_icon_idx(gbinit->sprite_idx,my_player_number);
    gbtn->tooltip_stridx = gbinit->tooltip_stridx;
    gbtn->parent_menu = gbinit->parent_menu;
    gbtn->content = gbinit->content;
    gbtn->maxval = gbinit->maxval;
    gbtn->maintain_call = gbinit->maintain_call;
    gbtn->flags |= LbBtnF_Enabled;
    gbtn->flags &= ~LbBtnF_MouseOver;
    gbtn->button_state_left_pressed = 0;
    gbtn->flags |= LbBtnF_Visible;
    gbtn->flags ^= (gbtn->flags ^ LbBtnF_Toggle * (gbinit->button_flags >> 8)) & LbBtnF_Toggle;
    if ((gbinit->scr_pos_x == 999) || (gbinit->pos_x == 999))
    {
        i = gmnu->pos_x + ((gmnuinit->width >> 1) - (gbinit->width >> 1)) * units_per_px / 16;
        gbtn->scr_pos_x = i;
        gbtn->pos_x = i;
    } else
    {
        gbtn->pos_x = gmnu->pos_x + (gbinit->pos_x * units_per_px + 8) / 16;
        gbtn->scr_pos_x = gmnu->pos_x + (gbinit->scr_pos_x * units_per_px + 8) / 16;
    }
    if ((gbinit->scr_pos_y == 999) || (gbinit->pos_y == 999))
    {
        i = gmnu->pos_y + (((gmnuinit->height >> 1) - (gbinit->height >> 1)) * units_per_px + 8) / 16;
        gbtn->scr_pos_y = i;
        gbtn->pos_y = i;
    } else
    {
        gbtn->pos_y = (gbinit->pos_y * units_per_px + 8) / 16 + gmnu->pos_y;
        gbtn->scr_pos_y = gmnu->pos_y + (gbinit->scr_pos_y * units_per_px + 8) / 16;
    }
    if (gbtn->gbtype == LbBtnT_RadioBtn)
    {
        struct TextScrollWindow *scrollwnd;
        scrollwnd = (struct TextScrollWindow *)gbtn->content.ptr;
        if ((scrollwnd != NULL) && (scrollwnd->text[0] == 1))
        {
            gbtn->button_state_left_pressed = 1;
            gbtn->button_state_right_pressed = 0;
        } else
        {
            gbtn->button_state_left_pressed = 0;
            gbtn->button_state_right_pressed = 0;
        }
    } else
    {
        gbtn->button_state_left_pressed = 0;
        gbtn->button_state_right_pressed = 0;
    }
    SYNCDBG(11,"Created button %d at (%d,%d) size (%d,%d)",gidx,
        gbtn->pos_x,gbtn->pos_y,gbtn->width,gbtn->height);
    return gidx;

}

long compute_menu_position_x(long desired_pos,int menu_width, int units_per_px)
{
  long scaled_width;
  scaled_width = (menu_width * units_per_px + 8) / 16;
  long pos;
  switch (desired_pos)
  {
  case POS_MOUSMID: // Place menu centered over mouse
      pos = GetMouseX() - (scaled_width >> 1);
      break;
  case POS_GAMECTR: // Player-based positioning
      pos = (local_state.engine_window_x) + (local_state.engine_window_width >> 1) - (scaled_width >> 1);
      break;
  case POS_MOUSPRV: // Place menu centered over previous mouse position
      pos = old_menu_mouse_x - (scaled_width >> 1);
      break;
  case POS_SCRCTR:
      pos = (MyScreenWidth >> 1) - (scaled_width >> 1);
      break;
  case POS_SCRBTM:
      pos = MyScreenWidth - scaled_width;
      break;
  default: // Desired position have direct coordinates
      pos = ((desired_pos*(long)units_per_pixel)>>4);
      if (pos+scaled_width > RendererPhysicalWidth())
        pos = RendererPhysicalWidth()-scaled_width;
/* Helps not to touch left panel - disabling, as needs additional conditions
      if (pos < status_panel_width)
        pos = status_panel_width;
*/
      break;
  }
  // Clipping position X
  if (desired_pos == POS_GAMECTR)
  {
    if (pos+scaled_width > MyScreenWidth)
      pos = MyScreenWidth-scaled_width;
    if (pos < local_state.engine_window_x)
      pos = local_state.engine_window_x;
  } else
  {
    if (pos+scaled_width > MyScreenWidth)
      pos = MyScreenWidth-scaled_width;
    if (pos < 0)
      pos = 0;
  }
  return pos;
}

long compute_menu_position_y(long desired_pos,int menu_height, int units_per_px)
{
    long scaled_height;
    scaled_height = (menu_height * units_per_px + 8) / 16;
    long pos;
    switch (desired_pos)
    {
    case POS_MOUSMID: // Place menu centered over mouse
        pos = GetMouseY() - (scaled_height >> 1);
        break;
    case POS_GAMECTR: // Player-based positioning
        pos = (local_state.engine_window_height >> 1) - ((scaled_height+20*units_per_px/16) >> 1);
        break;
    case POS_MOUSPRV: // Place menu centered over previous mouse position
        pos = old_menu_mouse_y - (scaled_height >> 1);
        break;
    case POS_SCRCTR:
        pos = (MyScreenHeight >> 1) - (scaled_height >> 1);
        break;
    case POS_SCRBTM:
        pos = MyScreenHeight - scaled_height;
        break;
    default: // Desired position have direct coordinates
        pos = ((desired_pos*((long)units_per_pixel))>>4);
        if (pos+scaled_height > lbDisplay.PhysicalScreenHeight)
          pos = lbDisplay.PhysicalScreenHeight-scaled_height;
        break;
    }
    // Clipping position Y
    if (pos+scaled_height > MyScreenHeight)
      pos = MyScreenHeight-scaled_height;
    if (pos < 0)
      pos = 0;
    return pos;
}

static int menu_units_per_px(const struct GuiMenu *gmnu)
{
    int units_per_px = min((int)units_per_pixel,units_per_pixel_min*16/10);
    // Decrease scale factor if for some reason resulting size would exceed screen (wierd aspec ratio support)
    if (gmnu->width * units_per_px > RendererPhysicalWidth() * 16)
        units_per_px = RendererPhysicalWidth() * 16 / gmnu->width;
    if (gmnu->height * units_per_px > RendererPhysicalHeight() * 16)
        units_per_px = RendererPhysicalHeight() * 16 / gmnu->height;
    return units_per_px;
}

MenuNumber create_menu(struct GuiMenu *gmnu)
{
    MenuNumber mnu_num;
    struct GuiMenu *amnu;
    Gf_Mnu_Callback callback;
    struct GuiButtonInit *btninit;
    int i;
    SYNCDBG(18,"Starting menu ID %d",gmnu->ident);
    mnu_num = menu_id_to_number(gmnu->ident);
    if (mnu_num >= 0)
    {
        amnu = get_active_menu(mnu_num);
        amnu->visual_state = 1;
        amnu->fade_time = gmnu->fade_time;
        amnu->is_turned_on = local_state.show_gui || !is_toggleable_menu(gmnu->ident);
        SYNCDBG(18,"Menu number %d already active",(int)mnu_num);
        return mnu_num;
    }
    add_to_menu_stack(gmnu->ident);
    mnu_num = first_available_menu();
    if (mnu_num == -1)
    {
        ERRORLOG("Too many menus open");
        return -1;
    }
    SYNCDBG(18,"Menu number %d added to stack",(int)mnu_num);
    amnu = get_active_menu(mnu_num);
    amnu->visual_state = 1;
    amnu->number = mnu_num;
    amnu->menu_init = gmnu;
    amnu->ident = gmnu->ident;
    if (amnu->ident == GMnu_MAIN)
    {
        old_menu_mouse_x = GetMouseX();
        old_menu_mouse_y = GetMouseY();
    }
    // Make scale factor
    const int units_per_px = menu_units_per_px(gmnu);
    // Setting position X
    amnu->pos_x = compute_menu_position_x(gmnu->pos_x,gmnu->width,units_per_px);
    // Setting position Y
    amnu->pos_y = compute_menu_position_y(gmnu->pos_y,gmnu->height,units_per_px);

    amnu->fade_time = gmnu->fade_time;
    if (amnu->fade_time < 1) {
        ERRORLOG("Fade time %d is less than 1.",(int)amnu->fade_time);
    }
    amnu->buttons = gmnu->buttons;
    amnu->width = (gmnu->width * units_per_px + 8) / 16;
    amnu->height = (gmnu->height * units_per_px + 8) / 16;
    amnu->draw_cb = gmnu->draw_cb;
    amnu->create_cb = gmnu->create_cb;
    amnu->is_monopoly_menu = gmnu->is_monopoly_menu;
    amnu->is_active_panel = gmnu->is_active_panel;
    amnu->is_turned_on = local_state.show_gui || !is_toggleable_menu(gmnu->ident);
    callback = amnu->create_cb;
    if (callback != NULL)
        callback(amnu);
    btninit = gmnu->buttons;
    for (i=0; btninit[i].gbtype != -1; i++)
    {
        if (create_button(amnu, &btninit[i], units_per_px) == -1)
        {
          ERRORLOG("Cannot Allocate button");
          return -1;
        }
    }
    update_radio_button_data(amnu);
    init_slider_bars(amnu);
    init_menu_buttons(amnu);
    SYNCDBG(18,"Created menu ID %d at slot %d, pos (%d,%d) size (%d,%d)",(int)gmnu->ident,
        (int)mnu_num,(int)amnu->pos_x,(int)amnu->pos_y,(int)amnu->width,(int)amnu->height);
    return mnu_num;
}

/**
 * Sets the status menu visiblity.
 *
 * Doesn't change anything if the current menu visibility is the same as the passed parameter.
 *
 * @param visible If TRUE show the menu, if FALSE hide the menu
 * @return The visibility of the menu before this function was called (used to store the user's previous setting when the menu is forcibly hidden).
 */
unsigned long toggle_status_menu(short visible)
{
  static TbBool room_on = false;
  static TbBool room_2_on = false;
  static TbBool spell_on = false;
  static TbBool spell_2_on = false;
  static TbBool spell_lost_on = false;
  static TbBool trap_on = false;
  static TbBool trap_2_on = false;
  static TbBool creat_on = false;
  static TbBool event_on = false;
  static TbBool query_on = false;
  static TbBool creature_query1_on = false;
  static TbBool creature_query2_on = false;
  static TbBool creature_query3_on = false;
  static TbBool creature_query4_on = false;
  static TbBool objective_on = false;
  static TbBool battle_on = false;
  static TbBool special_on = false;

  long k = menu_id_to_number(GMnu_MAIN);
  if (k < 0) return 0;
  // Update pannel width
  status_panel_width = get_active_menu(k)->width;
  unsigned long i = get_active_menu(k)->is_turned_on;
  if (visible != i)
  {
    if ( visible )
    {
      set_menu_visible_on(GMnu_MAIN);
      set_menu_visible_on(game.active_panel_mnu_idx);
      if ( room_on )
        set_menu_visible_on(GMnu_ROOM);
      if ( room_2_on )
        set_menu_visible_on(GMnu_ROOM2);
      if ( spell_on )
        set_menu_visible_on(GMnu_SPELL);
      if ( spell_2_on )
        set_menu_visible_on(GMnu_SPELL2);
      if ( spell_lost_on )
        set_menu_visible_on(GMnu_SPELL_LOST);
      if ( trap_on )
        set_menu_visible_on(GMnu_TRAP);
      if ( trap_2_on )
        set_menu_visible_on(GMnu_TRAP2);
      if ( event_on )
        set_menu_visible_on(GMnu_EVENT);
      if ( query_on )
        set_menu_visible_on(GMnu_QUERY);
      if ( creat_on )
        set_menu_visible_on(GMnu_CREATURE);
      if ( creature_query1_on )
        set_menu_visible_on(GMnu_CREATURE_QUERY1);
      if ( creature_query2_on )
        set_menu_visible_on(GMnu_CREATURE_QUERY2);
      if ( creature_query3_on )
        set_menu_visible_on(GMnu_CREATURE_QUERY3);
      if ( creature_query4_on )
        set_menu_visible_on(GMnu_CREATURE_QUERY4);
      if ( battle_on )
        set_menu_visible_on(GMnu_BATTLE);
      if ( objective_on )
        set_menu_visible_on(GMnu_TEXT_INFO);
      if ( special_on )
        set_menu_visible_on(GMnu_DUNGEON_SPECIAL);
    } else
    {
      set_menu_visible_off(GMnu_MAIN);

      k = menu_id_to_number(GMnu_ROOM);
      if (k >= 0)
        room_on = get_active_menu(k)->is_turned_on;
      set_menu_visible_off(GMnu_ROOM);

      k = menu_id_to_number(GMnu_ROOM2);
      if (k >= 0)
        room_2_on = get_active_menu(k)->is_turned_on;
      set_menu_visible_off(GMnu_ROOM2);

      k = menu_id_to_number(GMnu_SPELL);
      if (k >= 0)
        spell_on = get_active_menu(k)->is_turned_on;
      set_menu_visible_off(GMnu_SPELL);

      k = menu_id_to_number(GMnu_SPELL2);
      if (k >= 0)
        spell_2_on = get_active_menu(k)->is_turned_on;
      set_menu_visible_off(GMnu_SPELL2);

      k = menu_id_to_number(GMnu_SPELL_LOST);
      if (k >= 0)
        spell_lost_on = get_active_menu(k)->is_turned_on;
      set_menu_visible_off(GMnu_SPELL_LOST);

      k = menu_id_to_number(GMnu_TRAP);
      if (k >= 0)
      trap_on = get_active_menu(k)->is_turned_on;
      set_menu_visible_off(GMnu_TRAP);

      k = menu_id_to_number(GMnu_TRAP2);
      if (k >= 0)
        trap_2_on = get_active_menu(k)->is_turned_on;
      set_menu_visible_off(GMnu_TRAP2);

      k = menu_id_to_number(GMnu_CREATURE);
      if (k >= 0)
        creat_on = get_active_menu(k)->is_turned_on;
      set_menu_visible_off(GMnu_CREATURE);

      k = menu_id_to_number(GMnu_EVENT);
      if (k >= 0)
        event_on = get_active_menu(k)->is_turned_on;
      set_menu_visible_off(GMnu_EVENT);

      k = menu_id_to_number(GMnu_QUERY);
      if (k >= 0)
        query_on = get_active_menu(k)->is_turned_on;
      set_menu_visible_off(GMnu_QUERY);

      k = menu_id_to_number(GMnu_CREATURE_QUERY1);
      if (k >= 0)
        creature_query1_on = get_active_menu(k)->is_turned_on;
      set_menu_visible_off(GMnu_CREATURE_QUERY1);

      k = menu_id_to_number(GMnu_CREATURE_QUERY2);
      if (k >= 0)
        creature_query2_on = get_active_menu(k)->is_turned_on;
      set_menu_visible_off(GMnu_CREATURE_QUERY2);

      k = menu_id_to_number(GMnu_CREATURE_QUERY3);
      if (k >= 0)
        creature_query3_on = get_active_menu(k)->is_turned_on;
      set_menu_visible_off(GMnu_CREATURE_QUERY3);

      k = menu_id_to_number(GMnu_CREATURE_QUERY4);
      if (k >= 0)
        creature_query4_on = get_active_menu(k)->is_turned_on;
      set_menu_visible_off(GMnu_CREATURE_QUERY4);

      k = menu_id_to_number(GMnu_TEXT_INFO);
      if (k >= 0)
        objective_on = get_active_menu(k)->is_turned_on;
      set_menu_visible_off(GMnu_TEXT_INFO);

      k = menu_id_to_number(GMnu_BATTLE);
      if (k >= 0)
        battle_on = get_active_menu(k)->is_turned_on;
      set_menu_visible_off(GMnu_BATTLE);

      k = menu_id_to_number(GMnu_DUNGEON_SPECIAL);
      if (k >= 0)
        special_on = get_active_menu(k)->is_turned_on;
      set_menu_visible_off(GMnu_DUNGEON_SPECIAL);
    }
  }
  return i;
}

TbBool toggle_first_person_menu(TbBool visible)
{
  static unsigned char creature_query_on = 0;
  if (visible)
  {
    if (creature_query_on == 1)
        set_menu_visible_on(GMnu_CREATURE_QUERY1);
    else
        if (creature_query_on == 2)
      set_menu_visible_on(GMnu_CREATURE_QUERY2);
    else
        if (creature_query_on == 3)
        set_menu_visible_on(GMnu_CREATURE_QUERY3);
    else
        if (creature_query_on == 4)
        set_menu_visible_on(GMnu_CREATURE_QUERY4);
    else
    {
      WARNMSG("No active query for first person menu; assuming query 1.");
      set_menu_visible_on(GMnu_CREATURE_QUERY1);
    }
    return true;
  } else
  {
    long menu_num;
    // CREATURE_QUERY1
    menu_num = menu_id_to_number(GMnu_CREATURE_QUERY1);
    if (menu_num >= 0)
        creature_query_on = 1;
    set_menu_visible_off(GMnu_CREATURE_QUERY1);
    // CREATURE_QUERY2
    menu_num = menu_id_to_number(GMnu_CREATURE_QUERY2);
    if (menu_num >= 0)
        creature_query_on = 2;
    set_menu_visible_off(GMnu_CREATURE_QUERY2);
    // CREATURE_QUERY3
    menu_num = menu_id_to_number(GMnu_CREATURE_QUERY3);
    if (menu_num >= 0)
        creature_query_on = 3;
    set_menu_visible_off(GMnu_CREATURE_QUERY3);
    // CREATURE_QUERY4
    menu_num = menu_id_to_number(GMnu_CREATURE_QUERY4);
    if (menu_num >= 0)
        creature_query_on = 4;
    set_menu_visible_off(GMnu_CREATURE_QUERY4);
    return true;
  }
}

void set_gui_visible(TbBool visible)
{
    SYNCDBG(6,"Starting");
    local_state.show_gui = visible;
    switch (get_local_view_type()) {
    case PVT_CreatureContrl:
    case PVT_CreaturePasngr:
        toggle_first_person_menu(visible);
        break;
    case PVT_MapScreen:
    case PVT_MapFadeIn:
    case PVT_MapFadeOut:
        local_state.show_panel = visible;
        toggle_status_menu(false);
        break;
    case PVT_DungeonTop:
    default:
        toggle_status_menu(visible);
        break;
    }
    setup_engine_window(0, 0, MyScreenWidth, MyScreenHeight);
}

void toggle_gui(void)
{
    TbBool visible = !local_state.show_gui;
    set_gui_visible(visible);
}

void reinit_all_menus(void)
{
    TbBool visible = local_state.show_gui;
    // The main panel doesn't exist in possession, so its width can't be read back from the menu.
    status_panel_width = (main_menu.width * menu_units_per_px(&main_menu) + 8) / 16;
    init_gui();
    reset_gui_based_on_player_mode();
    set_gui_visible(visible);
}

const char * mdlf_for_cd(const char * input)
{
    if (input[0] != '*') {
        snprintf(path_string, sizeof(path_string), "%s/%s", install_info.inst_path, input); // todo check out
        return path_string;
    }
    return input;
}

void frontend_load_data_from_cd(void)
{
    LbDataLoadSetModifyFilenameFunction(mdlf_for_cd);
}

void frontend_load_data_reset(void)
{
  LbDataLoadSetModifyFilenameFunction(defaultModifyDataLoadFilename);
}

void initialise_tab_tags(MenuID menu_id)
{
    info_tag =  (menu_id == GMnu_QUERY) || (menu_id == GMnu_CREATURE_QUERY1) ||
        (menu_id == GMnu_CREATURE_QUERY2) || (menu_id == GMnu_CREATURE_QUERY3) || (menu_id == GMnu_CREATURE_QUERY4);
    if (menu_id == GMnu_ROOM)
    {
        room_tag = 1;
    }
    else if (menu_id == GMnu_ROOM2)
    {
        room_tag = 2;
    }
    else
    {
        room_tag = 0;
    }
    if (menu_id == GMnu_SPELL)
    {
        spell_tag = 1;
    }
    else if (menu_id == GMnu_SPELL2)
    {
        spell_tag = 2;
    }
    else
    {
        spell_tag = 0;
    }
    if (menu_id == GMnu_TRAP)
    {
        trap_tag = 1;
    }
    else if (menu_id == GMnu_TRAP2)
    {
        trap_tag = 2;
    }
    else
    {
        trap_tag = 0;
    }
    creature_tag = (menu_id == GMnu_CREATURE);
}

void initialise_tab_tags_and_menu(MenuID menu_id)
{
    MenuNumber menu_num;
    initialise_tab_tags(menu_id);
    menu_num = menu_id_to_number(menu_id);
    if (menu_num >= 0) {
        setup_radio_buttons(get_active_menu(menu_num));
    }
}

void init_gui(void)
{
  memset(breed_activities, 0, CREATURE_TYPES_MAX *sizeof(uint16_t));
  memset(menu_stack, 0, ACTIVE_MENUS_COUNT*sizeof(unsigned char));
  memset(active_menus, 0, ACTIVE_MENUS_COUNT*sizeof(struct GuiMenu));
  memset(active_buttons, 0, ACTIVE_BUTTONS_COUNT*sizeof(struct GuiButton));
  breed_activities[0] = get_players_special_digger_model(my_player_number);
  no_of_breeds_owned = 1;
  top_of_breed_list = 0;
  old_menu_mouse_x = -999;
  old_menu_mouse_y = -999;
  drag_menu_x = -999;
  drag_menu_y = -999;
  initialise_tab_tags(GMnu_ROOM);
  new_objective = 0;
  input_button = 0;
  busy_doing_gui = 0;
  no_of_active_menus = 0;
}

void frontend_shutdown_state(FrontendMenuState pstate)
{
    char *fname;
    switch (pstate)
    {
    case FeSt_INITIAL:
        init_gui();
        fname = prepare_file_path(FGrp_LoData,"front.pal");
        if (LbFileLoadAt(fname, frontend_palette) != PALETTE_SIZE)
            ERRORLOG("Unable to load FRONTEND PALETTE");
        LbMoveGameCursorToHostCursor(); // set the initial cursor position for the main menu
        update_mouse();
        break;
    case FeSt_MAIN_MENU: // main menu state
        turn_off_menu(GMnu_FEMAIN);
        break;
    case FeSt_FELOAD_GAME:
        turn_off_menu(GMnu_FELOAD);
        break;
    case FeSt_LAND_VIEW:
        frontmap_unload();
        frontend_load_data();
        break;
    case FeSt_NET_SERVICE:
        turn_off_menu(GMnu_FENET_SERVICE);
        break;
    case FeSt_NET_SESSION: // Network play mode
        turn_off_menu(GMnu_FENET_SESSION);
        break;
    case FeSt_NET_START:
        LbStopTextInput();
        turn_off_menu(GMnu_FENET_START);
        break;
    case FeSt_STORY_POEM:
    case FeSt_STORY_BIRTHDAY:
        frontstory_unload();
        break;
    case FeSt_CREDITS:
        stop_music(true);
        break;
    case FeSt_LEVEL_STATS:
        stop_streamed_samples();
        turn_off_menu(GMnu_FESTATISTICS);
        break;
    case FeSt_HIGH_SCORES:
        turn_off_menu(GMnu_FEHIGH_SCORE_TABLE);
        break;
    case FeSt_TORTURE:
        set_pointer_graphic_none();
        fronttorture_clear_state();
        fronttorture_unload();
        frontend_load_data();
        break;
    case FeSt_NETLAND_VIEW:
        frontnetmap_unload();
        frontend_load_data();
        break;
    case FeSt_FEDEFINE_KEYS:
        turn_off_menu(GMnu_FEDEFINE_KEYS);
        save_settings();
        break;
    case FeSt_FEOPTIONS:
        turn_off_menu(GMnu_FEOPTION);
        stop_music(true);
        break;
    case FeSt_LEVEL_SELECT:
        turn_off_menu(GMnu_FELEVEL_SELECT);
        frontend_level_list_unload();
        break;
    case FeSt_MAPPACK_SELECT:
        turn_off_menu(GMnu_MAPPACK_SELECT);
        break;
    case FeSt_CAMPAIGN_SELECT:
        turn_off_menu(GMnu_FECAMPAIGN_SELECT);
        break;
    case FeSt_SKIRMISH_LOBBY:
        turn_off_menu(GMnu_SKIRMISH_LOBBY);
        break;
    case FeSt_START_KPRLEVEL:
    case FeSt_START_MPLEVEL:
    case FeSt_QUIT_GAME:
    case FeSt_LOAD_GAME:
    case FeSt_INTRO:
    case FeSt_DRAG:
    case FeSt_CAMPAIGN_INTRO:
    case FeSt_DEMO: //demo state (intro/credits)
    case FeSt_OUTRO:
    case FeSt_PACKET_DEMO:
        break;
#if (BFDEBUG_LEVEL > 0)
    case FeSt_FONT_TEST:
        free_testfont_fonts();
        break;
#endif
    default:
        ERRORLOG("Unhandled FRONTEND state %d shutdown",(int)pstate);
        break;
    }
}

/**
 * Initializes given front-end state.
 * Loads required assets and initializes variables for each state.
 * Does not do network connection initialization for MP states.
 *
 * @param nstate The new state to be initialized.
 * @return The state which was really initialized.
 */
FrontendMenuState frontend_setup_state(FrontendMenuState nstate)
{
    SYNCDBG(9,"Starting for state %d",(int)nstate);
    switch ( nstate )
    {
      case FeSt_INITIAL:
          set_pointer_graphic_none();
          break;
      case FeSt_MAIN_MENU:
          stop_music(true);
          continue_game_option_available = SaveManager_ContinueAvailable();
          if (!is_campaign_loaded()) {
              change_campaign(CampgnT_Default,"");
          }
          turn_on_menu(GMnu_FEMAIN);
          last_mouse_x = GetMouseX();
          last_mouse_y = GetMouseY();
          time_last_played_demo = LbTimerClock();
          fe_high_score_table_from_main_menu = true;
          frontend_alliances = 0;
          if (frontnet_service_selected(FrontendNetSvc_Skirmish)) {
              net_service_index_selected = FrontendNetSvc_None;
          }
          clear_flag(local_system_flags, GSF_NetworkActive);
          skip_high_score_screen = 0;
          set_pointer_graphic_menu();
          break;
      case FeSt_FELOAD_GAME:
          turn_on_menu(GMnu_FELOAD);
          set_pointer_graphic_menu();
          break;
      case FeSt_LAND_VIEW:
          set_pointer_graphic_none();
          if ( !frontmap_load() ) {
              // Fallback in case of error
                ERRORLOG("Failed to load campaign landview, going back to main menu");
                frontend_set_state(FeSt_MAIN_MENU);
                nstate = FeSt_MAIN_MENU;
          }
          break;
      case FeSt_NET_SERVICE:
          turn_on_menu(GMnu_FENET_SERVICE);
          frontnet_service_setup();
          set_pointer_graphic_menu();
          break;
      case FeSt_NET_SESSION:
          turn_on_menu(GMnu_FENET_SESSION);
          frontnet_session_setup();
          clear_flag(local_system_flags, GSF_NetworkActive);
          set_pointer_graphic_menu();
          break;
      case FeSt_NET_START:
          frontnet_start_setup();
          LbNetwork_EnableNewPlayers(1);
          turn_on_menu(GMnu_FENET_START);
          LbStartTextInput();
          set_flag(local_system_flags, GSF_NetworkActive);
          set_pointer_graphic_menu();
          break;
      case FeSt_START_KPRLEVEL:
      case FeSt_QUIT_GAME:
      case FeSt_LOAD_GAME:
      case FeSt_INTRO:
      case FeSt_DRAG:
      case FeSt_CAMPAIGN_INTRO:
      case FeSt_DEMO:
      case FeSt_OUTRO:
      case FeSt_PACKET_DEMO:
          fade_palette_in = 0;
          break;
      case FeSt_START_MPLEVEL:
          frontend_close_error_box(NULL);
          fade_palette_in = 0;
          break;
      case FeSt_STORY_POEM:
      case FeSt_STORY_BIRTHDAY:
          set_pointer_graphic_none();
          frontstory_load();
          break;
      case FeSt_CREDITS:
          set_pointer_graphic_none();
          credits_offset = lbDisplay.PhysicalScreenHeight;
          credits_end = 0;
          LbTextSetWindow(0, 0, RendererPhysicalWidth(), lbDisplay.PhysicalScreenHeight);
          RendererSetDrawFlags(Lb_TEXT_HALIGN_CENTER);
          play_music_track(7);
          break;
      case FeSt_LEVEL_STATS:
          if (network_is_active()) {
              LbNetwork_Stop();
          }
          turn_on_menu(GMnu_FESTATISTICS);
          frontstats_set_timer();
          set_pointer_graphic_menu();
          break;
      case FeSt_HIGH_SCORES:
          turn_on_menu(GMnu_FEHIGH_SCORE_TABLE);
          frontstats_save_high_score();
          set_pointer_graphic_menu();
          break;
      case FeSt_TORTURE:
          set_pointer_graphic_none();
          fronttorture_load();
          break;
      case FeSt_NETLAND_VIEW:
          frontend_close_error_box(NULL);
          set_pointer_graphic_none();
          if(!frontnetmap_load())
          {
                ERRORLOG("Failed to load netmap, going back to main menu");
                frontend_set_state(FeSt_MAIN_MENU);
                nstate = FeSt_MAIN_MENU;
          }
          break;
      case FeSt_FEDEFINE_KEYS:
          defining_a_key = 0;
          define_key_scroll_offset = 0;
          turn_on_menu(GMnu_FEDEFINE_KEYS);
          break;
      case FeSt_FEOPTIONS:
          play_music_track(3);
          turn_on_menu(GMnu_FEOPTION);
          set_pointer_graphic_menu();
          break;
    case FeSt_LEVEL_SELECT:
        turn_on_menu(GMnu_FELEVEL_SELECT);
        frontend_level_list_load();
        set_pointer_graphic_menu();
        break;
    case FeSt_MAPPACK_SELECT:
        turn_on_menu(GMnu_MAPPACK_SELECT);
        frontend_mappack_list_load();
        set_pointer_graphic_menu();
        break;
    case FeSt_CAMPAIGN_SELECT:
        frontend_campaign_list_load();
        turn_on_menu(GMnu_FECAMPAIGN_SELECT);
        set_pointer_graphic_menu();
        break;
    case FeSt_SKIRMISH_LOBBY:
        turn_on_menu(GMnu_SKIRMISH_LOBBY);
        net_lobby_apply_settings();
        set_pointer_graphic_menu();
        break;
  #if (BFDEBUG_LEVEL > 0)
    case FeSt_FONT_TEST:
        fade_palette_in = 0;
        load_testfont_fonts();
        set_pointer_graphic_menu();
        break;
  #endif
      default:
        ERRORLOG("Unhandled FRONTEND new state");
        break;
    }
    return nstate;
}

static const char * menu_state_str(FrontendMenuState state)
{
    switch (state) {
        case FeSt_INITIAL: return "FeSt_INITIAL";
        case FeSt_MAIN_MENU: return "FeSt_MAIN_MENU";
        case FeSt_FELOAD_GAME: return "FeSt_FELOAD_GAME";
        case FeSt_LAND_VIEW: return "FeSt_LAND_VIEW";
        case FeSt_NET_SERVICE: return "FeSt_NET_SERVICE";
        case FeSt_NET_SESSION: return "FeSt_NET_SESSION";
        case FeSt_NET_START: return "FeSt_NET_START";
        case FeSt_START_KPRLEVEL: return "FeSt_START_KPRLEVEL";
        case FeSt_START_MPLEVEL: return "FeSt_START_MPLEVEL";
        case FeSt_QUIT_GAME: return "FeSt_QUIT_GAME";
        case FeSt_LOAD_GAME: return "FeSt_LOAD_GAME";
        case FeSt_INTRO: return "FeSt_INTRO";
        case FeSt_STORY_POEM: return "FeSt_STORY_POEM";
        case FeSt_CREDITS: return "FeSt_CREDITS";
        case FeSt_DEMO: return "FeSt_DEMO";
        case FeSt_UNUSED1: return "FeSt_UNUSED1";
        case FeSt_UNUSED2: return "FeSt_UNUSED2";
        case FeSt_LEVEL_STATS: return "FeSt_LEVEL_STATS";
        case FeSt_HIGH_SCORES: return "FeSt_HIGH_SCORES";
        case FeSt_TORTURE: return "FeSt_TORTURE";
        case FeSt_UNUSED_STATE1: return "FeSt_UNUSED_STATE1";
        case FeSt_OUTRO: return "FeSt_OUTRO";
        case FeSt_UNUSED_STATE2: return "FeSt_UNUSED_STATE2";
        case FeSt_UNUSED_STATE3: return "FeSt_UNUSED_STATE3";
        case FeSt_NETLAND_VIEW: return "FeSt_NETLAND_VIEW";
        case FeSt_PACKET_DEMO: return "FeSt_PACKET_DEMO";
        case FeSt_FEDEFINE_KEYS: return "FeSt_FEDEFINE_KEYS";
        case FeSt_FEOPTIONS: return "FeSt_FEOPTIONS";
        case FeSt_UNUSED_STATE4: return "FeSt_UNUSED_STATE4";
        case FeSt_STORY_BIRTHDAY: return "FeSt_STORY_BIRTHDAY";
        case FeSt_LEVEL_SELECT: return "FeSt_LEVEL_SELECT";
        case FeSt_CAMPAIGN_SELECT: return "FeSt_CAMPAIGN_SELECT";
        case FeSt_DRAG: return "FeSt_DRAG";
        case FeSt_CAMPAIGN_INTRO: return "FeSt_CAMPAIGN_INTRO";
        case FeSt_MAPPACK_SELECT: return "FeSt_MAPPACK_SELECT";
        case FeSt_SKIRMISH_LOBBY: return "FeSt_SKIRMISH_LOBBY";
        case FeSt_FONT_TEST: return "FeSt_FONT_TEST";
    }
    return "unknown";
}

FrontendMenuState frontend_set_state(FrontendMenuState nstate)
{
    SYNCDBG(8,"State %d will be switched to %d",(int)frontend_menu_state,(int)nstate);
    frontend_shutdown_state(frontend_menu_state);
    if ( frontend_menu_state )
      fade_out();
    fade_palette_in = 1;
    SYNCMSG("Frontend state change from %d (%s) into %d (%s)",
        frontend_menu_state, menu_state_str(frontend_menu_state),
        nstate, menu_state_str(nstate));
    frontend_menu_state = frontend_setup_state(nstate);
    if (frontend_menu_state == FeSt_NETLAND_VIEW) {
        net_lobby_set_phase(NetPhase_InLandview);
    } else if (frontend_menu_state == FeSt_NET_START) {
        net_lobby_set_phase(NetPhase_Lobby);
    } else if (frontend_menu_state == FeSt_START_MPLEVEL) {
        net_lobby_set_phase(NetPhase_Loading);
    }
    try_restore_frontend_error_box();
    return frontend_menu_state;
}

TbBool frontmainmnu_input(void)
{
    int mouse_x;
    int mouse_y;
    // check if mouse position has changed
    mouse_x = GetMouseX();
    mouse_y = GetMouseY();
    if ((mouse_x != last_mouse_x) || (mouse_y != last_mouse_y))
    {
        last_mouse_x = mouse_x;
        last_mouse_y = mouse_y;
        time_last_played_demo = LbTimerClock();
    }
    // Handle key inputs
    if (lbKeyOn[KC_G] && lbKeyOn[KC_LSHIFT])
    {
        lbKeyOn[KC_G] = 0;
        frontend_set_state(FeSt_CREDITS);
        return true;
    }
    if (lbKeyOn[KC_T] && lbKeyOn[KC_LSHIFT])
    {
        if (start_params.easter_egg == true)
        {
            lbKeyOn[KC_T] = 0;
            set_player_as_won_level(get_my_player());
            frontend_set_state(FeSt_TORTURE);
            return true;
        }
    }
#if (BFDEBUG_LEVEL > 0)
    if (lbKeyOn[KC_F] && lbKeyOn[KC_LSHIFT])
    {
        if (start_params.easter_egg == true)
        {
            lbKeyOn[KC_F] = 0;
            frontend_set_state(FeSt_FONT_TEST);
            return true;
        }
    }
#endif
    return false;
}

TbBool front_continue_pressed(TbBool force)
{
    TbBool got_input;
    got_input = force;
    if (lbKeyOn[KC_SPACE])
    {
        lbKeyOn[KC_SPACE] = 0;
        got_input = true;
    }
    if (lbKeyOn[KC_RETURN])
    {
        lbKeyOn[KC_RETURN] = 0;
        got_input = true;
    }
    if (left_button_clicked)
    {
        left_button_clicked = 0;
        got_input = true;
    }
    return got_input;
}

TbBool frontscreen_end_input(TbBool force)
{
    TbBool do_change;
    do_change = force;
    if (lbKeyOn[KC_ESCAPE])
    {
        lbKeyOn[KC_ESCAPE] = 0;
        do_change = true;
    }
    if (right_button_clicked)
    {
        right_button_clicked = 0;
        do_change = true;
    }
    if (do_change)
    {
        FrontendMenuState nstate;
        nstate = get_menu_state_when_back_from_substate(frontend_menu_state);
        if (nstate != frontend_menu_state) {
            frontend_set_state(nstate);
        } else {
            do_change = false;
        }
    }
    return do_change;
}

short get_frontend_global_inputs(void)
{
    if (is_game_key_pressed(Gkey_ExitGame, true ,false))
    {
        exit_keeper = true;
    } else {
        return false;
    }
    return true;
}

void frontend_input(void)
{
    SYNCDBG(7,"Starting");
    if (menu_is_active(GMnu_FEERROR_BOX)) {
        time_last_played_demo = LbTimerClock();
        get_gui_inputs(0);
        if (is_key_pressed(KC_ESCAPE, KMod_DONTCARE)) {
            clear_key_pressed(KC_ESCAPE);
            frontend_close_error_box(NULL);
        }
        get_frontend_global_inputs();
        get_screen_capture_inputs();
        return;
    }
    TbBool input_consumed;
    input_consumed = false;
    switch (frontend_menu_state)
    {
    case FeSt_MAIN_MENU:
        get_gui_inputs(0);
        input_consumed = frontscreen_end_input(false);
        if (input_consumed) {
            break;
        }
        input_consumed = frontmainmnu_input();
        break;
    case FeSt_LAND_VIEW:
        frontmap_input();
        break;
    case FeSt_NET_SESSION:
        get_gui_inputs(0);
        break;
    case FeSt_NET_START:
        get_gui_inputs(0);
        frontnet_start_input();
        break;
    case FeSt_STORY_POEM:
    case FeSt_STORY_BIRTHDAY:
        input_consumed = frontscreen_end_input(front_continue_pressed(false));
        if (input_consumed) {
            break;
        }
        input_consumed = frontstory_input();
        break;
    case FeSt_CREDITS:
        input_consumed = frontscreen_end_input(front_continue_pressed(credits_end));
        if (input_consumed) {
            break;
        }
        frontcredits_input();
        break;
    case FeSt_HIGH_SCORES:
        get_gui_inputs(0);
        if (high_score_entry_input_active < 0) {
            input_consumed = frontscreen_end_input(false);
        }
        if (input_consumed) {
            break;
        }
        input_consumed = frontend_high_score_table_input();
        break;
    case FeSt_TORTURE:
        fronttorture_input();
        break;
    case FeSt_NETLAND_VIEW:
        frontnetmap_input();
        break;
    case FeSt_FEDEFINE_KEYS:
        if (!defining_a_key) {
            get_gui_inputs(0);
            input_consumed = frontscreen_end_input(false);
        } else {
            define_key_input();
            input_consumed = true;
        }
        break;
#if (BFDEBUG_LEVEL > 0)
    case FeSt_FONT_TEST:
        get_gui_inputs(0);
        input_consumed = frontscreen_end_input(false);
        if (input_consumed) {
            break;
        }
        //fronttestfont_input();
        break;
#endif
    default:
        get_gui_inputs(0);
        input_consumed = frontscreen_end_input(false);
        break;
    } // end switch
    get_frontend_global_inputs();
    if (!input_consumed) {
        get_screen_capture_inputs();
    }
    SYNCDBG(19,"Finished");
}

void draw_defining_a_key_box(void)
{
    draw_text_box(get_string(GUIStr_PressAKey));
}

char update_menu_fade_level(struct GuiMenu *gmnu)
{
    switch (gmnu->visual_state)
    {
    case 1: // Fade in
        if (gmnu->fade_time-1.0 <= 0.0)
        {
            gmnu->fade_time = gmnu->menu_init->fade_time;
            gmnu->visual_state = 2;
            return 0;
        }
        if (local_state.fast_forward == 0)
        {
            gmnu->fade_time -= local_state.delta_time;
        } else {
            gmnu->fade_time -= 1.0;
        }
        return 0;
    case 3: // Fade out
        if (gmnu->fade_time-1.0 <= 0.0)
        {
            gmnu->fade_time = 0.0;
            return -1; // Kill menu
        }
        if (local_state.fast_forward == 0)
        {
            gmnu->fade_time -= local_state.delta_time;
        } else {
            gmnu->fade_time -= 1.0;
        }
        return 0;
    default:
        break;
    }
    return 0;
}

void toggle_gui_overlay_map(void)
{
    local_state.show_gui = !local_state.show_gui;
}

void draw_menu_buttons(struct GuiMenu *gmnu)
{
    int i;
    struct GuiButton *gbtn;
    Gf_Btn_Callback callback;
    SYNCDBG(18,"Starting phase one");
    for (i=0; i<ACTIVE_BUTTONS_COUNT; i++)
    {
        gbtn = &active_buttons[i];
        callback = gbtn->draw_call;
        if ((callback != NULL) && (gbtn->flags & LbBtnF_Visible) && (gbtn->flags & LbBtnF_Active) && (gbtn->gmenu_idx == gmnu->number))
        {
          if ( ((gbtn->button_state_left_pressed == 0) && (gbtn->button_state_right_pressed == 0)) || (gbtn->gbtype == LbBtnT_HorizSlider) || (callback == gui_area_null) )
            callback(gbtn);
        }
    }
    SYNCDBG(18,"Starting phase two");
    for (i=0; i<ACTIVE_BUTTONS_COUNT; i++)
    {
        gbtn = &active_buttons[i];
        callback = gbtn->draw_call;
        if ((callback != NULL) && (gbtn->flags & LbBtnF_Visible) && (gbtn->flags & LbBtnF_Active) && (gbtn->gmenu_idx == gmnu->number))
        {
          if (((gbtn->button_state_left_pressed) || (gbtn->button_state_right_pressed)) && (gbtn->gbtype != LbBtnT_HorizSlider) && (callback != gui_area_null))
            callback(gbtn);
        }
    }
    SYNCDBG(19,"Finished");
}

void update_fade_active_menus(void)
{
    SYNCDBG(8,"Starting");
    struct GuiMenu *gmnu;
    int k;
    for (k=0; k < ACTIVE_MENUS_COUNT; k++)
    {
        gmnu = &active_menus[k];
        if (update_menu_fade_level(gmnu) == -1)
        {
            kill_menu(gmnu);
            remove_from_menu_stack(gmnu->ident);
        }
    }
    SYNCDBG(19,"Finished");
}

void draw_active_menus_buttons(void)
{
    struct GuiMenu *gmnu;
    int k;
    long menu_num;
    Gf_Mnu_Callback callback;
    SYNCDBG(8,"Starting with %d active menus",no_of_active_menus);
    for (k=0; k < no_of_active_menus; k++)
    {
        menu_num = menu_id_to_number(menu_stack[k]);
        if (menu_num < 0) continue;
        gmnu = &active_menus[menu_num];
        //SYNCMSG("DRAW menu %d, fields %d, %d",menu_num,gmnu->visual_state,gmnu->is_turned_on);
        if ((gmnu->visual_state != 0) && (gmnu->is_turned_on))
        {
            if ((gmnu->visual_state != 2) && (gmnu->fade_time > 0))
            {
              if (gmnu->menu_init != NULL)
                if (gmnu->menu_init->fade_time)
                  RendererAddDrawFlags(Lb_SPRITE_TRANSPAR4);
            }
            callback = gmnu->draw_cb;
            if (callback != NULL)
              callback(gmnu);
            if (gmnu->visual_state == 2)
              draw_menu_buttons(gmnu);
            RendererClearDrawFlags(Lb_SPRITE_TRANSPAR4);
        }
    }
    SYNCDBG(9,"Finished");
}

void spangle_button(struct GuiButton *gbtn)
{
    const struct TbSprite *spr;
    spr = get_button_sprite(GBS_guisymbols_new_function_1);
    int bs_units_per_px;
    bs_units_per_px = 50 * units_per_pixel / spr->SHeight;
    long x;
    long y;
    unsigned long i;
    x = gbtn->pos_x + (gbtn->width >> 1)  - ((spr->SWidth*bs_units_per_px/16) / 2);
    y = gbtn->pos_y + (gbtn->height >> 1) - ((spr->SHeight*bs_units_per_px/16) / 2);
    i = GBS_guisymbols_new_function_1+((get_gameturn() >> 1) & 7);
    spr = get_button_sprite(i);
    LbSpriteDrawResized(x, y, bs_units_per_px, spr);
}

void draw_menu_spangle(struct GuiMenu *gmnu)
{
    if (gmnu->is_turned_on == 0)
      return;
    for (int i = 0; i < ACTIVE_BUTTONS_COUNT; i++)
    {
        struct GuiButton *gbtn = &active_buttons[i];
        if ((gbtn->draw_call == NULL) || ((gbtn->flags & LbBtnF_Visible) == 0) || ((gbtn->flags & LbBtnF_Active) == 0) || (game.flash_button_index == 0))
          continue;
        if ((gbtn->id_num > BID_DEFAULT) && (gbtn->id_num == button_designation_to_tab_designation(game.flash_button_index)))
        {
            // Button is a tab header; spangle if the tab is not active
            MenuNumber idx = gbtn->btype_value & LbBFeF_IntValueMask;
            if (idx == GMnu_SPELL)
            {
                if ( (game.flash_button_index >= BID_POWER_TD17) && (game.flash_button_index <= BID_POWER_TD32) )
                {
                    idx = GMnu_SPELL2;
                }
            }
            else if (idx == GMnu_ROOM)
            {
                if ( (game.flash_button_index >= BID_ROOM_TD17) && (game.flash_button_index <= BID_ROOM_TD32) )
                {
                    idx = GMnu_ROOM2;
                }
            }
            else if (idx == GMnu_TRAP)
            {
                if ( (game.flash_button_index >= BID_MNFCT_TD17) && (game.flash_button_index <= BID_MNFCT_TD32) )
                {
                    idx = GMnu_TRAP2;
                }
            }
            if (!menu_is_active(idx))
            {
                spangle_button(gbtn);
            }
        } else
        if ((gbtn->id_num > BID_DEFAULT) && (gbtn->id_num == game.flash_button_index))
        {
            spangle_button(gbtn);
        }
    }
}

void draw_active_menus_highlights(void)
{
    struct GuiMenu *gmnu;
    int k;
    SYNCDBG(8,"Starting");
    for (k=0; k<ACTIVE_MENUS_COUNT; k++)
    {
        gmnu = &active_menus[k];
        if ((gmnu->visual_state != 0) && (gmnu->ident == GMnu_MAIN))
          draw_menu_spangle(gmnu);
    }
}

void draw_gui(void)
{
    SYNCDBG(6,"Starting");
    unsigned int flg_mem;
    LbTextSetFont(winfont);
    flg_mem = RendererGetDrawFlags();
    LbTextSetWindow(0, 0, MyScreenWidth, MyScreenHeight);
    update_fade_active_menus();
    draw_active_menus_buttons();
    if (game.flash_button_index != 0)
    {
        draw_active_menus_highlights();
        if (game.flash_button_time > 0)
        {
            game.flash_button_time -= local_state.delta_time;
            if (game.flash_button_time <= 0) {
                game.flash_button_index = 0;
            }
        }
    }
    RendererSetDrawFlags(flg_mem);
    SYNCDBG(8,"Finished");
}

void draw_debug_messages() {
    LbTextSetFont(frontend_font[0]);
    LbTextSetWindow(0, 0, 640, 200);
    RendererSetDrawFlags(0);
    const int x = 8;
    int y = 8;
    for (auto message = debug_messages_head; message != nullptr; ) {
        LbTextDraw(x, y, message->text);
        y += 32;
        const auto next = message->next;
        free(message);
        message = next;
    }
    debug_messages_head = nullptr;
    debug_messages_tail = &debug_messages_head;
}

/**
 * Frontend drawing function.
 * @return Gives 0 if a movie has started, 1 if normal draw occured, 2 on error.
 */
short frontend_draw(void)
{
    lbMousePointerHidden = false;
    poll_inputs();
    short result;
    switch (frontend_menu_state)
    {
    case FeSt_INTRO:
        intro();
        return 0;
    case FeSt_DEMO:
        demo();
        return 0;
    case FeSt_CAMPAIGN_INTRO:
        campaign_intro();
        return 0;
    case FeSt_DRAG:
        drag_video();
        return 0;
    case FeSt_OUTRO:
        campaign_outro();
        return 0;
    }

    if (!RendererBeginFrame())
        return 2;

    result = 1;
    switch ( frontend_menu_state )
    {
    case FeSt_MAIN_MENU:
    case FeSt_FELOAD_GAME:
    case FeSt_NET_SERVICE:
    case FeSt_NET_SESSION:
    case FeSt_NET_START:
    case FeSt_LEVEL_STATS:
    case FeSt_HIGH_SCORES:
    case FeSt_UNUSED_STATE1:
    case FeSt_FEOPTIONS:
    case FeSt_LEVEL_SELECT:
    case FeSt_MAPPACK_SELECT:
    case FeSt_CAMPAIGN_SELECT:
    case FeSt_SKIRMISH_LOBBY:
        frontend_copy_background();
        draw_gui();
        break;
    case FeSt_LAND_VIEW:
        frontmap_draw();
        break;
    case FeSt_STORY_POEM:
        frontstory_draw();
        break;
    case FeSt_CREDITS:
        frontcredits_draw();
        break;
    case FeSt_TORTURE:
        fronttorture_draw();
        break;
    case FeSt_NETLAND_VIEW:
        frontnetmap_draw();
        break;
    case FeSt_FEDEFINE_KEYS:
        frontend_copy_background();
        draw_gui();
        if ( defining_a_key )
            draw_defining_a_key_box();
        break;
    case FeSt_STORY_BIRTHDAY:
        frontbirthday_draw();
        break;
#if (BFDEBUG_LEVEL > 0)
    case FeSt_FONT_TEST:
        //fronttestfont_draw();
        break;
#endif
    default:
        break;
    }
    if ((frontend_menu_state == FeSt_LAND_VIEW || frontend_menu_state == FeSt_NETLAND_VIEW) && menu_is_active(GMnu_FEERROR_BOX)) {
        draw_gui();
    }
    draw_debug_messages();
    perform_any_screen_capturing();
    RendererEndFrame();
    return result;
}

void load_game_update(void)
{
    if ((SaveManager_SavedGamesCount()>0) && (load_game_scroll_offset>=0))
    {
        if ( load_game_scroll_offset > SaveManager_SavedGamesCount()-1 )
          load_game_scroll_offset = SaveManager_SavedGamesCount()-1;
    } else
    {
        load_game_scroll_offset = 0;
    }
}

void gui_set_autopilot(struct GuiButton *gbtn)
{
  do_sound_button_click(gbtn);
  uint8_t kind = gbtn->btype_value + 1;
  if (!replay.load_enable)
  {
    settings.computer_assistant_kind = kind;
    save_settings();
  }
  set_players_packet_action(get_my_player(), PckA_SetComputerKind, kind, 0, 0, 0);
}

void set_level_objective(PlayerNumber plyr_idx, const char *msg_text)
{
    if (msg_text == NULL)
    {
        ERRORLOG("Invalid message pointer");
        return;
    }
    snprintf(game.evntbox_text_objective[plyr_idx], MESSAGE_TEXT_LEN, "%s", msg_text);
    if (is_my_player_number(plyr_idx))
    {
        new_objective = 1;
    }
}

void update_player_objectives(PlayerNumber plyr_idx)
{
    struct PlayerInfo *player;
    SYNCDBG(6,"Starting for player %d",(int)plyr_idx);
    player = get_player(plyr_idx);
    if (game.game_kind == GKind_MultiGame)
    {
      if ((!player->display_objective_turn) && (player->victory_state != VicS_Undecided))
        player->display_objective_turn = get_gameturn()+1;
    }
    if (player->display_objective_turn == get_gameturn())
    {
      switch (player->victory_state)
      {
      case VicS_WonLevel:
          set_level_objective(player->id_number,get_string(CpgStr_SuccessLandIsYours));
          display_objectives(player->id_number, 0, 0);
          break;
      case VicS_LostLevel:
          TextStringId msg_idx = CpgStr_LevelLost;
          if ((game.game_kind == GKind_MultiGame) && (player->id_number == get_net_user_player_number(SERVER_ID)) && network_human_contenders_remain()) {
              msg_idx = GUIStr_NetHostLostWaitingForPlayers;
          }
          set_level_objective(player->id_number, get_string(msg_idx));
          display_objectives(player->id_number, 0, 0);
          break;
      }
    }
}

void display_objectives(PlayerNumber plyr_idx, MapSubtlCoord x, MapSubtlCoord y)
{
    display_objectives_with_icon(plyr_idx, x, y, -1);
}

void display_objectives_with_icon(PlayerNumber plyr_idx, MapSubtlCoord x, MapSubtlCoord y, short icon_idx)
{
    MapCoord cor_x;
    MapCoord cor_y;
    cor_y = 0;
    cor_x = 0;
    if ((x > 0) || (y > 0))
    {
        cor_x = subtile_coord_center(x);
        cor_y = subtile_coord_center(y);
    }
    int evbtn_idx;
    for (evbtn_idx=0; evbtn_idx < EVENT_BUTTONS_COUNT+1; evbtn_idx++)
    {
        struct Dungeon *dungeon;
        dungeon = get_players_num_dungeon(plyr_idx);
        EventIndex evidx;
        evidx = dungeon->event_button_index[evbtn_idx];
        struct Event *event;
        event = &game.event[evidx];
        if (event->kind == EvKind_Objective)
        {
            event_create_event_or_update_old_event(cor_x, cor_y, EvKind_Objective, plyr_idx, 0);
            game.event[evidx].icon_idx = icon_idx;
            return;
        }
    }
    if ((x == 255) && (y == 255))
    {
        struct Thing *creatng = lord_of_the_land_find();
        if (thing_exists(creatng))
        {
            cor_x = creatng->mappos.x.val;
            cor_y = creatng->mappos.y.val;
        }
        event_create_event_or_update_old_event(cor_x, cor_y, EvKind_Objective, plyr_idx, creatng->index);
        struct Event *event = get_event_of_type_for_player(
            EvKind_Objective, plyr_idx);

        if (!event_is_invalid(event))
        {
            event->icon_idx = icon_idx;
        }
    } else
    {
        event_create_event_or_update_old_event(cor_x, cor_y, EvKind_Objective, plyr_idx, 0);
        struct Event *event = get_event_of_type_for_player(
            EvKind_Objective, plyr_idx);

        if (!event_is_invalid(event))
        {
            event->icon_idx = icon_idx;
        }
    }
}

void frontend_update(short *finish_menu)
{
    SYNCDBG(18,"Starting for menu state %d", (int)frontend_menu_state);
    switch ( frontend_menu_state )
    {
    case FeSt_MAIN_MENU:
        frontend_button_info[8].font_index = (continue_game_option_available?1:3);
        //this uses original timing function for compatibility with frontend_set_state()
        if ( abs(LbTimerClock()-(long)time_last_played_demo) > MNU_DEMO_IDLE_TIME )
          frontend_set_state(FeSt_DEMO);
        break;
    case FeSt_FELOAD_GAME:
        load_game_update();
        break;
    case FeSt_LAND_VIEW:
        *finish_menu = frontmap_update();
        break;
    case FeSt_CAMPAIGN_INTRO:
        break;
    case FeSt_NET_SERVICE:
        frontnet_service_update();
        break;
    case FeSt_NET_SESSION:
        frontnet_session_update();
        break;
    case FeSt_NET_START:
        frontnet_start_update();
        break;
    case FeSt_START_KPRLEVEL:
    case FeSt_START_MPLEVEL:
    case FeSt_LOAD_GAME:
    case FeSt_PACKET_DEMO:
        *finish_menu = 1;
        break;
    case FeSt_QUIT_GAME:
        *finish_menu = 1;
        exit_keeper = 1;
        break;
    case FeSt_CREDITS:
        break;
    case FeSt_LEVEL_STATS:
        frontstats_update();
        break;
    case FeSt_TORTURE:
        fronttorture_update();
        break;
    case FeSt_NETLAND_VIEW:
        *finish_menu = frontnetmap_update();
        break;
    case FeSt_FEOPTIONS:
        break;
    case FeSt_LEVEL_SELECT:
        frontend_level_select_update();
        break;
    case FeSt_CAMPAIGN_SELECT:
        frontend_campaign_select_update();
        break;
    case FeSt_MAPPACK_SELECT:
        frontend_mappack_select_update();
        break;
    case FeSt_SKIRMISH_LOBBY:
        frontnet_skirmish_update();
        break;
    case FeSt_HIGH_SCORES:
        frontend_high_scores_update();
        break;
    default:
        break;
    }
    SYNCDBG(17,"Finished");
}

/**
 * Chooses frontend menu state to which we should return when exiting specific level.
 */
FrontendMenuState get_menu_state_based_on_last_level(LevelNumber lvnum)
{
    if (is_singleplayer_level(lvnum) || is_bonus_level(lvnum) || is_extra_level(lvnum))
    {
        return FeSt_LAND_VIEW;
    } else
    if (is_multiplayer_level(lvnum))
    {
        return FeSt_NET_SERVICE;
    } else
    if (is_freeplay_level(lvnum))
    {
        return FeSt_LEVEL_SELECT;
    } else
    {
        return FeSt_MAIN_MENU;
    }
}

/**
 * Chooses frontend menu state to which we should return when exiting another frontend menu.
 * @return The frontend menu state to be used when a substate is cancelled.
 */
FrontendMenuState get_menu_state_when_back_from_substate(FrontendMenuState substate)
{
    LevelNumber lvnum;
    struct PlayerInfo *player;
    switch (substate)
    {
    case FeSt_START_KPRLEVEL:
    case FeSt_START_MPLEVEL:
        lvnum = get_loaded_level_number();
        return get_menu_state_based_on_last_level(lvnum);
    case FeSt_LOAD_GAME:
        return FeSt_START_KPRLEVEL;
    case FeSt_NET_START:
        return FeSt_NET_SESSION;
    case FeSt_SKIRMISH_LOBBY:
        return FeSt_NET_SERVICE;
    case FeSt_LEVEL_SELECT:
         return FeSt_MAPPACK_SELECT;
    case FeSt_NET_SESSION:
    case FeSt_NETLAND_VIEW:
        return FeSt_NET_SERVICE;
    case FeSt_TORTURE:
    case FeSt_CAMPAIGN_INTRO:
        return FeSt_LAND_VIEW;
    case FeSt_OUTRO:
        return FeSt_LEVEL_STATS;
    case FeSt_DRAG:
        return FeSt_TORTURE;
    case FeSt_LEVEL_STATS:
        if (network_is_active() || skip_high_score_screen) {
            return FeSt_NET_SESSION;
        }
        lvnum = get_loaded_level_number();
        if (is_multiplayer_level(lvnum))
            return get_menu_state_based_on_last_level(lvnum);
        player = get_my_player();
        if (player->victory_state == VicS_WonLevel)
            return FeSt_HIGH_SCORES;
        return get_menu_state_based_on_last_level(lvnum);
    case FeSt_HIGH_SCORES:
        if (fe_high_score_table_from_main_menu)
            return FeSt_MAIN_MENU;
        lvnum = get_loaded_level_number();
        return get_menu_state_based_on_last_level(lvnum);
    case FeSt_FEDEFINE_KEYS:
        return FeSt_FEOPTIONS;
    case FeSt_CREDITS:
        return FeSt_MAIN_MENU;
    default:
        return FeSt_MAIN_MENU;
    }
}

/**
 * Chooses initial frontend menu state.
 * Used when game is first run, or player exits from gameplay.
 */
FrontendMenuState get_startup_menu_state(void)
{
  struct PlayerInfo *player;
  struct UserState *ustate = get_user_state(get_local_user());
  LevelNumber lvnum;
  if (load_game_failed)
  {
      load_game_failed = false;
      SYNCLOG("Failed load; back to the menu it started from");
      return load_game_menu_state;
  }
  if (net_startup_return_to_lobby) {
      net_startup_return_to_lobby = false;
      SYNCLOG("Loaded files differ between players; back to the lobby");
      frontend_set_player_number(my_player_number);
      return FeSt_NET_START;
  }
  if (game_flags2 & GF2_Server)
  {
      game_flags2 &= ~GF2_Server;
      SYNCLOG("Setup server");

      if (setup_network_service(FrontendNetSvc_Online))
      {
          frontnet_service_setup();
          frontnet_session_setup();
          frontnet_session_create(NULL);
          return FeSt_NET_START;
      }
  }
  else if (game_flags2 & GF2_Connect)
  {
      game_flags2 &= ~GF2_Connect;
      SYNCLOG("Setup client");
      if (setup_network_service(FrontendNetSvc_Online))
      {
          frontnet_service_setup();
          frontnet_session_setup();
          net_number_of_sessions = 0;
          memset(net_session, 0, sizeof(net_session));
          // TODO: should disable actual network enumerating if either
          if (LbNetwork_EnumerateSessions(enum_sessions_callback, 0))
          {
              ERRORLOG("LbNetwork_EnumerateSessions() failed");
          }
          else
          {
              net_session_index_active = 0;
              frontnet_session_join(NULL);
              return frontend_menu_state;
          }
      }
  }
  else if ((game.mode_flags & MFlg_DemoMode) != 0)
  { // If starting up the game after intro
    if (is_full_moon)
    {
        SYNCLOG("Full moon state selected");
        return FeSt_STORY_POEM;
    } else
    if (get_team_birthday() != NULL)
    {
        SYNCLOG("Birthday state selected");
        return FeSt_STORY_BIRTHDAY;
    } else
    {
        SYNCLOG("Standard startup state selected");
        return FeSt_MAIN_MENU;
    }
  } else
  {
    player = get_my_player();
    lvnum = get_loaded_level_number();
    if (network_is_active())
    { // If played real network game, then resulting screen isn't changed based on victory
        SYNCLOG("Network game summary state selected");
        if ((ustate->additional_flags & UsrAF_UnlockedLordTorture) != 0)
        { // Player has won - go FeSt_TORTURE before any others
          ustate->additional_flags &= ~UsrAF_UnlockedLordTorture;
          return FeSt_TORTURE;
        } else
        if ((player->display_flags & PlaF6_PlyrHasQuit) == 0)
        {
          return FeSt_LEVEL_STATS;
        } else
        if (setup_old_network_service())
        {
          return FeSt_NET_SESSION;
        } else
        {
          return FeSt_MAIN_MENU;
        }
    } else
    if (((player->display_flags & PlaF6_PlyrHasQuit) != 0) || (player->victory_state == VicS_Undecided))
    {
        SYNCLOG("Undecided victory state selected");
        return get_menu_state_based_on_last_level(lvnum);
    } else
    if (game.mode_flags & MFlg_IsDemoMode)
    { // It wasn't a real game, just a demo - back to main menu
        SYNCLOG("Demo mode state selected");
        game.mode_flags &= ~MFlg_IsDemoMode;
        return FeSt_MAIN_MENU;
    } else
    if (player->victory_state == VicS_WonLevel)
    {
        SYNCLOG("Victory achieved state selected");
        if (is_singleplayer_level(lvnum))
        {
            if (get_continue_level_number() == SINGLEPLAYER_FINISHED)
            {
                return FeSt_OUTRO;
            } else
            if ((ustate->additional_flags & UsrAF_UnlockedLordTorture) != 0)
            {
                ustate->additional_flags &= ~UsrAF_UnlockedLordTorture;
                return FeSt_DRAG;
            } else
            {
                return FeSt_LEVEL_STATS;
            }
        } else
        if (is_bonus_level(lvnum) || is_extra_level(lvnum))
        {
            return FeSt_LAND_VIEW;
        } else
        {
            return FeSt_LEVEL_STATS;
        }
    } else
    if (player->victory_state == VicS_State3)
    {
        SYNCLOG("Victory st3 state selected");
        return FeSt_LEVEL_STATS;
    } else
    {
        SYNCLOG("Lost level state selected");
        return get_menu_state_based_on_last_level(lvnum);
    }
  }
  ERRORLOG("Unresolved menu state");
  return FeSt_MAIN_MENU;
}

void frontend_start_load_game(long slot_num)
{
    game.save_game_slot = slot_num;
    load_game_menu_state = frontend_menu_state;
    frontend_set_state(FeSt_LOAD_GAME);
}

/**
 * Queues a message to show the next time the frontend is entered, without
 * forcing which menu it lands on. Use this for a failure that ends a running
 * game (in-game load, console load): the usual victory/campaign logic still
 * decides the destination screen, e.g. the landview mid-campaign.
 */
void frontend_queue_message(TextStringId msg_idx)
{
    queue_frontend_error_box(get_string(msg_idx));
}

/**
 * Called when a load has failed, before the frontend is entered again: the
 * frontend opens on the menu the load started from, showing the message.
 * Only for a load that starts from the frontend itself, before any game is
 * running (frontend_start_load_game's FeSt_LOAD_GAME) -- an in-game failure
 * should use frontend_queue_message instead, so it doesn't hijack the normal
 * post-game menu (see get_startup_menu_state).
 */
void frontend_load_game_failed(TextStringId msg_idx)
{
    load_game_failed = true;
    // Shown by try_restore_frontend_error_box() once the frontend is up
    frontend_queue_message(msg_idx);
}

void try_restore_frontend_error_box()
{
    if (frontend_error_pending) {
        turn_on_menu(GMnu_FEERROR_BOX);
        add_to_menu_stack(GMnu_FEERROR_BOX);
    }
}

void queue_frontend_error_box(const char *text)
{
    gui_message_header[0] = '\0';
    snprintf(gui_message_text, TEXT_BUFFER_LENGTH, "%s", text);
    frontend_error_scroll_line = 0;
    frontend_error_pending = true;
}

void create_frontend_error_box(const char *text)
{
    if (game_is_busy_doing_gui_string_input()) {
        kill_button_area_input();
    }
    queue_frontend_error_box(text);
    turn_on_menu(GMnu_FEERROR_BOX);
}

void create_frontend_error_box_with_header(const char *header_format, const char *header_name, const char *text)
{
    create_frontend_error_box(text);
    snprintf(gui_message_header, sizeof(gui_message_header), "%s", header_format);
    snprintf(gui_message_header_name, sizeof(gui_message_header_name), "%s", header_name);
}

void frontend_close_error_box(struct GuiButton *gbtn)
{
    frontend_error_pending = false;
    turn_off_menu(GMnu_FEERROR_BOX);
}

static void frontend_error_text_scroll_by(int32_t delta)
{
    frontend_error_scroll_line = max(0, min(frontend_error_scroll_line + delta, frontend_error_max_scroll_line));
}

void frontend_draw_error_text_header(struct GuiButton *gbtn)
{
    if (gbtn->content.str[0] == '\0') {
        return;
    }
    frontnet_draw_section_header_with_name(gbtn, Lb_TEXT_HALIGN_CENTER, gbtn->content.str, gui_message_header_name);
    RendererSetDrawFlags(0);
}

void frontend_draw_error_text_box(struct GuiButton *gbtn)
{
    int units_per_px = lobby_menu_scale(gbtn);
    int border = FRONTEND_ERROR_BOX_BORDER * units_per_px / 16;
    int32_t window_x = gbtn->scr_pos_x + border;
    int32_t window_width = gbtn->width - 2 * border;
    int32_t window_height = FRONTEND_ERROR_TEXT_HEIGHT * units_per_px / 16;
    int font_idx = 2;
    unsigned short alignment = Lb_TEXT_HALIGN_CENTER;
    if (gui_message_header[0] != '\0') {
        font_idx = 1;
        alignment = Lb_TEXT_HALIGN_LEFT;
    }
    LbTextSetFont(frontend_font[font_idx]);
    LbTextSetWindow(window_x, 0, window_width, window_height);
    int32_t line_height = max(1, LbTextLineHeight() * units_per_px / 16);
    int32_t text_height = text_string_height(units_per_px, gbtn->content.str);
    int32_t visible_lines = window_height / line_height;
    frontend_error_max_scroll_line = max(0, text_height / line_height - visible_lines);
    frontend_error_text_scroll_by(0);
    int32_t clip_height = visible_lines * line_height;
    int32_t text_y = (clip_height - text_height) / 2;
    if (frontend_error_max_scroll_line > 0) {
        frontnet_draw_lobby_panel(gbtn);
        text_y = -frontend_error_scroll_line * line_height;
    } else {
        frontnet_draw_lobby_panel_without_scrollbar(gbtn);
    }
    LbTextSetWindow(window_x, gbtn->scr_pos_y + FRONTEND_ERROR_TEXT_TOP * units_per_px / 16 + (window_height - clip_height) / 2, window_width, clip_height);
    RendererSetDrawFlags(alignment);
    LbTextDrawResized(0, text_y, units_per_px, gbtn->content.str);
    RendererSetDrawFlags(0);
}

void frontend_maintain_error_text_box(struct GuiButton *gbtn)
{
    if (wheel_scrolled_up) {
        frontend_error_text_scroll_by(-1);
    }
    if (wheel_scrolled_down) {
        frontend_error_text_scroll_by(1);
    }
}

void frontend_error_text_scroll_up(struct GuiButton *gbtn)
{
    frontend_error_text_scroll_by(-1);
}

void frontend_error_text_scroll_down(struct GuiButton *gbtn)
{
    frontend_error_text_scroll_by(1);
}

void frontend_error_text_scroll_drag(struct GuiButton *gbtn)
{
    frontend_error_scroll_line = frontend_scroll_tab_to_offset(gbtn, GetMouseY(), 0, frontend_error_max_scroll_line + 1);
}

void frontend_maintain_error_text_scroll(struct GuiButton *gbtn)
{
    TbBool enabled = (frontend_error_max_scroll_line > 0);
    int arrow = gbtn->btype_value & LbBFeF_IntValueMask;
    if (arrow == ERROR_BOX_ARROW_UP) {
        enabled = enabled && (frontend_error_scroll_line > 0);
    } else if (arrow == ERROR_BOX_ARROW_DOWN) {
        enabled = enabled && (frontend_error_scroll_line < frontend_error_max_scroll_line);
    }
    if (enabled) {
        gbtn->flags |= LbBtnF_Enabled;
    } else {
        gbtn->flags &= ~LbBtnF_Enabled;
    }
}

void frontend_draw_error_text_scroll_tab(struct GuiButton *gbtn)
{
    if ((gbtn->flags & LbBtnF_Enabled) == 0) {
        return;
    }
    frontend_draw_scroll_tab(gbtn, frontend_error_scroll_line, 0, frontend_error_max_scroll_line + 1);
}

static TbClockMSec last_click_time = 0;
static int32_t last_click_x = -1;
static int32_t last_click_y = -1;

// returns true if this click is the second of a double-click (same mouse position)
TbBool frontend_register_click(void)
{
    TbClockMSec now = LbTimerClock();
    int32_t x = GetMouseX();
    int32_t y = GetMouseY();
    TbBool double_click = (last_click_x == x) && (last_click_y == y) && (now - last_click_time <= DOUBLE_CLICK_MS);
    last_click_x = x;
    last_click_y = y;
    last_click_time = double_click ? 0 : now;
    return double_click;
}

void frontend_draw_product_version(struct GuiButton *gbtn)
{
    RendererSetDrawFlags(Lb_TEXT_HALIGN_LEFT);
    LbTextSetFont(frontend_font[1]);
    int units_per_px = simple_frontend_sprite_height_units_per_px(gbtn, GFS_hugebutton_a05l, 100);
    int h = LbTextLineHeight() * units_per_px / 16;
    LbTextSetWindow(0, gbtn->scr_pos_y, gbtn->width, h);
    char text[128];
    snprintf(text, sizeof(text), "%s %s", PRODUCT_NAME, PRODUCT_VERSION);
    LbTextDrawResized(0, 0, units_per_px, text);
}

/******************************************************************************/
#ifdef __cplusplus
}
#endif
