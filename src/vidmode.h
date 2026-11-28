/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file vidmode.h
 *     Header file for vidmode.c.
 *     Note that this file is a C header, while its code is CPP.
 * @par Purpose:
 *     Video mode switching/setting function.
 * @par Comment:
 *     Just a header file - #defines, typedefs, function prototypes etc.
 * @author   Tomasz Lis
 * @date     05 Jan 2009 - 12 Jan 2009
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/

#ifndef DK_VIDMODE_H
#define DK_VIDMODE_H

#include "bflib_basics.h"
#include "globals.h"

#include "bflib_video.h"
#include "bflib_filelst.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_GAME_VIDMODE_COUNT 6 /**< the size of the switching_vidmodes array. */

enum MousePointerGraphics {
    MousePG_Invisible = 0,
    MousePG_Arrow,
    MousePG_Pickaxe,
    MousePG_Sell,
    MousePG_Query,
    MousePG_PlaceTrap01,
    MousePG_PlaceTrap02,
    MousePG_PlaceTrap03,
    MousePG_PlaceTrap04,
    MousePG_PlaceTrap05,
    MousePG_PlaceTrap06,
    MousePG_PlaceDoor01,
    MousePG_PlaceDoor02,
    MousePG_PlaceDoor03,
    MousePG_PlaceDoor04,
    MousePG_DenyMark,
    MousePG_SpellCharge0,
    MousePG_SpellCharge1,
    MousePG_SpellCharge2,
    MousePG_SpellCharge3,
    MousePG_SpellCharge4,
    MousePG_SpellCharge5,
    MousePG_SpellCharge6,
    MousePG_SpellCharge7,
    MousePG_SpellCharge8,
    MousePG_PlaceRoom01,
    MousePG_PlaceRoom02,
    MousePG_PlaceRoom03,
    MousePG_PlaceRoom04,
    MousePG_PlaceRoom05,
    MousePG_PlaceRoom06,
    MousePG_PlaceRoom07,
    MousePG_PlaceRoom08,
    MousePG_PlaceRoom09,
    MousePG_PlaceRoom10,
    MousePG_PlaceRoom11,
    MousePG_PlaceRoom12,
    MousePG_PlaceRoom13,
    MousePG_PlaceRoom14,
    MousePG_LockMark,
    MousePG_Unkn40,
    MousePG_Unkn41,
    MousePG_Unkn42,
    MousePG_Unkn43,
    MousePG_Unkn44,
    MousePG_Unkn45,
    MousePG_Unkn46,
    MousePG_Unkn47,
    MousePG_Unkn48,
    MousePG_Unkn49,
    MousePG_PlaceImpRock = 144,
    MousePG_PlaceGold    = 145,
    MousePG_PlaceEarth   = 146,
    MousePG_PlaceWall    = 147,
    MousePG_PlacePath    = 148,
    MousePG_PlaceClaimed = 149,
    MousePG_PlaceLava    = 150,
    MousePG_PlaceWater   = 151,
    MousePG_PlaceGems    = 152,
    MousePG_MkDigger     = 153,
    MousePG_MkCreature   = 154,
    MousePG_MvCreature   = 155,
    MousePG_Mystery      = 156,
    MousePG_PlaceTrap07  = 157,
    MousePG_PlaceTrap08  = 158,
    MousePG_PlaceTrap09  = 159,
    MousePG_PlaceTrap10  = 160,
    MousePG_PlaceTrap11  = 161,
    MousePG_PlaceTrap12  = 162,
    MousePG_PlaceTrap13  = 163,
    MousePG_PlaceTrap14  = 164,
    MousePG_PlaceRoom15  = 165,
    MousePG_Pickaxe2     = 473,
};
/******************************************************************************/

struct TbColorTables {
  unsigned char fade_tables[64*256];
  unsigned char ghost[256*256];
  unsigned char flat_colours_tl[2*256];
  unsigned char flat_colours_tr[2*256];
  unsigned char flat_colours_br[2*256];
  unsigned char flat_colours_bl[2*256];
  unsigned char map_abyss[256];
};

struct TbAlphaTables {
    unsigned char void_black[256];
    unsigned char white[8*256];
    unsigned char yellow[8*256];
    unsigned char red[8*256];
    unsigned char blue[8*256];
    unsigned char green[8*256];
    unsigned char purple[8*256];
    unsigned char black[8*256];
    unsigned char orange[8*256];
    // This is to force the array to have 256x256 size
    unsigned char unused[191*256];
};

/******************************************************************************/
extern struct TbSpriteSheet *pointer_sprites;
extern struct TbLoadFiles legal_load_files[];
extern struct TbLoadFilesV2 game_load_files[];
extern unsigned short units_per_pixel_min;
extern long base_mouse_sensitivity;

extern struct TbColorTables pixmap;

/** Background-tint lookup shared by the minimap (frontmenu_ingame_map.c) and
 *  the parchment overhead map (gui_parchment.c). */
static inline TbPixel ghost_table_blend(TbPixel bg_pixel, int table_offset, int shift, int add)
{
    return (TbPixel)(add + (pixmap.ghost[table_offset + (int)bg_pixel] >> shift));
}
/** True once init_fades_table() has populated pixmap.fade_tables with real
 *  data -- consumers that snapshot it before startup has run this (e.g. a
 *  GPU texture upload during renderer init) need to re-check this and
 *  refresh their copy once. */
extern TbBool fade_tables_ready;
extern struct TbAlphaTables alpha_sprite_table;
extern unsigned char white_pal[256];
extern unsigned char red_pal[256];

extern TbBool MinimalResolutionSetup;
/******************************************************************************/
void switch_to_next_video_mode_wrapper(void);
TbBool switch_to_next_video_mode(void);
void set_game_vidmode(uint i, TbScreenMode nmode);
TbScreenMode get_game_vidmode(uint i);
TbScreenMode reenter_video_mode(void);
TbScreenMode get_failsafe_vidmode(void);
TbScreenMode get_movies_vidmode(void);
TbScreenMode get_frontend_vidmode(void);
void set_failsafe_vidmode(TbScreenMode nmode);
void set_movies_vidmode(TbScreenMode nmode);
void set_frontend_vidmode(TbScreenMode nmode);
char *get_vidmode_name(TbScreenMode mode);

TbScreenMode setup_screen_mode(TbScreenMode nmode, TbBool failsafe);
TbScreenMode setup_screen_mode_minimal(TbScreenMode nmode);
TbScreenMode setup_screen_mode_zero(TbScreenMode nmode);

TbBool frontend_assets_enter(void);
TbBool game_assets_enter(void);
void screen_assets_register_listeners(void);

short LoadMcgaData(void);
TbBool update_screen_mode_data(long width, long height);
void load_pointer_file(short hi_res);
TbBool load_testfont_fonts(void);
void free_testfont_fonts(void);

TbBool init_fades_table(void);
TbBool init_alpha_table(void);
void init_colours(void);

TbBool set_pointer_graphic_none(void);
TbBool set_pointer_graphic_menu(void);
TbBool set_pointer_graphic_spell(long spridx, long frame);
TbBool set_pointer_graphic(long ptr_idx);

/******************************************************************************/
#ifdef __cplusplus
}
#endif
#endif
