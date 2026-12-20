/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file frontend.h
 *     Header file for frontend.cpp.
 * @par Purpose:
 *     Functions to display and maintain the game menu.
 * @par Comment:
 *     Just a header file - #defines, typedefs, function prototypes etc.
 * @author   Tomasz Lis
 * @date     10 Nov 2008 - 01 Feb 2009
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#ifndef DK_FRONTEND_H
#define DK_FRONTEND_H

#include "globals.h"
#include "bflib_guibtns.h"
#include "gui_frontmenu.h"
#include "kfx/save/SaveTypes.h"

#ifdef __cplusplus
extern "C" {
#endif

/******************************************************************************/
// Limits for GUI arrays
#define ACTIVE_BUTTONS_COUNT        100
#define DOUBLE_CLICK_MS 250
#define MENU_LIST_ITEMS_COUNT       52
#define FRONTEND_BUTTON_INFO_COUNT 118
#define NET_MESSAGES_COUNT           8
#define NET_MESSAGE_LEN             192
// Sprite limits
#define PANEL_SPRITES_COUNT 514
#define FRONTEND_FONTS_COUNT 4
// After that much milliseconds in main menu, demo is started
#define MNU_DEMO_IDLE_TIME 30000
/******************************************************************************/
#pragma pack(1)

enum DemoItem_Kind {
    DIK_PlaySmkVideo,
    DIK_LoadPacket,
    DIK_SwitchState,
    DIK_ListEnd,
};

enum FrontendMenuStates {
  FeSt_INITIAL = 0,
  FeSt_MAIN_MENU,
  FeSt_FELOAD_GAME,
  FeSt_LAND_VIEW,
  FeSt_NET_SERVICE, /**< Network service selection, wgere player can select Serial/Modem/IPX/TCP IP/1 player. */
  FeSt_NET_SESSION, /**< Network session selection screen, where list of games is displayed, with possibility to join or create own game. */
  FeSt_NET_START, /**< Network game start screen (the menu with chat), when created new session or joined existing session. */
  FeSt_START_KPRLEVEL,
  FeSt_START_MPLEVEL,
  FeSt_QUIT_GAME,
  FeSt_LOAD_GAME, // 10
  FeSt_INTRO,
  FeSt_STORY_POEM,
  FeSt_CREDITS,
  FeSt_DEMO,
  FeSt_UNUSED1,
  FeSt_UNUSED2,
  FeSt_LEVEL_STATS,
  FeSt_HIGH_SCORES,
  FeSt_TORTURE,
  FeSt_UNUSED_STATE1, // 20 - Unused state, draws GUI but not used
  FeSt_OUTRO,
  FeSt_UNUSED_STATE2, // Unused state
  FeSt_UNUSED_STATE3, // Unused state
  FeSt_NETLAND_VIEW,
  FeSt_PACKET_DEMO,
  FeSt_FEDEFINE_KEYS,
  FeSt_FEOPTIONS,
  FeSt_UNUSED_STATE4, // Unused state
  FeSt_STORY_BIRTHDAY,
  FeSt_LEVEL_SELECT, //30
  FeSt_CAMPAIGN_SELECT,
  FeSt_DRAG,
  FeSt_CAMPAIGN_INTRO,
  FeSt_MAPPACK_SELECT,
  FeSt_SKIRMISH_LOBBY,
  // Special testing states
  FeSt_FONT_TEST          = 255,
};

enum IngameButtonDesignationIDs {
    BID_INFO_TAB = BID_DEFAULT+1,
    BID_ROOM_TAB,
    BID_SPELL_TAB,
    BID_MNFCT_TAB,
    BID_CREATR_TAB,//5
    BID_ROOM_TD01,
    BID_ROOM_TD02,
    BID_ROOM_TD03,
    BID_ROOM_TD04,
    BID_ROOM_TD05,//10
    BID_ROOM_TD06,
    BID_ROOM_TD07,
    BID_ROOM_TD08,
    BID_ROOM_TD09,
    BID_ROOM_TD10,//15
    BID_ROOM_TD11,
    BID_ROOM_TD12,
    BID_ROOM_TD13,
    BID_ROOM_TD14,
    //BID_ROOM_TD15, -- no such index
    BID_ROOM_TD16,//20
    BID_POWER_TD01,
    BID_POWER_TD02,
    BID_POWER_TD03,
    BID_POWER_TD04,
    BID_POWER_TD05,//25
    BID_POWER_TD06,
    BID_POWER_TD07,
    BID_POWER_TD08,
    BID_POWER_TD09,
    BID_POWER_TD10,//30
    BID_POWER_TD11,
    BID_POWER_TD12,
    BID_POWER_TD13,
    BID_POWER_TD14,
    BID_POWER_TD15,//35
    BID_POWER_TD16,
    BID_MAP_ZOOM_FS,
    BID_MAP_ZOOM_IN,
    BID_MAP_ZOOM_OU,
    BID_MSG_EV01,//40
    BID_MSG_EV02,
    BID_MSG_EV03,
    BID_MSG_EV04,
    BID_MSG_EV05,
    BID_MSG_EV06,//45
    BID_MSG_EV07,
    BID_MSG_EV08,
    BID_MSG_EV09,
    BID_MSG_EV10,
    BID_MSG_EV11,//50
    BID_MSG_EV12,
    BID_MSG_EV13,
    BID_MNFCT_TD01,
    BID_MNFCT_TD02,
    BID_MNFCT_TD03,//55
    BID_MNFCT_TD04,
    BID_MNFCT_TD05,
    BID_MNFCT_TD06,
    BID_MNFCT_TD07,
    BID_MNFCT_TD08,//60
    BID_MNFCT_TD09,
    BID_MNFCT_TD10,
    BID_MNFCT_TD11,
    BID_MNFCT_TD12,
    BID_MNFCT_TD13,//65
    BID_MNFCT_TD14,
    BID_MNFCT_TD15,
    BID_MNFCT_TD16,
    BID_QRY_IMPRSN,
    BID_QRY_FLEE,//70
    BID_QRY_BTN3,
    BID_CRTR_NXWNDR,
    BID_CRTR_NXWRKR,
    BID_CRTR_NXFIGT,
    BID_QUERY_INFO, //75
    BID_DUNGEON_INFO,
    BID_OPTIONS,
    BID_EVENT_ZOOM,
    BID_OBJ_CLOSE,
    BID_OBJ_SCRL_UP, //80
    BID_OBJ_SCRL_DWN,
    BID_MENU_TITLE,
    BID_POWER_TD17,
    BID_POWER_TD18,
    BID_POWER_TD19, //85
    BID_POWER_TD20,
    BID_POWER_TD21,
    BID_POWER_TD22,
    BID_POWER_TD23,
    BID_POWER_TD24, //90
    BID_POWER_TD25,
    BID_POWER_TD26,
    BID_POWER_TD27,
    BID_POWER_TD28,
    BID_POWER_TD29, //95
    BID_POWER_TD30,
    BID_POWER_TD31,
    BID_POWER_TD32,
    BID_POWER_NXPG,
    BID_ROOM_TD17, //100
    BID_ROOM_TD18,
    BID_ROOM_TD19,
    BID_ROOM_TD20,
    BID_ROOM_TD21,
    BID_ROOM_TD22, //105
    BID_ROOM_TD23,
    BID_ROOM_TD24,
    BID_ROOM_TD25,
    BID_ROOM_TD26,
    BID_ROOM_TD27, //110
    BID_ROOM_TD28,
    BID_ROOM_TD29,
    BID_ROOM_TD30,
    BID_ROOM_TD31,
    BID_ROOM_TD32, //115
    BID_ROOM_NXPG,
    BID_MNFCT_TD17,
    BID_MNFCT_TD18,
    BID_MNFCT_TD19,
    BID_MNFCT_TD20, //120
    BID_MNFCT_TD21,
    BID_MNFCT_TD22,
    BID_MNFCT_TD23,
    BID_MNFCT_TD24,
    BID_MNFCT_TD25, //125
    BID_MNFCT_TD26,
    BID_MNFCT_TD27,
    BID_MNFCT_TD28,
    BID_MNFCT_TD29,
    BID_MNFCT_TD30, //130
    BID_MNFCT_TD31,
    BID_MNFCT_TD32,
    BID_MNFCT_NXPG,
    BID_QUERY_2,
    BID_ASSIST,     // 135
    BID_SOUND_VOL,
    BID_MUSIC_VOL,
    BID_MENTOR_VOL,
    BID_MOUSE_MUL,
    BID_SCROLL_UP,  // 140
    BID_SCROLL_DOWN
};

struct GuiMenu;
struct GuiButton;
struct TbLoadFiles;
struct TextScrollWindow;

struct DemoItem { //sizeof = 5
    uint8_t kind;
    union {
      FrontendMenuState state;
      const char *fname;
    };
};

struct NetMessage {
  unsigned char plyr_idx;
  uint32_t connection_id;
  char text[NET_MESSAGE_LEN];
};

/******************************************************************************/
extern char info_tag;
extern char room_tag;
extern char spell_tag;
extern char trap_tag;
extern char creature_tag;
extern char input_string[8][SAVE_TEXTNAME_LEN + 1];
extern char gui_error_text[256];
extern long net_service_scroll_offset;
extern long net_number_of_services;
extern long net_number_of_players;
extern long net_number_of_enum_players;
extern long net_level_highlighted;
extern struct NetMessage net_message[NET_MESSAGES_COUNT];
extern long net_number_of_messages;
extern long net_message_scroll_offset;
extern long net_session_index_active_id;
extern long net_session_scroll_offset;
extern long net_player_scroll_offset;
extern struct GuiButton active_buttons[ACTIVE_BUTTONS_COUNT];
extern long frontend_mouse_over_button_start_time;
extern short old_menu_mouse_x;
extern short old_menu_mouse_y;
extern unsigned char menu_ids[3];
extern unsigned char new_objective;
extern int frontend_menu_state;
extern int skip_high_score_screen;
extern int load_game_scroll_offset;
extern unsigned char video_gamma_correction;
extern MenuID vid_change_query_menu;
extern TbBool right_click_tag_mode_toggle;
extern unsigned char default_tag_mode;

// *** SPRITES ***
extern struct TbSpriteSheet *font_sprites;
extern struct TbSpriteSheet *frontend_font[FRONTEND_FONTS_COUNT];
extern struct TbSpriteSheet *button_sprites;
extern struct TbSpriteSheet *winfont;
extern unsigned long playing_bad_descriptive_speech;
extern unsigned long playing_good_descriptive_speech;
extern long scrolling_index;
extern float scrolling_offset;
extern long packet_left_button_double_clicked[6];
extern long packet_left_button_click_space_count[6];
extern int32_t frontend_alliances;
extern char busy_doing_gui;
extern long gui_last_left_button_pressed_id;
extern long gui_last_right_button_pressed_id;
extern int fe_computer_players;
extern long old_mouse_over_button;
extern long frontend_mouse_over_button;

#pragma pack()
/******************************************************************************/
// Variables - no longer imported
extern struct GuiMenu frontend_main_menu;
extern struct GuiMenu frontend_statistics_menu;
extern struct GuiMenu frontend_high_score_table_menu;
extern struct FrontEndButtonData frontend_button_info[FRONTEND_BUTTON_INFO_COUNT];
extern char gui_message_text[];

extern struct GuiMenu *menu_list[MENU_LIST_ITEMS_COUNT];

extern int status_panel_width;

#if (BFDEBUG_LEVEL > 0)
#define TESTFONTS_COUNT 12
extern struct TbSpriteSheet *testfont[TESTFONTS_COUNT];
extern unsigned char *testfont_palette[3];
#endif
/******************************************************************************/
const char * mdlf_default(const char *);
/******************************************************************************/
int frontend_font_char_width(int fnt_idx,char c);
int frontend_font_string_width(int fnt_idx, const char *str);

/** Layout of the in-game error box, in menu units. */
#define ERROR_BOX_WIDTH            300
#define ERROR_BOX_HEIGHT           244
#define ERROR_BOX_INSET_X          24
#define ERROR_BOX_INSET_Y          46
#define ERROR_BOX_INSET_WIDTH      226
#define ERROR_BOX_INSET_HEIGHT     138
#define ERROR_BOX_INSET_PADDING    6
#define ERROR_BOX_SCROLL_X         (ERROR_BOX_INSET_X + ERROR_BOX_INSET_WIDTH + 4)
#define ERROR_BOX_SCROLL_WIDTH     22
#define ERROR_BOX_ARROW_HEIGHT     24
#define ERROR_BOX_ARROW_GAP        2
#define ERROR_BOX_ARROW_DOWN_Y     (ERROR_BOX_INSET_Y + ERROR_BOX_INSET_HEIGHT - ERROR_BOX_ARROW_HEIGHT)
#define ERROR_BOX_TRACK_Y          (ERROR_BOX_INSET_Y + ERROR_BOX_ARROW_HEIGHT + ERROR_BOX_ARROW_GAP)
#define ERROR_BOX_TRACK_HEIGHT     (ERROR_BOX_INSET_HEIGHT - 2 * (ERROR_BOX_ARROW_HEIGHT + ERROR_BOX_ARROW_GAP))
/** btype_value of the scroll arrow buttons. */
#define ERROR_BOX_ARROW_UP         1
#define ERROR_BOX_ARROW_DOWN       2
/** The close button's sprite has empty space above its artwork, so it is hit lower than it is drawn. */
#define ERROR_BOX_BUTTON_Y         170
#define ERROR_BOX_BUTTON_HIT_Y     200

/** Layout of the frontend error box, in menu units. */
#define FRONTEND_ERROR_MENU_WIDTH       640
#define FRONTEND_ERROR_MENU_HEIGHT      480
#define FRONTEND_ERROR_BOX_WIDTH        476
#define FRONTEND_ERROR_BOX_LINES        9
#define FRONTEND_ERROR_BOX_LINE_HEIGHT  22
#define FRONTEND_ERROR_BOX_EDGE_HEIGHT  13
#define FRONTEND_ERROR_BOX_HEIGHT       (2 * FRONTEND_ERROR_BOX_EDGE_HEIGHT + FRONTEND_ERROR_BOX_LINES * FRONTEND_ERROR_BOX_LINE_HEIGHT)
#define FRONTEND_ERROR_BOX_X            ((FRONTEND_ERROR_MENU_WIDTH - FRONTEND_ERROR_BOX_WIDTH) / 2)
#define FRONTEND_ERROR_BOX_Y            ((FRONTEND_ERROR_MENU_HEIGHT - FRONTEND_ERROR_BOX_HEIGHT) / 2)
#define FRONTEND_ERROR_BOX_BORDER       20
#define FRONTEND_ERROR_HEADER_WIDTH     (FRONTEND_ERROR_BOX_WIDTH - LOBBY_HEADER_INSET)
#define FRONTEND_ERROR_HEADER_Y         (FRONTEND_ERROR_BOX_Y - LOBBY_HEADER_HEIGHT)
#define FRONTEND_ERROR_TEXT_TOP         10
#define FRONTEND_ERROR_TEXT_HEIGHT      156
#define FRONTEND_ERROR_OK_HEIGHT        46
#define FRONTEND_ERROR_OK_BOTTOM_GAP    8
#define FRONTEND_ERROR_OK_Y             (FRONTEND_ERROR_BOX_Y + FRONTEND_ERROR_BOX_HEIGHT - FRONTEND_ERROR_OK_BOTTOM_GAP - FRONTEND_ERROR_OK_HEIGHT)
/** The scrollbar sits just outside the box's right edge, like the other frontend list boxes. */
#define FRONTEND_ERROR_SCROLL_X         ((FRONTEND_ERROR_MENU_WIDTH + FRONTEND_ERROR_BOX_WIDTH) / 2)
#define FRONTEND_ERROR_SCROLL_WIDTH     26
#define FRONTEND_ERROR_ARROW_HEIGHT     14
#define FRONTEND_ERROR_ARROW_RAISE      1
#define FRONTEND_ERROR_ARROW_UP_Y       (FRONTEND_ERROR_BOX_Y - FRONTEND_ERROR_ARROW_RAISE)
#define FRONTEND_ERROR_ARROW_DOWN_Y     (FRONTEND_ERROR_BOX_Y + FRONTEND_ERROR_BOX_HEIGHT - FRONTEND_ERROR_BOX_EDGE_HEIGHT)
#define FRONTEND_ERROR_TAB_INSET        4
#define FRONTEND_ERROR_TAB_X            (FRONTEND_ERROR_SCROLL_X + FRONTEND_ERROR_TAB_INSET)
#define FRONTEND_ERROR_TAB_Y            (FRONTEND_ERROR_BOX_Y + FRONTEND_ERROR_BOX_EDGE_HEIGHT)
#define FRONTEND_ERROR_TAB_WIDTH        20
#define FRONTEND_ERROR_TAB_HEIGHT       (FRONTEND_ERROR_ARROW_DOWN_Y - FRONTEND_ERROR_TAB_Y)

void create_error_box(TextStringId msg_idx);
void gui_close_error_box(struct GuiButton *gbtn);
void gui_area_error_message(struct GuiButton *gbtn);
void maintain_error_message(struct GuiButton *gbtn);
void gui_error_message_scroll_up(struct GuiButton *gbtn);
void gui_error_message_scroll_down(struct GuiButton *gbtn);
void gui_error_message_scroll_drag(struct GuiButton *gbtn);
void maintain_error_message_scroll(struct GuiButton *gbtn);
void gui_area_error_scrollbar(struct GuiButton *gbtn);
void create_message_box(const char *title, const char *line1, const char *line2, const char *line3, const char *line4, const char* line5);
void gui_area_text(struct GuiButton *gbtn);
TbBool get_button_area_input(struct GuiButton *gbtn, int a2);
void finish_button_area_input(void);
const char *frontend_button_caption_text(const struct GuiButton *gbtn);
int frontend_button_caption_font(const struct GuiButton *gbtn, long mouse_over_btn_idx);
void maintain_loadsave(struct GuiButton *gbtn);
void gui_video_cluedo_maintain(struct GuiButton *gbtn);
void maintain_zoom_to_event(struct GuiButton *gbtn);
void maintain_scroll_up(struct GuiButton *gbtn);
void maintain_scroll_down(struct GuiButton *gbtn);
void frontend_continue_game_maintain(struct GuiButton *gbtn);
void frontend_main_menu_load_game_maintain(struct GuiButton *gbtn);
void frontend_main_menu_netservice_maintain(struct GuiButton *gbtn);
void frontend_main_menu_highscores_maintain(struct GuiButton *gbtn);
void maintain_loadsave(struct GuiButton *gbtn);
void gui_quit_game(struct GuiButton *gbtn);
void gui_area_slider(struct GuiButton *gbtn);
void frontend_draw_icon(struct GuiButton *gbtn);
void frontend_draw_error_text_header(struct GuiButton *gbtn);
void frontend_draw_error_text_box(struct GuiButton *gbtn);
void frontend_maintain_error_text_box(struct GuiButton *gbtn);
void frontend_error_text_scroll_up(struct GuiButton *gbtn);
void frontend_error_text_scroll_down(struct GuiButton *gbtn);
void frontend_error_text_scroll_drag(struct GuiButton *gbtn);
void frontend_maintain_error_text_scroll(struct GuiButton *gbtn);
void frontend_draw_error_text_scroll_tab(struct GuiButton *gbtn);
void frontend_close_error_box(struct GuiButton *gbtn);
void frontend_queue_message(TextStringId msg_idx);
short is_toggleable_menu(short mnu_idx);

void activate_room_build_mode(RoomKind rkind, TextStringId tooltip_id);
void choose_spell(PowerKind pwkind, TextStringId tooltip_id);
TbBool is_special_power(PowerKind pwkind);
void choose_special_spell(PowerKind pwkind, TextStringId tooltip_id);
void choose_workshop_item(int manufctr_idx, TextStringId tooltip_id);

int frontend_load_data(void);
void frontend_draw_scroll_tab(struct GuiButton *gbtn, long scroll_offset, long first_elem, long last_elem);
long frontend_scroll_tab_to_offset(struct GuiButton *gbtn, long scr_pos, long first_elem, long last_elem);
void frontend_init_options_menu(struct GuiMenu *gmnu);
void frontend_draw_text(struct GuiButton *gbtn);
void frontend_change_state(struct GuiButton *gbtn);
void frontend_draw_enter_text(struct GuiButton *gbtn);
void frontend_draw_small_menu_button(struct GuiButton *gbtn);
void frontend_toggle_computer_players(struct GuiButton *gbtn);
void set_packet_start(struct GuiButton *gbtn);
void gui_area_scroll_window(struct GuiButton *gbtn);
void draw_scrolling_text_at(long pos_x, long pos_y, long width, long height, struct TextScrollWindow *scrollwnd, const char *text);
void gui_go_to_event(struct GuiButton *gbtn);
void maintain_zoom_to_event(struct GuiButton *gbtn);
void gui_close_objective(struct GuiButton *gbtn);
void gui_scroll_text_up(struct GuiButton *gbtn);
void gui_scroll_text_down(struct GuiButton *gbtn);
void maintain_scroll_up(struct GuiButton *gbtn);
void maintain_scroll_down(struct GuiButton *gbtn);
void gui_scroll_text_down(struct GuiButton *gbtn);
void frontend_ldcampaign_change_state(struct GuiButton *gbtn);
void frontend_netservice_change_state(struct GuiButton *gbtn);
void frontend_start_new_game(struct GuiButton *gbtn);
void frontend_draw_campaign_menu_button(struct GuiButton *gbtn);
TbBool frontend_register_click(void);
void frontend_campaign_menu_button_maintain(struct GuiButton *gbtn);
void frontend_load_mappacks(struct GuiButton *gbtn);
void frontend_load_continue_game(struct GuiButton *gbtn);
short frontend_save_continue_game(short allow_lvnum_grow);
void frontend_continue_game_maintain(struct GuiButton *gbtn);
void frontend_main_menu_load_game_maintain(struct GuiButton *gbtn);
void frontend_mappacks_maintain(struct GuiButton *gbtn);
void frontend_main_menu_netservice_maintain(struct GuiButton *gbtn);
void frontend_main_menu_highscores_maintain(struct GuiButton *gbtn);
void frontend_load_data_from_cd(void);
void frontend_load_data_reset(void);
void init_load_menu(struct GuiMenu *gmnu);
void init_save_menu(struct GuiMenu *gmnu);
void init_video_menu(struct GuiMenu *gmnu);
void init_audio_menu(struct GuiMenu *gmnu);
void frontend_init_options_menu(struct GuiMenu *gmnu);
int32_t frontend_alliance_flag(int32_t seat1, int32_t seat2);
char update_menu_fade_level(struct GuiMenu *gmnu);
void draw_menu_buttons(struct GuiMenu *gmnu);
MenuNumber create_menu(struct GuiMenu *mnu);
void do_button_release_actions(struct GuiButton *gbtn, unsigned char *, Gf_Btn_Callback callback);
void draw_gui(void);
void init_gui(void);
void reinit_all_menus(void);

void gui_set_autopilot(struct GuiButton *gbtn);

FrontendMenuState frontend_set_state(FrontendMenuState nstate);
FrontendMenuState get_startup_menu_state(void);
void frontend_start_load_game(long slot_num);
void frontend_load_game_failed(TextStringId msg_idx);
FrontendMenuState get_menu_state_when_back_from_substate(FrontendMenuState substate);
void frontend_input(void);
void frontend_update(short *finish_menu);
short frontend_draw(void);
void queue_frontend_error_box(const char *text);
void create_frontend_error_box(const char *text);
void create_frontend_error_box_with_header(const char *header_format, const char *header_name, const char *text);
void try_restore_frontend_error_box(); // Restore error box if frontend state was switched

short menu_is_active(short idx);
TbBool a_menu_window_is_active(void);
short game_is_busy_doing_gui(void);
void set_gui_visible(TbBool visible);
void toggle_gui(void);
void add_message(long plyr_idx, char *msg);
unsigned long toggle_status_menu(short visib);
TbBool toggle_first_person_menu(TbBool visible);
void toggle_gui_overlay_map(void);

void update_player_objectives(PlayerNumber plyr_idx);
void set_level_objective(PlayerNumber plyr_idx, const char *msg_text);
void display_objectives(PlayerNumber plyr_idx,MapSubtlCoord x,MapSubtlCoord y);
void display_objectives_with_icon(PlayerNumber plyr_idx,MapSubtlCoord x,MapSubtlCoord y, short icon_idx);

short toggle_main_cheat_menu(void);
TbBool close_main_cheat_menu(void);
short toggle_instance_cheat_menu(void);
TbBool close_instance_cheat_menu(void);
TbBool open_creature_cheat_menu(void);
TbBool close_creature_cheat_menu(void);
TbBool toggle_creature_cheat_menu(void);
TbBool open_secondary_cheat_menu(void);
TbBool close_secondary_cheat_menu(void);
TbBool toggle_secondary_cheat_menu(void);
void initialise_tab_tags(MenuID menu_id);
void initialise_tab_tags_and_menu(MenuID menu_id);
void turn_off_roaming_menus(void);

void frontend_set_player_number(long plr_num);
TbBool frontend_start_new_campaign(const char *cmpgn_fname);
void frontend_draw_product_version(struct GuiButton *gbtn);
/******************************************************************************/
#ifdef __cplusplus
}
#endif
#endif
