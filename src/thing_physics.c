/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file thing_physics.c
 *     Implementation of physics functions used for things.
 * @par Purpose:
 *     Functions to move things, with acceleration, speed and bouncing/sliding
 *     on walls.
 * @par Comment:
 *     None.
 * @author   Tomasz Lis
 * @date     25 Mar 2009 - 02 Mar 2011
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "thing_physics.h"

#include "globals.h"
#include "bflib_basics.h"
#include "thing_creature.h"
#include "thing_effects.h"
#include "thing_data.h"
#include "thing_shots.h"
#include "thing_stats.h"
#include "thing_list.h"
#include "thing_navigate.h"
#include "thing_objects.h"
#include "thing_traps.h"
#include "creature_control.h"
#include "config_creature.h"
#include "config_objects.h"
#include "config_trapdoor.h"
#include "player_data.h"
#include "player_instances.h"
#include "ariadne.h"
#include "ariadne_update.h"
#include "config_terrain.h"
#include "engine_camera.h"
#include "map_data.h"
#include "map_columns.h"
#include "map_blocks.h"
#include "map_utils.h"
#include "game_legacy.h"
#include "post_inc.h"

#ifdef __cplusplus
extern "C" {
#endif
/******************************************************************************/


/******************************************************************************/

void destroy_thing(struct Thing* thing)
{
    switch (thing->class_id) {
        case TCls_Door:
        {
            destroy_door(thing);
            break;
        }
        case TCls_Effect:
        {
            destroy_effect_thing(thing);
            break;
        }
        case TCls_Object:
        {
            destroy_object(thing);
            break;
        }
        case TCls_DeadCreature: {
            if (flag_is_set(thing->alloc_flags, TAlF_IsControlled)) {
                prepare_to_controlled_creature_death(thing);
            }
            delete_thing_structure(thing, 0);
            break;
        }
        default:
        {
            delete_thing_structure(thing, 0);
        }
    }
}

TbBool thing_touching_floor(const struct Thing *thing)
{
    return (thing->floor_height == thing->mappos.z.val) && !subtile_has_abyss_on_top(thing->mappos.x.stl.num, thing->mappos.y.stl.num);
}

TbBool thing_touching_flight_altitude(const struct Thing *thing)
{
    if (thing->veloc_push_add.z.val != 0) {
        return false;
    }
    int floor_height = get_floor_height_under_thing_at(thing, &thing->mappos);
    return (thing->mappos.z.val >= floor_height + 16*NORMAL_FLYING_ALTITUDE/17)
        && (thing->mappos.z.val <= floor_height + 19*NORMAL_FLYING_ALTITUDE/17);
}

TbBool thing_has_landed(const struct Thing *thing)
{
    if (thing_touching_floor(thing)) {
        return true;
    }
    return flag_is_set(thing->movement_flags, TMvF_Flying) && thing_touching_flight_altitude(thing);
}

TbBool thing_above_flight_altitude(const struct Thing* thing)
{
    int floor_height = get_floor_height_under_thing_at(thing, &thing->mappos);
    return (thing->mappos.z.val > floor_height + 19 * NORMAL_FLYING_ALTITUDE / 17);
}

void slide_thing_against_wall_at(struct Thing *thing, struct Coord3d *pos, long blocked_flags)
{
  MapCoord x_thing;
  MapCoord sizexy;
  MapCoord x_pos;
  MapCoord y_thing;
  MapCoord y_pos;
  switch ( blocked_flags )
  {
    case SlbBloF_WalledX:
      x_thing = thing->mappos.x.val;
      sizexy = thing_nav_sizexy(thing)/2;
      x_pos = pos->x.val;
      if ( x_pos != x_thing )
      {
        if ( x_pos > x_thing )
        {
          pos->x.val = ((x_pos + sizexy) & 0xFFFFFF00) - sizexy - 1;
          return;
        }
        x_thing = (((x_pos - sizexy) & 0xFFFFFF00) + sizexy + COORD_PER_STL);
      }
      pos->x.val = x_thing;
      break;
    case SlbBloF_WalledY:
      y_thing = thing->mappos.y.val;
      sizexy =  thing_nav_sizexy(thing)/2;
      y_pos = pos->y.val;
      if ( y_thing != y_pos )
      {
        if ( y_thing < y_pos )
        {
          pos->y.val = ((y_pos + sizexy) & 0xFFFFFF00) - sizexy - 1;
          return;
        }
        y_thing = (((y_pos - sizexy) & 0xFFFFFF00) + sizexy + COORD_PER_STL);
      }
      pos->y.val = y_thing;
      break;
    case SlbBloF_WalledX|SlbBloF_WalledY:
      x_thing = thing->mappos.x.val;
      sizexy =  thing_nav_sizexy(thing)/2;
      x_pos = pos->x.val;
      if ( x_pos != x_thing )
      {
        if ( x_pos <= x_thing )
          x_thing = (((x_pos - sizexy) & 0xFFFFFF00) + sizexy + COORD_PER_STL);
        else
          x_thing = (((sizexy + x_pos) & 0xFFFFFF00) - sizexy - 1);
      }
      y_thing = thing->mappos.y.val;
      y_pos = pos->y.val;
      if ( y_pos != y_thing )
      {
        if ( y_pos <= y_thing )
          y_thing = (((y_pos - sizexy) & 0xFFFFFF00) + sizexy + COORD_PER_STL);
        else
          y_thing = (((sizexy + y_pos) & 0xFFFFFF00) - sizexy - 1);
      }
      pos->x.val = x_thing;
      pos->y.val = y_thing;
      break;
    case SlbBloF_WalledZ:
      pos->z.val = push_thingz_against_wall_at(thing, pos);
      break;
    case SlbBloF_WalledZ|SlbBloF_WalledX:
      x_thing = thing->mappos.x.val;
      sizexy =  thing_nav_sizexy(thing)/2;
      x_pos = pos->x.val;
      if ( x_pos != x_thing )
      {
        if ( x_pos <= x_thing )
          x_thing = (((x_pos - sizexy) & 0xFFFFFF00) + sizexy + COORD_PER_STL);
        else
          x_thing = (((sizexy + x_pos) & 0xFFFFFF00) - sizexy - 1);
      }
      pos->x.val = x_thing;
      pos->z.val = push_thingz_against_wall_at(thing, pos);
      break;
    case SlbBloF_WalledZ|SlbBloF_WalledY:
      y_thing = thing->mappos.y.val;
      sizexy =  thing_nav_sizexy(thing)/2;
      y_pos = pos->y.val;
      if ( y_thing != y_pos )
      {
        if ( y_thing >= y_pos )
          y_thing = (((y_pos - sizexy) & 0xFFFFFF00) + sizexy + COORD_PER_STL);
        else
          y_thing = (((y_pos + sizexy) & 0xFFFFFF00) - sizexy - 1);
      }
      pos->y.val = y_thing;
      pos->z.val = push_thingz_against_wall_at(thing, pos);
      break;
    case SlbBloF_WalledX|SlbBloF_WalledY|SlbBloF_WalledZ:
      x_thing = thing->mappos.x.val;
      sizexy =  thing_nav_sizexy(thing)/2;
      x_pos = pos->x.val;
      if ( x_pos != x_thing )
      {
        if ( x_pos <= x_thing )
          x_thing = (((x_pos - sizexy) & 0xFFFFFF00) + sizexy + COORD_PER_STL);
        else
          x_thing = (((sizexy + x_pos) & 0xFFFFFF00) - sizexy - 1);
      }
      y_pos = pos->y.val;
      y_thing = thing->mappos.y.val;
      if ( y_pos != y_thing )
      {
        if ( y_pos <= y_thing )
          y_thing = (((y_pos - sizexy) & 0xFFFFFF00) + sizexy + COORD_PER_STL);
        else
          y_thing = (((sizexy + y_pos) & 0xFFFFFF00) - sizexy - 1);
      }
      pos->x.val = x_thing;
      pos->y.val = y_thing;
      pos->z.val = push_thingz_against_wall_at(thing, pos);
      break;
    default:
      return;
  }
}

void bounce_thing_off_wall_at(struct Thing *thing, struct Coord3d *pos, long blocked_flags)
{
  MapCoordDelta x = thing->veloc_base.x.val;
  MapCoordDelta y = thing->veloc_base.y.val;
  MapCoordDelta z = thing->veloc_base.z.val;
  int i;
  switch ( blocked_flags )
  {
    case SlbBloF_WalledX:
      pos->x.val = thing->mappos.x.val;
      thing->veloc_base.x.val = -(x * thing->bounce_angle / DEGREES_22_5);
      i = DEGREES_45 - thing->inertia_floor;
      thing->veloc_base.y.val = i * thing->veloc_base.y.val / COORD_PER_STL;
      thing->veloc_base.z.val = i * thing->veloc_base.z.val / COORD_PER_STL;
      break;
    case SlbBloF_WalledY:
      pos->y.val = thing->mappos.y.val;
      thing->veloc_base.y.val = -(y * thing->bounce_angle / DEGREES_22_5);
      i = DEGREES_45 - thing->inertia_floor;
      thing->veloc_base.x.val = i * thing->veloc_base.x.val / COORD_PER_STL;
      thing->veloc_base.z.val = i * thing->veloc_base.z.val / COORD_PER_STL;
      break;
    case SlbBloF_WalledX|SlbBloF_WalledY:
      pos->x.val = thing->mappos.x.val;
      pos->y.val = thing->mappos.y.val;
      i = thing->bounce_angle;
      thing->veloc_base.x.val = -(i * x / DEGREES_22_5);
      thing->veloc_base.y.val = -(i * y / DEGREES_22_5);
      break;
    case SlbBloF_WalledZ:
      pos->z.val = thing->mappos.z.val;
      thing->veloc_base.z.val = -(z * thing->bounce_angle / DEGREES_22_5);
      i = DEGREES_45 - thing->inertia_floor;
      thing->veloc_base.x.val = i * thing->veloc_base.x.val / COORD_PER_STL;
      thing->veloc_base.y.val = i * thing->veloc_base.y.val / COORD_PER_STL;
      break;
    case SlbBloF_WalledZ|SlbBloF_WalledX:
      pos->z.val = thing->mappos.z.val;
      pos->x.val = thing->mappos.x.val;
      i = thing->bounce_angle;
      thing->veloc_base.x.val = -(i * x / DEGREES_22_5);
      thing->veloc_base.z.val = -(i * z / DEGREES_22_5);
      break;
    case SlbBloF_WalledZ|SlbBloF_WalledY:
      pos->y.val = thing->mappos.y.val;
      pos->z.val = thing->mappos.z.val;
      i = thing->bounce_angle;
      thing->veloc_base.y.val = -(i * y / DEGREES_22_5);
      int n = i * y;
      int j = thing->inertia_floor;
      int k = thing->veloc_base.x.val;
      thing->veloc_base.z.val = -(n / DEGREES_22_5);
      thing->veloc_base.x.val = k * (DEGREES_45 - j) / DEGREES_45;
      break;
    case SlbBloF_WalledX|SlbBloF_WalledY|SlbBloF_WalledZ:
      pos->x.val = thing->mappos.x.val;
      pos->y.val = thing->mappos.y.val;
      pos->z.val = thing->mappos.z.val;
      i = thing->bounce_angle;
      thing->veloc_base.x.val = -(i * x / DEGREES_22_5);
      thing->veloc_base.y.val = -(i * y / DEGREES_22_5);
      thing->veloc_base.z.val = -(i * z / DEGREES_22_5);
      break;
    default:
      return;
  }
}

void remove_relevant_forces_from_thing_after_slide(struct Thing *thing, struct Coord3d *pos, long blocked_flags)
{
    switch (blocked_flags)
    {
    case SlbBloF_WalledX:
        thing->veloc_base.x.val = 0;
        break;
    case SlbBloF_WalledY:
        thing->veloc_base.y.val = 0;
        break;
    case SlbBloF_WalledX|SlbBloF_WalledY:
        thing->veloc_base.x.val = 0;
        thing->veloc_base.y.val = 0;
        break;
    case SlbBloF_WalledZ:
        thing->veloc_base.z.val = 0;
        break;
    case SlbBloF_WalledX|SlbBloF_WalledZ:
        thing->veloc_base.x.val = 0;
        thing->veloc_base.z.val = 0;
        break;
    case SlbBloF_WalledY|SlbBloF_WalledZ:
        thing->veloc_base.y.val = 0;
        thing->veloc_base.z.val = 0;
        break;
    case SlbBloF_WalledX|SlbBloF_WalledY|SlbBloF_WalledZ:
        thing->veloc_base.x.val = 0;
        thing->veloc_base.y.val = 0;
        thing->veloc_base.z.val = 0;
        break;
    }
}

TbBool positions_equivalent(const struct Coord3d *pos_a, const struct Coord3d *pos_b)
{
    if (pos_a->x.val != pos_b->x.val)
        return false;
    if (pos_a->y.val != pos_b->y.val)
        return false;
    if (pos_a->z.val != pos_b->z.val)
        return false;
    return true;
}

void creature_set_speed(struct Thing *thing, long speed)
{
    struct CreatureControl* cctrl = creature_control_get_from_thing(thing);
    if (speed < -MAX_VELOCITY)
    {
        cctrl->move_speed = -MAX_VELOCITY;
    } else
    if (speed > MAX_VELOCITY)
    {
        cctrl->move_speed = MAX_VELOCITY;
    } else
    {
        cctrl->move_speed = speed;
    }
    cctrl->creature_control_flags |= CCFlg_MoveY;
}

TbBool cross_x_boundary_first(const struct Coord3d *pos1, const struct Coord3d *pos2)
{
    int mul_x;
    int mul_y;
    int delta_x = pos2->x.val - (int)pos1->x.val;
    int delta_y = pos2->y.val - (int)pos1->y.val;
    if (delta_x < 0)
    {
        mul_x = pos1->x.stl.pos;
  } else {
      mul_x = 255 - (int)pos1->x.stl.pos;
  }
  if ( delta_y < 0 ) {
      mul_y = pos1->y.stl.pos;
  } else {
      mul_y = 255 - (int)pos1->y.stl.pos;
  }
  return abs(delta_x * mul_y) > abs(mul_x * delta_y);
}

TbBool cross_y_boundary_first(const struct Coord3d *pos1, const struct Coord3d *pos2)
{
    int mul_x;
    int mul_y;
    int delta_x = pos2->x.val - (int)pos1->x.val;
    int delta_y = pos2->y.val - (int)pos1->y.val;
    if (delta_x < 0)
    {
        mul_x = pos1->x.stl.pos;
  } else {
      mul_x = 255 - (int)pos1->x.stl.pos;
  }
  if ( delta_y < 0 ) {
      mul_y = pos1->y.stl.pos;
  } else {
      mul_y = 255 - (int)pos1->y.stl.pos;
  }
  return abs(delta_y * mul_x) > abs(mul_y * delta_x);
}

TbBool thing_can_traverse_abyss_at(const struct Thing *thing, MapSubtlCoord stl_x, MapSubtlCoord stl_y)
{
    return !subtile_has_abyss_on_top(stl_x, stl_y) || flag_is_set(thing->movement_flags, TMvF_Flying);
}

TbBool position_over_floor_level(const struct Thing *thing, const struct Coord3d *pos)
{
    struct Coord3d modpos;
    modpos.x.val = pos->x.val;
    modpos.y.val = pos->y.val;
    modpos.z.val = pos->z.val;
    if (thing_in_wall_at(thing, &modpos))
    {
        long curr_height = thing->mappos.z.val;
        long norm_height = get_floor_height_under_thing_at(thing, &modpos);
        if (norm_height < curr_height)
        {
            return true;
        }
        modpos.z.val = -1;
        norm_height = get_thing_height_at(thing, &modpos);
        if ((norm_height == -1) || (norm_height - curr_height > 256))
        {
            return true;
        }
    }
    return false;
}

TbBool creature_cannot_move_directly_to(struct Thing *thing, struct Coord3d *pos)
{
    struct Coord3d realpos;
    realpos.x.val = thing->mappos.x.val;
    realpos.y.val = thing->mappos.y.val;
    realpos.z.val = thing->mappos.z.val;
    int delta_x = pos->x.val - (long)realpos.x.val;
    int delta_y = pos->y.val - (long)realpos.y.val;
    // Backup original position - we will have to restore it before each return
    struct Coord3d origpos = thing->mappos;

    if ((pos->x.stl.num != realpos.x.stl.num) && (pos->y.stl.num != realpos.y.stl.num))
    {
        struct Coord3d modpos;

        if (cross_x_boundary_first(&realpos, pos))
        {
            int i;

            if (pos->x.val <= realpos.x.val)
              i = (realpos.x.val & 0xFFFFFF00) - 1;
            else
              i = (realpos.x.val + COORD_PER_STL) & 0xFFFFFF00;
            modpos.x.val = i;
            modpos.y.val = delta_y * (i - origpos.x.val) / delta_x + origpos.y.val;
            modpos.z.val = realpos.z.val;
            if (position_over_floor_level(thing, &modpos)) {
                // No need to restore mappos - it was not modified yet
                return true;
            }
            thing->mappos.x.val = modpos.x.val;
            thing->mappos.y.val = modpos.y.val;
            thing->mappos.z.val = modpos.z.val;
            thing->mappos.z.val = get_thing_height_at(thing, &modpos);

            realpos.x.val = thing->mappos.x.val;
            realpos.y.val = thing->mappos.y.val;
            realpos.z.val = thing->mappos.z.val;

            if (pos->y.val <= realpos.y.val)
              i = (realpos.y.val & 0xFFFFFF00) - 1;
            else
              i = (realpos.y.val + COORD_PER_STL) & 0xFFFFFF00;
            modpos.y.val = i;
            modpos.x.val = delta_x * (i - origpos.y.val) / delta_y + origpos.x.val;
            modpos.z.val = realpos.z.val;
            if (position_over_floor_level(thing, &modpos)) {
                thing->mappos = origpos;
                return true;
            }
            thing->mappos.x.val = modpos.x.val;
            thing->mappos.y.val = modpos.y.val;
            thing->mappos.z.val = modpos.z.val;
            thing->mappos.z.val = get_thing_height_at(thing, &modpos);

            realpos.x.val = thing->mappos.x.val;
            realpos.y.val = thing->mappos.y.val;
            realpos.z.val = thing->mappos.z.val;

            modpos.x.val = pos->x.val;
            modpos.y.val = pos->y.val;
            modpos.z.val = realpos.z.val;
            if (position_over_floor_level(thing, &modpos)) {
                thing->mappos = origpos;
                return true;
            }
            thing->mappos = origpos;
            return false;
        }

        if (cross_y_boundary_first(&realpos, pos))
        {
            int i;

            if (pos->y.val <= realpos.y.val)
              i = (realpos.y.val & 0xFFFFFF00) - 1;
            else
              i = (realpos.y.val + COORD_PER_STL) & 0xFFFFFF00;
            modpos.y.val = i;
            modpos.x.val = delta_x * (i - origpos.y.val) / delta_y + origpos.x.val;
            modpos.z.val = realpos.z.val;
            if (position_over_floor_level(thing, &modpos)) {
                // No need to restore mappos - it was not modified yet
                return true;
            }
            thing->mappos.x.val = modpos.x.val;
            thing->mappos.y.val = modpos.y.val;
            thing->mappos.z.val = modpos.z.val;
            thing->mappos.z.val = get_thing_height_at(thing, &modpos);

            realpos.x.val = thing->mappos.x.val;
            realpos.y.val = thing->mappos.y.val;
            realpos.z.val = thing->mappos.z.val;

            if (pos->x.val <= realpos.x.val)
              i = (realpos.x.val & 0xFFFFFF00) - 1;
            else
              i = (realpos.x.val + COORD_PER_STL) & 0xFFFFFF00;
            modpos.x.val = i;
            modpos.y.val = delta_y * (modpos.x.val - origpos.x.val) / delta_x + origpos.y.val;
            modpos.z.val = realpos.z.val;
            if (position_over_floor_level(thing, &modpos)) {
                thing->mappos = origpos;
                return true;
            }
            thing->mappos.x.val = modpos.x.val;
            thing->mappos.y.val = modpos.y.val;
            thing->mappos.z.val = modpos.z.val;
            thing->mappos.z.val = get_thing_height_at(thing, &modpos);

            realpos.x.val = thing->mappos.x.val;
            realpos.y.val = thing->mappos.y.val;
            realpos.z.val = thing->mappos.z.val;

            modpos.x.val = pos->x.val;
            modpos.y.val = pos->y.val;
            modpos.z.val = realpos.z.val;
            if (position_over_floor_level(thing, &modpos)) {
                thing->mappos = origpos;
                return true;
            }
            thing->mappos = origpos;
            return false;
        }

        if (position_over_floor_level(thing, pos)) {
            thing->mappos = origpos;
            return true;
        }
        thing->mappos = origpos;
        return false;
    }

    if (position_over_floor_level(thing, pos)) {
        return 1;
    }
    return 0;
}

/** Retrieves planned next position for given thing, without collision detection.
 *  Just adds thing velocity to current position and does some clipping. Nothing fancy.
 * @param pos The position to be set.
 * @param thing Source thing which position and velocity is used.
 * @return Gives true if values were in map coords range, false if they were
 *  outside map area and had to be corrected.
 */
TbBool get_thing_next_position(struct Coord3d *pos, const struct Thing *thing)
{
    // Don't clip the Z coord - clipping would make impossible to hit base ground (ie. water drip over water)
    unsigned short flags = (thing_is_exempt_from_z_axis_clipping(thing)) ? MapCoord_ClipX|MapCoord_ClipY : MapCoord_ClipX|MapCoord_ClipY|MapCoord_ClipZ;
    return set_coords_add_velocity(pos, &thing->mappos, &thing->velocity, flags);
}

static int thing_collision_radius(const struct Thing *thing)
{
    if (thing->class_id == TCls_Creature) {
        return thing_nav_sizexy(thing) / 2;
    }
    return thing->clipbox_size_xy / 2;
}

long get_thing_height_at(const struct Thing *thing, const struct Coord3d *pos)
{
    SYNCDBG(18,"Starting");
    int radius = thing_collision_radius(thing);

    return get_thing_height_at_with_radius(thing, pos, radius);

}

long get_thing_height_at_with_radius(const struct Thing *thing, const struct Coord3d *pos, unsigned long radius)
{
    MapCoord pos_x_beg = max((MapCoord)pos->x.val - radius, 0);
    MapCoord pos_y_beg = max((MapCoord)pos->y.val - radius, 0);
    MapCoord pos_x_end = min((MapCoord)pos->x.val + radius, subtile_coord(game.map_subtiles_x, COORD_PER_STL - 1));
    MapCoord pos_y_end = min((MapCoord)pos->y.val + radius, subtile_coord(game.map_subtiles_y, COORD_PER_STL - 1));
    MapSubtlCoord floor_height;
    MapSubtlCoord ceiling_height;
    get_min_floor_and_ceiling_heights_for_rect(coord_subtile(pos_x_beg), coord_subtile(pos_y_beg),
        coord_subtile(pos_x_end), coord_subtile(pos_y_end), &floor_height, &ceiling_height);
    MapCoord pos_z_ceiling = subtile_coord(ceiling_height, 0);
    MapCoord pos_z_floor = subtile_coord(floor_height, 0);
    if (pos_z_floor + thing->clipbox_size_z >= pos_z_ceiling)
        return  pos->z.val;
    else
        return pos_z_floor;
}

/**
 * Height at which the thing would stand at pos, for a position of which only x and y
 * are set. Where the thing does not fit (a wall, a low ceiling) get_thing_height_at()
 * returns pos->z; here the thing keeps its own height instead.
 */
long get_thing_height_at_xy(const struct Thing *thing, const struct Coord3d *pos)
{
    return get_thing_height_at_xy_with_radius(thing, pos, thing_collision_radius(thing));
}

long get_thing_height_at_xy_with_radius(const struct Thing *thing, const struct Coord3d *pos, unsigned long radius)
{
    struct Coord3d xypos;
    xypos.x.val = pos->x.val;
    xypos.y.val = pos->y.val;
    xypos.z.val = thing->mappos.z.val;
    return get_thing_height_at_with_radius(thing, &xypos, radius);
}

TbBool map_is_solid_at_height(MapSubtlCoord stl_x, MapSubtlCoord stl_y, MapCoord height_beg, MapCoord height_end)
{
    struct Map* mapblk = get_map_block_at(stl_x, stl_y);
    if ((mapblk->flags & SlbAtFlg_Blocking) != 0)
    {
        return true;
    }
    if (get_map_floor_height(mapblk) > height_beg)
    {
        return true;
    }
    if (get_map_ceiling_height(mapblk) < height_end)
    {
        return true;
    }
    return false;
}

TbBool creature_can_pass_through_wall_at(const struct Thing *creatng, const struct Coord3d *pos)
{
    struct CreatureModelConfig* crconf = creature_stats_get_from_thing(creatng);
    if (crconf->can_go_locked_doors)
    {
        int radius = thing_collision_radius(creatng);
        // Base on the radius, determine bounds of the object
        MapCoord height_beg = pos->z.val;
        MapCoord height_end = height_beg + creatng->clipbox_size_z;
        MapSubtlCoord stl_x_beg = coord_subtile(pos->x.val - radius);
        MapSubtlCoord stl_x_end = coord_subtile(pos->x.val + radius);
        MapSubtlCoord stl_y_beg = coord_subtile(pos->y.val - radius);
        MapSubtlCoord stl_y_end = coord_subtile(pos->y.val + radius);
        TbBool allow = false;
        for (MapSubtlCoord stl_y = stl_y_beg; stl_y <= stl_y_end; stl_y++)
        {
            for (MapSubtlCoord stl_x = stl_x_beg; stl_x <= stl_x_end; stl_x++)
            {
                if (subtile_is_door(stl_x, stl_y)) {
                    allow = true;
                } else
                if (map_is_solid_at_height(stl_x, stl_y, height_beg, height_end)) {
                    return false;
                }
            }
        }
        return allow;
    }
    return false;
}

static TbBool blocked_moving_along(const struct Thing *thing, const struct Coord3d *pos, int32_t axes, TbBool (*blocked_at)(const struct Thing *thing, const struct Coord3d *pos, const struct Thing *obstacle), const struct Thing *obstacle)
{
    struct Coord3d probe_pos = thing->mappos;
    if (flag_is_set(axes, SlbBloF_WalledX)) {
        probe_pos.x.val = pos->x.val;
    }
    if (flag_is_set(axes, SlbBloF_WalledY)) {
        probe_pos.y.val = pos->y.val;
    }
    if (flag_is_set(axes, SlbBloF_WalledZ)) {
        probe_pos.z.val = pos->z.val;
    }
    return blocked_at(thing, &probe_pos, obstacle);
}

int32_t get_blocked_flags_at(const struct Thing *thing, const struct Coord3d *pos, TbBool (*blocked_at)(const struct Thing *thing, const struct Coord3d *pos, const struct Thing *obstacle), const struct Thing *obstacle)
{
    const int32_t all_axes = SlbBloF_WalledX | SlbBloF_WalledY | SlbBloF_WalledZ;
    int32_t blocked_flags = SlbBloF_None;
    for (int32_t axis = SlbBloF_WalledX; axis <= SlbBloF_WalledZ; axis <<= 1) {
        if (blocked_moving_along(thing, pos, axis, blocked_at, obstacle)) {
            blocked_flags |= axis;
        }
    }
    TbBool blocked_on_one_axis_at_most = ((blocked_flags & (blocked_flags - 1)) == 0);
    if (blocked_on_one_axis_at_most && blocked_moving_along(thing, pos, all_axes & ~blocked_flags, blocked_at, obstacle)) {
        return all_axes;
    }
    return blocked_flags;
}

struct SubtileArea {
    MapSubtlCoord x_beg;
    MapSubtlCoord y_beg;
    MapSubtlCoord x_end;
    MapSubtlCoord y_end;
};

static struct SubtileArea get_subtile_area_around(const struct Coord3d *pos, MapCoordDelta half_size)
{
    MapCoordDelta extent = max(half_size, 1);
    struct SubtileArea area;
    area.x_beg = coord_subtile(pos->x.val - extent);
    area.y_beg = coord_subtile(pos->y.val - extent);
    area.x_end = coord_subtile(pos->x.val + extent - 1);
    area.y_end = coord_subtile(pos->y.val + extent - 1);
    return area;
}

static uint32_t get_collision_flags(const struct Thing *thing)
{
    if (thing_is_deployed_trap(thing)) {
        return get_trap_model_stats(thing->model)->collision_flags;
    }
    if (thing_is_object(thing)) {
        return get_object_model_stats(thing->model)->collision_flags;
    }
    return 0;
}

MapSubtlDelta barrier_search_margin = -1;
static GameTurn barrier_search_turn = 0;

void refresh_barrier_search_margin(void)
{
    barrier_search_margin = -1;
    for (ThingModel model = 0; model < game.conf.object_conf.object_types_count; model++) {
        struct ObjectConfigStats *objst = get_object_model_stats(model);
        if (objst->collision_flags != 0) {
            barrier_search_margin = max(barrier_search_margin, objst->size_xy / 2 / COORD_PER_STL + 1);
        }
    }
    for (ThingModel model = 0; model < game.conf.trapdoor_conf.trap_types_count; model++) {
        struct TrapConfigStats *trapst = get_trap_model_stats(model);
        if (trapst->collision_flags != 0) {
            barrier_search_margin = max(barrier_search_margin, trapst->size_xy / 2 / COORD_PER_STL + 1);
        }
    }
    barrier_search_turn = get_gameturn();
}

TbBool barrier_blocks(const struct Thing *barrier, uint32_t collision_flag)
{
    if ((barrier->health < 0) || flag_is_set(barrier->alloc_flags, TAlF_IsInLimbo) || (thing_is_deployed_trap(barrier) && (barrier->trap.num_shots <= 0))) {
        return false;
    }
    return flag_is_set(get_collision_flags(barrier), collision_flag);
}

MapCoordDelta get_combat_distance_to_barrier(const struct Thing *creatng, const struct Thing *barrier)
{
    struct SubtileArea area = get_subtile_area_around(&barrier->mappos, barrier->solid_size_xy / 2);
    MapCoordDelta gap_x = max(subtile_coord(area.x_beg, 0) - creatng->mappos.x.val, creatng->mappos.x.val - subtile_coord(area.x_end + 1, 0));
    MapCoordDelta gap_y = max(subtile_coord(area.y_beg, 0) - creatng->mappos.y.val, creatng->mappos.y.val - subtile_coord(area.y_end + 1, 0));
    return max(max(gap_x, gap_y) + COORD_PER_STL / 2 - creatng->clipbox_size_xy / 2, 0);
}

static TbBool barrier_overlaps_area(const struct Thing *barrier, const struct SubtileArea *area)
{
    struct SubtileArea barrier_area = get_subtile_area_around(&barrier->mappos, barrier->solid_size_xy / 2);
    return (barrier_area.x_beg <= area->x_end) && (area->x_beg <= barrier_area.x_end)
        && (barrier_area.y_beg <= area->y_end) && (area->y_beg <= barrier_area.y_end);
}

static struct Thing *find_barrier_covering_area(const struct SubtileArea *area, TbBool (*accept)(const struct Thing *barrier, void *context), void *context)
{
    if (barrier_search_turn != get_gameturn()) {
        refresh_barrier_search_margin();
    }
    if (barrier_search_margin < 0) {
        return INVALID_THING;
    }
    for (MapSubtlCoord stl_y = area->y_beg - barrier_search_margin; stl_y <= area->y_end + barrier_search_margin; stl_y++) {
        for (MapSubtlCoord stl_x = area->x_beg - barrier_search_margin; stl_x <= area->x_end + barrier_search_margin; stl_x++) {
            ThingIndex i = get_mapwho_thing_index(get_map_block_at(stl_x, stl_y));
            while (i != 0) {
                struct Thing *thing = thing_get(i);
                if (thing_is_invalid(thing)) {
                    break;
                }
                i = thing->next_on_mapblk;
                if ((get_collision_flags(thing) != 0) && barrier_overlaps_area(thing, area) && accept(thing, context)) {
                    return thing;
                }
            }
        }
    }
    return INVALID_THING;
}

static TbBool barrier_blocks_creature(const struct Thing *barrier, void *context)
{
    const struct Coord3d *feet_pos = context;
    return barrier_blocks(barrier, TCF_BlockCreatures) && (feet_pos->z.val <= barrier->mappos.z.val + barrier->solid_size_z);
}

struct BarrierLine {
    struct Coord3d from;
    struct Coord3d to;
    const struct Thing *target;
    uint32_t collision_flag;
};

static TbBool pos_in_barrier_hitbox(const struct Thing *barrier, const struct Coord3d *pos)
{
    MapCoordDelta half_size = barrier->solid_size_xy / 2;
    return (abs(pos->x.val - barrier->mappos.x.val) < half_size) && (abs(pos->y.val - barrier->mappos.y.val) < half_size)
        && (pos->z.val >= barrier->mappos.z.val) && (pos->z.val <= barrier->mappos.z.val + barrier->solid_size_z);
}

static TbBool barrier_crosses_line(const struct Thing *barrier, void *context)
{
    const struct BarrierLine *line = context;
    if ((barrier == line->target) || !barrier_blocks(barrier, line->collision_flag) || pos_in_barrier_hitbox(barrier, &line->from)) {
        return false;
    }
    MapCoordDelta delta_x = line->to.x.val - line->from.x.val;
    MapCoordDelta delta_y = line->to.y.val - line->from.y.val;
    MapCoordDelta delta_z = line->to.z.val - line->from.z.val;
    int32_t steps = max(abs(delta_x), abs(delta_y)) / (COORD_PER_STL / 4) + 1;
    for (int32_t step = 1; step <= steps; step++) {
        struct Coord3d step_pos;
        step_pos.x.val = line->from.x.val + delta_x * step / steps;
        step_pos.y.val = line->from.y.val + delta_y * step / steps;
        step_pos.z.val = line->from.z.val + delta_z * step / steps;
        if (pos_in_barrier_hitbox(barrier, &step_pos)) {
            return true;
        }
    }
    return false;
}

TbBool barrier_blocks_line_to_thing(const struct Coord3d *frpos, const struct Thing *target, uint32_t collision_flag)
{
    struct BarrierLine line = {*frpos, target->mappos, target, collision_flag};
    line.to.z.val += target->clipbox_size_z;
    struct SubtileArea area = {
        min(frpos->x.stl.num, target->mappos.x.stl.num),
        min(frpos->y.stl.num, target->mappos.y.stl.num),
        max(frpos->x.stl.num, target->mappos.x.stl.num),
        max(frpos->y.stl.num, target->mappos.y.stl.num),
    };
    return !thing_is_invalid(find_barrier_covering_area(&area, barrier_crosses_line, &line));
}

TbBool barrier_blocks_sight_between(const struct Thing *viewer, const struct Thing *target)
{
    struct Coord3d eye_pos = viewer->mappos;
    eye_pos.z.val += get_creature_eye_height(viewer);
    return barrier_blocks_line_to_thing(&eye_pos, target, TCF_BlockSight);
}

static TbBool collect_barrier_navigation_colour(const struct Thing *barrier, void *context)
{
    NavColour *colour = context;
    if (!barrier_blocks(barrier, TCF_BlockCreatures)) {
        return false;
    }
    TbBool destructible = (thing_is_destructible_trap(barrier) > 0) || object_is_destructible(barrier);
    if (destructible) {
        *colour |= NAVMAP_BREAKABLE_BARRIER;
    }
    for (PlayerNumber plyr_idx = 0; plyr_idx < PLAYERS_COUNT; plyr_idx++) {
        if (!destructible || players_are_mutual_allies(plyr_idx, barrier->owner)) {
            *colour |= (to_flag(plyr_idx) << NAVMAP_OWNERSELECT_BIT);
        }
    }
    return false;
}

NavColour get_barrier_navigation_colour_at(MapSubtlCoord stl_x, MapSubtlCoord stl_y)
{
    struct SubtileArea area = {stl_x, stl_y, stl_x, stl_y};
    NavColour colour = 0;
    find_barrier_covering_area(&area, collect_barrier_navigation_colour, &colour);
    return colour;
}

void update_navigation_around_barrier(const struct Thing *thing)
{
    if (!nav_map_initialised || !flag_is_set(get_collision_flags(thing), TCF_BlockCreatures)) {
        return;
    }
    struct SubtileArea area = get_subtile_area_around(&thing->mappos, thing->solid_size_xy / 2);
    update_navigation_triangulation(area.x_beg, area.y_beg, area.x_end, area.y_end);
}

void update_navigation_around_all_barriers(void)
{
    const ThingClass barrier_classes[] = {TCls_Object, TCls_Trap};
    for (size_t n = 0; n < sizeof(barrier_classes) / sizeof(barrier_classes[0]); n++) {
        ThingIndex i = get_list_for_thing_class(barrier_classes[n])->index;
        while (i != 0) {
            struct Thing *thing = thing_get(i);
            if (thing_is_invalid(thing)) {
                break;
            }
            i = thing->next_of_class;
            update_navigation_around_barrier(thing);
        }
    }
}

static struct Thing *get_barrier_blocking_creature_at(const struct Thing *creatng, const struct Coord3d *pos)
{
    int radius = thing_collision_radius(creatng);
    struct SubtileArea curr_area = get_subtile_area_around(&creatng->mappos, radius);
    struct SubtileArea dest_area = get_subtile_area_around(pos, radius);
    if (memcmp(&curr_area, &dest_area, sizeof(struct SubtileArea)) == 0) {
        return INVALID_THING;
    }
    return find_barrier_covering_area(&dest_area, barrier_blocks_creature, (void *)pos);
}

TbBool creature_in_barrier_at(const struct Thing *creatng, const struct Coord3d *pos)
{
    struct SubtileArea area = get_subtile_area_around(pos, thing_collision_radius(creatng));
    return !thing_is_invalid(find_barrier_covering_area(&area, barrier_blocks_creature, (void *)pos));
}

static TbBool barrier_blocks_creature_at(const struct Thing *creatng, const struct Coord3d *pos, const struct Thing *barrier)
{
    return !thing_is_invalid(get_barrier_blocking_creature_at(creatng, pos));
}

static void sidestep_barrier_at(const struct Thing *creatng, const struct Thing *barrier, struct Coord3d *pos, struct Coord3d wanted_pos, TbBool sidestep_y, int32_t step)
{
    struct SubtileArea area = get_subtile_area_around(&barrier->mappos, barrier->solid_size_xy / 2);
    struct Coord3d heading_pos = wanted_pos;
    if (!thing_is_possessed(creatng)) {
        heading_pos = creature_control_get_from_thing(creatng)->arid.current_waypoint_pos;
    }
    MapSubtlCoord barrier_beg = area.x_beg;
    MapSubtlCoord barrier_end = area.x_end;
    int32_t *axis = &pos->x.val;
    int32_t *wanted_axis = &wanted_pos.x.val;
    int32_t creature_axis = creatng->mappos.x.val;
    int32_t heading_axis = heading_pos.x.val;
    if (sidestep_y) {
        barrier_beg = area.y_beg;
        barrier_end = area.y_end;
        axis = &pos->y.val;
        wanted_axis = &wanted_pos.y.val;
        creature_axis = creatng->mappos.y.val;
        heading_axis = heading_pos.y.val;
    }
    int32_t radius = thing_collision_radius(creatng);
    int32_t clear_sides[2] = {subtile_coord(barrier_end + 1, 0) + radius, subtile_coord(barrier_beg, 0) - radius};
    int32_t detours[2];
    for (int n = 0; n < 2; n++) {
        detours[n] = abs(clear_sides[n] - creature_axis) + abs(clear_sides[n] - heading_axis);
    }
    int preferred_side = 0;
    if (detours[1] < detours[0]) {
        preferred_side = 1;
    }
    int32_t unchanged_axis = *axis;
    for (int n = 0; n < 2; n++) {
        int32_t clear_side = clear_sides[(preferred_side + n) % 2];
        *wanted_axis = clear_side;
        if (barrier_blocks_creature_at(creatng, &wanted_pos, barrier)) {
            continue;
        }
        *axis = creature_axis + clamp(clear_side - creature_axis, -step, step);
        if (!barrier_blocks_creature_at(creatng, pos, barrier)) {
            return;
        }
        *axis = unchanged_axis;
    }
}

struct Thing *slide_creature_against_barrier_at(struct Thing *creatng, struct Coord3d *pos)
{
    struct Thing *barrier = get_barrier_blocking_creature_at(creatng, pos);
    if (thing_is_invalid(barrier)) {
        return INVALID_THING;
    }
    int32_t step_x = abs(pos->x.val - creatng->mappos.x.val);
    int32_t step_y = abs(pos->y.val - creatng->mappos.y.val);
    int32_t blocked_flags = get_blocked_flags_at(creatng, pos, barrier_blocks_creature_at, barrier);
    TbBool blocked_only_diagonally = (blocked_flags == (SlbBloF_WalledX | SlbBloF_WalledY | SlbBloF_WalledZ));
    if (blocked_only_diagonally) {
        blocked_flags = SlbBloF_WalledY;
        if (step_y > step_x) {
            blocked_flags = SlbBloF_WalledX;
        }
    }
    struct Coord3d wanted_pos = *pos;
    slide_thing_against_wall_at(creatng, pos, blocked_flags);
    if ((blocked_flags == SlbBloF_WalledX) && (step_y < step_x)) {
        sidestep_barrier_at(creatng, barrier, pos, wanted_pos, true, step_x);
    } else if ((blocked_flags == SlbBloF_WalledY) && (step_x < step_y)) {
        sidestep_barrier_at(creatng, barrier, pos, wanted_pos, false, step_y);
    }
    if (barrier_blocks_creature_at(creatng, pos, barrier)) {
        pos->x.val = creatng->mappos.x.val;
        pos->y.val = creatng->mappos.y.val;
    }
    return barrier;
}

long thing_in_wall_at(const struct Thing *thing, const struct Coord3d *pos)
{
    int radius = thing_collision_radius(thing);
    // Base on the radius, determine bounds of the object
    MapCoord height_beg = pos->z.val;
    MapCoord height_end = height_beg + thing->clipbox_size_z;
    MapSubtlCoord stl_x_beg = coord_subtile(pos->x.val - radius);
    MapSubtlCoord stl_x_end = coord_subtile(pos->x.val + radius);
    MapSubtlCoord stl_y_beg = coord_subtile(pos->y.val - radius);
    MapSubtlCoord stl_y_end = coord_subtile(pos->y.val + radius);
    if ((stl_x_beg <= 0) || (stl_x_end >= game.map_subtiles_x) || (stl_y_beg <= 0) || (stl_y_end >= game.map_subtiles_y))
        return 1;
    for (MapSubtlCoord stl_y = stl_y_beg; stl_y <= stl_y_end; stl_y++)
    {
        for (MapSubtlCoord stl_x = stl_x_beg; stl_x <= stl_x_end; stl_x++)
        {
            if (((height_beg >= 0) || !subtile_has_abyss_on_top(stl_x, stl_y)) && map_is_solid_at_height(stl_x, stl_y, height_beg, height_end)) {
                return 1;
            }
        }
    }
    return 0;
}

long thing_in_wall_at_with_radius(const struct Thing *thing, const struct Coord3d *pos, unsigned long radius)
{
    MapCoord z_beg = pos->z.val;
    MapCoord z_end = z_beg + thing->clipbox_size_z;
    MapSubtlCoord stl_x_beg = coord_subtile(pos->x.val - radius);
    MapSubtlCoord stl_x_end = coord_subtile(pos->x.val + radius);
    MapSubtlCoord stl_y_beg = coord_subtile(pos->y.val - radius);
    MapSubtlCoord stl_y_end = coord_subtile(pos->y.val + radius);
    for (MapSubtlCoord stl_y = stl_y_beg; stl_y <= stl_y_end; stl_y++)
    {
        for (MapSubtlCoord stl_x = stl_x_beg; stl_x <= stl_x_end; stl_x++)
        {
            if (((z_beg >= 0) || !subtile_has_abyss_on_top(stl_x, stl_y)) && map_is_solid_at_height(stl_x, stl_y, z_beg, z_end)) {
                return true;
            }
        }
    }
    return false;
}

long get_floor_height_under_thing_at(const struct Thing *thing, const struct Coord3d *pos)
{
    int radius = thing_collision_radius(thing);
    // Get range of coords under thing
    MapCoord pos_x_beg = (pos->x.val - radius);
    if (pos_x_beg < 0)
        pos_x_beg = 0;
    MapCoord pos_x_end = pos->x.val + radius;
    MapCoord pos_y_beg = (pos->y.val - radius);
    if (pos_y_beg < 0)
        pos_y_beg = 0;
    if (pos_x_end >= subtile_coord(game.map_subtiles_x,COORD_PER_STL-1))
        pos_x_end = subtile_coord(game.map_subtiles_x,COORD_PER_STL-1);
    MapCoord pos_y_end = pos->y.val + radius;
    if (pos_y_end >= subtile_coord(game.map_subtiles_y,COORD_PER_STL-1))
        pos_y_end = subtile_coord(game.map_subtiles_y,COORD_PER_STL-1);
    // Find correct floor and ceiling plane for the area
    MapSubtlCoord floor_height;
    MapSubtlCoord ceiling_height;
    get_min_floor_and_ceiling_heights_for_rect(coord_subtile(pos_x_beg), coord_subtile(pos_y_beg),
        coord_subtile(pos_x_end), coord_subtile(pos_y_end), &floor_height, &ceiling_height);
    return subtile_coord(floor_height,0);
}

long get_ceiling_height_above_thing_at(const struct Thing *thing, const struct Coord3d *pos)
{
    int radius = thing_collision_radius(thing);
    int pos_x_beg = (int)pos->x.val - radius;
    if (pos_x_beg < 0)
        pos_x_beg = 0;
    int pos_y_beg = (int)pos->y.val - radius;
    if (pos_y_beg < 0)
        pos_y_beg = 0;
    int pos_x_end = (int)pos->x.val + radius;
    if (pos_x_end >= subtile_coord(game.map_subtiles_x,COORD_PER_STL-1))
        pos_x_end = subtile_coord(game.map_subtiles_x,COORD_PER_STL-1);
    int pos_y_end = (int)pos->y.val + radius;
    if (pos_y_end >= subtile_coord(game.map_subtiles_y,COORD_PER_STL-1))
        pos_y_end = subtile_coord(game.map_subtiles_y,COORD_PER_STL-1);
    // Set initial values for computing floor and ceiling heights
    MapSubtlCoord floor_height;
    MapSubtlCoord ceiling_height;
    // Sweep through subtiles and select highest floor and lowest ceiling
    get_min_floor_and_ceiling_heights_for_rect(coord_subtile(pos_x_beg), coord_subtile(pos_y_beg),
        coord_subtile(pos_x_end), coord_subtile(pos_y_end), &floor_height, &ceiling_height);
    // Now we can be sure the value is correct
    SYNCDBG(19,"Ceiling %d after (%d,%d)", (int)ceiling_height,(int)pos_x_end>>8,(int)pos_y_end>>8);
    return subtile_coord(ceiling_height,0);
}

void get_floor_and_ceiling_height_under_thing_at(const struct Thing *thing,
    const struct Coord3d *pos, MapCoord *floor_height_cor, MapCoord *ceiling_height_cor)
{
    int radius = thing_collision_radius(thing);
    // Get range of coords under thing
    MapCoord pos_x_beg = (pos->x.val - radius);
    if (pos_x_beg < 0)
        pos_x_beg = 0;
    MapCoord pos_x_end = pos->x.val + radius;
    MapCoord pos_y_beg = (pos->y.val - radius);
    if (pos_y_beg < 0)
        pos_y_beg = 0;
    if (pos_x_end >= subtile_coord(game.map_subtiles_x,COORD_PER_STL-1))
        pos_x_end = subtile_coord(game.map_subtiles_x,COORD_PER_STL-1);
    MapCoord pos_y_end = pos->y.val + radius;
    if (pos_y_end >= subtile_coord(game.map_subtiles_y,COORD_PER_STL-1))
        pos_y_end = subtile_coord(game.map_subtiles_y,COORD_PER_STL-1);
    // Find correct floor and ceiling plane for the area
    MapSubtlCoord floor_height;
    MapSubtlCoord ceiling_height;
    get_min_floor_and_ceiling_heights_for_rect(coord_subtile(pos_x_beg), coord_subtile(pos_y_beg),
        coord_subtile(pos_x_end), coord_subtile(pos_y_end), &floor_height, &ceiling_height);
    *floor_height_cor = subtile_coord(floor_height,0);
    *ceiling_height_cor = subtile_coord(ceiling_height,0);
}

void apply_transitive_velocity_to_thing(struct Thing *thing, struct ComponentVector *veloc)
{
    thing->veloc_push_once.x.val += veloc->x;
    thing->veloc_push_once.y.val += veloc->y;
    thing->veloc_push_once.z.val += veloc->z;
    thing->state_flags |= TF1_PushOnce;
}

void apply_thing_pushes_to_velocity(struct Thing *thing)
{
    if ((thing->state_flags & TF1_PushAdd) != 0) {
        thing->veloc_base.x.val += thing->veloc_push_add.x.val;
        thing->veloc_base.y.val += thing->veloc_push_add.y.val;
        thing->veloc_base.z.val += thing->veloc_push_add.z.val;
        thing->veloc_push_add.x.val = 0;
        thing->veloc_push_add.y.val = 0;
        thing->veloc_push_add.z.val = 0;
        thing->state_flags &= ~TF1_PushAdd;
    }
    thing->velocity.x.val = thing->veloc_base.x.val;
    thing->velocity.y.val = thing->veloc_base.y.val;
    thing->velocity.z.val = thing->veloc_base.z.val;
    if ((thing->state_flags & TF1_PushOnce) != 0) {
        thing->velocity.x.val += thing->veloc_push_once.x.val;
        thing->velocity.y.val += thing->veloc_push_once.y.val;
        thing->velocity.z.val += thing->veloc_push_once.z.val;
        thing->veloc_push_once.x.val = 0;
        thing->veloc_push_once.y.val = 0;
        thing->veloc_push_once.z.val = 0;
        thing->state_flags &= ~TF1_PushOnce;
    }
}

void apply_thing_drag_and_gravity(struct Thing *thing)
{
    if ((thing->mappos.z.val > thing->floor_height) || !thing_can_traverse_abyss_at(thing, thing->mappos.x.stl.num, thing->mappos.y.stl.num)) {
        if (thing->veloc_base.x.val != 0) {
            thing->veloc_base.x.val = thing->veloc_base.x.val * (256 - thing->inertia_air) / 256;
        }
        if (thing->veloc_base.y.val != 0) {
            thing->veloc_base.y.val = thing->veloc_base.y.val * (256 - thing->inertia_air) / 256;
        }
        if ((thing->movement_flags & TMvF_Flying) == 0) {
            thing->veloc_push_add.z.val -= thing->fall_acceleration;
            thing->state_flags |= TF1_PushAdd;
        } else if (thing->veloc_base.z.val != 0) {
            // For flying creatures, the Z velocity should also decrease over time
            thing->veloc_base.z.val = thing->veloc_base.z.val * (256 - thing->inertia_air) / 256;
        } else if (thing_above_flight_altitude(thing) && ((thing->alloc_flags & TAlF_IsControlled) == 0)) {
            thing->veloc_push_add.z.val -= thing->fall_acceleration;
            thing->state_flags |= TF1_PushAdd;
        }
    } else {
        if (thing->veloc_base.x.val != 0) {
            thing->veloc_base.x.val = thing->veloc_base.x.val * (256 - thing->inertia_floor) / 256;
        }
        if (thing->veloc_base.y.val != 0) {
            thing->veloc_base.y.val = thing->veloc_base.y.val * (256 - thing->inertia_floor) / 256;
        }
        thing->mappos.z.val = thing->floor_height;
        if ((thing->movement_flags & TMvF_ZeroVerticalVelocity) != 0) {
            thing->veloc_base.z.val = 0;
        }
    }
}

TbBool thing_starts_falling_into_abyss(const struct Thing *thing)
{
    return (thing->class_id != TCls_EffectElem) && !flag_is_set(thing->movement_flags, TMvF_Immobile) && (thing->fall_acceleration != 0)
        && (thing->mappos.z.val <= 0) && !thing_can_traverse_abyss_at(thing, thing->mappos.x.stl.num, thing->mappos.y.stl.num);
}

void clear_thing_acceleration(struct Thing* thing)
{
    thing->veloc_push_add.x.val = 0;
    thing->veloc_push_add.y.val = 0;
    thing->veloc_push_add.z.val = 0;
    clear_flag(thing->state_flags, TF1_PushAdd);
}

void clear_thing_velocity(struct Thing* thing)
{
    thing->veloc_base.x.val = 0;
    thing->veloc_base.y.val = 0;
    thing->veloc_base.z.val = 0;
    thing->veloc_push_once.x.val = 0;
    thing->veloc_push_once.y.val = 0;
    thing->veloc_push_once.z.val = 0;
    clear_flag(thing->state_flags, TF1_PushOnce);
}

/**
 * Returns if things will collide if first moves to given position.
 * @param firstng
 * @param pos
 * @param sectng
 * @return
 */
TbBool thing_on_thing_at(const struct Thing *firstng, const struct Coord3d *pos, const struct Thing *sectng)
{
    MapCoordDelta dist_collide = (sectng->solid_size_xy + firstng->solid_size_xy) / 2;
    MapCoordDelta dist_x = pos->x.val - (MapCoordDelta)sectng->mappos.x.val;
    MapCoordDelta dist_y = pos->y.val - (MapCoordDelta)sectng->mappos.y.val;
    if ((abs(dist_x) >= dist_collide) || (abs(dist_y) >= dist_collide)) {
        return false;
    }
    dist_collide = (sectng->solid_size_z + firstng->solid_size_z) / 2;
    MapCoordDelta dist_z = pos->z.val - (MapCoordDelta)sectng->mappos.z.val - (sectng->solid_size_z >> 1) + (firstng->solid_size_z >> 1);
    if (abs(dist_z) >= dist_collide) {
        return false;
    }
    return true;
}

TbBool things_collide_while_first_moves_to(const struct Thing *firstng, const struct Coord3d *dstpos, const struct Thing *sectng)
{
    SYNCDBG(8,"The %s index %d, check with %s index %d",thing_model_name(firstng),(int)firstng->index,thing_model_name(sectng),(int)sectng->index);
    if ((firstng->parent_idx != 0) && (sectng->parent_idx == firstng->parent_idx)) {
        return false;
    }
    // Compute shift in thing position
    struct CoordDelta3d dt;
    dt.x.val = dstpos->x.val - (MapCoordDelta)firstng->mappos.x.val;
    dt.y.val = dstpos->y.val - (MapCoordDelta)firstng->mappos.y.val;
    dt.z.val = dstpos->z.val - (MapCoordDelta)firstng->mappos.z.val;
    // Compute amount of interpoints for collision check
    int interpoints;
    {
        MapCoordDelta dt_max = max(max(dt.x.val, dt.y.val), dt.z.val);
        // Require checking at 1/4 of max collision distance
        MapCoordDelta dt_limit = (sectng->solid_size_xy + firstng->solid_size_xy) / 4 + 1;
        interpoints = dt_max / dt_limit;
    }
    for (int i = 1; i < interpoints; i++)
    {
        struct Coord3d pos;
        pos.x.val = firstng->mappos.x.val + dt.x.val * i / interpoints;
        pos.y.val = firstng->mappos.y.val + dt.y.val * i / interpoints;
        pos.z.val = firstng->mappos.z.val + dt.z.val * i / interpoints;
        if (thing_on_thing_at(firstng, &pos, sectng)) {
            return true;
        }
    }
    return thing_on_thing_at(firstng, dstpos, sectng);
}

TbBool thing_is_exempt_from_z_axis_clipping(const struct Thing *thing)
{
    if (thing_is_shot(thing))
    {
        return (!shot_is_boulder(thing));
    }
    if (thing->class_id == TCls_EffectElem)
    {
        return true;
    }
    if (thing->class_id == TCls_Effect)
    {
        return true;
    }
    return false;
}

MapCoord push_thingz_against_wall_at(const struct Thing *thing, const struct Coord3d *pos)
{
  unsigned short clipbox_size = thing->clipbox_size_z;
  long height = get_ceiling_height_above_thing_at(thing, pos);
  MapCoord z_thing = thing->mappos.z.val;
  MapCoord z_pos = pos->z.val;
  if ( (height - 1) <= (z_pos + clipbox_size) )
  {
    return (height - clipbox_size) - 1;
  }
  if ( z_pos == z_thing )
  {
    return pos->z.val;
  }
  if ( z_pos < z_thing )
  {
    return (z_pos & 0xFFFFFF00) + COORD_PER_STL;
  }
  return ((((z_pos + clipbox_size) & 0xFFFFFF00) - clipbox_size) + 255);
}

TbBool move_object_to_nearest_free_position(struct Thing *thing)
{
    TRACE_THING(thing)
    if (!thing_exists(thing))
    {
        ERRORLOG("Attempt to move non-existing object out of wall.");
        return false;
    }
    struct Coord3d pos;
    MapCoordDelta nav_radius = thing_nav_sizexy(thing) / 2;

    MapSubtlCoord start_stl_x = thing->mappos.x.stl.num;
    MapSubtlCoord start_stl_y = thing->mappos.y.stl.num;

    for (int k = 0; k < 120; k++)
    {
        MapSubtlCoord stl_x = spiral_step[k].h + start_stl_x;
        MapSubtlCoord stl_y = spiral_step[k].v + start_stl_y;

        struct Map *mapblk = get_map_block_at(stl_x, stl_y);


        if (!map_block_invalid(mapblk) && (mapblk->flags & SlbAtFlg_Blocking) == 0 && thing_is_invalid(find_base_thing_on_mapwho(TCls_Object, 0, stl_x, stl_y)))
        {
            pos.x.val = subtile_coord_center(stl_x);
            pos.y.val = subtile_coord_center(stl_y);
            pos.z.val = get_thing_height_at_xy_with_radius(thing, &pos, nav_radius);
            if (!thing_in_wall_at_with_radius(thing, &pos, nav_radius))
            {
                pos.z.val = get_thing_height_at(thing, &pos);
                move_thing_in_map(thing, &pos);
                return true;
            }
        }
    }
    ERRORLOG("Could not find a nearby space for thing Class:%d Model:%d",thing->class_id,thing->model);
    return false;

}
/******************************************************************************/
#ifdef __cplusplus
}
#endif
