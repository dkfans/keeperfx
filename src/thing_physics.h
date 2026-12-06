/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file thing_physics.h
 *     Header file for thing_physics.c.
 * @par Purpose:
 *     Implementation of physics functions used for things.
 * @par Comment:
 *     Just a header file - #defines, typedefs, function prototypes etc.
 * @author   Tomasz Lis
 * @date     25 Mar 2009 - 02 Mar 2011
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#ifndef DK_TNGPHYSICS_H
#define DK_TNGPHYSICS_H

#include "bflib_basics.h"
#include "globals.h"

#ifdef __cplusplus
extern "C" {
#endif
/******************************************************************************/
#define MAX_VELOCITY 256
#define CREATURE_FALL_ACCELERATION 32
#define CREATURE_TERMINAL_VELOCITY (MAX_VELOCITY - CREATURE_FALL_ACCELERATION)
/******************************************************************************/
#pragma pack(1)

struct Thing;
struct Dungeon;
struct ComponentVector;

#pragma pack()
/******************************************************************************/
void destroy_thing(struct Thing* thing);
TbBool thing_touching_floor(const struct Thing *thing);
TbBool thing_touching_flight_altitude(const struct Thing *thing);
TbBool thing_has_landed(const struct Thing *thing);
TbBool thing_above_flight_altitude(const struct Thing* thing);

TbBool thing_on_thing_at(const struct Thing *firstng, const struct Coord3d *pos, const struct Thing *sectng);
TbBool things_collide_while_first_moves_to(const struct Thing *firstng, const struct Coord3d *dstpos, const struct Thing *sectng);
TbBool cross_x_boundary_first(const struct Coord3d *pos1, const struct Coord3d *pos2);
TbBool cross_y_boundary_first(const struct Coord3d *pos1, const struct Coord3d *pos2);

void slide_thing_against_wall_at(struct Thing *thing, struct Coord3d *pos, long blocked_flags);
void bounce_thing_off_wall_at(struct Thing *thing, struct Coord3d *pos, long blocked_flags);
TbBool get_thing_next_position(struct Coord3d *pos, const struct Thing *thing);
void remove_relevant_forces_from_thing_after_slide(struct Thing *thing, struct Coord3d *pos, long a3);
void apply_transitive_velocity_to_thing(struct Thing *thing, struct ComponentVector *veloc);
TbBool positions_equivalent(const struct Coord3d *pos_a, const struct Coord3d *pos_b);
TbBool creature_cannot_move_directly_to(struct Thing *thing, struct Coord3d *pos);
void creature_set_speed(struct Thing *thing, long speed);

long get_thing_height_at(const struct Thing *thing, const struct Coord3d *pos);
long get_thing_height_at_with_radius(const struct Thing *thing, const struct Coord3d *pos, unsigned long radius);
long get_thing_height_at_xy(const struct Thing *thing, const struct Coord3d *pos);
long get_thing_height_at_xy_with_radius(const struct Thing *thing, const struct Coord3d *pos, unsigned long radius);
long thing_in_wall_at(const struct Thing *thing, const struct Coord3d *pos);
long thing_in_wall_at_with_radius(const struct Thing *thing, const struct Coord3d *pos, unsigned long radius);
TbBool creature_can_pass_through_wall_at(const struct Thing *thing, const struct Coord3d *pos);
int32_t get_blocked_flags_at(const struct Thing *thing, const struct Coord3d *pos, TbBool (*blocked_at)(const struct Thing *thing, const struct Coord3d *pos, const struct Thing *obstacle), const struct Thing *obstacle);
extern MapSubtlDelta barrier_search_margin;
extern uint32_t configured_barrier_collision_flags;
TbBool barrier_blocks(const struct Thing *barrier, uint32_t collision_flag);
TbBool barrier_blocks_line_to_thing(const struct Coord3d *frpos, const struct Thing *target, uint32_t collision_flag);
TbBool barrier_blocks_sight_between(const struct Thing *viewer, const struct Thing *target);
MapCoordDelta get_combat_distance_to_barrier(const struct Thing *creatng, const struct Thing *barrier);
NavColour get_barrier_navigation_colour_at(MapSubtlCoord stl_x, MapSubtlCoord stl_y);
void refresh_barrier_search_margin(void);
void update_navigation_around_barrier(const struct Thing *thing);
void update_navigation_around_all_barriers(void);
void update_navigation_around_model(ThingClass class_id, ThingModel model, uint32_t old_collision_flags, MapCoordDelta old_size_xy);
struct Thing *slide_creature_against_barrier_at(struct Thing *creatng, struct Coord3d *pos);
struct Thing *get_barrier_blocking_creature_at(const struct Thing *creatng, const struct Coord3d *pos);
TbBool creature_in_barrier_at(const struct Thing *creatng, const struct Coord3d *pos);
long get_floor_height_under_thing_at(const struct Thing *thing, const struct Coord3d *pos);
long get_ceiling_height_above_thing_at(const struct Thing *thing, const struct Coord3d *pos);
void get_floor_and_ceiling_height_under_thing_at(const struct Thing *thing,
    const struct Coord3d *pos, MapCoord *floor_height_cor, MapCoord *ceiling_height_cor);
TbBool thing_is_exempt_from_z_axis_clipping(const struct Thing *thing);
MapCoord push_thingz_against_wall_at(const struct Thing *thing, const struct Coord3d *pos);
TbBool position_over_floor_level(const struct Thing* thing, const struct Coord3d* pos);
TbBool thing_can_traverse_abyss_at(const struct Thing *thing, MapSubtlCoord stl_x, MapSubtlCoord stl_y);
TbBool map_is_solid_at_height(MapSubtlCoord stl_x, MapSubtlCoord stl_y, MapCoord height_beg, MapCoord height_end);
TbBool move_object_to_nearest_free_position(struct Thing *thing);
void apply_thing_pushes_to_velocity(struct Thing *thing);
void apply_thing_drag_and_gravity(struct Thing *thing);
TbBool thing_starts_falling_into_abyss(const struct Thing *thing);
void clear_thing_acceleration(struct Thing* thing);
void clear_thing_velocity(struct Thing* thing);
/******************************************************************************/
#ifdef __cplusplus
}
#endif
#endif
