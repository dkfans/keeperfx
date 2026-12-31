/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file frontmenu_ingame_map.h
 *     Header file for frontmenu_ingame_map.c.
 * @par Purpose:
 *     Map on in-game GUI panel drawing and support functions.
 * @par Comment:
 *     Just a header file - #defines, typedefs, function prototypes etc.
 * @author   Tomasz Lis
 * @date     20 Jan 2009 - 23 Nov 2012
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/

#ifndef DK_FRONTMENU_INGAMEMAP_H
#define DK_FRONTMENU_INGAMEMAP_H

#include "bflib_basics.h"
#include "globals.h"

#ifdef __cplusplus
extern "C" {
#endif
/******************************************************************************/
#define PANEL_MAP_RADIUS       58
/******************************************************************************/
struct Packet;

extern long MapDiagonalLength;
extern unsigned char grabbed_small_map;
extern long clicked_on_small_map;
/******************************************************************************/
void panel_map_update(long x, long y, long w, long h);
struct TiledSprite;
/** The panel art the minimap sits on, drawn at the screen origin. */
void panel_map_set_backdrop(struct TiledSprite *art, long units_per_px);
void panel_map_draw_slabs(long x, long y, long units_per_px, long zoom);
void panel_map_draw_overlay_things(int32_t units_per_px, int32_t zoom, int32_t basic_zoom);
void panel_map_submit_to_renderer(void);

short do_left_map_drag(int32_t curr_x, int32_t curr_y, int32_t zoom, struct Packet *pckt);
short do_left_map_click(long begin_x, long begin_y, int32_t curr_x, int32_t curr_y, long zoom, struct Packet *pckt);
short do_right_map_click(long start_x, long start_y, long curr_x, long curr_y, long zoom, struct Packet *pckt);

void update_panel_colors(void);
void update_panel_color_player_color(PlayerNumber plyr_idx, unsigned char color_idx);
void setup_panel_colors();

/******************************************************************************/

#ifdef __cplusplus
}
#endif
#endif
