/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file front_torture.c
 *     Torture screen displaying routines.
 * @par Purpose:
 *     Functions to show and maintain the torture screen.
 *     Torture screen is a bonus, available after the game which has finished
 *     with imprisoning Lord of the Land.
 * @par Comment:
 *     None.
 * @author   Tomasz Lis
 * @date     11 May 2009 - 20 Jun 2009
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "kfx/renderer/RendererManager.h"
#include "front_torture.h"
#include "net_lobby.h"
#include "globals.h"
#include "bflib_basics.h"
#include "config_settings.h"
#include "bflib_sprite.h"
#include "bflib_sprfnt.h"
#include "bflib_filelst.h"
#include "bflib_dernc.h"
#include "bflib_keybrd.h"
#include "bflib_datetm.h"
#include "bflib_video.h"
#include "bflib_vidraw.h"
#include "bflib_mouse.h"
#include "bflib_sound.h"
#include "bflib_sndlib.h"
#include "config.h"
#include "engine_render.h"
#include "engine_textures.h"
#include "game_lghtshdw.h"
#include "player_data.h"
#include "room_list.h"
#include "kjm_input.h"
#include "front_simple.h"
#include "frontend.h"
#include "vidmode.h"
#include "vidfade.h"
#include "game_legacy.h"

#include "keeperfx.hpp"
#include "config_strings.h"
#include "gui_touch_buttons.h"
#include "post_inc.h"

#ifdef __cplusplus
extern "C" {
#endif
/******************************************************************************/
static long torture_left_button;
static long torture_sprite_direction;
static long torture_end_sprite;
static long torture_sprite_frame;
static long torture_door_selected;
static struct DoorSoundState door_sound_state[TORTURE_DOORS_COUNT];
static struct TortureState torture_state;
static TbClockMSec torture_idle_start;
static TbClockMSec torture_screen_start;
static unsigned char *torture_background;
static unsigned char *torture_palette;
static unsigned char *torture_buf;
extern struct DoorDesc doors[TORTURE_DOORS_COUNT];
extern struct TbSpriteSheet *fronttor_sprites;
long torture_doors_available = TORTURE_DOORS_COUNT;
#define TORTURE_MULTIPLAYER_IDLE_TIMEOUT 10000
#define TORTURE_MULTIPLAYER_MAX_TIME 45000
/******************************************************************************/
#ifdef __cplusplus
}
#endif
/******************************************************************************/
void torture_play_sound(long door_id, TbBool state)
{
  if ((door_id < 0) || (door_id >= TORTURE_DOORS_COUNT))
    return;
  if (state)
  {
    play_non_3d_sample(doors[door_id].smptbl_id);
    door_sound_state[door_id].current_volume = 0;
    door_sound_state[door_id].volume_step = FULL_LOUDNESS / 16;
  }
  else
  {
    door_sound_state[door_id].volume_step = -(FULL_LOUDNESS / 16);
  }
}

long torture_door_over_point(long x,long y)
{
    int units_per_px = min(units_per_pixel, units_per_pixel_min * 16 / 10);
    const int img_width = 640;
    const int img_height = 480;
    int w = img_width * units_per_px / 16;
    int h = img_height * units_per_px / 16;
    // Starting point coords
    int spx = (RendererPhysicalWidth() - w) >> 1;
    int spy = (RendererPhysicalHeight() - h) >> 1;
    for (long i = 0; i < torture_doors_available; i++)
    {
        struct DoorDesc* door = &doors[i];
        if ((x >= spx + door->pos_x * units_per_px / 16) && (x < spx + door->pos_x * units_per_px / 16 + door->width * units_per_px / 16))
            if ((y >= spy + door->pos_y * units_per_px / 16) && (y < spy + door->pos_y * units_per_px / 16 + door->height * units_per_px / 16))
                return i;
    }
    return -1;
}

void fronttorture_unload(void)
{
  for (int i = 0; i < TORTURE_DOORS_COUNT; ++i) {
    free_spritesheet(&doors[i].sprites);
  }
  free_spritesheet(&fronttor_sprites);
  memcpy(&frontend_palette, frontend_backup_palette, PALETTE_SIZE);
  StopAllSamples();
  // Clearing the space used for torture graphics
  clear_light_system(&game.lish);
  clear_computer();
  clear_things_and_persons_data();
  clear_mapmap();
  clear_slabs();
  clear_rooms();
  clear_dungeons();
  if (torture_buf != NULL)
  {
      RendererWaitIdle();
      free(torture_buf);
      torture_buf = NULL;
  }
  torture_background = NULL;
  torture_palette = NULL;
}

void fronttorture_load(void)
{
    frontend_load_data_from_cd();
    memcpy(frontend_backup_palette, &frontend_palette, PALETTE_SIZE);
    // Load RAW/PAL background
    char raw_path[2048];
    snprintf(raw_path, sizeof(raw_path), "%s", prepare_file_path(FGrp_LoData, "torture.raw"));
    char* pal_name = prepare_file_path(FGrp_LoData, "torture.pal");
    // The draw code always reads a full 640x480 image, whatever the file holds.
    const int32_t image_bytes = 640 * 480;
    int32_t raw_len = (int32_t)LbFileLengthRnc(raw_path);
    int32_t pal_len = (int32_t)LbFileLengthRnc(pal_name);
    int32_t image_space = (raw_len > image_bytes) ? raw_len : image_bytes;
    int32_t pal_space = (pal_len > PALETTE_SIZE) ? pal_len : PALETTE_SIZE;
    torture_buf = (unsigned char *)calloc((size_t)image_space + (size_t)pal_space, 1);
    if (torture_buf == NULL)
    {
        ERRORLOG("Not enough memory for the torture screen");
        return;
    }
    torture_background = torture_buf;
    LbFileLoadAt(raw_path, torture_background);
    torture_palette = torture_buf + image_space;
    LbFileLoadAt(pal_name, torture_palette);
    // Load DAT/TAB sprites for doors
    for (int idx = 0; idx < TORTURE_DOORS_COUNT; ++idx) {
        char tab_name[2048];
        char dat_name[2048];
        strcpy(tab_name, prepare_file_fmtpath(FGrp_LoData,"door%02d.tab", idx + 1));
        strcpy(dat_name, prepare_file_fmtpath(FGrp_LoData,"door%02d.dat", idx + 1));
        doors[idx].sprites = load_spritesheet(dat_name, tab_name);
        if (!doors[idx].sprites) ERRORLOG("Unable to load torture door %d", idx + 1);
    }
    fronttor_sprites = load_spritesheet("ldata/fronttor.dat", "ldata/fronttor.tab");
    if (!fronttor_sprites) ERRORLOG("Unable to load torture sprites");
    frontend_load_data_reset();
    memcpy(&frontend_palette, torture_palette, PALETTE_SIZE);
    torture_state.action = 0;
    torture_door_selected = -1;
    torture_end_sprite = -1;
    torture_sprite_direction = 0;
    memset(door_sound_state, 0, TORTURE_DOORS_COUNT*sizeof(struct DoorSoundState));

    struct PlayerInfo* player = get_my_player();
    if (player->victory_state == VicS_WonLevel)
    {
        LbMouseChangeSpriteAndHotspot(get_sprite(fronttor_sprites, 1), 0, 0);
    } else
    {
        LbMouseChangeSpriteAndHotspot(0, 0, 0);
    }
    torture_left_button = 0;
    torture_idle_start = LbTimerClock();
    torture_screen_start = torture_idle_start;
}

TbBool fronttorture_draw(void)
{
  const int img_width = 640;
  const int img_height = 480;
  // Only 8bpp supported for now
  if (LbGraphicsScreenBPP() != 8)
    return false;
  int units_per_px = min(units_per_pixel, units_per_pixel_min * 16 / 10);
  int w = img_width * units_per_px / 16;
  int h = img_height * units_per_px / 16;
  // Starting point coords
  int spx = (RendererPhysicalWidth() - w) >> 1;
  int spy = (RendererPhysicalHeight() - h) >> 1;
  struct RendererPresentImageDesc desc = {0};
  desc.dst_x = spx;  desc.dst_y = spy;
  desc.dst_w = w;    desc.dst_h = h;
  desc.src = torture_background;  desc.src_pitch = img_width;
  desc.src_w = img_width;         desc.src_h = img_height;
  RendererPresentImage(&desc);

  for (int i = 0; i < torture_doors_available; i++)
  {
      const struct TbSprite* spr;
      if (i == torture_door_selected)
      {
          spr = get_sprite(doors[i].sprites, torture_sprite_frame);
    } else
    {
      spr = get_sprite(doors[i].sprites, 1);
    }
    LbSpriteDrawResized(spx + doors[i].pos_spr_x*units_per_px/16, spy + doors[i].pos_spr_y*units_per_px/16, units_per_px, spr);
  }
  if (get_my_player()->victory_state == VicS_WonLevel)
  {
      // Leaving takes Space, Enter or Escape - a touch screen has none of them.
      draw_touch_key_button(get_string(GUIStr_FinishLevel), KC_SPACE, KMod_NONE, frontend_font[1], false);
  }
  return true;
}

void fronttorture_clear_state(void)
{
    torture_state.action = 0;
    torture_door_selected = -1;
}

void fronttorture_input(void)
{
    long x;
    long y;
    NetUserId user;
    clear_packets();
    struct PlayerInfo* player = get_my_player();
    struct Packet* pckt = get_local_packet();
    // Get inputs and create packet
    if (player->victory_state == VicS_WonLevel)
    {
        if (left_button_clicked)
        {
            torture_left_button = 1;
            left_button_clicked = 0;
        }
        if ((lbKeyOn[KC_SPACE]) || (lbKeyOn[KC_RETURN]) || (lbKeyOn[KC_ESCAPE]))
        {
            lbKeyOn[KC_SPACE] = 0;
            lbKeyOn[KC_RETURN] = 0;
            lbKeyOn[KC_ESCAPE] = 0;
            pckt->action |= 0x01;
        }
        if (torture_left_button)
            pckt->action |= 0x02;
        if (left_button_held)
            pckt->action |= 0x04;
        pckt->actn_par1 = GetMouseX();
        pckt->actn_par2 = GetMouseY();
    }
    if (network_is_active())
    {
        TbClockMSec now = LbTimerClock();
        if (now - torture_idle_start >= TORTURE_MULTIPLAYER_IDLE_TIMEOUT)
        {
            pckt->action |= 0x01;
        }
        if (now - torture_screen_start >= TORTURE_MULTIPLAYER_MAX_TIME)
        {
            pckt->action |= 0x01;
        }
    }
    // Exchange packet with other players
    if (network_is_active())
    {
        if (LbNetwork_ExchangeFrontend(pckt, game.packets, sizeof(struct Packet)))
            ERRORLOG("LbNetwork_Exchange failed");
    }
    // Determine the controlling user's mouse coords
    for (user = 0; user < MAX_NET_USERS; user++)
    {
        pckt = get_packet(user);
        if (pckt->action != 0)
            break;
    }
    if (user < MAX_NET_USERS)
    {
        x = pckt->actn_par1;
        y = pckt->actn_par2;
        torture_idle_start = LbTimerClock();
    } else
    {
        pckt = get_local_packet();
        x = 0;
        y = 0;
    }
    if ((pckt->action & 0x01) != 0)
    {
        frontend_set_state(FeSt_LEVEL_STATS);
        return;
    }
    // Get active door
    long door_id = torture_door_over_point(x, y);
    if ((torture_door_selected != -1) && (torture_door_selected != door_id))
        door_id = -1;
    // Make the action
    if (door_id == -1)
      torture_left_button = 0;
    switch (torture_state.action)
    {
    case 0:
        if (door_id != -1)
        {
          torture_state.action = 1;
          torture_sprite_direction = 1;
          torture_door_selected = door_id;
          torture_sprite_frame = 3;
          torture_end_sprite = 7;
        }
        break;
    case 1:
        if (torture_sprite_frame == torture_end_sprite)
        {
          if (door_id == -1)
          {
            torture_state.action = 2;
            torture_sprite_frame = 8;
            torture_end_sprite = 4;
            torture_sprite_direction = -1;
          } else
          if ((pckt->action & (0x02|0x04)) != 0)
          {
            torture_state.action = 3;
            torture_left_button = 0;
            torture_sprite_frame = 7;
            torture_end_sprite = 11;
            torture_sprite_direction = 1;
            torture_play_sound(torture_door_selected, true);
          }
        }
        break;
    case 2:
        if (torture_sprite_frame == torture_end_sprite)
        {
          torture_state.action = 0;
          torture_door_selected = -1;
        }
        break;
    case 3:
        if (torture_sprite_frame == torture_end_sprite)
        {
          if (((pckt->action & 0x04) == 0) || (door_id == -1))
          {
            torture_state.action = 4;
            torture_sprite_frame = 12;
            torture_end_sprite = 8;
            torture_sprite_direction = -1;
            torture_play_sound(torture_door_selected, false);
          }
        }
        break;
    case 4:
        if (torture_sprite_frame == torture_end_sprite)
        {
          torture_state.action = 1;
          torture_sprite_frame = 7;
          torture_end_sprite = 7;
        }
        break;
    }
}

void fronttorture_update(void)
{
    if (torture_state.action != 0)
    {
      if ( torture_sprite_frame != torture_end_sprite )
        torture_sprite_frame += torture_sprite_direction;
    }
    SoundEmitterID emit_id = get_emitter_id(S3DGetSoundEmitter(Non3DEmitter));
    for (int i = 0; i < TORTURE_DOORS_COUNT; i++)
    {
        struct DoorDesc* door = &doors[i];
        struct DoorSoundState* doorsnd = &door_sound_state[i];
        if (doorsnd->volume_step != 0)
        {
            int volume = doorsnd->volume_step + doorsnd->current_volume;
            if (volume <= 0)
            {
                volume = 0;
                doorsnd->volume_step = 0;
                stop_sample(emit_id, door->smptbl_id);
            } else
            if (volume >= FULL_LOUDNESS)
            {
                volume = FULL_LOUDNESS;
                doorsnd->volume_step = 0;
            }
            doorsnd->current_volume = volume;
            if (volume > 0)
            {
              SetSampleVolume(emit_id, door->smptbl_id, (settings.sound_volume * volume) / FULL_LOUDNESS);
            }
        }
    }
}
/******************************************************************************/
