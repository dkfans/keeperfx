/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file lua_base.h
 *     Header file for lua_base.c.
 * @par Purpose:
 *     Console commands
 * @par Comment:
 *     Just a header file - #defines, typedefs, function prototypes etc.
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#ifndef LUATRIGGERS_H
#define LUATRIGGERS_H

#include "globals.h"
#include "bflib_basics.h"

#ifdef __cplusplus
extern "C" {
#endif

struct Thing;
struct Room;

void lua_on_chatmsg(PlayerNumber plyr_idx, const char *msg);
void lua_on_game_start();
void lua_on_game_tick();
void lua_on_game_save();
void lua_on_game_load();
void lua_on_power_cast(PlayerNumber plyr_idx, PowerKind pwkind,unsigned short splevel, MapSubtlCoord stl_x, MapSubtlCoord stl_y, struct Thing *thing);
void lua_on_special_box_activate(PlayerNumber plyr_idx, struct Thing *cratetng);
void lua_on_dungeon_destroyed(PlayerNumber plyr_idx);
void lua_on_creature_death(struct Thing *crtng);
void lua_on_creature_rebirth(struct Thing* crtng);
void lua_on_creature_fell_into_abyss(struct Thing *crtng);
void lua_on_trap_placed(struct Thing *traptng);
void lua_on_object_destroyed(struct Thing* objtng);
void lua_on_apply_damage_to_thing(struct Thing *thing, HitPoints dmg, PlayerNumber dealing_plyr_idx);
void lua_on_level_up(struct Thing *thing);
TbBool lua_on_pick_up(struct Thing* thing, PlayerNumber plyr_idx);
TbBool lua_on_creature_drop(struct Thing* thing, PlayerNumber plyr_idx, struct Coord3d *pos);
void lua_on_creature_landed(struct Thing *crtng, PlayerNumber plyr_idx);
void lua_on_slap(struct Thing* thing, PlayerNumber plyr_idx);
void lua_on_slab_kind_change(MapSlabCoord slb_x, MapSlabCoord slb_y, SlabKind old_slab);
void lua_on_slab_owner_change(MapSlabCoord slb_x, MapSlabCoord slb_y, PlayerNumber old_owner);
void lua_on_room_owner_change(struct Room *room, PlayerNumber old_owner);
void lua_on_shot_hit(struct Thing *shot, struct Thing *shooter, struct Thing *target, MapSubtlCoord next_stl_x, MapSubtlCoord next_stl_y, bool rebound_hit);

#ifdef __cplusplus
}
#endif

#endif
