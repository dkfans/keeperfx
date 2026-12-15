/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file frontmenu_ingame_evnt.c
 *     In-game events GUI, visible during gameplay at bottom.
 * @par Purpose:
 *     Functions to show and maintain message menu appearing ingame.
 * @par Comment:
 *     None.
 * @author   KeeperFX Team
 * @date     05 Jan 2009 - 03 Jan 2011
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "kfx/renderer/RendererManager.h"
#include "frontmenu_ingame_evnt.h"
#include "globals.h"
#include "bflib_basics.h"
#include "bflib_datetm.h"
#include "bflib_guibtns.h"
#include "bflib_vidraw.h"
#include "bflib_sprfnt.h"
#include "bflib_enet.h"
#include "custom_sprites.h"
#include "player_data.h"
#include "config_players.h"
#include "player_utils.h"
#include "dungeon_data.h"
#include "creature_battle.h"
#include "creature_graphics.h"
#include "config_creature.h"
#include "magic_powers.h"
#include "gui_draw.h"
#include "gui_frontbtns.h"
#include "gui_frontmenu.h"
#include "packets.h"
#include "net_input_lag.h"
#include "net_game.h"
#include "net_spectator.h"
#include "observer.h"
#include "frontend.h"
#include "front_input.h"
#include "kjm_input.h"
#include "vidfade.h"
#include "game_legacy.h"
#include "map_events.h"
#include "local_camera.h"
#include "local_hand.h"
#include "sprites.h"
#include "timer.h"
#include "replay_rewind.h"
#include "vidmode.h"
#include "config_objects.h"
#include "config_spritecolors.h"
#include "config_terrain.h"
#include "gui_touch_buttons.h"
#include "config_trapdoor.h"
#include "creature_control.h"
#include "creature_instances.h"
#include "creature_states.h"
#include "engine_render.h"
#include "gui_msgs.h"
#include "player_instances.h"
#include "power_hand.h"
#include "thing_creature.h"

#include "keeperfx.hpp"
#include "post_inc.h"

#define HIGHLIGHTED_TEXT_FADE_LEVEL 48
#define PAUSED_MESSAGE_HOVER_PADDING_HEIGHTS 3
extern int32_t multiplayer_speed_adjustment_ns;

unsigned long TimerTurns = 0;
unsigned short battle_creature_over;
EventIndex my_visible_event_idx;
unsigned char my_event_button_state[EVENTS_COUNT];
int debug_display_network_stats = 0;

/******************************************************************************/
EventIndex get_my_event_button_index(unsigned int button_idx)
{
    if (button_idx > EVENT_BUTTONS_COUNT) {
        return 0;
    }
    EventIndex evidx = get_my_dungeon()->event_button_index[button_idx];
    if (my_event_button_state[evidx] & EvBtnS_Hidden) {
        return 0;
    }
    return evidx;
}

void gui_open_event(struct GuiButton *gbtn)
{
    SYNCDBG(5,"Starting");
    EventIndex evidx = get_my_event_button_index(gbtn->content.lval);
    if (evidx == my_visible_event_idx)
    {
        gui_close_objective(gbtn);
    } else
    if (evidx != 0)
    {
        activate_event_box(evidx);
    }
}

void gui_kill_event(struct GuiButton *gbtn)
{
    struct PlayerInfo* player = get_my_player();
    EventIndex evidx = get_my_event_button_index(gbtn->content.lval);
    turn_off_event_box_if_necessary(player->id_number, evidx);
    if (replay.load_enable || (network_is_active() && net_join_role == NetRole_Spectator)) {
        return;
    }
    if (game.event[evidx].kind != EvKind_Objective) {
        my_event_button_state[evidx] |= EvBtnS_Hidden;
        set_players_packet_action(player, PckA_EventBoxTurnOff, evidx, 0, 0, 0);
    }
}

void turn_on_event_info_panel_if_necessary(EventIndex evidx)
{
    struct Event* event = &game.event[evidx];
    if ((event->kind == EvKind_FriendlyFight) || (event->kind == EvKind_EnemyFight))
    {
        if (!menu_is_active(GMnu_BATTLE))
          turn_on_menu(GMnu_BATTLE);
    } else
    {
        if (!menu_is_active(GMnu_TEXT_INFO))
          turn_on_menu(GMnu_TEXT_INFO);
    }
}

void gui_previous_battle(struct GuiButton *gbtn)
{
    struct Dungeon* dungeon = get_my_dungeon();
    BattleIndex battle_id = dungeon->visible_battles[0];
    if (battle_id != 0)
    {
        battle_id = find_previous_battle_of_mine_excluding_current_list(dungeon->owner, battle_id);
        if (battle_id > 0)
        {
            dungeon->visible_battles[0] = battle_id;
            battle_id = find_next_battle_of_mine_excluding_current_list(dungeon->owner, battle_id);
            dungeon->visible_battles[1] = battle_id;
            battle_id = find_next_battle_of_mine_excluding_current_list(dungeon->owner, battle_id);
            dungeon->visible_battles[2] = battle_id;
        }
    }
}

void gui_next_battle(struct GuiButton *gbtn)
{
    struct Dungeon* dungeon = get_my_dungeon();
    BattleIndex battle_id = dungeon->visible_battles[2];
    if (battle_id != 0)
    {
        battle_id = find_next_battle_of_mine_excluding_current_list(dungeon->owner, battle_id);
        if (battle_id > 0)
        {
            dungeon->visible_battles[2] = battle_id;
            battle_id = find_previous_battle_of_mine_excluding_current_list(dungeon->owner, battle_id);
            dungeon->visible_battles[1] = battle_id;
            battle_id = find_previous_battle_of_mine_excluding_current_list(dungeon->owner, battle_id);
            dungeon->visible_battles[0] = battle_id;
        }
    }
}

void gui_get_creature_in_battle(struct GuiButton *gbtn)
{
    if (battle_creature_over <= 0) {
        return;
    }
    PowerKind pwkind = get_local_user_state_prediction()->chosen_power_kind;
    struct Thing* thing = thing_get(battle_creature_over);
    if (!thing_exists(thing)) {
        WARNLOG("Nonexisting thing %d in battle",(int)battle_creature_over);
        battle_creature_over = 0;
        return;
    }
    TRACE_THING(thing);
    // Touch screens have no right button here: a tap goes to the creature
    // (the right button's action) and a second quick tap on it picks it up.
    if (touch_buttons_wanted && (pwkind <= 0))
    {
        static ThingIndex last_tapped = 0;
        static TbClockMSec last_tap_time = 0;
        const TbClockMSec now = LbTimerClock();
        if ((last_tapped != battle_creature_over) || (now - last_tap_time > 400))
        {
            last_tapped = battle_creature_over;
            last_tap_time = now;
            gui_go_to_person_in_battle(gbtn);
            return;
        }
        last_tapped = 0;
    }
    // If a spell is selected, try to cast it
    if (pwkind > 0)
    {
        if (can_cast_spell(my_player_number, get_local_user(),pwkind, thing->mappos.x.stl.num, thing->mappos.y.stl.num, thing, CastChk_Default)) {
            set_packet_power_on_thing(get_local_packet(), pwkind, battle_creature_over);
        }
    } else
    {
        if (can_cast_spell(my_player_number, get_local_user(),PwrK_HAND, thing->mappos.x.stl.num, thing->mappos.y.stl.num, thing, CastChk_Default)) {
            struct Packet* pckt = get_local_packet();
            set_packet_action(pckt, PckA_UsePwrHandPick, battle_creature_over, 0, 0, 0);
        }
    }
    battle_creature_over = 0;
}

void gui_go_to_person_in_battle(struct GuiButton *gbtn)
{
    struct Thing* thing = thing_get(battle_creature_over);
    if (thing_exists(thing))
    {
        move_local_camera_to_position(thing->mappos.x.val, thing->mappos.y.val);
    }
}

static void hover_cursor_over_creature_icon_in_battle_menu(struct GuiButton *gbtn, struct Thing *thing)
{
    if (!thing_exists(thing) || !thing_revealed(thing, my_player_number)) {
        return;
    }
    battle_creature_over = thing->index;
    TbBool dragging_spell_onto_creature = (left_button_held || left_button_released) && (get_local_user_state_prediction()->chosen_power_kind > 0);
    if (dragging_spell_onto_creature) {
        gbtn->button_state_left_pressed = 1;
    }
}

void gui_setup_friend_over(struct GuiButton *gbtn)
{
    int visbtl_id = gbtn->btype_value & LbBFeF_IntValueMask;
    if (battle_creature_over == 0)
    {
        struct Dungeon* dungeon = get_my_dungeon();
        struct Thing* thing = INVALID_THING;
        if (dungeon->visible_battles[visbtl_id] != 0)
        {
            int battlr_id = (gbtn->scr_pos_x - lbDisplay.MMouseX * pixel_size) / (gbtn->width / 7) + 6;
            if (battlr_id < MESSAGE_BATTLERS_COUNT-1) {
                thing = thing_get(friendly_battler_list[MESSAGE_BATTLERS_COUNT * visbtl_id + battlr_id]);
            }
        }
        hover_cursor_over_creature_icon_in_battle_menu(gbtn, thing);
    }
}

void draw_battle_head(struct Thing *thing, long scr_x, long scr_y, int units_per_px)
{
    if (thing_is_invalid(thing)) {
        return;
    }
    short spr_idx = get_creature_model_graphics(thing->model, CGI_HandSymbol);
    const struct TbSprite* spr = get_panel_sprite(spr_idx);
    if (spr->SHeight == 0)
    {
        ERRORLOG("Trying to draw non existing icon in battle menu for %s", thing_model_name(thing));
        return;
    }
    int ps_units_per_px = (50 * units_per_px + spr->SHeight / 2) / spr->SHeight;
    int curscr_x = scr_x - (spr->SWidth * ps_units_per_px / 16) / 2;
    int curscr_y = scr_y - (spr->SHeight * ps_units_per_px / 16) / 2;
    if (local_hand_shows_flash(thing, LocalHandFlash_HealthFlower) && ((get_gameturn() % (2 * gui_blink_rate)) >= gui_blink_rate)) {
        LbSpriteDrawResizedOneColour(curscr_x, curscr_y, ps_units_per_px, spr, player_flash_colours[get_player_color_idx(thing->owner)]);
    } else {
        LbSpriteDrawResized(curscr_x, curscr_y, ps_units_per_px, spr);
    }
    curscr_x = scr_x - 8*units_per_px/16;
    curscr_y = scr_y - 8*units_per_px/16 + (spr->SHeight*ps_units_per_px/16)/2;
    LbDrawBox(curscr_x, curscr_y, 16*units_per_px/16, 6*units_per_px/16, colours[0][0][0]);
    // Show health
    struct CreatureControl* cctrl = creature_control_get_from_thing(thing);
    HitPoints health = thing->health;
    if (health < 0)
        health = 0;
    HitPoints max_health = cctrl->max_health;
    if (max_health < 1)
        max_health = 1;
    LbDrawBox(curscr_x + 2*units_per_px/16, curscr_y + 2*units_per_px/16, ((12 * health)/max_health)*units_per_px/16, 2*units_per_px/16, player_room_colours[get_player_color_idx(thing->owner)]);
    // Draw experience level
    spr = get_button_sprite(GBS_creature_flower_level_01);
    int bs_units_per_px = (17 * units_per_px + spr->SHeight / 2) / spr->SHeight;
    TbBool high_res = (MyScreenHeight >= 400);
    curscr_y = (scr_y - ((spr->SHeight*bs_units_per_px/16) >> (unsigned char)high_res));
    curscr_x = (scr_x - ((spr->SWidth*bs_units_per_px/16) >> (unsigned char)high_res));
    spr = get_button_sprite(GBS_creature_flower_level_01 + cctrl->exp_level);
    LbSpriteDrawResized(curscr_x, curscr_y, ps_units_per_px, spr);
}

void gui_area_friendly_battlers(struct GuiButton *gbtn)
{
    int visbtl_id = gbtn->btype_value & LbBFeF_IntValueMask;
    struct Dungeon* dungeon = get_players_num_dungeon(my_player_number);
    BattleIndex battle_id = dungeon->visible_battles[visbtl_id];
    struct CreatureBattle* battle = creature_battle_get(battle_id);
    if (creature_battle_invalid(battle)) {
        return;
    }
    if (battle->fighters_num <= 0) {
        return;
    }
    int units_per_px = (gbtn->width * 16 + 160 / 2) / 160;
    int wdelta = gbtn->width / 7;
    int scr_pos_x = gbtn->scr_pos_x - wdelta + gbtn->width;
    RendererAddDrawFlags(Lb_SPRITE_TRANSPAR4);
    LbDrawBox(gbtn->scr_pos_x, gbtn->scr_pos_y,
        gbtn->width, gbtn->height, colours[0][0][0]);
    RendererClearDrawFlags(Lb_SPRITE_TRANSPAR4);
    for (int battlr_id = 0; battlr_id < MESSAGE_BATTLERS_COUNT-1; battlr_id++)
    {
        int i = friendly_battler_list[MESSAGE_BATTLERS_COUNT * visbtl_id + battlr_id];
        struct Thing* thing = thing_get(i);
        if (thing_is_creature(thing))
        {
            draw_battle_head(thing, scr_pos_x + wdelta / 2, gbtn->scr_pos_y, units_per_px);
            if (thing->index == battle_creature_over)
            {
              if ((get_gameturn() % (4 * gui_blink_rate)) >= 2 * gui_blink_rate)
              {
                  TbPixel col = player_flash_colours[(get_gameturn() % (4 * neutral_flash_rate)) / neutral_flash_rate];
                  RendererAddDrawFlags((Lb_SPRITE_OUTLINE|0x0004));
                  LbDrawBox(scr_pos_x, gbtn->scr_pos_y,
                    wdelta, gbtn->height, col);
                  RendererClearDrawFlags((Lb_SPRITE_OUTLINE|0x0004));
              }
            }
            scr_pos_x -= wdelta;
        }
    }
}

void gui_setup_enemy_over(struct GuiButton *gbtn)
{
    int visbtl_id = gbtn->btype_value & LbBFeF_IntValueMask;
    if (battle_creature_over == 0)
    {
        struct Dungeon* dungeon = get_my_dungeon();
        struct Thing* thing = INVALID_THING;
        if (dungeon->visible_battles[visbtl_id] != 0)
        {
            int battlr_id = (lbDisplay.MMouseX * pixel_size - gbtn->scr_pos_x) / (gbtn->width / 7);
            if (battlr_id < MESSAGE_BATTLERS_COUNT-1) {
                thing = thing_get(enemy_battler_list[MESSAGE_BATTLERS_COUNT * visbtl_id + battlr_id]);
            }
        }
        hover_cursor_over_creature_icon_in_battle_menu(gbtn, thing);
    }
}

void gui_area_enemy_battlers(struct GuiButton *gbtn)
{
    int visbtl_id = gbtn->btype_value & LbBFeF_IntValueMask;
    struct Dungeon* dungeon = get_players_num_dungeon(my_player_number);
    BattleIndex battle_id = dungeon->visible_battles[visbtl_id];
    struct CreatureBattle* battle = creature_battle_get(battle_id);
    if (creature_battle_invalid(battle)) {
        return;
    }
    if (battle->fighters_num <= 0) {
        return;
    }
    int units_per_px = (gbtn->width * 16 + 160 / 2) / 160;
    int wdelta = gbtn->width / 7;
    int scr_pos_x = gbtn->scr_pos_x;
    RendererAddDrawFlags(Lb_SPRITE_TRANSPAR4);
    LbDrawBox(gbtn->scr_pos_x, gbtn->scr_pos_y,
        gbtn->width, gbtn->height, colours[0][0][0]);
    RendererClearDrawFlags(Lb_SPRITE_TRANSPAR4);
    for (int battlr_id = 0; battlr_id < MESSAGE_BATTLERS_COUNT-1; battlr_id++)
    {
        int i = enemy_battler_list[MESSAGE_BATTLERS_COUNT * visbtl_id + battlr_id];
        struct Thing* thing = thing_get(i);
        if (thing_is_creature(thing))
        {
            draw_battle_head(thing, scr_pos_x + wdelta / 2, gbtn->scr_pos_y, units_per_px);
            if (thing->index == battle_creature_over)
            {
              if ((get_gameturn() % (4 * gui_blink_rate)) >= 2 * gui_blink_rate)
              {
                  TbPixel col = player_flash_colours[(get_gameturn() % (4 * neutral_flash_rate)) / neutral_flash_rate];
                  RendererAddDrawFlags((Lb_SPRITE_OUTLINE|0x0004));
                  LbDrawBox(scr_pos_x, gbtn->scr_pos_y,
                    wdelta, gbtn->height, col);
                  RendererClearDrawFlags((Lb_SPRITE_OUTLINE|0x0004));
              }
            }
            scr_pos_x += wdelta;
        }
    }
}

short zoom_to_fight(PlayerNumber plyr_idx)
{
    if (active_battle_exists(plyr_idx))
    {
        struct Dungeon* dungeon = get_players_num_dungeon(my_player_number);
        struct CreatureBattle* battle = creature_battle_get(dungeon->visible_battles[0]);
        struct Thing* thing = thing_get(battle->first_creatr);
        if (thing_exists(thing)) {
            move_local_camera_to_position(thing->mappos.x.val, thing->mappos.y.val);
        }
        step_battles_forward(plyr_idx);
        return true;
    }
    return false;
}

void draw_bonus_timer(void)
{
    int nturns = game.bonus_time - get_gameturn();
    char text[32];
    if (game.timer_real)
    {
        unsigned long total_seconds = ((nturns) / turns_per_second) + 1;
        unsigned char seconds = total_seconds % 60;
        unsigned long total_minutes = total_seconds / 60;
        unsigned char minutes = total_minutes % 60;
        unsigned char hours = total_minutes / 60;
        if (nturns >= 0) {
            snprintf(text, sizeof(text), "%02d:%02d:%02d", hours, minutes, seconds);
        } else {
            snprintf(text, sizeof(text), "%s", "00:00:00");
        }
    }
    else
    {
        if (nturns < 0)
        {
            nturns = 0;
        }
        else if (nturns > 99999)
        {
            nturns = 99999;
        }
        snprintf(text, sizeof(text), "%05d", nturns / 2);
    }
    LbTextSetFont(winfont);
    long width = 10 * (LbTextCharWidth('0') * units_per_pixel / 16);
    long height = LbTextLineHeight() * units_per_pixel / 16 + (LbTextLineHeight() * units_per_pixel / 16) / 2;
    if (MyScreenHeight < 400)
    {
        height *= 2;
        width *= 2;
        if ((dbc_initialized && dbc_enabled) && (game.timer_real))
        {
            width += (width / 8);
        }
    }
    RendererSetDrawFlags(Lb_TEXT_HALIGN_CENTER);
    long scr_x = MyScreenWidth - width - 16 * units_per_pixel / 16;
    long scr_y = 16 * units_per_pixel / 16;
    if (game.armageddon_cast_turn != 0)
    {
        struct GuiMenu *gmnu = get_active_menu(menu_id_to_number(GMnu_MAIN));
        scr_x = (gmnu->width + (width >> 1) - 16 * units_per_pixel / 16);
    }
    LbTextSetWindow(scr_x, scr_y, width, height);
    draw_slab64k(scr_x, scr_y, units_per_pixel, width, height);
    int tx_units_per_px;
    int y;
    if ( (MyScreenHeight < 400) && (dbc_initialized && dbc_enabled) )
    {
        tx_units_per_px = scale_ui_value(32);
        y = 0;
    }
    else if ( (MyScreenWidth > 1280) && (dbc_initialized && dbc_enabled) )
    {
        tx_units_per_px = scale_ui_value(16 - (MyScreenWidth / 640));
        y = height / 4;
    }
    else
    {
        tx_units_per_px = (22 * units_per_pixel) / LbTextLineHeight();
        y = 0;
    }
    LbTextDrawResized(0, y, tx_units_per_px, text);
    LbTextSetWindow(0/pixel_size, 0/pixel_size, MyScreenWidth/pixel_size, MyScreenHeight/pixel_size);
}

/**
 * Returns if there is a bonus timer visible on the level.
 */
TbBool bonus_timer_enabled(void)
{
  return ((game.flags_gui & GGUI_CountdownTimer) != 0);
}

void draw_timer(void)
{
    char text[32];
    if (TimerGame)
    {
        if (TimerGameReal)
        {
            snprintf(text, sizeof(text), "%02d:%02d:%02d", GameT.Hours, GameT.Minutes, GameT.Seconds);
        }
        else
        {
            snprintf(text, sizeof(text), "%08ld", TimerTurns);
        }
    }
    else
    {
        snprintf(text, sizeof(text), "%02d:%02d:%02d", Timer.Hours, Timer.Minutes, Timer.Seconds);
    }
    LbTextSetFont(winfont);
    long width = 10 * (LbTextCharWidth('0') * units_per_pixel >> 4);
    long height = LbTextLineHeight() * units_per_pixel / 16 + (LbTextLineHeight() * units_per_pixel / 16) / 2;
    if (MyScreenHeight < 400)
    {
        height *= 2;
        width *= 2;
        if (dbc_initialized && dbc_enabled)
        {
            if (TimerGame)
            {
                width += (width / 4);
            }
            else
            {
                width += (width / 8);
            }
        }
    }
    RendererSetDrawFlags(Lb_TEXT_HALIGN_CENTER);
    long scr_x = MyScreenWidth - width - 16 * units_per_pixel / 16;
    long scr_y = 16 * units_per_pixel / 16;
    if ( (bonus_timer_enabled()) || (script_timer_enabled()) || (display_variable_enabled()) || (game.armageddon_cast_turn != 0) )
    {
        scr_y <<= 2;
    }
    LbTextSetWindow(scr_x, scr_y, width, height);
    draw_slab64k(scr_x, scr_y, units_per_pixel, width, height);
    int tx_units_per_px;
    int y;
    if ( (MyScreenHeight < 400) && (dbc_initialized && dbc_enabled) )
    {
        tx_units_per_px = scale_ui_value(32);
        y = 0;
    }
    else if ( (MyScreenWidth > 1280) && (dbc_initialized && dbc_enabled) )
    {
        tx_units_per_px = scale_ui_value(16 - (MyScreenWidth / 640));
        y = height / 4;
    }
    else
    {
        tx_units_per_px = (22 * units_per_pixel) / LbTextLineHeight();
        y = 0;
    }
    LbTextDrawResized(0, y, tx_units_per_px, text);
    LbTextSetWindow(0/pixel_size, 0/pixel_size, MyScreenWidth/pixel_size, MyScreenHeight/pixel_size);
}

struct TextBoxLayout {
    int32_t scr_x;
    int32_t scr_y;
    int32_t width;
    int32_t height;
    int32_t icon_scale;
};

static void get_bottom_right_text_layout(const char *text, int line, TbBool player_icon, struct TextBoxLayout *layout)
{
    LbTextSetFont(winfont);
    int textLength = strlen(text);
    int textCharWidth = 0;
    for (int i = 0; i < textLength; ++i) {
        textCharWidth += LbTextCharWidth(text[i]);
    }

    layout->width = textCharWidth * units_per_pixel / 16;
    layout->height = LbTextLineHeight() * units_per_pixel / 16 + (LbTextLineHeight() * units_per_pixel / 16) / 2;
    if (MyScreenHeight < 400) {
        layout->height *= 2;
        layout->width *= 2;
        if ((dbc_initialized && dbc_enabled) && (game.timer_real)) {
            layout->width += (layout->width / 8);
        }
    }
    layout->scr_x = MyScreenWidth - layout->width - 16 * units_per_pixel / 16;
    layout->icon_scale = 0;
    if (player_icon) {
        const struct TbSprite *icon = get_panel_sprite(GPS_plyrsym_symbol_room_red_std_a);
        layout->icon_scale = calculate_relative_upp(22 * units_per_pixel / 16, 16, icon->SHeight);
        layout->scr_x -= icon->SWidth * layout->icon_scale / 16 + 4 * units_per_pixel / 16;
    }
    layout->scr_y = MyScreenHeight - (line + 1) * layout->height - 16 * units_per_pixel / 16;
}

static void draw_bottom_right_text(const char *text, const struct TextBoxLayout *layout, TbBool highlighted)
{
    LbTextSetFont(winfont);
    RendererSetDrawFlags(Lb_TEXT_HALIGN_CENTER);
    if (highlighted) {
        LbTextSetRemap(&pixmap.fade_tables[HIGHLIGHTED_TEXT_FADE_LEVEL * PALETTE_COLORS]);
    }
    LbTextSetWindow(layout->scr_x, layout->scr_y, layout->width, layout->height);
    //draw_slab64k(layout->scr_x, layout->scr_y, units_per_pixel, layout->width, layout->height);
    int tx_units_per_px;
    int y;
    if ((MyScreenHeight < 400) && (dbc_initialized && dbc_enabled)) {
        tx_units_per_px = scale_ui_value(32);
        y = 0;
    } else if ((MyScreenWidth > 1280) && (dbc_initialized && dbc_enabled)) {
        tx_units_per_px = scale_ui_value(16 - (MyScreenWidth / 640));
        y = layout->height / 4;
    } else {
        tx_units_per_px = (22 * units_per_pixel) / LbTextLineHeight();
        y = 0;
    }
    LbTextDrawResized(0, y, tx_units_per_px, text);
    LbTextSetRemap(NULL);
    if (layout->icon_scale != 0) {
        draw_gui_panel_sprite_left_player(layout->scr_x + layout->width + 4 * units_per_pixel / 16,
            layout->scr_y + y, layout->icon_scale, GPS_plyrsym_symbol_room_red_std_a, my_player_number);
    }
    LbTextSetWindow(0/pixel_size, 0/pixel_size, MyScreenWidth/pixel_size, MyScreenHeight/pixel_size);
}

// name of user to display while watching a game
static const char *get_displayed_user_name(void)
{
    const NetUserId watched = observer_get_watched_user();
    if (network_is_active() && network_user_is_spectator(netstate.my_id)) {
        return watched >= 0 ? netstate.users[watched].name : NULL;
    }
    if (!replay.load_enable) {
        return NULL;
    }
    int users = 0;
    for (NetUserId user = 0; user < MAX_NET_USERS; user++) {
        if (replay.head.user_players[user] >= 0)
            users++;
    }
    const NetUserId user = observer_is_active() ? watched : get_local_user();
    if ((users < 1) || (user < 0) || (user >= MAX_NET_USERS))
        return NULL;
    return replay.head.user_names[user];
}

void draw_gameturn_timer(void)
{
    char text[32];
    if (!local_state.rewinding || !replay_rewind_at_limit() || ((get_time_tick_ns() / 250000000) % 2 == 0)) {
        snprintf(text, sizeof(text), "%sGameTurn %u", local_state.rewinding ? "< " : "", get_gameturn());
        struct TextBoxLayout layout;
        get_bottom_right_text_layout(text, 0, false, &layout);
        draw_bottom_right_text(text, &layout, false);
    }
}

static TbBool get_watched_player_name_layout(char *text, size_t text_size, struct TextBoxLayout *layout)
{
    const char *name = get_displayed_user_name();
    if (name == NULL && !(replay.load_enable && is_observer_camera_active())) {
        return false;
    }
    const char *marker = "";
    if (is_observer_camera_active()) {
        marker = "*";
    }
    if (name == NULL) {
        name = "";
    }
    snprintf(text, text_size, "%s%.*s", marker, (int32_t)sizeof(replay.head.user_names[0]), name);
    int32_t line = 0;
    if (gameturn_timer_enabled()) {
        line = 1;
    }
    get_bottom_right_text_layout(text, line, true, layout);
    return true;
}

static TbBool mouse_is_over_padded_area(int32_t x, int32_t y, int32_t width, int32_t height, int32_t padding)
{
    int32_t mouse_x = GetMouseX();
    int32_t mouse_y = GetMouseY();
    return mouse_x >= x - padding && mouse_x < x + width + padding && mouse_y >= y - padding / 2 && mouse_y < y + height + padding / 2;
}

static TbBool mouse_is_over_bottom_right_text(const struct TextBoxLayout *layout)
{
    return mouse_is_over_padded_area(layout->scr_x, layout->scr_y, MyScreenWidth - layout->scr_x, MyScreenHeight - layout->scr_y, layout->height);
}

TbBool mouse_is_over_watched_player_name(void)
{
    char text[sizeof(netstate.users[0].name) + 2];
    struct TextBoxLayout layout;
    return get_watched_player_name_layout(text, sizeof(text), &layout) && mouse_is_over_bottom_right_text(&layout);
}

static long top_right_timers_bottom(void)
{
    LbTextSetFont(winfont);
    long height = LbTextLineHeight() * units_per_pixel / 16;
    height += height / 2;
    if (MyScreenHeight < 400)
        height *= 2;
    long top = 16 * units_per_pixel / 16;
    TbBool upper = bonus_timer_enabled() || script_timer_enabled() || display_variable_enabled() || (game.armageddon_cast_turn != 0);
    long bottom = 0;
    if (upper)
        bottom = top + height;
    if (timer_enabled())
        bottom = (upper ? (top << 2) : top) + height;
    return bottom;
}

static TbBool user_is_viewing_creature(const struct UserState *ustate)
{
    if ((ustate->view_type == PVT_CreatureContrl) || (ustate->view_type == PVT_CreaturePasngr))
        return true;
    return (ustate->work_state == PSt_CreatrQuery) || (ustate->work_state == PSt_CreatrInfo) || (ustate->work_state == PSt_CreatrInfoAll);
}

static long archon_user_status_icon(const struct UserState *ustate)
{
    PlayerNumber plyr_idx = ustate->player_id;
    const struct PlayerInfo *player = get_player(plyr_idx);
    if (flag_is_set(ustate->additional_flags, UsrAF_GameMenuOpen))
        return GPS_symbols_symbol_idle;
    if (flag_is_set(ustate->additional_flags, UsrAF_ChatOpen))
        return GPS_symbols_symbol_typing;
    if (player->victory_state == VicS_LostLevel)
        return get_player_colored_icon_idx(GPS_plyrsym_symbol_player_red_dead, plyr_idx);
    if (ustate->view_type == PVT_MapScreen)
        return GPS_symbols_symbol_map;
    const struct Thing *thing = thing_get(ustate->controlled_thing_idx);
    if ((ustate->controlled_thing_idx > 0) && user_is_viewing_creature(ustate) && (thing_is_creature(thing) || thing_is_dead_creature(thing)))
    {
        long spr_idx = get_creature_model_graphics(thing->model, CGI_HandSymbol);
        if (spr_idx > 0)
        {
            TbBool dis = thing_is_dead_creature(thing) || creature_is_dying(thing) || thing_is_picked_up(thing)
                || (thing_is_creature(thing) && creature_under_spell_effect(thing, CSAfF_Freeze));
            return dis ? spr_idx + 1 : spr_idx;
        }
    }
    if ((ustate->instance_num == PI_Whip) || (ustate->instance_num == PI_WhipEnd))
        return get_power_model_stats(PwrK_SLAP)->medsym_sprite_idx;
    if ((ustate->last_dig_order_turn != 0) && (get_gameturn() - ustate->last_dig_order_turn < 10))
        return ustate->last_dig_order_was_removal ? GPS_crspell_dig_std_s + 1 : GPS_crspell_dig_std_s;
    if (flag_is_set(ustate->additional_flags, UsrAF_SpecialMenuOpen))
        return GPS_trapdoor_bonus_box_std_s;
    if ((ustate->chosen_power_kind > 0) && (get_power_model_stats(ustate->chosen_power_kind)->work_state == ustate->work_state))
        return get_power_model_stats(ustate->chosen_power_kind)->medsym_sprite_idx;
    switch (ustate->work_state)
    {
    case PSt_BuildRoom:
        return get_room_kind_stats(ustate->chosen_room_kind)->medsym_sprite_idx;
    case PSt_PlaceTrap:
        return get_trap_model_stats(ustate->chosen_trap_kind)->medsym_sprite_idx;
    case PSt_PlaceDoor:
        return get_door_model_stats(ustate->chosen_door_kind)->medsym_sprite_idx;
    case PSt_Sell:
        return GPS_symbols_symbol_sell;
    }
    if (ustate->num_things_in_hand > 0)
        return get_power_model_stats(PwrK_HAND)->medsym_sprite_idx;
    if (player_has_heart(plyr_idx))
        return get_player_colored_icon_idx(GPS_plyrsym_symbol_player_red_std_a, plyr_idx);
    return get_player_colored_icon_idx(GPS_plyrsym_symbol_player_red_dead, plyr_idx);
}

/** range of rows [top, bottom) containing any non-transparent pixel */
void sprite_visible_box(const struct TbSprite *spr, int *left, int *top, int *right, int *bottom)
{
    *left = spr->SWidth;
    *top = spr->SHeight;
    *right = 0;
    *bottom = 0;
    const unsigned char *data = spr->Data;
    for (int row = 0; (data != NULL) && (row < spr->SHeight); row++)
    {
        int col = 0;
        for (;;)
        {
            signed char cmd = (signed char)*data++;
            if (cmd == 0)
                break;
            if (cmd > 0) {
                *left = min(*left, col);
                *right = max(*right, col + cmd);
                *top = min(*top, row);
                *bottom = row + 1;
                data += cmd;
                col += cmd;
            } else {
                col -= cmd;
            }
        }
    }
    if (*top >= *bottom) {
        *left = 0;
        *top = 0;
        *right = spr->SWidth;
        *bottom = spr->SHeight;
    }
}

static void sprite_visible_rows(const struct TbSprite *spr, int *top, int *bottom)
{
    int left;
    int right;
    sprite_visible_box(spr, &left, top, &right, bottom);
}

/** Top-left at which the sprite's visible pixels are centred in the box. */
static void hud_icon_origin(long x, long y, long box_w, long box_h, int units_per_px, long spr_idx, long *out_x, long *out_y)
{
    const struct TbSprite *spr = get_panel_sprite(spr_idx);
    int top;
    int bottom;
    sprite_visible_rows(spr, &top, &bottom);
    *out_x = x + (box_w - spr->SWidth * units_per_px / 16) / 2;
    *out_y = y + (box_h - (bottom - top) * units_per_px / 16) / 2 - top * units_per_px / 16;
}

static void draw_hud_icon_centered(long x, long y, long box_w, long box_h, int units_per_px, long spr_idx, PlayerNumber plyr_idx)
{
    if (spr_idx <= 0)
        return;
    long icon_x;
    long icon_y;
    hud_icon_origin(x, y, box_w, box_h, units_per_px, spr_idx, &icon_x, &icon_y);
    draw_gui_panel_sprite_left_player(icon_x, icon_y, units_per_px, spr_idx, plyr_idx);
}

static void draw_hud_text_right(long right, long y, long height, int tx_units_per_px, const char *text)
{
    LbTextSetWindow(0, y, right, height);
    RendererSetDrawFlags(Lb_TEXT_HALIGN_RIGHT);
    LbTextDrawResized(0, (height - LbTextLineHeight() * tx_units_per_px / 16) / 2, tx_units_per_px, text);
    RendererSetDrawFlags(0);
    LbTextSetWindow(0, 0, MyScreenWidth, MyScreenHeight);
}

/** Lists the other users sharing the displayed user's keeper (archon mode) */
void draw_archon_co_users(void)
{
    const NetUserId displayed = get_displayed_user();
    const struct UserState *dstate = get_user_state(displayed);
    if (user_state_invalid(dstate) || (dstate->instance_num == PI_HeartZoom))
        return;
    const PlayerNumber plyr_idx = dstate->player_id;
    if ((plyr_idx < 0) || (plyr_idx >= PLAYERS_COUNT))
        return;
    const struct TbSprite *ref = get_panel_sprite(GPS_trapdoor_bonus_box_std_s);
    const int icon_upp = calculate_relative_upp(46, units_per_pixel_ui, ref->SHeight);
    const long slot_w = ref->SWidth * icon_upp / 32;
    const long icon_h = ref->SHeight * icon_upp / 16;
    const long gap = 4 * units_per_pixel_ui / 16;
    const long margin = 16 * units_per_pixel / 16;
    const long right = MyScreenWidth - margin + 4 * units_per_pixel_ui / 16;
    const long slot_x = right - slot_w;
    LbTextSetFont(winfont);
    const int tx_units_per_px = font_size_units_per_px(chat_font_size);
    const long row_h = LbTextLineHeight() * tx_units_per_px / 16;
    long y = top_right_timers_bottom() + 8 * units_per_pixel_ui / 16;
    for (NetUserId user = 0; user < MAX_NET_USERS; user++)
    {
        const struct UserState *ustate = get_user_state(user);
        if ((user == displayed) || !user_present(user) || (ustate->player_id != plyr_idx))
            continue;
        long spr_idx = archon_user_status_icon(ustate);
        draw_hud_text_right(slot_x - gap, y, row_h, tx_units_per_px, ustate->name);
        draw_hud_icon_centered(slot_x, y, slot_w, row_h, icon_upp, spr_idx, plyr_idx);
        long status_icon_bottom = y + row_h;
        if (spr_idx > 0)
        {
            long icon_x;
            long icon_y;
            int top_row;
            int bottom_row;
            hud_icon_origin(slot_x, y, slot_w, row_h, icon_upp, spr_idx, &icon_x, &icon_y);
            sprite_visible_rows(get_panel_sprite(spr_idx), &top_row, &bottom_row);
            status_icon_bottom = icon_y + bottom_row * icon_upp / 16;
        }
        y += row_h;
        const struct Thing *thing = thing_get(ustate->controlled_thing_idx);
        TbBool show_possession = (ustate->view_type == PVT_CreatureContrl) && thing_is_creature(thing);
        TbBool show_hand = (ustate->num_things_in_hand > 0);
        const long possession_h = max(0, (icon_h - row_h) / 2) + icon_h;
        const long hand_margin = 8 * units_per_pixel_ui / 16;
        const long hand_h = get_mini_things_in_hand_height() - 2 * hand_margin;
        const long area_y = y;
        
        const long area_h = max(possession_h, hand_h);
        if (show_possession && show_hand)
        {
            if (get_gameturn() % 16 >= 8)
                show_possession = false;
            else
                show_hand = false;
        }
        if (show_possession)
        {
            const struct CreatureControl *cctrl = creature_control_get_from_thing(thing);
            const struct InstanceInfo *inst_inf = creature_instance_info_get(cctrl->active_instance_id);
            spr_idx = 0;
            if (thing_is_picked_up(thing)) {
                // Held in a co-user's hand
                spr_idx = get_power_model_stats(PwrK_HAND)->medsym_sprite_idx;
            } else
            if (!creature_instance_info_invalid(inst_inf) && (inst_inf->symbol_spridx > 0)) {
                spr_idx = inst_inf->symbol_spridx;
                if (cctrl->instance_id != cctrl->active_instance_id)
                    spr_idx++;
            }
            
            const struct TbSprite *health_spr = get_button_sprite_for_player(choose_health_sprite(thing), thing->owner);
            const struct TbSprite *level_spr = get_button_sprite(GBS_creature_flower_level_01 + cctrl->exp_level);
            const int flower_upp = calculate_relative_upp(32, units_per_pixel_ui, health_spr->SHeight);
            const long flower_w = health_spr->SWidth * flower_upp / 16;
            const long flower_h = health_spr->SHeight * flower_upp / 16;
            const long flower_cx = slot_x + slot_w / 2;
            int flower_top_row;
            int flower_bottom_row;
            sprite_visible_rows(health_spr, &flower_top_row, &flower_bottom_row);
            const long flower_bottom = status_icon_bottom + gap - flower_top_row * flower_upp / 16 + flower_h;
            LbSpriteDrawResized(flower_cx - flower_w / 2, flower_bottom - flower_h, flower_upp, health_spr);
            LbSpriteDrawResized(flower_cx - level_spr->SWidth * flower_upp / 32, flower_bottom - level_spr->SHeight * flower_upp / 16, flower_upp, level_spr);
            
            const long flower_cy = flower_bottom - flower_h + (flower_top_row + flower_bottom_row) * flower_upp / 32;
            if (spr_idx > 0)
            {
                const long ability_w = get_panel_sprite(spr_idx)->SWidth * icon_upp / 16;
                const long ability_right = flower_cx - flower_w / 2 - (gap + 5 * units_per_pixel_ui / 16) / 2;
                draw_hud_icon_centered(ability_right - ability_w, flower_cy - icon_h / 2, ability_w, icon_h, icon_upp, spr_idx, plyr_idx);
            }
            y += icon_h;
        }
        if (show_hand)
        {
            draw_user_mini_things_in_hand(user, right - get_mini_things_in_hand_width(user), area_y + get_mini_things_in_hand_height() - hand_margin);
        }
        y = area_y + area_h + gap;
    }
}

void draw_watched_player_name(void)
{
    char text[sizeof(netstate.users[0].name) + 2];
    struct TextBoxLayout layout;
    if (get_watched_player_name_layout(text, sizeof(text), &layout)) {
        draw_bottom_right_text(text, &layout, mouse_is_over_bottom_right_text(&layout));
    }
}

static TbBool get_paused_message_layout(struct TextBoxLayout *layout)
{
    if (((game.operation_flags & GOF_Paused) == 0) || ((game.operation_flags & GOF_WorldInfluence) != 0) || unpausing_in_progress) {
        return false;
    }
    LbTextSetFont(winfont);
    layout->width = LbTextStringWidth(get_string(GUIStr_PausedMsg)) * units_per_pixel / 16 + 2 * (LbTextCharWidth(' ') * units_per_pixel / 16);
    layout->height = LbTextLineHeight() * units_per_pixel / 16;
    if (get_local_view_type() != PVT_MapScreen) {
        layout->scr_x = local_state.engine_window_x + (MyScreenWidth - layout->width - local_state.engine_window_x) / 2;
    } else {
        layout->scr_x = (MyScreenWidth - layout->width) / 2;
    }
    layout->scr_y = 16 * units_per_pixel / 16;
    layout->icon_scale = 0;
    if (MyScreenHeight < 400) {
        layout->width *= 2;
        layout->height *= 3;
    }
    return true;
}

static TbBool mouse_is_over_paused_message_layout(const struct TextBoxLayout *layout)
{
    if (observer_is_active() || (get_my_player()->victory_state == VicS_LostLevel)) {
        return false;
    }
    int32_t padding = PAUSED_MESSAGE_HOVER_PADDING_HEIGHTS * LbTextLineHeight() * units_per_pixel / 16;
    return mouse_is_over_padded_area(layout->scr_x, 0, layout->width, layout->scr_y + layout->height, padding);
}

TbBool mouse_is_over_paused_message(void)
{
    struct TextBoxLayout layout;
    return get_paused_message_layout(&layout) && mouse_is_over_paused_message_layout(&layout);
}

TbBool mouse_is_over_clickable_hud_text(void)
{
    return mouse_is_over_paused_message() || mouse_is_over_watched_player_name();
}

void draw_paused_message(int tx_units_per_px)
{
    struct TextBoxLayout layout;
    if (!get_paused_message_layout(&layout)) {
        return;
    }
    int32_t text_x = layout.scr_x;
    int32_t text_width = layout.width;
    if ((MyScreenHeight < 400) && (dbc_initialized && dbc_enabled)) {
        text_x -= 12;
        text_width += 32;
    }
    RendererSetDrawFlags(Lb_TEXT_HALIGN_CENTER);
    LbTextSetWindow(text_x, layout.scr_y, text_width, layout.height);
    draw_slab64k(layout.scr_x, layout.scr_y, units_per_pixel, layout.width, layout.height);
    if (mouse_is_over_paused_message_layout(&layout)) {
        LbTextSetRemap(&pixmap.fade_tables[HIGHLIGHTED_TEXT_FADE_LEVEL * PALETTE_COLORS]);
    }
    LbTextDrawResized(0, 0, tx_units_per_px, get_string(GUIStr_PausedMsg));
    LbTextSetRemap(NULL);
    LbTextSetWindow(0/pixel_size, 0/pixel_size, MyScreenWidth/pixel_size, MyScreenHeight/pixel_size);
}

TbBool timer_enabled(void)
{
  return ((game_flags2 & GF2_Timer) != 0);
}

TbBool frametime_enabled(void)
{
  return (debug_display_frametime != 0);
}

TbBool consolelog_enabled(void)
{
    return (debug_display_consolelog != 0);
}

TbBool script_timer_enabled(void)
{
  return ((game.flags_gui & GGUI_ScriptTimer) != 0);
}

TbBool gameturn_timer_enabled(void)
{
    return flag_is_set(start_params.debug_flags, DFlg_ShowGameTurns) || replay.load_enable;
}

void draw_script_timer(PlayerNumber plyr_idx, unsigned char timer_id, unsigned long limit, TbBool real)
{
    struct Dungeon* dungeon = get_dungeon(plyr_idx);
    int nturns = (limit > 0) ? limit - (get_gameturn() - dungeon->turn_timers[timer_id].count) : get_gameturn() - dungeon->turn_timers[timer_id].count;
    if (nturns < 0)
    {
        game.flags_gui &= ~GGUI_ScriptTimer;
        return;
    }
    char text[32];
    if (real)
    {
        unsigned long total_seconds = ((nturns) / turns_per_second) + 1;
        unsigned char seconds = total_seconds % 60;
        unsigned long total_minutes = total_seconds / 60;
        unsigned char minutes = total_minutes % 60;
        unsigned char hours = total_minutes / 60;
        if (nturns >= 0) {
            snprintf(text, sizeof(text), "%02d:%02d:%02d", hours, minutes, seconds);
        } else {
            snprintf(text, sizeof(text), "%s", "00:00:00");
        }
    }
    else
    {
        snprintf(text, sizeof(text), "%08d", nturns);
    }

    LbTextUseByteCoding(false);
    LbTextSetFont(winfont);
    long width = 10 * (LbTextCharWidth('0') * units_per_pixel / 16);
    long height = LbTextLineHeight() * units_per_pixel / 16 + (LbTextLineHeight() * units_per_pixel / 16) / 2;
    if (MyScreenHeight < 400)
    {
        height *= 2;
        width *= 2;
    }
    RendererSetDrawFlags(Lb_TEXT_HALIGN_CENTER);
    long scr_x = MyScreenWidth - width - 16 * units_per_pixel / 16;
    long scr_y = 16 * units_per_pixel / 16;
    if (game.armageddon_cast_turn != 0)
    {
        struct GuiMenu *gmnu = get_active_menu(menu_id_to_number(GMnu_MAIN));
        scr_x = (gmnu->width + (width >> 1) - 16 * units_per_pixel / 16);
    }
    LbTextSetWindow(scr_x, scr_y, width, height);
    draw_slab64k(scr_x, scr_y, units_per_pixel, width, height);
    int tx_units_per_px = (22 * units_per_pixel) / LbTextLineHeight();
    int y = 0;


    LbTextDrawResized(0, y, tx_units_per_px, text);
    LbTextUseByteCoding(true);
    LbTextSetWindow(0/pixel_size, 0/pixel_size, MyScreenWidth/pixel_size, MyScreenHeight/pixel_size);
}

TbBool display_variable_enabled(void)
{
  return ((game.flags_gui & GGUI_Variable) != 0);
}

void draw_script_variable_list(void)
{
    LbTextSetFont(winfont);    
    int valid_vars = 0;

    for (int i = 0; i < game.active_script_var_count; i++)
    {
        if (game.script_variables[i].is_active)
            valid_vars++;
    }
    if(valid_vars > 0){
        int h = LbTextLineHeight();
        int row_height = h * units_per_pixel / 16;
        
        long width = 10 * (LbTextCharWidth('0') * units_per_pixel / 16);
        long height = row_height + (row_height) / 2;
        if (MyScreenHeight < 400)
        {
            height *= 2;
            width *= 2;
            if (dbc_initialized && dbc_enabled)
            {
                width += (width / 3);
            }
        }
        RendererSetDrawFlags(Lb_TEXT_HALIGN_CENTER);
        long scr_x = MyScreenWidth - width - 16 * units_per_pixel / 16;
        long scr_y = 16 * units_per_pixel / 16;
        if (game.armageddon_cast_turn != 0)
        {
            struct GuiMenu *gmnu = get_active_menu(menu_id_to_number(GMnu_MAIN));
            scr_x = (gmnu->width + (width >> 1) - 16 * units_per_pixel / 16);
            if ( (bonus_timer_enabled()) || (script_timer_enabled()) )
            {
                scr_x += ((width + (width >> 1)) - 16 * units_per_pixel / 16);
            }
        }
        else if ( (bonus_timer_enabled()) || (script_timer_enabled()) )
        {
            scr_x -= ((width + (width >> 1)) - 16 * units_per_pixel / 16);
        }
        long padding = 8 * units_per_pixel / 16;
        height += row_height*(valid_vars-1);
        draw_round_slab64k(scr_x, scr_y, units_per_pixel, width, height + padding, ROUNDSLAB64K_DARK);
    
        scr_y += padding;
        width -= 4 * units_per_pixel / 16;    
        LbTextSetWindow(scr_x, scr_y, width, height);  
        // draw_slab64k(scr_x, scr_y, units_per_pixel, width, height);
        int y;
        int tx_units_per_px;
                
        if ( (dbc_initialized && dbc_enabled) && (MyScreenWidth > 1280) )
        {
            tx_units_per_px = scale_ui_value(16 - (MyScreenWidth / 640));
            y = height / 4;
        }
        else
        {
            tx_units_per_px = ( (MyScreenHeight < 400) && (dbc_initialized && dbc_enabled) ) ? scale_ui_value(32) : (22 * units_per_pixel) / LbTextLineHeight();
            y = 0;
        }
        for (int i = 0; i < game.active_script_var_count; i++)
        {        
            struct ScriptVariable scval = game.script_variables[i];
            int sprite_x = scr_x + 4 * units_per_pixel / 16;
            int sprite_y = scr_y;

            struct ScriptVariableDetails details = get_condition_details(scval.variable_player, scval.value_type, scval.value_id);
        
            short icon_idx = scval.icon_idx;
            if(scval.include_icon && icon_idx < 0)
                icon_idx = details.icon_idx;
            if (scval.variable_target != 0)
            {
                if ((scval.variable_target_type == 0) || (scval.variable_target_type == 2) )
                {
                    details.value = scval.variable_target - details.value;
                }
                else if (scval.variable_target_type == 1)
                {
                    details.value = ((~scval.variable_target)+1) + details.value;
                }
            }
            if (scval.variable_target_type != 2)
            {
                if (details.value < 0)
                {
                    details.value = 0;
                }
            }
            char value_text[32];
            snprintf(value_text, sizeof(value_text), "%ld", details.value);

            if ((icon_idx > -1 && scval.include_icon)) {
                RendererSetDrawFlags(Lb_TEXT_HALIGN_RIGHT);          
                LbTextDrawResized(4, y, tx_units_per_px, value_text);
            } else {                
                RendererSetDrawFlags(Lb_TEXT_HALIGN_CENTER);          
                LbTextDrawResized(0, y, tx_units_per_px, value_text);
            }
            if(icon_idx > -1 && scval.include_icon){
                const struct TbSprite* spr;
                int ps_units_per_px = 0;
                if(scval.icon_idx == -1){
                    spr = get_panel_sprite(GPS_message_rpanel_msg_blank_std);                
                    ps_units_per_px = (22 * units_per_pixel) / spr->SHeight;
                    LbSpriteDrawResized(sprite_x, sprite_y + (2.5 * units_per_pixel / 16), ps_units_per_px, spr);
                }
                sprite_x += details.x_offset;                
                sprite_y += details.y_offset;
                spr = get_panel_sprite(icon_idx);
                ps_units_per_px = (22 * units_per_pixel) / spr->SHeight;
                LbSpriteDrawResized(sprite_x, sprite_y, ps_units_per_px, spr);
            }            
            y += row_height;
            scr_y += row_height;
        
        }
    }

    LbTextSetWindow(0/pixel_size, 0/pixel_size, MyScreenWidth/pixel_size, MyScreenHeight/pixel_size);
}

void draw_script_variable(PlayerNumber plyr_idx, unsigned char valtype, unsigned char validx, long target, unsigned char targettype)
{
    long value = get_condition_value(plyr_idx, valtype, validx);
    if (target != 0)
    {
        if ( (targettype == 0) || (targettype == 2) )
        {
            value = target - value;
        }
        else if (targettype == 1)
        {
            value = ((~target)+1) + value;
        }
    }
    if (targettype != 2)
    {
        if (value < 0)
        {
            value = 0;
        }
    }
    char text[16];
    snprintf(text, sizeof(text), "%ld", value);
    LbTextSetFont(winfont);
    long width = 10 * (LbTextCharWidth('0') * units_per_pixel / 16);
    long height = LbTextLineHeight() * units_per_pixel / 16 + (LbTextLineHeight() * units_per_pixel / 16) / 2;
    if (MyScreenHeight < 400)
    {
        height *= 2;
        width *= 2;
        if (dbc_initialized && dbc_enabled)
        {
            width += (width / 3);
        }
    }
    RendererSetDrawFlags(Lb_TEXT_HALIGN_CENTER);
    long scr_x = MyScreenWidth - width - 16 * units_per_pixel / 16;
    long scr_y = 16 * units_per_pixel / 16;
    if (game.armageddon_cast_turn != 0)
    {
        struct GuiMenu *gmnu = get_active_menu(menu_id_to_number(GMnu_MAIN));
        scr_x = (gmnu->width + (width >> 1) - 16 * units_per_pixel / 16);
        if ( (bonus_timer_enabled()) || (script_timer_enabled()) )
        {
            scr_x += ((width + (width >> 1)) - 16 * units_per_pixel / 16);
        }
    }
    else if ( (bonus_timer_enabled()) || (script_timer_enabled()) )
    {
        scr_x -= ((width + (width >> 1)) - 16 * units_per_pixel / 16);
    }
    LbTextSetWindow(scr_x, scr_y, width, height);
    draw_slab64k(scr_x, scr_y, units_per_pixel, width, height);
    int tx_units_per_px;
    int y;
    if ( (dbc_initialized && dbc_enabled) && (MyScreenWidth > 1280) )
    {
        tx_units_per_px = scale_ui_value(16 - (MyScreenWidth / 640));
        y = height / 4;
    }
    else
    {
        tx_units_per_px = ( (MyScreenHeight < 400) && (dbc_initialized && dbc_enabled) ) ? scale_ui_value(32) : (22 * units_per_pixel) / LbTextLineHeight();
        y = 0;
    }
    LbTextDrawResized(0, y, tx_units_per_px, text);
    LbTextSetWindow(0/pixel_size, 0/pixel_size, MyScreenWidth/pixel_size, MyScreenHeight/pixel_size);
}

#define DEBUG_TEXT_FONT_SIZE 11

int consolelog_font_size = 11;
int consolelog_simultaneous_message_count = 21;
int consolelog_max_line_width = 1250; // Maximum line width
void draw_consolelog()
{
    draw_round_slab64k(0, 0, units_per_pixel, RendererScreenWidth(), (RendererScreenHeight()/2), ROUNDSLAB64K_DARK);
    LbTextSetFont(winfont);
    RendererSetDrawFlags(Lb_TEXT_HALIGN_LEFT);

    int text_height = (consolelog_font_size * units_per_pixel) / LbTextLineHeight();
    int draw_ypos = text_height / 2; // Starting ypos

    int totalLinesDrawn = 0;

    size_t startIdx = 0;
    if (consoleLogArraySize > consolelog_simultaneous_message_count) {
        startIdx = consoleLogArraySize - consolelog_simultaneous_message_count;
    }

    for (int i = startIdx; i < consoleLogArraySize && totalLinesDrawn < consolelog_simultaneous_message_count; i++) {
        char* text = consoleLogArray[i];
        int offset = 0; // Initialize offset for each text line
        while (text[offset] != '\0' && totalLinesDrawn < consolelog_simultaneous_message_count) {
            int currentLineWidth = 0; // Reset line width for each new line
            int sub_len = 1;

            // Iterate over the characters in the string to find the substring length
            while (text[offset + sub_len] != '\0') {
                int charWidth = LbTextCharWidth(text[offset + sub_len - 1]);
                if (currentLineWidth + charWidth > consolelog_max_line_width) {
                    break; // Exit the loop if adding the next character would exceed the line width
                }

                currentLineWidth += charWidth; // Add the width of the current character
                sub_len++; // Move to the next character
            }

            //char line_buffer[sub_len + 1];
            char *line_buffer = (char*)malloc((sub_len + 1) * sizeof(char));
            if (!line_buffer) continue;
            strncpy(line_buffer, text + offset, sub_len);
            line_buffer[sub_len] = '\0';

            LbTextDrawResized(text_height, draw_ypos, text_height, line_buffer);
            free(line_buffer);
            draw_ypos += text_height; // Move to the next line position
            offset += sub_len;
            totalLinesDrawn++;
        }
    }
    RendererSetDrawFlags(Lb_TEXT_HALIGN_LEFT);
}

int font_size_units_per_px(int font_size)
{
    int tx_units_per_px = (font_size * units_per_pixel) / LbTextLineHeight();
    if (tx_units_per_px < 16) {
        return 16;
    }
    return tx_units_per_px;
}

void draw_frametime()
{
    char text[64];
    LbTextSetFont(winfont);
    RendererSetDrawFlags(Lb_TEXT_HALIGN_RIGHT);
    int tx_units_per_px = font_size_units_per_px(DEBUG_TEXT_FONT_SIZE);

    int iStartLine = (MyScreenHeight / tx_units_per_px) / 2 + 1;
    memset(text, 0, sizeof(text));
    if(debug_display_frametime == 1) {
        snprintf(text, sizeof(text), "%-13s", "Current");
    } else if(debug_display_frametime == 2) {
        snprintf(text, sizeof(text), "%-7s | %-7s | %-10s", "Current", "Min", "Max");
    }
    if (text[0] != 0)
        LbTextDrawResized(0, (iStartLine)*tx_units_per_px, tx_units_per_px, text);

    iStartLine += 1;
    // Frametimes
    for (int i = 0; i < TOTAL_FRAMETIME_KINDS; i++) {
        memset(text, 0, sizeof(text));
        const char *frame_type = NULL;
        switch (i) {
            case Frametime_FullFrame:
                frame_type = "Frame";
                break;
            case Frametime_Logic:
                frame_type = "Logic";
                break;
            case Frametime_Draw:
                frame_type = "Draw";
                break;
            case Frametime_Sleep:
                frame_type = "Sleep";
                break;
        }
        if (frame_type != NULL) {
            if (debug_display_frametime == 1) {
                snprintf(text, sizeof(text), "%s: %010.6f ms", frame_type, frametime_measurements.frametime_display[i]);
            } else if (debug_display_frametime == 2) {
                snprintf(text, sizeof(text), "%s: %07.3f | %07.3f | %07.3f ms", frame_type, frametime_measurements.frametime_display[i], frametime_measurements.frametime_get_min[i], frametime_measurements.frametime_get_max[i]);
            }
        }
        if (text[0] != 0)
            LbTextDrawResized(0, (iStartLine+i)*tx_units_per_px, tx_units_per_px, text);
    }

    // Framerates
    iStartLine += TOTAL_FRAMETIME_KINDS;
    for (int i = 0; i < TOTAL_FRAMERATE_KINDS; i++) {
        memset(text, 0, sizeof(text));
        const char *frame_type = NULL;
        switch (i) {
            case Framerate_FullFrame:
                frame_type = "Frame FPS";
                break;
            case Framerate_Logic:
                frame_type = "Logic FPS";
                break;
            case Framerate_Draw:
                frame_type = "Draw FPS";
                break;
        }
        if (frame_type != NULL) {
            if (debug_display_frametime == 1) {
                snprintf(text, sizeof(text), "%s: %03d", frame_type, frametime_measurements.framerate_display[i]);
            } else if (debug_display_frametime == 2) {
                snprintf(text, sizeof(text), "%s: %03d | %03d | %03d", frame_type, frametime_measurements.framerate_display[i], frametime_measurements.framerate_min[i], frametime_measurements.framerate_max[i]);
            }
        }
        if (text[0] > 0)
            LbTextDrawResized(0, (iStartLine+i)*tx_units_per_px, tx_units_per_px, text);
    }

    RendererSetDrawFlags(Lb_TEXT_HALIGN_LEFT);
}

void draw_network_stats()
{
    char text[128];
    LbTextSetFont(winfont);
    RendererSetDrawFlags(Lb_TEXT_HALIGN_RIGHT);
    int tx_units_per_px = font_size_units_per_px(DEBUG_TEXT_FONT_SIZE);

    uint32_t ping = GetPlayersPing();
    uint32_t half_ping = ping / 2;
    unsigned int packet_loss_percent = GetPacketLoss(my_player_number);
    unsigned int transit = GetClientDataInTransit();
    unsigned int lost_packet_count = GetClientPacketsLost();
    unsigned int outgoing_rate_kb10 = (GetUploadRateBytesPerSecond() * 10) / 1024;
    unsigned int incoming_rate_kb10 = (GetDownloadRateBytesPerSecond() * 10) / 1024;
    struct InputLagStats input_lag_stats;
    input_lag_get_stats(&input_lag_stats);
    int64_t turn_length_ns = 0;
    if (turns_per_second > 0) {
        turn_length_ns = 1000000000 / turns_per_second;
        turn_length_ns += multiplayer_speed_adjustment_ns;
        if (turn_length_ns < 0) {
            turn_length_ns = 0;
        }
    }
    int32_t input_lag_ms = (int32_t)(game.input_lag_turns * turn_length_ns / 1000000);
    int32_t line = 0;

    snprintf(text, sizeof(text), "Full ping: %ums", ping);
    LbTextDrawResized(0, tx_units_per_px * line++, tx_units_per_px, text);
    snprintf(text, sizeof(text), "Half ping: %ums", half_ping);
    LbTextDrawResized(0, tx_units_per_px * line++, tx_units_per_px, text);
    if (network_user_is_spectator(netstate.my_id)) {
        snprintf(text, sizeof(text), "Input lag: N/A");
    } else if (input_lag_stats.target != game.input_lag_turns) {
        snprintf(text, sizeof(text), "Input lag: %d turns (%dms) -> %d", game.input_lag_turns, input_lag_ms, input_lag_stats.target);
    } else {
        snprintf(text, sizeof(text), "Input lag: %d turns (%dms)", game.input_lag_turns, input_lag_ms);
    }
    LbTextDrawResized(0, tx_units_per_px * line++, tx_units_per_px, text);
    snprintf(text, sizeof(text), "Packets arrive in: %dms", input_lag_stats.packet_delay);
    LbTextDrawResized(0, tx_units_per_px * line++, tx_units_per_px, text);
    snprintf(text, sizeof(text), "Raise lag to: %d turns", input_lag_stats.increase_level);
    LbTextDrawResized(0, tx_units_per_px * line++, tx_units_per_px, text);
    if (input_lag_stats.sample_count >= INPUT_LAG_DECREASE_WINDOW_TURNS) {
        snprintf(text, sizeof(text), "Lower lag to: %d turns", input_lag_stats.decrease_level);
    } else {
        snprintf(text, sizeof(text), "Lower lag to: collecting %d%%", input_lag_stats.sample_count * 100 / INPUT_LAG_DECREASE_WINDOW_TURNS);
    }
    LbTextDrawResized(0, tx_units_per_px * line++, tx_units_per_px, text);
    snprintf(text, sizeof(text), "Download: %u.%u KB/s",
        incoming_rate_kb10 / 10, incoming_rate_kb10 % 10);
    LbTextDrawResized(0, tx_units_per_px * line++, tx_units_per_px, text);
    snprintf(text, sizeof(text), "Upload: %u.%u KB/s",
        outgoing_rate_kb10 / 10, outgoing_rate_kb10 % 10);
    LbTextDrawResized(0, tx_units_per_px * line++, tx_units_per_px, text);
    snprintf(text, sizeof(text), "Congestion: %u bytes", transit);
    LbTextDrawResized(0, tx_units_per_px * line++, tx_units_per_px, text);
    snprintf(text, sizeof(text), "Loss rate: %u%%", packet_loss_percent);
    LbTextDrawResized(0, tx_units_per_px * line++, tx_units_per_px, text);
    snprintf(text, sizeof(text), "Lost packets: %u", lost_packet_count);
    LbTextDrawResized(0, tx_units_per_px * line++, tx_units_per_px, text);
    snprintf(text, sizeof(text), "Stutter: %dms", stutter_detection_current);
    LbTextDrawResized(0, tx_units_per_px * line++, tx_units_per_px, text);
    snprintf(text, sizeof(text), "Average stutter: %dms", stutter_detection_average);
    LbTextDrawResized(0, tx_units_per_px * line++, tx_units_per_px, text);
    snprintf(text, sizeof(text), "Max stutter: %dms", stutter_detection_max);
    LbTextDrawResized(0, tx_units_per_px * line++, tx_units_per_px, text);
    snprintf(text, sizeof(text), "Turn length: %" PRId64, turn_length_ns);
    LbTextDrawResized(0, tx_units_per_px * line++, tx_units_per_px, text);
    snprintf(text, sizeof(text), "Gameturn: %u", get_gameturn());
    LbTextDrawResized(0, tx_units_per_px * line++, tx_units_per_px, text);
}
/******************************************************************************/
