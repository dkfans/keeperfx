/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file player_instances.c
 *     Player instances support and switching code.
 * @par Purpose:
 *     Supports various states of a player, and switching between them.
 * @par Comment:
 *     None.
 * @author   Tomasz Lis
 * @date     10 Mar 2009 - 20 Mar 2009
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "observer.h"
#include "player_instances.h"

#include "globals.h"
#include "bflib_basics.h"
#include "bflib_datetm.h"
#include "bflib_math.h"
#include "bflib_sound.h"
#include "config_sounds.h"
#include "bflib_planar.h"

#include "creature_control.h"
#include "creature_states.h"
#include "creature_graphics.h"
#include "creature_instances.h"
#include "config_creature.h"
#include "config_crtrstates.h"
#include "config_powerhands.h"
#include "thing_stats.h"
#include "light_data.h"
#include "thing_effects.h"
#include "thing_navigate.h"
#include "thing_traps.h"
#include "thing_physics.h"
#include "front_simple.h"
#include "frontend.h"
#include "power_hand.h"
#include "player_utils.h"
#include "config_players.h"
#include "room_workshop.h"
#include "magic_powers.h"
#include "gui_frontmenu.h"
#include "gui_soundmsgs.h"
#include "engine_arrays.h"
#include "engine_camera.h"
#include "local_camera.h"
#include "local_hand.h"
#include "engine_redraw.h"
#include "sounds.h"
#include "config_settings.h"
#include "config_terrain.h"
#include "game_legacy.h"
#include "config_magic.h"
#include "thing_shots.h"
#include "bflib_inputctrl.h"
#include "map_blocks.h"
#include "lua_triggers.h"
#include "lens_api.h"
#include "timer.h"
#include "net_game.h"

#include "keeperfx.hpp"
#include "post_inc.h"

#ifdef __cplusplus
extern "C" {
#endif
/******************************************************************************/
int32_t pinstfs_hand_animation(NetUserId user, int32_t *n);
int32_t pinstfe_hand_grab(NetUserId user, int32_t *n);
int32_t pinstfs_hand_drop(NetUserId user, int32_t *n);
int32_t pinstfe_hand_drop(NetUserId user, int32_t *n);
int32_t pinstfe_hand_whip(NetUserId user, int32_t *n);
int32_t pinstfe_hand_whip_end(NetUserId user, int32_t *n);
int32_t pinstfs_direct_control_creature(NetUserId user, int32_t *n);
int32_t pinstfs_passenger_control_creature(NetUserId user, int32_t *n);
int32_t pinstfm_control_creature(NetUserId user, int32_t *n);
int32_t pinstfe_direct_control_creature(NetUserId user, int32_t *n);
int32_t pinstfe_passenger_control_creature(NetUserId user, int32_t *n);
int32_t pinstfs_direct_leave_creature(NetUserId user, int32_t *n);
int32_t pinstfm_leave_creature(NetUserId user, int32_t *n);
int32_t pinstfs_passenger_leave_creature(NetUserId user, int32_t *n);
int32_t pinstfe_leave_creature(NetUserId user, int32_t *n);
int32_t pinstfs_query_creature(NetUserId user, int32_t *n);
int32_t pinstfs_unquery_creature(NetUserId user, int32_t *n);
int32_t pinstfs_zoom_to_heart(NetUserId user, int32_t *n);
int32_t pinstfm_zoom_to_heart(NetUserId user, int32_t *n);
int32_t pinstfe_zoom_to_heart(NetUserId user, int32_t *n);
int32_t pinstfs_zoom_out_of_heart(NetUserId user, int32_t *n);
int32_t pinstfm_zoom_out_of_heart(NetUserId user, int32_t *n);
int32_t pinstfe_zoom_out_of_heart(NetUserId user, int32_t *n);
int32_t pinstfm_control_creature_fade(NetUserId user, int32_t *n);
int32_t pinstfe_control_creature_fade(NetUserId user, int32_t *n);
int32_t pinstfs_zoom_to_position(NetUserId user, int32_t *n);
int32_t pinstfm_zoom_to_position(NetUserId user, int32_t *n);
int32_t pinstfe_zoom_to_position(NetUserId user, int32_t *n);

struct PlayerInstanceInfo player_instance_info[PLAYER_INSTANCES_COUNT] = {
  { 0, 0, NULL,                                 NULL,                           NULL,                                {0}, {0}, 0, 0}, // PI_Unset
  { 3, 1, pinstfs_hand_animation,               NULL,                           pinstfe_hand_grab,                   {0}, {0}, 0, 0}, // PI_Grab
  { 3, 1, pinstfs_hand_drop,                    NULL,                           pinstfe_hand_drop,                   {0}, {0}, 0, 0}, // PI_Drop
  { 4, 0, pinstfs_hand_animation,               NULL,                           pinstfe_hand_whip,                   {0}, {0}, 0, 0}, // PI_Whip
  { 5, 0, pinstfs_hand_animation,               NULL,                           pinstfe_hand_whip_end,               {0}, {0}, 0, 0}, // PI_WhipEnd
  {12, 1, pinstfs_direct_control_creature,      pinstfm_control_creature,       pinstfe_direct_control_creature,     {0}, {0}, 0, 0}, // PI_DirctCtrl
  {12, 1, pinstfs_passenger_control_creature,   pinstfm_control_creature,       pinstfe_passenger_control_creature,  {0}, {0}, 0, 0}, // PI_PsngrCtrl
  {12, 1, pinstfs_direct_leave_creature,        pinstfm_leave_creature,         pinstfe_leave_creature,              {0}, {0}, 0, 0}, // PI_DirctCtLeave
  {12, 1, pinstfs_passenger_leave_creature,     pinstfm_leave_creature,         pinstfe_leave_creature,              {0}, {0}, 0, 0}, // PI_PsngrCtLeave
  { 0, 1, pinstfs_query_creature,               NULL,                           NULL,                                {0}, {0}, 0, 0}, // PI_QueryCrtr
  { 0, 1, pinstfs_unquery_creature,             NULL,                           NULL,                                {0}, {0}, 0, 0}, // PI_UnqueryCrtr
  {16, 1, pinstfs_zoom_to_heart,                pinstfm_zoom_to_heart,          pinstfe_zoom_to_heart,               {0}, {0}, 0, 0}, // PI_HeartZoom
  {16, 1, pinstfs_zoom_out_of_heart,            pinstfm_zoom_out_of_heart,      pinstfe_zoom_out_of_heart,           {0}, {0}, 0, 0}, // PI_HeartZoomOut
  {12, 1, NULL,                                 pinstfm_control_creature_fade,  pinstfe_control_creature_fade,       {0}, {0}, 0, 0}, // PI_CrCtrlFade
  { 0, 0, NULL,                                 NULL,                           NULL,                                {0}, {0}, 0, 0}, // PI_UnusedSlot14
  { 0, 0, NULL,                                 NULL,                           NULL,                                {0}, {0}, 0, 0}, // PI_UnusedSlot15
  {-1, 1, pinstfs_zoom_to_position,             pinstfm_zoom_to_position,       pinstfe_zoom_to_position,            {0}, {0}, 0, 0}, // PI_ZoomToPos
  { 0, 0, NULL,                                 NULL,                           NULL,                                {0}, {0}, 0, 0}, // PI_UnusedSlot17
  { 0, 0, NULL,                                 NULL,                           NULL,                                {0}, {0}, 0, 0}, // PI_UnusedSlot18
};

/******************************************************************************/
#ifdef __cplusplus
}
#endif
/******************************************************************************/

/** How many turns the zoom to position takes to arrive. */
static int32_t zoom_to_position_turns(const struct UserState *ustate)
{
    struct DungeonCamera dcam = ustate->dungeon_camera;
    MapCoordDelta move_x;
    MapCoordDelta move_y;
    view_set_camera_move_to_position(dcam.x, dcam.y, ustate->zoom_to_pos_x, ustate->zoom_to_pos_y, &move_x, &move_y);
    int32_t turns = 1;
    while (!view_move_camera_to_position(&dcam.x, &dcam.y, ustate->zoom_to_pos_x, ustate->zoom_to_pos_y, move_x, move_y)
        && (turns < 64))
        turns++;
    return turns;
}

static void heart_zoom_out_position(const struct Thing *heart, int32_t yaw, MapCoord *x, MapCoord *y)
{
    const int32_t radius = heart->mappos.z.val + (heart->clipbox_size_z >> 1);
    *x = heart->mappos.x.val + distance_with_angle_to_coord_x(radius, yaw);
    *y = heart->mappos.y.val + distance_with_angle_to_coord_y(radius, yaw);
}

static int32_t instance_elapsed_turns(const struct UserState *ustate, unsigned char inum)
{
    return max((int32_t)player_instance_info[inum].length_turns - (int32_t)ustate->instance_remain_turns, 0);
}

static void set_local_leave_creature_camera(NetUserId user, unsigned char inum, TbBool snap)
{
    const struct UserState *ustate = get_user_state(user);
    if (ustate->prefs[UPref_FrontView] != 0)
        return;
    struct DungeonCamera pose = ustate->dungeon_camera;
    const int32_t dungeon_zoom = pose.zoom[false];
    int32_t zoom = get_local_possession_start_zoom(user);
    for (int32_t i = 0; i < player_instance_info[PI_DirctCtrl].length_turns; i++)
        zoom = zoom_in_step(zoom, 30000, 0);
    const int32_t elapsed = instance_elapsed_turns(ustate, inum);
    for (int32_t i = 0; i < elapsed; i++)
        zoom = max(zoom_out_step(zoom, 30000, 0), dungeon_zoom);
    pose.zoom[false] = zoom;
    if (snap)
        sync_local_camera_pose(user, &pose);
    else
        set_local_camera_destination_pose(user, &pose);
}

static void set_local_heart_zoom_out_camera(NetUserId user, TbBool snap)
{
    struct PlayerInfo *player = get_user_player(user);
    const struct UserState *ustate = get_user_state(user);
    const struct Thing *heart = get_player_soul_container(player->id_number);
    struct DungeonCamera pose = ustate->dungeon_camera;
    const int32_t total_turns = player_instance_info[PI_HeartZoomOut].length_turns;
    const int32_t elapsed = instance_elapsed_turns(ustate, PI_HeartZoomOut);
    if (ustate->prefs[UPref_FrontView] == 0 && thing_exists(heart) && (elapsed < total_turns))
    {
        const int32_t start_zoom = 24000;
        pose.zoom[false] = start_zoom - elapsed * ((start_zoom - pose.zoom[false]) / total_turns);
        pose.yaw[false] = (elapsed * DEGREES_2_8125) & ANGLE_MASK;
        heart_zoom_out_position(heart, pose.yaw[false], &pose.x, &pose.y);
    }
    if (snap)
        sync_local_camera_pose(user, &pose);
    else
        set_local_camera_destination_pose(user, &pose);
}

TbBool player_instance_controls_camera(unsigned char inum)
{
    switch (inum)
    {
    case PI_DirctCtrl:
    case PI_PsngrCtrl:
    case PI_DirctCtLeave:
    case PI_PsngrCtLeave:
    case PI_HeartZoom:
    case PI_HeartZoomOut:
    case PI_ZoomToPos:
        return true;
    default:
        return false;
    }
}

int32_t get_hand_instance_animation(unsigned char inum)
{
    switch (inum) {
    case PI_Grab:
    case PI_Drop:
        return HndA_Pickup;
    case PI_Whip:
        return HndA_Slap;
    case PI_WhipEnd:
        return HndA_SideSlap;
    default:
        return HndA_None;
    }
}

int32_t get_hand_instance_end_animation(unsigned char inum)
{
    switch (inum) {
    case PI_Drop:
        return HndA_Hover;
    case PI_WhipEnd:
        return HndA_SideHover;
    default:
        return HndA_None;
    }
}

int32_t pinstfs_hand_animation(NetUserId user, int32_t *n)
{
    struct UserState* ustate = get_user_state(user);
    if (thing_exists(thing_get(ustate->hand_thing_idx))) {
        set_power_hand_graphic(user, get_hand_instance_animation(ustate->instance_num));
    }
    return 0;
}

int32_t pinstfe_hand_grab(NetUserId user, int32_t *n)
{
    struct PlayerInfo *player = get_user_player(user);
    struct UserState* ustate = get_user_state(user);
    SYNCDBG(8,"Starting");
    struct Thing* dsttng = thing_get(ustate->influenced_thing_idx);
    if (dsttng->creation_turn != ustate->influenced_thing_creation) {
        WARNLOG("The thing index %d is no longer the same",(int)ustate->influenced_thing_idx);
        ustate->influenced_thing_creation = 0;
        ustate->influenced_thing_idx = 0;
        return 0;
    }
    ustate->influenced_thing_creation = 0;
    ustate->influenced_thing_idx = 0;
    if (magic_use_available_power_on_thing(player->id_number, user, PwrK_HAND, 0,dsttng->mappos.x.stl.num, dsttng->mappos.y.stl.num, dsttng, PwMod_Default) == Lb_FAIL) {
        WARNLOG("Cannot pick up %s index %d",thing_model_name(dsttng),(int)dsttng->index);
        return 0;
    }
    return 0;
}

int32_t pinstfs_hand_drop(NetUserId user, int32_t *n)
{
    struct UserState* ustate = get_user_state(user);
    ustate->influenced_thing_idx = ustate->things_in_hand[0];
    ustate->influenced_thing_creation = thing_get(ustate->things_in_hand[0])->creation_turn;
    return pinstfs_hand_animation(user, n);
}

int32_t pinstfe_hand_drop(NetUserId user, int32_t *n)
{
    struct UserState* ustate = get_user_state(user);
    struct Thing* thing = thing_get(ustate->hand_thing_idx);
    if (thing_exists(thing))
    {
        set_power_hand_graphic(user, get_hand_instance_end_animation(PI_Drop));
    }
    ustate->influenced_thing_idx = 0;
    ustate->influenced_thing_creation = 0;
    return 0;
}

void show_power_slap_feedback(struct Thing *thing)
{
    struct PowerConfigStats *powerst = get_power_model_stats(PwrK_SLAP);
    if (thing_is_object(thing)) {
        struct Thing *efftng = create_effect(&thing->mappos, TngEff_Dummy, thing->owner);
        if (!thing_is_invalid(efftng)) {
            thing_play_sample(efftng, powerst->select_sound_idx, NORMAL_PITCH, 0, 3, 0, 3, FULL_LOUDNESS);
        }
        return;
    }
    if (creature_model_bleeds(thing->model)) {
        struct Coord3d pos = thing->mappos;
        pos.z.val += thing->clipbox_size_z >> 1;
        create_effect(&pos, TngEff_HitBleedingUnit, thing->owner);
    }
    play_creature_sound(thing, CrSnd_Slap, 3, 0);
    thing_play_sample(thing, powerst->select_sound_idx, NORMAL_PITCH, 0, 3, 0, 3, FULL_LOUDNESS);
}

TbBool slap_thing(struct PlayerInfo *player, NetUserId user, struct Thing *thing)
{
    struct TrapConfigStats *trapst;
    struct ShotConfigStats* shotst;
    if (!thing_exists(thing) || !thing_slappable(thing, player->id_number))
        return false;
  switch (thing->class_id)
  {
  case TCls_Creature:
  {
      if (creature_under_spell_effect(thing, CSAfF_Freeze))
      {
          kill_creature(thing, INVALID_THING, thing->owner, CrDed_Default);
      } else
      {
          slap_creature(player, thing);
          if (local_hand_takes_over_action(user, LocalHandAction_Slap)) {
              local_hand_hide_damage_flash(thing);
          } else {
              show_power_slap_feedback(thing);
          }
          thing->veloc_base.x.val += distance_with_angle_to_coord_x(64, get_user_dungeon_yaw(user));
          thing->veloc_base.y.val += distance_with_angle_to_coord_y(64, get_user_dungeon_yaw(user));
      }
      break;
  }
  case TCls_Shot:
      shotst = get_shot_model_stats(thing->model);
      if (shotst->model_flags & ShMF_Boulder)
      {
          thing->move_angle_xy = get_user_dungeon_yaw(user);
          if (thing->model != ShM_SolidBoulder) // TODO CONFIG shot model dependency, make config option instead.
          {
              thing->health -= game.conf.rules[thing->owner].gameplay.boulder_reduce_health_slap;
          }
      }
      else
      {
          detonate_shot(thing,true);
      }
      break;
  case TCls_Trap:
      trapst = get_trap_model_stats(thing->model);
      if ((trapst->slappable > 0) && trap_is_active(thing))
      {
          activate_trap_by_slap(user, thing);

          struct Dungeon* dungeon = get_dungeon(thing->owner);
          if (!dungeon_invalid(dungeon))
          {
              dungeon->trap_info.activated[thing->trap.flag_number]++;
              if (thing->trap.flag_number > 0)
              {
                  memcpy(&dungeon->last_trap_event_location, &thing->mappos, sizeof(struct Coord3d));
              }
          }
          process_trap_charge(thing);
      }
      break;
      case TCls_Object:
          if (object_is_slappable_by_player(thing, player->id_number)) {
              if (!local_hand_takes_over_action(user, LocalHandAction_Slap)) {
                  show_power_slap_feedback(thing);
              }
              slap_object(thing);
          }
          break;
  }
  return true;
}

int32_t pinstfe_hand_whip(NetUserId user, int32_t *n)
{
    struct UserState* ustate = get_user_state(user);
    struct Thing* thing = thing_get(ustate->influenced_thing_idx);
    if (thing->creation_turn != ustate->influenced_thing_creation || !slap_thing(get_user_player(user), user, thing))
    {
        ustate->influenced_thing_creation = 0;
        ustate->influenced_thing_idx = 0;
        return 0;
    }
    set_user_instance(user, PI_WhipEnd, false);
    return 0;
}

int32_t pinstfe_hand_whip_end(NetUserId user, int32_t *n)
{
    struct UserState* ustate = get_user_state(user);
    struct Thing* thing = thing_get(ustate->hand_thing_idx);
    if (thing_exists(thing))
    {
        set_power_hand_graphic(user, get_hand_instance_end_animation(PI_WhipEnd));
    }
    return 0;
}

int32_t pinstfs_passenger_control_creature(NetUserId user, int32_t *n)
{
    struct UserState *ustate = get_user_state(user);
    ustate->init_flags |= UsrIF_MouseInputDisabled;
    turn_user_cursor_light(user, false);
    if (user == get_displayed_user())
          local_state.palette_fade_step_possession = 1;
    if (is_local_user(user))
    {
          turn_off_all_window_menus();
          turn_off_menu(GMnu_CREATURE_QUERY1);
          turn_off_menu(GMnu_CREATURE_QUERY2);
    }
    ustate->init_flags |= UsrIF_KeyboardInputDisabled;
    record_local_possession_start(user);
    const struct Thing *thing = thing_get(ustate->influenced_thing_idx);
    if (thing_exists(thing))
    {
          ustate->dungeon_camera.x = thing->mappos.x.val;
          ustate->dungeon_camera.y = thing->mappos.y.val;
    }
    // Play possession sound
    play_user_sample(user, get_power_model_stats(PwrK_POSSESS)->select_sound_idx);
    return 0;
}

int32_t pinstfs_direct_control_creature(NetUserId user, int32_t *n)
{
    struct UserState* ustate = get_user_state(user);
    // Reset state of the thing being possessed
    struct Thing* thing = thing_get(ustate->influenced_thing_idx);
    if (thing_can_be_controlled_as_controller(thing))
    {
        SYNCDBG(8,"Cleaning up state %s of %s index %d",creature_state_code_name(thing->active_state),thing_model_name(thing),(int)thing->index);
        initialise_thing_state(thing, CrSt_ManualControl);
        LbGrabMouseCheck(MG_OnPossessionEnter);
    }
    return pinstfs_passenger_control_creature(user, n);
}

int32_t pinstfm_control_creature(NetUserId user, int32_t *n)
{
    struct PlayerInfo *player = get_user_player(user);
    struct UserState* ustate = get_user_state(user);
    struct Thing* thing = thing_get(ustate->influenced_thing_idx);
    if (!thing_exists(thing) || (thing->class_id == TCls_DeadCreature) || creature_is_dying(thing))
    {
        if (user == get_displayed_user())
            PaletteSetPlayerPalette(player,engine_palette);
        ustate->influenced_thing_idx = 0;
        ustate->influenced_thing_creation = 0;
        ustate->init_flags &= ~UsrIF_KeyboardInputDisabled;
        ustate->init_flags &= ~UsrIF_MouseInputDisabled;
        set_user_instance(user, PI_Unset, true);
        set_local_camera_destination(user);
        return 0;
    }
    if (ustate->prefs[UPref_FrontView] == 0)
        step_local_possession_camera(user, thing);
    return 0;
}

int32_t pinstfe_direct_control_creature(NetUserId user, int32_t *n)
{
    struct PlayerInfo *player = get_user_player(user);
    struct UserState* ustate = get_user_state(user);
    struct Thing* thing = thing_get(ustate->influenced_thing_idx);
    if (thing_exists(thing) && (thing->creation_turn == ustate->influenced_thing_creation))
    {
        if (!control_creature_as_controller(user, thing)) {
            thing = INVALID_THING;
        }
    }
    if (!thing_exists(thing))
    {
        if (user == get_displayed_user()) {
            PaletteSetPlayerPalette(player,engine_palette);
        }
        ustate->init_flags &= ~UsrIF_KeyboardInputDisabled;
        ustate->init_flags &= ~UsrIF_MouseInputDisabled;
        set_local_camera_destination(user);
        return 0;
    }
    set_user_instance(user, PI_CrCtrlFade, false);
    TbBool my_player = is_local_user(user);
    if (thing->class_id == TCls_Creature)
    {
        if (my_player) {
            load_swipe_graphic_for_creature(thing);
        }
        if (user == get_displayed_user()) {
            if (creature_under_spell_effect(thing, CSAfF_Freeze))
            {
                PaletteSetPlayerPalette(player,blue_palette);
            }
        }
        creature_choose_first_available_instance(thing);
    }
    if (my_player)
    {
        turn_on_menu(GMnu_CREATURE_QUERY1);
    }
    return 0;
}

int32_t pinstfe_passenger_control_creature(NetUserId user, int32_t *n)
{
    struct UserState* ustate = get_user_state(user);
    struct Thing* thing = thing_get(ustate->influenced_thing_idx);
    if (thing_exists(thing))
    {
        if (is_local_user(user)) {
            load_swipe_graphic_for_creature(thing);
        }
        control_creature_as_passenger(user, thing);
    }
    set_user_instance(user, PI_CrCtrlFade, false);
    if (is_local_user(user))
    {
        if (thing->class_id == TCls_Creature)
        {
            turn_on_menu(GMnu_CREATURE_QUERY1);
        }
    }
    return 0;
}

/**
 * Cancels a possession entry zoom interrupted before the creature became
 * controlled (the user is not in a creature view yet).
 *
 * controlled_thing_idx may still hold a previously queried creature, so the
 * normal leave cleanup must not run on the influenced target: it would return
 * at its index-mismatch guard without resetting the entry target, which
 * direct-control entry already put into CrSt_ManualControl. Instead validate
 * the influenced target and, for direct control, restore its start state --
 * but only if no other user has taken control of it in the meantime. The user
 * view is reset the same way as the guard branch of the leave functions.
 */
static void cancel_possession_entry(NetUserId user, struct Thing *thing, TbBool direct)
{
    struct UserState* ustate = get_user_state(user);
    if (direct && thing_exists(thing)
      && (thing->creation_turn == ustate->influenced_thing_creation)
      && (thing->class_id == TCls_Creature) && !thing_is_picked_up(thing)
      && !thing_controlled_by_other_user(user, thing, UCT_Direct | UCT_Passenger | UCT_Other | UCT_PossessionEntryZoom))
    {
        thing->alloc_flags &= ~TAlF_IsControlled;
        set_start_state(thing);
    }
    set_user_view_type(user, PVT_DungeonTop);
    if (direct)
    {
        set_user_lens(user, 0);
    }
    ustate->init_flags &= ~UsrIF_CreaturePassengerMode;
    update_local_view(user, false);
    ustate->dungeon_camera.x = subtile_coord_center(game.map_subtiles_x/2);
    ustate->dungeon_camera.y = subtile_coord_center(game.map_subtiles_y/2);
    sync_local_camera(user);
    clear_selected_thing(ustate);
}

int32_t pinstfs_direct_leave_creature(NetUserId user, int32_t *n)
{
    struct PlayerInfo *player = get_user_player(user);
  struct UserState* ustate = get_user_state(user);
  if (ustate->influenced_thing_idx == 0)
  {
    set_user_instance(user, PI_Unset, true);
    return 0;
  }
  ustate->init_flags |= UsrIF_MouseInputDisabled;
  struct Thing* thing = thing_get(ustate->influenced_thing_idx);
  if (user == get_displayed_user())
  {
      PaletteSetPlayerPalette(player,engine_palette);
      local_state.palette_fade_step_possession = 11;
  }
  if (is_local_user(user))
  {
      turn_off_all_window_menus();
      turn_off_query_menus();
      turn_on_main_panel_menu();
      local_state.show_panel = local_state.show_gui;
      LbGrabMouseCheck(MG_OnPossessionLeave);
  }
  thing = thing_get(ustate->influenced_thing_idx);
  if (ustate->view_type == PVT_CreatureContrl)
  {
      leave_creature_as_controller(user, thing);
  } else
  {
      // Entry zoom interrupted before controlled_thing_idx was populated;
      // restore the influenced target separately (see cancel_possession_entry).
      cancel_possession_entry(user, thing, true);
  }
  ustate->init_flags |= UsrIF_KeyboardInputDisabled;
  ustate->influenced_thing_idx = 0;
  ustate->influenced_thing_creation = 0;
  set_local_leave_creature_camera(user, PI_DirctCtLeave, true);
  return 0;
}

int32_t pinstfm_leave_creature(NetUserId user, int32_t *n)
{
    set_local_leave_creature_camera(user, get_user_state(user)->instance_num, false);
    return 0;
}

int32_t pinstfs_passenger_leave_creature(NetUserId user, int32_t *n)
{
    struct PlayerInfo *player = get_user_player(user);
  struct UserState* ustate = get_user_state(user);
  if (ustate->influenced_thing_idx == 0)
  {
      set_user_instance(user, PI_Unset, true);
      return 0;
  }
  ustate->init_flags |= UsrIF_MouseInputDisabled;
  struct Thing* thing = thing_get(ustate->influenced_thing_idx);
  if (user == get_displayed_user())
  {
    PaletteSetPlayerPalette(player,engine_palette);
    local_state.palette_fade_step_possession = 11;
  }
  if (is_local_user(user))
  {
    turn_off_all_window_menus();
    turn_off_query_menus();
    turn_off_all_panel_menus();
    turn_on_main_panel_menu();
    local_state.show_panel = local_state.show_gui;
  }
  if (ustate->view_type == PVT_CreaturePasngr)
  {
      leave_creature_as_passenger(user, thing);
  } else
  {
      // Entry zoom interrupted before possession began; cancel it separately
      // (passenger entry does not pause the creature, so nothing to restore).
      cancel_possession_entry(user, thing, false);
  }
  ustate->init_flags |= UsrIF_KeyboardInputDisabled;
  ustate->influenced_thing_idx = 0;
  ustate->influenced_thing_creation = 0;
  set_local_leave_creature_camera(user, PI_PsngrCtLeave, true);
  return 0;
}

int32_t pinstfe_leave_creature(NetUserId user, int32_t *n)
{
    struct PlayerInfo *player = get_user_player(user);
    struct UserState* ustate = get_user_state(user);
  if (user == get_displayed_user()) {
    PaletteSetPlayerPalette(player,engine_palette);
  }
  ustate->init_flags &= ~UsrIF_KeyboardInputDisabled;
  ustate->init_flags &= ~UsrIF_MouseInputDisabled;
  return 0;
}

int32_t pinstfs_query_creature(NetUserId user, int32_t *n)
{
    struct UserState* ustate = get_user_state(user);
    struct Thing* thing = thing_get(ustate->influenced_thing_idx);
    set_selected_creature(ustate, thing);
    unsigned char state = ( (ustate->work_state == PSt_QueryAll) || (ustate->work_state == PSt_CreatrInfoAll) ) ? PSt_CreatrInfoAll : PSt_CreatrInfo;
    set_user_work_state(user, state, 0);
    return 0;
}

int32_t pinstfs_unquery_creature(NetUserId user, int32_t *n)
{
    set_user_work_state(user, PSt_CtrlDungeon, 0);
    clear_selected_thing(get_user_state(user));
    return 0;
}

int32_t pinstfs_zoom_to_heart(NetUserId user, int32_t *n)
{
    struct PlayerInfo *player = get_user_player(user);
    struct UserState* ustate = get_user_state(user);
    SYNCDBG(6,"Starting for player %d",(int)player->id_number);
    if (user == get_displayed_user()) {
        LbPaletteDataFillWhite(zoom_to_heart_palette);
    }
    turn_user_cursor_light(user, false);
    struct Thing* thing = get_player_soul_container(player->id_number);
    ThingModel spectator_breed = get_players_spectator_model(player->id_number);
    struct Coord3d mappos;
    mappos.x.val = thing->mappos.x.val;
    mappos.y.val = thing->mappos.y.val + subtile_coord(7,0);
    mappos.z.val = thing->mappos.z.val + subtile_coord(1,0);
    thing = create_and_control_creature_as_controller(user, spectator_breed, &mappos);
    if (!thing_is_invalid(thing))
    {
        struct CreatureControl* cctrl = creature_control_get_from_thing(thing);
        cctrl->creature_control_flags |= CCFlg_NoCompControl;
        ustate->init_flags |= UsrIF_KeyboardInputDisabled;
        ustate->init_flags |= UsrIF_MouseInputDisabled;
        if (is_local_user(user))
            game.view_mode_flags |= GNFldD_CreaturePasngr;
    }
    return 0;
}

int32_t pinstfm_zoom_to_heart(NetUserId user, int32_t *n)
{
    struct Thing* thing = thing_get(get_user_state(user)->controlled_thing_idx);
    if (thing_exists(thing))
    {
        struct Coord3d pos;
        pos.x.val = thing->mappos.x.val;
        pos.y.val = thing->mappos.y.val - subtile_coord(7, 0) / 16;
        pos.z.val = thing->mappos.z.val + (thing->solid_size_z / 2);
        move_thing_in_map(thing, &pos);
  }
  if (user == get_displayed_user()) {
      if (get_user_state(user)->instance_remain_turns <= 8) {
        LbPaletteFade(zoom_to_heart_palette, 8, Lb_PALETTE_FADE_OPEN);
      }
  }
  return 0;
}


int32_t pinstfe_zoom_to_heart(NetUserId user, int32_t *n)
{
    set_user_instance(user, PI_HeartZoomOut, false);
    if (user == get_displayed_user()) {
        LbPaletteStopOpenFade();
    }
    return 0;
}

int32_t pinstfs_zoom_out_of_heart(NetUserId user, int32_t *n)
{
    struct PlayerInfo *player = get_user_player(user);
    struct UserState* ustate = get_user_state(user);
    struct Thing* thing = thing_get(get_user_state(user)->controlled_thing_idx);
    if (thing_exists(thing))
        leave_creature_as_controller(user, thing);
    set_user_view_type(user, PVT_DungeonTop);
    struct DungeonCamera* cam = &ustate->dungeon_camera;
    const TbBool front_view = ustate->prefs[UPref_FrontView] != 0;
    thing = get_player_soul_container(player->id_number);
    if (!thing_exists(thing))
    {
        cam->x = subtile_coord_center(game.map_subtiles_x / 2);
        cam->y = subtile_coord_center(game.map_subtiles_y / 2);
        cam->yaw[front_view] = 0;
        return 0;
  }
  if (front_view)
  {
    cam->x = thing->mappos.x.val;
    cam->y = thing->mappos.y.val;
    cam->yaw[true] = 0;
  } else
  {
    cam->yaw[false] = DEGREES_45;
    heart_zoom_out_position(thing, cam->yaw[false], &cam->x, &cam->y);
  }
  set_local_heart_zoom_out_camera(user, true);
  if (!TimerNoReset)
  {
     timerstarttime = LbTimerClock();
  }
  TimerFreeze = false;
  return 0;
}

int32_t pinstfm_zoom_out_of_heart(NetUserId user, int32_t *n)
{
    set_local_heart_zoom_out_camera(user, false);
    if (user == get_displayed_user() && get_user_state(user)->instance_remain_turns >= 8) {
        LbPaletteFade(engine_palette, 8, Lb_PALETTE_FADE_OPEN);
    }
    return 0;
}

int32_t pinstfe_zoom_out_of_heart(NetUserId user, int32_t *n)
{
    struct PlayerInfo *player = get_user_player(user);
  struct UserState* ustate = get_user_state(user);
  if (ustate->prefs[UPref_FrontView] == 0)
    set_local_camera_destination_pose(user, &ustate->dungeon_camera);
  turn_user_cursor_light(user, true);
  ustate->init_flags &= ~UsrIF_KeyboardInputDisabled;
  ustate->init_flags &= ~UsrIF_MouseInputDisabled;
  if (is_local_user(user))
      game.view_mode_flags &= ~GNFldD_CreaturePasngr;
  if (user == get_displayed_user()) {
    LbPaletteStopOpenFade();
    PaletteSetPlayerPalette(player,engine_palette);
  }
  return 0;
}

int32_t pinstfm_control_creature_fade(NetUserId user, int32_t *n)
{
  get_user_state(user)->init_flags |= UsrIF_MouseInputDisabled;
  return 0;
}

int32_t pinstfe_control_creature_fade(NetUserId user, int32_t *n)
{
    struct PlayerInfo *player = get_user_player(user);
  struct UserState* ustate = get_user_state(user);
  if (user == get_displayed_user())
  {
    if (local_state.freeze_palette_active)
      PaletteSetPlayerPalette(player,blue_palette);
    else
      PaletteSetPlayerPalette(player,engine_palette);
  }
  ustate->init_flags &= ~UsrIF_KeyboardInputDisabled;
  turn_user_cursor_light(user, false);
  ustate->init_flags &= ~UsrIF_MouseInputDisabled;
  return 0;
}

void set_player_zoom_to_position(struct PlayerInfo *player,struct Coord3d *pos)
{
    const NetUserId user = get_player_primary_user(player);
    struct UserState *ustate = get_user_state(user);
    if (user_state_invalid(ustate))
        return;
    // Make sure we are in the normal Dungeon Top view
    if (ustate->view_type != PVT_DungeonTop)
        return;

    // Make sure we are not in some weird instance
    if(ustate->instance_num == PI_DirctCtrl ||
       ustate->instance_num == PI_PsngrCtrl ||
       ustate->instance_num == PI_HeartZoom ||
       ustate->instance_num == PI_HeartZoomOut ||
       ustate->instance_num == PI_CrCtrlFade ||
       ustate->instance_num == PI_ZoomToPos ||
       ustate->instance_num == PI_UnusedSlot17 ||
       ustate->instance_num == PI_UnusedSlot18)
        return;

    // Set zoom position
    ustate->zoom_to_pos_x = pos->x.val;
    ustate->zoom_to_pos_y = pos->y.val;

    // Make player zoom to location
    set_user_instance(user, PI_ZoomToPos, 0);
}

int32_t pinstfs_zoom_to_position(NetUserId user, int32_t *n)
{
    struct UserState* ustate = get_user_state(user);
    ustate->controlled_thing_idx = 0;
    ustate->controlled_thing_creatrn = 0;
    ustate->init_flags |= UsrIF_MouseInputDisabled;
    ustate->init_flags |= UsrIF_KeyboardInputDisabled;
    ustate->instance_remain_turns = zoom_to_position_turns(get_user_state(user));
    set_view_position(&ustate->dungeon_camera.x, &ustate->dungeon_camera.y, ustate->zoom_to_pos_x, ustate->zoom_to_pos_y);
    if (is_local_user(user) && !is_observer_camera_active()) {
        move_local_camera_to_position(ustate->zoom_to_pos_x, ustate->zoom_to_pos_y);
    }
    return 0;
}

int32_t pinstfm_zoom_to_position(NetUserId user, int32_t *n)
{
    return 0;
}

int32_t pinstfe_zoom_to_position(NetUserId user, int32_t *n)
{
    struct UserState* ustate = get_user_state(user);
    ustate->init_flags &= ~UsrIF_MouseInputDisabled;
    ustate->init_flags &= ~UsrIF_KeyboardInputDisabled;
    if ( (ustate->work_state == PSt_CreatrInfo) || (ustate->work_state == PSt_CreatrInfoAll) )
    {
        get_user_state(user)->controlled_thing_idx = ustate->influenced_thing_idx;
    }
    return 0;
}

TbBool begin_user_instance(struct UserState *ustate, int32_t ninum, TbBool force)
{
    int32_t inum = ustate->instance_num;
    if (inum >= PLAYER_INSTANCES_COUNT) {
        inum = 0;
    }
    if ((inum != 0) && (player_instance_info[inum].instance_state == 1) && !force) {
        return false;
    }
    ustate->instance_num = ninum % PLAYER_INSTANCES_COUNT;
    ustate->instance_remain_turns = player_instance_info[ustate->instance_num].length_turns;
    return true;
}

void set_user_instance(NetUserId user, int32_t ninum, TbBool force)
{
    struct UserState *ustate = get_user_state(user);
    if (user_state_invalid(ustate)) {
        return;
    }
    if ((user == OBSERVER_USER) && (ninum == PI_ZoomToPos)) {
        observer_camera_jump(coord_subtile(ustate->zoom_to_pos_x), coord_subtile(ustate->zoom_to_pos_y));
        return;
    }
    if (!begin_user_instance(ustate, ninum, force)) {
        return;
    }
    struct PlayerInstanceInfo* inst_info = &player_instance_info[ustate->instance_num];
    InstncInfo_Func callback = inst_info->start_cb;
    if (callback != NULL) {
        callback(user, &inst_info->start_callback_parameters[0]);
    }
}

void process_user_instance(NetUserId user)
{
    struct PlayerInstanceInfo *inst_info;
    InstncInfo_Func callback;
    struct UserState *ustate = get_user_state(user);
    if (user_state_invalid(ustate) || ustate->instance_num <= 0) {
        return;
    }
    if (!player_exists(get_user_player(user))) {
        return;
    }
    SYNCDBG(16,"Starting for instance %d",(int)ustate->instance_num);
    if (ustate->instance_remain_turns > 0)
    {
        ustate->instance_remain_turns--;
        inst_info = &player_instance_info[ustate->instance_num%PLAYER_INSTANCES_COUNT];
        callback = inst_info->maintain_cb;
        if (callback != NULL) {
            callback(user, &inst_info->maintain_end_callback_parameter);
        }
    }
    if (ustate->instance_remain_turns == 0)
    {
        inst_info = &player_instance_info[ustate->instance_num%PLAYER_INSTANCES_COUNT];
        ustate->instance_num = PI_Unset;
        callback = inst_info->end_cb;
        if (callback != NULL) {
            callback(user, &inst_info->maintain_end_callback_parameter);
        }
    }
}

void process_player_instances(void)
{
    for (NetUserId user = 0; user < MAX_NET_USERS; user++)
        process_user_instance(user);
    SYNCDBG(9,"Finished");
}

void leave_creature_as_controller(NetUserId user, struct Thing *thing)
{
    struct PlayerInfo *player = get_user_player(user);
    struct UserState* ustate = get_user_state(user);
    SYNCDBG(7,"Starting for player %d within %s index %d",(int)player->id_number,thing_model_name(thing),(int)thing->index);
    if (((thing->owner != player->id_number) && (ustate->work_state != PSt_FreeCtrlDirect))
      || (thing->index != ustate->controlled_thing_idx))
    {
        set_user_instance(user, PI_Unset, false);
        set_user_view_type(user, PVT_DungeonTop);
        set_user_lens(user, 0);
        ustate->init_flags &= ~UsrIF_CreaturePassengerMode;
        update_local_view(user, false);
        ustate->dungeon_camera.x = subtile_coord_center(game.map_subtiles_x/2);
        ustate->dungeon_camera.y = subtile_coord_center(game.map_subtiles_y/2);
        sync_local_camera(user);
        clear_selected_thing(ustate);
        return;
    }
    clear_selected_thing(ustate);
    set_user_view_type(user, PVT_DungeonTop);
    set_user_lens(user, 0);
    thing->alloc_flags &= ~TAlF_IsControlled;
    thing->rendering_flags &= ~TRF_Invisible;
    ustate->init_flags &= ~UsrIF_CreaturePassengerMode;
    update_local_view(user, false);
    int32_t i = get_user_dungeon_yaw(user);
    struct CreatureModelConfig* crconf = creature_stats_get_from_thing(thing);
    struct CreatureControl* cctrl = creature_control_get_from_thing(thing);
    int32_t k = max(thing->mappos.z.val + get_creature_eye_height(thing), 0);
    ustate->dungeon_camera.x = thing->mappos.x.val + distance_with_angle_to_coord_x(k,i);
    ustate->dungeon_camera.y = thing->mappos.y.val + distance_with_angle_to_coord_y(k,i);
    sync_local_camera(user);
    if (thing->class_id == TCls_Creature)
    {
        // A creature carried by a co-user stays in their hand
        if (!thing_is_picked_up(thing)) {
            set_start_state(thing);
        }
        cctrl->max_speed = calculate_correct_creature_maxspeed(thing);
        if ((cctrl->creature_state_flags & TF2_Spectator) != 0) {
          delete_thing_structure(thing, 0);
        } else {
          disband_creatures_group(thing);
        }
    }
    if ((thing->light_id != 0) && (!crconf->illuminated) && (!creature_under_spell_effect(thing, CSAfF_Light)))
    {
        light_delete_light(thing->light_id);
        thing->light_id = 0;
    }
}

void leave_creature_as_passenger(NetUserId user, struct Thing *thing)
{
  struct PlayerInfo *player = get_user_player(user);
  struct UserState* ustate = get_user_state(user);
  SYNCDBG(7,"Starting for player %d within %s index %d",(int)player->id_number,thing_model_name(thing),(int)thing->index);
  if (((thing->owner != player->id_number) && (ustate->work_state != PSt_FreeCtrlPassngr))
    || (thing->index != ustate->controlled_thing_idx))
  {
    set_user_instance(user, PI_Unset, false);
    set_user_view_type(user, PVT_DungeonTop);
    ustate->init_flags &= ~UsrIF_CreaturePassengerMode;
    update_local_view(user, false);
    ustate->dungeon_camera.x = subtile_coord_center(game.map_subtiles_x/2);
    ustate->dungeon_camera.y = subtile_coord_center(game.map_subtiles_y/2);
    sync_local_camera(user);
    clear_selected_thing(ustate);
    return;
  }
  set_user_view_type(user, PVT_DungeonTop);
  thing->rendering_flags &= ~TRF_Invisible;
  ustate->init_flags &= ~UsrIF_CreaturePassengerMode;
  update_local_view(user, false);
  int32_t i = get_user_dungeon_yaw(user);
  long k = thing->mappos.z.val + get_creature_eye_height(thing);
  ustate->dungeon_camera.x = thing->mappos.x.val + distance_with_angle_to_coord_x(k,i);
  ustate->dungeon_camera.y = thing->mappos.y.val + distance_with_angle_to_coord_y(k,i);
  sync_local_camera(user);
  clear_selected_thing(ustate);
}

TbBool thing_is_possessed(const struct Thing *thing)
{
    return user_controls_thing(ANY_USER, thing, UCT_Direct | UCT_Passenger | UCT_Other | UCT_PossessionEntryZoom);
}

TbBool leave_user_controlled_creature(NetUserId user)
{
    struct Thing *thing = thing_get(get_user_state(user)->controlled_thing_idx);
    switch (get_user_view_type(user))
    {
    case PVT_CreatureContrl:
        leave_creature_as_controller(user, thing);
        return true;
    case PVT_CreaturePasngr:
        leave_creature_as_passenger(user, thing);
        return true;
    }
    return false;
}

/**
 * Starts the leave instance for the creature the user is possessing (or is
 * zooming to possess), matching the normal possession exit packets.
 * Returns true if a leave instance was started.
 */
TbBool start_leave_controlled_creature(NetUserId user)
{
    struct UserState *ustate = get_user_state(user);
    if (user_state_invalid(ustate))
        return false;
    // During the possession entry zoom the creature is not controlled yet,
    // it is only in influenced_thing_idx. controlled_thing_idx can then still
    // hold a previously queried creature (switching from a query state to a
    // possession state preserves the selection), so preserve the influenced
    // entry target instead of overwriting it with the queried creature.
    const TbBool in_possession_entry = ((ustate->instance_num == PI_DirctCtrl) || (ustate->instance_num == PI_PsngrCtrl));
    if (!in_possession_entry && (ustate->controlled_thing_idx != 0))
    {
        ustate->influenced_thing_idx = ustate->controlled_thing_idx;
        ustate->influenced_thing_creation = ustate->controlled_thing_creatrn;
    }
    switch (ustate->view_type)
    {
    case PVT_CreatureContrl:
    {
        struct Thing *thing = thing_get(ustate->controlled_thing_idx);
        if (!thing_is_invalid(thing))
        {
            struct CreatureControl *cctrl = creature_control_get_from_thing(thing);
            if (!creature_control_invalid(cctrl))
            {
                struct Thing *dragtng = thing_get(cctrl->dragtng_idx);
                if (!thing_is_invalid(dragtng))
                {
                    creature_drop_dragged_object(thing, dragtng);
                }
            }
        }
        set_user_instance(user, PI_DirctCtLeave, true);
        return true;
    }
    case PVT_CreaturePasngr:
        set_user_instance(user, PI_PsngrCtLeave, true);
        return true;
    default:
        break;
    }
    switch (ustate->instance_num)
    {
    case PI_DirctCtrl:
        set_user_instance(user, PI_DirctCtLeave, true);
        return true;
    case PI_PsngrCtrl:
        set_user_instance(user, PI_PsngrCtLeave, true);
        return true;
    default:
        break;
    }
    return false;
}

static TbBool user_controls_thing_now(NetUserId user, const struct Thing *thing, uint32_t uct_flags)
{
    const struct UserState* ustate = get_user_state(user);
    if (user_state_invalid(ustate))
        return false;
    if ((uct_flags & UCT_Selected) && thing->index == ustate->controlled_thing_idx)
        return true;
    if (ustate->instance_num == PI_DirctCtrl || ustate->instance_num == PI_PsngrCtrl)
    {
        const uint32_t entry_flag = (ustate->instance_num == PI_DirctCtrl) ? UCT_Direct : UCT_Passenger;
        return (uct_flags & UCT_PossessionEntryZoom) && (uct_flags & entry_flag) && thing->index == ustate->influenced_thing_idx;
    }
    const TbBool direct = ustate->work_state == PSt_CtrlDirect || ustate->work_state == PSt_FreeCtrlDirect;
    const TbBool passenger = ustate->work_state == PSt_CtrlPassngr || ustate->work_state == PSt_FreeCtrlPassngr;
    if ((direct && (uct_flags & UCT_Direct)) || (passenger && (uct_flags & UCT_Passenger)))
    {
        switch (ustate->instance_num)
        {
        case PI_DirctCtLeave:
        case PI_PsngrCtLeave:
        case PI_ZoomToPos:
            return false;
        }
        return (thing->index == ustate->controlled_thing_idx);
    }
    if (!direct && !passenger && (uct_flags & UCT_Other) && ustate->view_type == PVT_CreatureContrl)
        return (thing->index == ustate->controlled_thing_idx);
    return false;
}

NetUserId get_user_controlling_thing(const struct Thing *thing, uint32_t uct_flags)
{
    if (!thing_exists(thing))
        return -1;
    for (NetUserId user = 0; user < MAX_NET_USERS; user++)
    {
        if (user_present(user) && user_controls_thing_now(user, thing, uct_flags))
            return user;
    }
    return -1;
}

TbBool thing_controlled_by_other_user(NetUserId user, const struct Thing *thing, uint32_t uct_flags)
{
    if (!thing_exists(thing))
        return false;
    for (NetUserId other = 0; other < MAX_NET_USERS; other++)
    {
        if ((other != user) && user_present(other) && user_controls_thing_now(other, thing, uct_flags))
            return true;
    }
    return false;
}

TbBool user_controls_thing(NetUserId user, const struct Thing *thing, uint32_t uct_flags)
{
    if (user == ANY_USER)
        return get_user_controlling_thing(thing, uct_flags) >= 0;
    if (!thing_exists(thing))
        return false;
    return user_controls_thing_now(user, thing, uct_flags);
}

TbBool set_selected_thing_f(struct UserState *ustate, struct Thing *thing, const char *func_name)
{
    if (thing_exists(thing))
    {
        ustate->controlled_thing_idx = thing->index;
        ustate->controlled_thing_creatrn = thing->creation_turn;
        return true;
    }
    ERRORLOG("%s: Cannot select %s index %d",func_name,thing_model_name(thing),(int)thing->index);
    return false;
}

TbBool set_selected_creature_f(struct UserState *ustate, struct Thing *thing, const char *func_name)
{
    if (thing_is_creature(thing))
    {
        ustate->controlled_thing_idx = thing->index;
        ustate->controlled_thing_creatrn = thing->creation_turn;
        return true;
    }
    ERRORLOG("%s: Cannot select %s index %d",func_name,thing_model_name(thing),(int)thing->index);
    return false;
}

TbBool clear_selected_thing(struct UserState *ustate)
{
    ustate->controlled_thing_idx = 0;
    ustate->controlled_thing_creatrn = 0;
    return true;
}

/** Builds room for the given player at given coords.
 * Takes money from dungeon, builds the room and updates stats.
 * Makes proper sound messages on failure.
 *
 * @param stl_x Target X coord to build on.
 * @param stl_y Target Y coord to build on.
 * @param plyr_idx Player owning the room.
 * @param rkind Kind of the room.
 * @return Returns room struct, or invalid room on error.
 */
struct Room *player_build_room_at(MapSubtlCoord stl_x, MapSubtlCoord stl_y, PlayerNumber plyr_idx, NetUserId user, RoomKind rkind, int slabs_left)
{
    struct PlayerInfo* player = get_player(plyr_idx);
    struct Dungeon* dungeon = get_players_dungeon(player);
    struct RoomConfigStats* roomst = get_room_kind_stats(rkind);
    // Check if we are allowed to build the room
    if (!is_room_available(plyr_idx, rkind)) {
        // It shouldn't be possible to select unavailable room
        WARNLOG("Player %d tried to build %s which is unavailable at (%d,%d)",(int)plyr_idx,room_code_name(rkind),(int)stl_x,(int)stl_y);
        play_action_sample(plyr_idx, user, snd_refusal);
        return INVALID_ROOM;
    }
    if (!can_build_room_at_slab(plyr_idx, rkind, subtile_slab(stl_x), subtile_slab(stl_y))) {
        // It shouldn't be possible to select unavailable room
        WARNLOG("Player %d tried to build %s on a forbidden subtile (%d,%d)",(int)plyr_idx,
            room_code_name(rkind),(int)stl_x,(int)stl_y);
        if (is_local_action(plyr_idx, user)) {
            if (!get_local_user_state()->roomspace.is_active)
            {
                play_non_3d_sample(snd_refusal);
            }
        }
        return INVALID_ROOM;
    }
    // Check if there's a place for new room
    if (!i_can_allocate_free_room_structure())
    {
      play_action_sample(plyr_idx, user, snd_refusal);
      return INVALID_ROOM;
    }
    if (slabs_left < 1)
        slabs_left = 1;
    if (dungeon->total_money_owned >= roomst->cost * slabs_left)
    {
        if (take_money_from_dungeon(plyr_idx, roomst->cost, 1) < 0)
        {
            output_player_message(player->id_number, SMsg_GoldNotEnough, 0);
            return INVALID_ROOM;
        }
    }
    else
    {
        output_player_message(player->id_number, SMsg_GoldNotEnough, 0);
        return INVALID_ROOM;
    }
    struct Room* room = place_room(plyr_idx, rkind, stl_x, stl_y);
    if (!room_is_invalid(room))
    {
        if (room_role_matches(rkind, RoRoF_PassWater | RoRoF_PassLava | RoRoF_PassAbyss))
        {
            if ((player->allocflags & PlaF_CompCtrl) != 0)
            {
                //Computer players need sight to build more bridge tiles
                set_explored_around(subtile_slab(stl_x), subtile_slab(stl_y), plyr_idx);
            }
            dungeon->lvstats.bridges_built++;
        }
      if (is_local_action(plyr_idx, user)) {
          play_non_3d_sample(snd_tile_place);
          if (slabs_left > 2) // more slabs follow this one
          {
              play_non_3d_sample(snd_larg_tile_down);
              play_non_3d_sample(snd_larg_tile_up);
          }
      }
    }
    return room;
}

TbBool player_place_trap_without_check_at(MapSubtlCoord stl_x, MapSubtlCoord stl_y, PlayerNumber plyr_idx, NetUserId user, ThingModel tngmodel, TbBool free)
{
    struct TrapConfigStats* trap_cfg = get_trap_model_stats(tngmodel);
    struct Coord3d pos;
    if (trap_cfg->place_on_subtile)
    {
        set_coords_to_subtile_center(&pos, stl_x, stl_y, 1);
    }
    else
    {
        set_coords_to_slab_center(&pos, subtile_slab(stl_x), subtile_slab(stl_y));
    }
    delete_room_slabbed_objects(get_slab_number(subtile_slab(stl_x), subtile_slab(stl_y)));
    struct Thing* traptng = create_trap(&pos, tngmodel, plyr_idx);
    if (thing_is_invalid(traptng))
    {
        return false;
    }
    traptng->mappos.z.val = get_thing_height_at(traptng, &traptng->mappos);
    traptng->trap.revealed = 0;
    struct Dungeon* dungeon = get_players_num_dungeon(plyr_idx);
    if (free)
    {
        rearm_trap(traptng);
        if (!dungeon_invalid(dungeon))
            dungeon->lvstats.traps_armed++;
    }
    else
    {
        remove_workshop_item_from_amount_placeable(plyr_idx, TCls_Trap, tngmodel);
        if (placing_offmap_workshop_item(plyr_idx, TCls_Trap, tngmodel))
        {
            remove_workshop_item_from_amount_stored(plyr_idx, TCls_Trap, tngmodel, WrkCrtF_NoStored);
            rearm_trap(traptng);
            if (!dungeon_invalid(dungeon))
                dungeon->lvstats.traps_armed++;
        }
        else if (trap_cfg->instant_placement)
        {
            remove_workshop_item_from_amount_stored(plyr_idx, TCls_Trap, tngmodel, WrkCrtF_NoOffmap);
            remove_workshop_object_from_player(plyr_idx, trap_crate_object_model(tngmodel));
            rearm_trap(traptng);
            if (!dungeon_invalid(dungeon))
                dungeon->lvstats.traps_armed++;
        }
    }
    if (!dungeon_invalid(dungeon))
        dungeon->camera_deviate_jump = 192;
    play_action_sample(plyr_idx, user, trap_cfg->place_sound_idx);

    lua_on_trap_placed(traptng);
    return true;
}

TbBool player_place_trap_at(MapSubtlCoord stl_x, MapSubtlCoord stl_y, PlayerNumber plyr_idx, NetUserId user, ThingModel tngmodel)
{
    if (!is_trap_placeable(plyr_idx, tngmodel))
    {
        SYNCDBG(7,"Player %d tried to build %s but has none to place", (int)plyr_idx, trap_code_name(tngmodel));
        return false;
    }
    return player_place_trap_without_check_at(stl_x, stl_y, plyr_idx, user, tngmodel, false);
}

TbBool player_place_door_without_check_at(MapSubtlCoord stl_x, MapSubtlCoord stl_y, PlayerNumber plyr_idx, NetUserId user, ThingModel tngmodel, TbBool free)
{
    unsigned char orient = find_door_angle(stl_x, stl_y, plyr_idx);
    struct Coord3d pos;
    set_coords_to_slab_center(&pos, subtile_slab(stl_x), subtile_slab(stl_y));
    struct Thing *door = create_door(&pos, tngmodel, orient, plyr_idx, 0);
    if (thing_is_invalid(door))
    {
        return false;
    }
    do_slab_efficiency_alteration(subtile_slab(stl_x), subtile_slab(stl_y));
    struct Dungeon* dungeon = get_players_num_dungeon(plyr_idx);
    if (!free)
    {
        int crate_source = remove_workshop_item_from_amount_stored(plyr_idx, TCls_Door, tngmodel, WrkCrtF_Default);
        switch (crate_source)
        {
        case WrkCrtS_Offmap:
            remove_workshop_item_from_amount_placeable(plyr_idx, TCls_Door, tngmodel);
            break;
        case WrkCrtS_Stored:
            remove_workshop_item_from_amount_placeable(plyr_idx, TCls_Door, tngmodel);
            remove_workshop_object_from_player(plyr_idx, door_crate_object_model(tngmodel));
            break;
        default:
            if (!dungeon_invalid(dungeon))
            {
                WARNLOG("Placeable door %s amount for player %d was incorrect; fixed", door_code_name(tngmodel), (int)dungeon->owner);
                dungeon->mnfct_info.door_amount_placeable[tngmodel] = 0;
            }
            break;
        }
    }
    if (!dungeon_invalid(dungeon))
        dungeon->camera_deviate_jump = 192;
    play_action_sample(plyr_idx, user, get_door_model_stats(tngmodel)->place_sound_idx);
    return true;
}

TbBool player_place_door_at(MapSubtlCoord stl_x, MapSubtlCoord stl_y, PlayerNumber plyr_idx, NetUserId user, ThingModel tngmodel)
{
    if (!is_door_placeable(plyr_idx, tngmodel)) {
        SYNCDBG(7,"Player %d tried to build %s but has none to place",(int)plyr_idx,door_code_name(tngmodel));
        return false;
    }
    return player_place_door_without_check_at(stl_x, stl_y, plyr_idx, user, tngmodel, false);
}

long packet_place_door(MapSubtlCoord stl_x, MapSubtlCoord stl_y, PlayerNumber plyr_idx, NetUserId user, ThingModel tngmodel, TbBool allowed)
{
    if (!allowed) {
        play_action_sample(plyr_idx, user, snd_refusal);
        return 0;
    }
    if (!player_place_door_at(stl_x, stl_y, plyr_idx, user, tngmodel)) {
        return 0;
    }
    MapSlabCoord slb_x = subtile_slab(stl_x);
    MapSlabCoord slb_y = subtile_slab(stl_y);
    delete_room_slabbed_objects(get_slab_number(slb_x, slb_y));
    remove_dead_creatures_from_slab(slb_x, slb_y);
    return 1;
}

/******************************************************************************/
