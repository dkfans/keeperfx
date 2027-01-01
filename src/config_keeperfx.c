/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file config_keeperfx.c
 * @par Purpose:
 *     load the main keeperfx.cfg config file.
 * @par Comment:
 *     None.
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#include "kfx_memory.h"
#include "pre_inc.h"
#include "config_keeperfx.h"

#include <stdarg.h>
#include "globals.h"
#include "bflib_basics.h"
#include "bflib_math.h"
#include "bflib_fileio.h"
#include "bflib_dernc.h"
#include "bflib_enet.h"
#include "bflib_video.h"
#include "kfx/renderer/RendererManager.h" // RENDERER_SOFTWARE/RENDERER_OPENGL
#include "bflib_keybrd.h"
#include "bflib_datetm.h"
#include "bflib_mouse.h"
#include "bflib_sound.h"
#include "bflib_fmvids.h"
#include "bflib_sprfnt.h"
#include "config_campaigns.h"
#include "engine_render.h"
#include "frontend.h"
#include "front_simple.h"
#include "front_input.h"
#include "gui_draw.h"
#include "gui_msgs.h"
#include "scrcapt.h"
#include "sounds.h"
#include "vidmode.h"
#include "kfx/display/DisplaySettings.h"
#include "moonphase.h"
#include "keeperfx.hpp"
#include "net_matchmaking.h"
#include "post_inc.h"

#ifdef __cplusplus
extern "C" {
#endif
/******************************************************************************/


static const char keeper_config_file[]="keeperfx.cfg";

char cmd_char = '!';
unsigned short AtmosRepeat = 1013;
unsigned short AtmosStart = 1014;
unsigned short AtmosEnd = 1034;
TbBool AssignCpuKeepers = 0;
struct InstallInfo install_info;
char keeper_runtime_directory[152];
short api_enabled = false;
uint16_t api_port = 5599;
uint32_t packetsave_max_kb = 32768;
TbBool replays_enabled = true;
uint32_t max_replays[ReplTyp_Count] = {5, 5, 10};
uint32_t replay_rewind_buffer_kb = 65536;
unsigned long features_enabled = 0;
static unsigned char parchment_map_fade_turns = 0;
static long max_sound_voices = SOUNDS_DEFAULT_COUNT;
static int sound_mixing_mode = SndMix_Balanced;
unsigned char viewport_mode = VpMode_Original;
/* Stopgap until renderer preferences are set in game. */
TbBool creature_outline_enabled = true;
TbBool exit_on_lua_error = false;
TbBool FLEE_BUTTON_DEFAULT = false;
TbBool IMPRISON_BUTTON_DEFAULT = false;

/**
 * Language 3-char abbreviations.
 * These are selected from ISO 639-2/B naming standard.
 */
const struct NamedCommand lang_type[] = {
  {"ENG", Lang_English},
  {"FRE", Lang_French},
  {"GER", Lang_German},
  {"ITA", Lang_Italian},
  {"SPA", Lang_Spanish},
  {"SWE", Lang_Swedish},
  {"POL", Lang_Polish},
  {"DUT", Lang_Dutch},
  {"HUN", Lang_Hungarian},
  {"KOR", Lang_Korean},
  {"DAN", Lang_Danish},
  {"NOR", Lang_Norwegian},
  {"CZE", Lang_Czech},
  {"ARA", Lang_Arabic},
  {"RUS", Lang_Russian},
  {"JPN", Lang_Japanese},
  {"CHI", Lang_ChineseInt}, // Simplified Chinese
  {"CHT", Lang_ChineseTra}, // Traditional Chinese (not from ISO 639-2/B)
  {"POR", Lang_Portuguese},
  {"HIN", Lang_Hindi},
  {"BEN", Lang_Bengali},
  {"JAV", Lang_Javanese},
  {"LAT", Lang_Latin}, // Classic Latin
  {"UKR", Lang_Ukrainian},
  {NULL,  Lang_Unset},
  };

const struct NamedCommand scrshot_type[] = {
  {"PNG", 1},
  {"BMP", 2},
  {NULL,  0},
  };

const struct NamedCommand atmos_volume[] = {
  {"LOW",     64},
  {"MEDIUM", 128},
  {"HIGH",   255},
  {NULL,  0},
  };

const struct NamedCommand atmos_freq[] = {
  {"LOW",    3200},
  {"MEDIUM",  800},
  {"HIGH",    400},
  {NULL,  0},
  };

const struct NamedCommand conf_commands[] = {
  {"INSTALL_PATH",         1},
  {"INSTALL_TYPE",         2},
  {"LANGUAGE",             3},
  {"KEYBOARD",             4},
  {"SCREENSHOT",           5},
  {"FRONTEND_RES",         6},
  {"INGAME_RES",           7},
  {"CENSORSHIP",           8},
  {"POINTER_SENSITIVITY",  9},
  {"ATMOSPHERIC_SOUNDS",  10},
  {"ATMOS_VOLUME",        11},
  {"ATMOS_FREQUENCY",     12},
  {"ATMOS_SAMPLES",       13},
  {"RESIZE_MOVIES",       14},
  {"GUI_BLINK_RATE",      15},
  {"NEUTRAL_FLASH_RATE",  16},
  {"FREEZE_GAME_ON_FOCUS_LOST"     , 17},
  {"UNLOCK_CURSOR_WHEN_GAME_PAUSED", 18},
  {"LOCK_CURSOR_IN_POSSESSION"     , 19},
  {"PAUSE_MUSIC_WHEN_GAME_PAUSED"  , 20},
  {"MUTE_AUDIO_ON_FOCUS_LOST"      , 21},
  {"STARTUP"                       , 22},
  {"SKIP_HEART_ZOOM"               , 23},
  {"CURSOR_EDGE_CAMERA_PANNING"    , 24},
  {"DELTA_TIME"                    , 25},
  {"CREATURE_STATUS_SIZE"          , 26},
  {"MAX_ZOOM_DISTANCE"             , 27},
  {"DISPLAY_NUMBER"                , 28},
  {"MUSIC_FROM_DISK"               , 29},
  {"HAND_SIZE"                     , 30},
  {"LINE_BOX_SIZE"                 , 31},
  {"COMMAND_CHAR"                  , 32},
  {"API_ENABLED"                   , 33},
  {"API_PORT"                      , 34},
  {"EXIT_ON_LUA_ERROR"             , 35},
  {"TURNS_PER_SECOND"              , 36},
  {"FLEE_BUTTON_DEFAULT"           , 37},
  {"IMPRISON_BUTTON_DEFAULT"       , 38},
  {"FRAMES_PER_SECOND"             , 39},
  {"TAG_MODE_TOGGLING"             , 40},
  {"DEFAULT_TAG_MODE"              , 41},
  {"ZOOM_TO_MOUSE"                 , 42},
  {"ROTATE_AROUND_MOUSE"           , 43},
  {"VSYNC"                         , 44},
  {"RELATIVE_MOUSE_MODE"           , 45},
  {"CAPTURE_CURSOR"                , 46},
  {"MATCHMAKING_SERVER"            , 47},
  {"MULTIPLAYER_PORT"              , 48},
  {"RENDERER"                      , 49},
  {"VIEWPORT_MODE"                 , 50},
  {"PARCHMENT_MAP_FADE"            , 51},
  {"AUTOMATIC_REPLAYS"             , 52},
  {"MAX_REPLAYS"                   , 53},
  {"REPLAY_MAX_SIZE"               , 54},
  {"CHAT_FONT_SIZE"                , 55},
  {"REPLAY_REWIND_BUFFER_SIZE"     , 56},
  {"MAX_SOUND_VOICES"              , 57},
  {"DISPLAY_MODE"                  , 58},
  {"RESOLUTION"                    , 59},
  {"SOUND_MIXING"                  , 60},
  {"CREATURE_OUTLINE"              , 61},
  {NULL,                   0},
  };

  static const struct NamedCommand sound_mixing_desc[] = {
  {"BALANCED",  SndMix_Balanced},
  {"UNLIMITED", SndMix_Unlimited},
  {"CLASSIC",   SndMix_Classic},
  {NULL,        0},
  };

  const struct NamedCommand viewport_mode_desc[] = {
  {"ORIGINAL",       VpMode_Original},
  {"FULL",           VpMode_Full},
  {"FULL_LETTERBOX", VpMode_FullLetterbox},
  {NULL,             0},
  };

  const struct NamedCommand renderer_type_desc[] = {
  {"SOFTWARE",     RENDERER_SOFTWARE},
  {"OPENGL",       RENDERER_OPENGL},
  {"AUTO",         RENDERER_AUTO},
  {NULL,           0},
  };

  const struct NamedCommand vidscale_type[] = {
  {"OFF",          0}, // No scaling of Smacker Video
  {"DISABLED",     0},
  {"FALSE",        0},
  {"NO",           0},
  {"0",            0},
  {"FIT",          SMK_FullscreenFit}, // Fit to fullscreen, using letterbox and pillarbox as necessary
  {"ON",           SMK_FullscreenFit}, // Duplicate of FIT, for legacy reasons
  {"ENABLED",      SMK_FullscreenFit},
  {"TRUE",         SMK_FullscreenFit},
  {"YES",          SMK_FullscreenFit},
  {"1",            SMK_FullscreenFit},
  {"STRETCH",      SMK_FullscreenStretch}, // Stretch to fullscreen - ignores aspect ratio difference between source and destination
  {"CROP",         SMK_FullscreenCrop}, // Fill fullscreen and crop - no letterbox or pillarbox
  {"4BY3",         SMK_FullscreenFit | SMK_FullscreenStretch}, // [Aspect Ratio correction mode] - stretch 320x200 to 4:3 (i.e. increase height by 1.2)
  {"PIXELPERFECT", SMK_FullscreenFit | SMK_FullscreenCrop}, // integer multiple scale only (FIT)
  {"4BY3PP",       SMK_FullscreenFit | SMK_FullscreenStretch | SMK_FullscreenCrop}, // integer multiple scale only (4BY3)
  {NULL,           0},
  };

  const struct NamedCommand startup_parameters[] = {
  {"LEGAL",                   1},
  {"FX",                      2},
  {"BULLFROG",                3}, // hidden
  {"EA",                      4}, // hidden
  {"INTRO",                   5},
  {NULL,                      0},
  };

  const struct NamedCommand tag_modes[] = {
  {"SINGLE",   1},
  {"DRAG",     2},
  {"PRESET",   3}, //legacy
  {"REMEMBER", 3},
  {NULL,       0},
  };

  const struct NamedCommand zoom_to_mouse_options[] = {
  {"WHEEL",    ZoomToMouse_Wheel},
  {NULL,       0},
  };

  const struct NamedCommand rotate_around_mouse_options[] = {
  {"ROTATION_KEYS", RotateAroundMouse_RotationKeys},
  {"MOVEMENT_KEYS", RotateAroundMouse_MovementKeys},
  {NULL,            0},
  };

unsigned int vid_scale_flags = SMK_FullscreenFit;


/******************************************************************************/
#ifdef __cplusplus
}
#endif
/******************************************************************************/

/**
 * Returns if the censorship is on. This mostly affects blood.
 * Originally, censorship was on for german language.
 */
TbBool local_censorship_enabled(void)
{
  return ((features_enabled & Ft_Censorship) != 0);
}

/**
 * Returns if Athmospheric sound is on.
 */
TbBool atmos_sounds_enabled(void)
{
  return ((features_enabled & Ft_Atmossounds) != 0);
}

/**
 * Returns if Resize Movie is on.
 */
TbBool resize_movies_enabled(void)
{
  return ((features_enabled & Ft_Resizemovies) != 0);
}

#include "game_legacy.h" // it would be nice to not have to include this
/**
 * Returns if we should freeze the game, if the game window loses focus.
 */
TbBool freeze_game_on_focus_lost(void)
{
    if (network_is_active())
    {
        return false;
    }
  return ((features_enabled & Ft_FreezeOnLoseFocus) != 0);
}

/**
 * Returns if we should unlock the mouse cursor from the window, if the user pauses the game.
 */
TbBool unlock_cursor_when_game_paused(void)
{
  return ((features_enabled & Ft_UnlockCursorOnPause) != 0);
}

/**
 * Returns if we should lock the mouse cursor to the window, when the user enters possession mode (when the cursor is already unlocked).
 */
TbBool lock_cursor_in_possession(void)
{
  return ((features_enabled & Ft_LockCursorInPossession) != 0);
}

/**
 * Returns if the mouse should use SDL relative ("raw") mode instead of the grab-and-warp scheme.
 */
TbBool use_relative_mouse_mode(void)
{
  return ((features_enabled & Ft_RelativeMouseMode) != 0);
}

/** Simultaneous sound limit from keeperfx.cfg, already clamped. */
long get_max_sound_voices(void)
{
    return max_sound_voices;
}
int get_sound_mixing_mode(void)
{
    return sound_mixing_mode;
}

/** This machine's map fade length in turns, from keeperfx.cfg; 0 means no fade. */
unsigned char get_parchment_map_fade_turns(void)
{
    return parchment_map_fade_turns;
}
/**
 * Returns if we should pause the music, if the user pauses the game.
 */
TbBool pause_music_when_game_paused(void)
{
  return ((features_enabled & Ft_PauseMusicOnGamePause) != 0);
}

/**
 * Returns if we should mute the game audio, if the game window loses focus.
 */
TbBool mute_audio_on_focus_lost(void)
{
  return ((features_enabled & Ft_MuteAudioOnLoseFocus) != 0);
}

TbBool is_feature_on(unsigned long feature)
{
  return ((features_enabled & feature) != 0);
}

void set_skip_heart_zoom_feature(TbBool enable)
{
  if (enable)
    features_enabled |= Ft_SkipHeartZoom;
  else
    features_enabled &= ~Ft_SkipHeartZoom;
}

TbBool get_skip_heart_zoom_feature(void)
{
  return ((features_enabled & Ft_SkipHeartZoom) != 0);
}

/**
 * Returns copy of the requested language string in lower case.
 */
const char *get_language_lwrstr(int lang_id)
{
    const char* src = get_conf_parameter_text(lang_type, lang_id);
#if (BFDEBUG_LEVEL > 0)
  if (strlen(src) != 3)
      WARNLOG("Bad text code for language index %d",(int)lang_id);
#endif
  static char lang_str[4];
  snprintf(lang_str, 4, "%s", src);
  make_lowercase(lang_str);
  return lang_str;
}

TbBool prepare_diskpath(char *buf,long buflen)
{
    int i = strlen(buf) - 1;
    if (i >= buflen)
        i = buflen - 1;
    if (i < 0)
        return false;
    // Strip trailing path separators and whitespace.
    while (i > 0)
    {
        if ((buf[i] != '\\') && (buf[i] != '/') &&
            ((unsigned char)(buf[i]) > 32))
            break;
        i--;
    }
    // Also strip trailing "/." and "\." (current-directory components).
    // This normalises paths like "ux0:data/keeperfx/./" -> "ux0:data/keeperfx"
    // which result from resolving a relative INSTALL_PATH such as "./".
    while (i >= 1 && buf[i] == '.' && (buf[i-1] == '/' || buf[i-1] == '\\'))
    {
        i -= 2; // drop the "/."
        // strip any additional trailing separators left behind
        while (i > 0 && (buf[i] == '/' || buf[i] == '\\'))
            i--;
    }
    buf[i+1]='\0';
    return true;
}

static void load_string_configuration(const char *buf, int32_t len, const char *config_textname)
{
    // Set text line number - we don't have blocks so we need to initialize it manually
    text_line_number = 1;
    int32_t pos = 0;
#define COMMAND_TEXT(cmd_num) get_conf_parameter_text(conf_commands,cmd_num)
    while (pos<len)
    {
      // Finding command number in this line
      int i = 0;
      int cmd_num = recognize_conf_command(buf, &pos, len, conf_commands);
      // Now store the config item in correct place
      int k;
      char word_buf[128];
      switch (cmd_num)
      {
      case 1: // INSTALL_PATH
          i = get_conf_parameter_whole(buf,&pos,len,install_info.inst_path,sizeof(install_info.inst_path));
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't read \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          prepare_diskpath(install_info.inst_path,sizeof(install_info.inst_path));
          // If the path is relative, resolve it against keeper_runtime_directory.
          // This makes INSTALL_PATH=./ work on platforms where CWD != data dir.
          if (install_info.inst_path[0] != '/' && strchr(install_info.inst_path, ':') == NULL) {
              char resolved[304];
              snprintf(resolved, sizeof(resolved), "%s/%s", keeper_runtime_directory, install_info.inst_path);
              prepare_diskpath(resolved, sizeof(resolved));
              strncpy(install_info.inst_path, resolved, sizeof(install_info.inst_path)-1);
              install_info.inst_path[sizeof(install_info.inst_path)-1] = '\0';
          }
          break;
      case 3: // LANGUAGE
          i = recognize_conf_parameter(buf,&pos,len,lang_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          install_info.lang_id = i;
          break;
      case 5: // SCREENSHOT
          i = recognize_conf_parameter(buf,&pos,len,scrshot_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          screenshot_format = i;
          break;
      case 6: // FRONTEND_RES (replaced by one window for menus, movies and play)
          DisplaySettings_NoteLegacyFrontendRes();
          break;
      case 7: // INGAME_RES (translated once when DISPLAY_MODE/RESOLUTION are absent)
          DisplaySettings_ClearLegacyModes();
          while (get_conf_parameter_single(buf,&pos,len,word_buf,sizeof(word_buf)) > 0)
              DisplaySettings_AddLegacyModeWord(word_buf);
          break;
      case 8: // CENSORSHIP
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          if (i == 1)
              features_enabled |= Ft_Censorship;
          else
              features_enabled &= ~Ft_Censorship;
          break;
      case 9: // POINTER_SENSITIVITY
          if (get_conf_parameter_single(buf,&pos,len,word_buf,sizeof(word_buf)) > 0)
          {
            i = atoi(word_buf);
          }
          if ((i >= 0) && (i <= 10000)) {
              base_mouse_sensitivity = i*256/100;
          } else {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
          }
          break;
      case 10: // Atmospheric sound
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          if (i == 1)
              features_enabled |= Ft_Atmossounds;
          else
              features_enabled &= ~Ft_Atmossounds;
          break;
      case 11: // Atmospheric Sound Volume
          i = recognize_conf_parameter(buf,&pos,len,atmos_volume);
          if (i <= 0)
          {
            CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          else
          {
            atmos_sound_volume = i;
            break;
          }
      case 12: // Atmospheric Sound Frequency - Chance of 1 in X
          i = recognize_conf_parameter(buf,&pos,len,atmos_freq);
          if (i <= 0)
          {
            CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          else
          {
            atmos_sound_frequency = i;
            break;
          }
      case 13: // Atmos_samples
          for (i=0; i<3; i++)
          {
            if (get_conf_parameter_single(buf,&pos,len,word_buf,sizeof(word_buf)) > 0)
              k = atoi(word_buf);
            else
              k = -1;
            if (k<=0)
            {
                CONFWRNLOG("Couldn't recognize setting %d in \"%s\" command of %s file.",
                   i+1,COMMAND_TEXT(cmd_num),config_textname);
               continue;
            }
            switch (i)
            {
            case 0:
                AtmosStart = k;
                break;
            case 1:
                AtmosEnd = k;
                break;
            case 2:
                AtmosRepeat = k;
                break;
            }
          }
          break;
      case 14: // Resize Movies
          i = recognize_conf_parameter(buf,&pos,len,vidscale_type);
          if (i < 0)
          {
            CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          if (i > 0) {
            features_enabled |= Ft_Resizemovies;
            vid_scale_flags = i;
          }
          else {
            features_enabled &= ~Ft_Resizemovies;
          }
          break;
      case 15: // GUI_BLINK_RATE
          if (get_conf_parameter_single(buf, &pos, len, word_buf, sizeof(word_buf)) > 0)
          {
              i = atoi(word_buf);
          }
          if (i < 1)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.", COMMAND_TEXT(cmd_num), config_textname);
              break;
          }
          else if (i > 160)
          {
              CONFWRNLOG("Value %d out of range for \"%s\" command of %s file. Set to 160.", i, COMMAND_TEXT(cmd_num), config_textname);
              i = 160;
          }
          gui_blink_rate = i;
          break;
      case 16: // NEUTRAL_FLASH_RATE
          if (get_conf_parameter_single(buf, &pos, len, word_buf, sizeof(word_buf)) > 0)
          {
              i = atoi(word_buf);
          }
          if (i < 1)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.", COMMAND_TEXT(cmd_num), config_textname);
              break;
          }
          else if (i > 160)
          {
              CONFWRNLOG("Value %d out of range for \"%s\" command of %s file. Set to 160.",i, COMMAND_TEXT(cmd_num), config_textname);
              i = 160;
          }
          neutral_flash_rate = i;
          break;
      case 17: // FREEZE_GAME_ON_FOCUS_LOST
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          if (i == 1)
              features_enabled |= Ft_FreezeOnLoseFocus;
          else
              features_enabled &= ~Ft_FreezeOnLoseFocus;
          break;
      case 18: // UNLOCK_CURSOR_WHEN_GAME_PAUSED
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          if (i == 1)
              features_enabled |= Ft_UnlockCursorOnPause;
          else
              features_enabled &= ~Ft_UnlockCursorOnPause;
          break;
      case 19: // LOCK_CURSOR_IN_POSSESSION
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          if (i == 1)
              features_enabled |= Ft_LockCursorInPossession;
          else
              features_enabled &= ~Ft_LockCursorInPossession;
          break;
      case 20: // PAUSE_MUSIC_WHEN_GAME_PAUSED
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          if (i == 1)
              features_enabled |= Ft_PauseMusicOnGamePause;
          else
              features_enabled &= ~Ft_PauseMusicOnGamePause;
          break;
      case 21: // MUTE_AUDIO_ON_FOCUS_LOST
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          if (i == 1)
              features_enabled |= Ft_MuteAudioOnLoseFocus;
          else
              features_enabled &= ~Ft_MuteAudioOnLoseFocus;
          break;
        case 22: // STARTUP
          start_params.startup_flags = 0;
          while (get_conf_parameter_single(buf,&pos,len,word_buf,sizeof(word_buf)) > 0)
          {
            k = get_id(startup_parameters, word_buf);
            switch (k)
            {
              case 1: // LEGAL
                set_flag(start_params.startup_flags, SFlg_Legal);
                break;
              case 2: // FX
                set_flag(start_params.startup_flags, SFlg_FX);
                break;
              case 3: // BULLFROG
                set_flag(start_params.startup_flags, SFlg_Bullfrog);
                break;
              case 4: // EA
                set_flag(start_params.startup_flags, SFlg_EA);
                break;
              case 5: // INTRO
                set_flag(start_params.startup_flags, SFlg_Intro);
                break;
              default:
                CONFWRNLOG("Incorrect value of \"%s\" parameter \"%s\" in %s file.",
                   COMMAND_TEXT(cmd_num), word_buf, config_textname);
                break;
              }
          }
          break;
        case 24: //CURSOR_EDGE_CAMERA_PANNING
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          if (i == 1)
              features_enabled &= ~Ft_DisableCursorCameraPanning;
          else
              features_enabled |= Ft_DisableCursorCameraPanning;
          break;
        case 25: //DELTA_TIME
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          if (i == 1)
              features_enabled |= Ft_DeltaTime;
          else
              features_enabled &= ~Ft_DeltaTime;
          break;
      case 26: // CREATURE_STATUS_SIZE
          if (get_conf_parameter_single(buf,&pos,len,word_buf,sizeof(word_buf)) > 0)
          {
            i = atoi(word_buf);
          }
          if ((i >= 0) && (i <= 32768)) {
              creature_status_size = i;
          } else {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",COMMAND_TEXT(cmd_num),config_textname);
          }
          break;
      case 27: // MAX_ZOOM_DISTANCE
          if (get_conf_parameter_single(buf,&pos,len,word_buf,sizeof(word_buf)) > 0)
          {
            i = atoi(word_buf);
          }
          if ((i >= 0) && (i <= 32768)) {
              if (i > 100) {i = 100;}
              zoom_distance_setting = LbLerp(4100, CAMERA_ZOOM_MIN, (float)i/100.0);
              frontview_zoom_distance_setting = LbLerp(16384, FRONTVIEW_CAMERA_ZOOM_MIN, (float)i/100.0);
          } else {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",COMMAND_TEXT(cmd_num),config_textname);
          }
          break;
      case 28: // DISPLAY_NUMBER
          if (get_conf_parameter_single(buf,&pos,len,word_buf,sizeof(word_buf)) > 0)
          {
            i = atoi(word_buf);
          }
          if ((i >= 0) && (i <= 32768)) {
              display_id = ((i == 0) ? 0 : (i - 1));
              DisplaySettings_SetMonitor(display_id);
          } else {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",COMMAND_TEXT(cmd_num),config_textname);
          }
          break;
      case 29: // MUSIC_FROM_DISK
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          if (i == 1)
              features_enabled |= Ft_NoCdMusic;
          else
              features_enabled &= ~Ft_NoCdMusic;
          break;
      case 30: // HAND_SIZE
          if (get_conf_parameter_single(buf,&pos,len,word_buf,sizeof(word_buf)) > 0)
          {
            i = atoi(word_buf);
          }
          if ((i >= 0) && (i <= SHRT_MAX)) {
              global_hand_scale = i/100.0;
          } else {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",COMMAND_TEXT(cmd_num),config_textname);
          }
          break;
      case 31: // LINE_BOX_SIZE
          if (get_conf_parameter_single(buf,&pos,len,word_buf,sizeof(word_buf)) > 0)
          {
            i = atoi(word_buf);
          }
          if ((i >= 0) && (i <= 32768)) {
              line_box_size = i;
          } else {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",COMMAND_TEXT(cmd_num),config_textname);
          }
          break;
      case 33: // API_ENABLED
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          api_enabled = (i == 1);
          break;
      case 34: // API_PORT
          if (get_conf_parameter_single(buf,&pos,len,word_buf,sizeof(word_buf)) > 0)
          {
            i = atoi(word_buf);
          }
          if ((i >= 0) && (i <= UINT16_MAX)) {
              api_port = i;
          } else {
              CONFWRNLOG("Invalid API port '%s' in %s file.",COMMAND_TEXT(cmd_num),config_textname);
          }
          break;
      case 35: // EXIT_ON_LUA_ERROR
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          exit_on_lua_error = (i == 1);
          break;
      case 36: // TURNS_PER_SECOND
          if (get_conf_parameter_single(buf, &pos, len, word_buf, sizeof(word_buf)) > 0)
          {
              i = atoi(word_buf);
          }
          if ((i >= 0) && (i <= INT32_MAX))
          {
              if (!start_params.overrides[Clo_GameTurns])
              {
                  start_params.num_fps = i;
              }
          }
          else {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.", COMMAND_TEXT(cmd_num), config_textname);
          }
          break;
      case 37: // FLEE_BUTTON_DEFAULT
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
                break;
          }
          if (i == 1) {
              FLEE_BUTTON_DEFAULT = true;
          } else {
              FLEE_BUTTON_DEFAULT = false;
          }
          break;
      case 38: // IMPRISON_BUTTON_DEFAULT
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          if (i == 1) {
              IMPRISON_BUTTON_DEFAULT = true;
          } else {
              IMPRISON_BUTTON_DEFAULT = false;
          }
          break;
      case 39: // FRAMES_PER_SECOND
          if (!start_params.overrides[Clo_FramesPerSecond] && get_conf_parameter_whole(buf, &pos, len, word_buf, sizeof(word_buf)) > 0)
          {
              i = parse_draw_fps_config_val(word_buf, &start_params.num_fps_draw_main, &start_params.num_fps_draw_secondary);
              if (i <= 0)
                  CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.", COMMAND_TEXT(cmd_num), config_textname);
          }
          break;
      case 40: // TAG_MODE_TOGGLING
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          right_click_tag_mode_toggle = (i == 1);
          break;
      case 41: // DEFAULT_TAG_MODE
          i = recognize_conf_parameter(buf,&pos,len,tag_modes);
          if (i <= 0)
          {
            CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",COMMAND_TEXT(cmd_num),config_textname);
          }
          else
          {
            default_tag_mode = i;
          }
          break;
      case 42: // ZOOM_TO_MOUSE
          i = recognize_conf_parameter(buf, &pos, len, logicval_type);
          if (i == 1)
          {
              zoom_to_mouse_option = ZoomToMouse_Always;
              break;
          }
          else if (i == 2)
          {
              zoom_to_mouse_option = ZoomToMouse_Never;
              break;
          }
          else if (i <= 0)
          {
              i = recognize_conf_parameter(buf, &pos, len, zoom_to_mouse_options);
              if (i > 0)
              {
                  zoom_to_mouse_option = i;
                  break;
              }
          }
          CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                     COMMAND_TEXT(cmd_num), config_textname);
          break;
      case 43: // ROTATE_AROUND_MOUSE
          i = recognize_conf_parameter(buf, &pos, len, logicval_type);
          if (i == 1)
          {
              rotate_around_mouse_option = RotateAroundMouse_Always;
              break;
          }
          else if (i == 2)
          {
              rotate_around_mouse_option = RotateAroundMouse_Never;
              break;
          }
          else if (i <= 0)
          {
              i = recognize_conf_parameter(buf, &pos, len, rotate_around_mouse_options);
              if (i > 0)
              {
                rotate_around_mouse_option = i;
                break;
              }
          }
          CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                     COMMAND_TEXT(cmd_num), config_textname);
          break;
      case 44: // VSYNC
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          vsync_enabled = (i == 1);
          break;
      case 45: // RELATIVE_MOUSE_MODE
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          if (i == 1)
              features_enabled |= Ft_RelativeMouseMode;
          else
              features_enabled &= ~Ft_RelativeMouseMode;
          break;
      case 46: // CAPTURE_CURSOR
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          if (i!=1) lbMouseGrab = false;
          break;
      case 47: // MATCHMAKING_SERVER
          get_conf_parameter_single(buf,&pos,len,word_buf,sizeof(word_buf));
          if (get_id(logicval_type, word_buf) == 2)
          {
              matchmaking_enabled = false;
              matchmaking_set_server(NULL);
              SYNCLOG("Matchmaking disabled (server set to OFF)");
          }
          else
          {
              matchmaking_enabled = true;
              matchmaking_set_server(word_buf);
              SYNCLOG("Matchmaking server: %s", matchmaking_ws_url);
          }
          break;
      case 48: // MULTIPLAYER_PORT
          if (get_conf_parameter_single(buf, &pos, len, word_buf, sizeof(word_buf)) > 0)
          {
            i = atoi(word_buf);
          }
          if (i > 0 && i <= UINT16_MAX) {
            enet_port = i;
          } else {
            CONFWRNLOG("Invalid MULTIPLAYER_PORT '%s' in %s file.", COMMAND_TEXT(cmd_num), config_textname);
          }
          break;
      case 49: // RENDERER
          i = recognize_conf_parameter(buf,&pos,len,renderer_type_desc);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          requested_renderer_type = i;
          break;
      case 61: // CREATURE_OUTLINE
          i = recognize_conf_parameter(buf,&pos,len,logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          creature_outline_enabled = (i == 1);
          break;
      case 50: // VIEWPORT_MODE
          i = recognize_conf_parameter(buf,&pos,len,viewport_mode_desc);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                COMMAND_TEXT(cmd_num),config_textname);
            break;
          }
          viewport_mode = i;
          break;
      case 51: // PARCHMENT_MAP_FADE
          i = recognize_conf_parameter(buf, &pos, len, logicval_type);
          if (i == 1)
          {
              parchment_map_fade_turns = PARCHMENT_MAP_FADE_FAST_TURNS;
              break;
          }
          else if (i == 2)
          {
              parchment_map_fade_turns = 0;
              break;
          }
          else
          {
              if (get_conf_parameter_single(buf, &pos, len, word_buf, sizeof(word_buf)) <= 0)
              {
                  CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                      COMMAND_TEXT(cmd_num), config_textname);
                  break;
              }
              if (strcasecmp(word_buf, "ORIGINAL") == 0)
                  parchment_map_fade_turns = PARCHMENT_MAP_FADE_ORIGINAL_TURNS;
              else
                  CONFWRNLOG("Incorrect value of \"%s\" parameter in %s file; expected OFF or ON.",
                      COMMAND_TEXT(cmd_num), config_textname);
          }
          break;
      case 52: // AUTOMATIC_REPLAYS
          i = recognize_conf_parameter(buf, &pos, len, logicval_type);
          if (i <= 0)
          {
              CONFWRNLOG("Couldn't recognize \"%s\" command parameter in %s file.",
                  COMMAND_TEXT(cmd_num), config_textname);
              break;
          }
          replays_enabled = (i == 1);
          break;
      case 53: // MAX_REPLAYS
          i = 0;
          for (int typ = 0; typ < ReplTyp_Count; typ++)
          {
              if (get_conf_parameter_single(buf,&pos,len,word_buf,sizeof(word_buf)) > 0)
              {
                  i = atoi(word_buf);
                  if (i < 0) {
                      CONFWRNLOG("Invalid \"%s\" value in %s file.",COMMAND_TEXT(cmd_num),config_textname);
                      i = 0;
                  }
              }
              max_replays[typ] = i;
          }
          break;
      case 54: // REPLAY_MAX_SIZE
          i = -1;
          if (get_conf_parameter_single(buf, &pos, len, word_buf, sizeof(word_buf)) > 0)
          {
              i = atoi(word_buf);
          }
          if (i >= 0) {
              packetsave_max_kb = i;
          }
          else {
              CONFWRNLOG("Invalid \"%s\" value in %s file.", COMMAND_TEXT(cmd_num), config_textname);
          }
          break;
      case 55: // CHAT_FONT_SIZE
          i = -1;
          if (get_conf_parameter_single(buf, &pos, len, word_buf, sizeof(word_buf)) > 0)
          {
              i = atoi(word_buf);
          }
          if (i > 0) {
              chat_font_size = i;
          }
          else {
              CONFWRNLOG("Invalid \"%s\" value in %s file.", COMMAND_TEXT(cmd_num), config_textname);
          }
          break;
      case 56: // REPLAY_REWIND_BUFFER_SIZE
          i = -1;
          if (get_conf_parameter_single(buf, &pos, len, word_buf, sizeof(word_buf)) > 0)
          {
              i = atoi(word_buf);
          }
          if (i >= 0) {
              replay_rewind_buffer_kb = i;
          }
          else {
              CONFWRNLOG("Invalid \"%s\" value in %s file.", COMMAND_TEXT(cmd_num), config_textname);
          }
          break;
      case 57: // MAX_SOUND_VOICES
          i = -1;
          if (get_conf_parameter_single(buf, &pos, len, word_buf, sizeof(word_buf)) > 0)
          {
              i = atoi(word_buf);
          }
          if (i > 0) {
              max_sound_voices = clamp_sound_count(i);
          }
          else {
              CONFWRNLOG("Invalid \"%s\" value in %s file.", COMMAND_TEXT(cmd_num), config_textname);
          }
          break;
      case 60: // SOUND_MIXING
          i = recognize_conf_parameter(buf,&pos,len,sound_mixing_desc);
          if (i <= 0)
          {
              CONFWRNLOG("Expected BALANCED, UNLIMITED or CLASSIC for \"%s\" in %s file; using BALANCED.",
                  COMMAND_TEXT(cmd_num), config_textname);
              i = SndMix_Balanced;
          }
          sound_mixing_mode = i;
          break;
      case 58: // DISPLAY_MODE
          if ((get_conf_parameter_single(buf,&pos,len,word_buf,sizeof(word_buf)) <= 0)
              || !DisplaySettings_SetKindWord(word_buf))
              CONFWRNLOG("Expected WINDOWED, BORDERLESS, FULLSCREEN or SPAN_ALL for \"%s\" in %s file.",
                  COMMAND_TEXT(cmd_num), config_textname);
          break;
      case 59: // RESOLUTION
          DisplaySettings_ClearResolutions();
          while (get_conf_parameter_single(buf,&pos,len,word_buf,sizeof(word_buf)) > 0)
              DisplaySettings_AddResolutionWord(word_buf);
          break;
      case ccr_comment:
          break;
      case ccr_endOfFile:
          break;
      case 2: // INSTALL_TYPE
      case 4: // KEYBOARD
      case 23: //SKIP_HEART_ZOOM
      case 32: // COMMAND_CHAR
          CONFLOG("The \"%s\" setting is depricated.", COMMAND_TEXT(cmd_num));
          break;
      default:
          CONFWRNLOG("Unrecognized command in %s file.",config_textname);
          break;
      }
      skip_conf_to_next_line(buf,&pos,len);
    }
#undef COMMAND_TEXT
}

static void load_file_configuration(const char *fname, const char *sname, const char *config_textname, unsigned short flags)
{
  long len = LbFileLengthRnc(fname);
  if (len < 2)
  {
    if ((flags & CnfLd_IgnoreErrors) == 0)
      WARNMSG("%s file \"%s\" doesn't exist or is too small.", config_textname,sname);
    return;
  }
  if (len > 65536)
  {
    WARNMSG("%s file \"%s\" is too large.", config_textname,sname);
    return;
  }
  char* buf = (char*)KfxCalloc(len + 256, 1);
  if (buf == NULL)
    return;

  len = LbFileLoadAt(fname, buf);
  if (len>0)
  {
    SYNCDBG(7,"Processing %s file, %ld bytes", config_textname, len);
    buf[len] = '\0';
    load_string_configuration(buf, len, config_textname);
  }
  SYNCDBG(7,"%s loaded", config_textname);
  // Freeing
  KfxFree(buf);

}

static void load_configuration_for_mod(const struct ModConfigItem *mod_item)
{
    char mod_dir[256] = {0}, config_textname[256] = {0};
    sprintf(mod_dir, "%s/%s", MODS_DIR_NAME, mod_item->name);
    sprintf(config_textname, "Mod config '%s'", mod_item->name);

    char *fname = get_mod_file_path_fmt(mod_dir, FGrp_Main, "%s", keeper_config_file);
    load_file_configuration(fname, keeper_config_file, config_textname, CnfLd_IgnoreErrors);
}

static void load_configuration_for_mod_list(const struct ModConfigItem *mod_items, long mod_cnt)
{
    for (long i=0; i<mod_cnt; i++)
    {
        const struct ModConfigItem *mod_item = mod_items + i;
        if (mod_item->state.mod_dir == 0)
            continue;

        load_configuration_for_mod(mod_item);
    }
}

void load_configuration_for_mod_all(void)
{
    if (mods_conf.after_base_cnt > 0)
    {
        load_configuration_for_mod_list(mods_conf.after_base_item, mods_conf.after_base_cnt);
    }

    if (mods_conf.after_campaign_cnt > 0)
    {
        load_configuration_for_mod_list(mods_conf.after_campaign_item, mods_conf.after_campaign_cnt);
    }

    if (mods_conf.after_map_cnt > 0)
    {
        load_configuration_for_mod_list(mods_conf.after_map_item, mods_conf.after_map_cnt);
    }
}

short load_configuration(void)
{
  // Variables to use when recognizing parameters
  SYNCDBG(4,"Starting");
  // Preparing config file name and checking the file
  strcpy(install_info.inst_path,"");
  // Set default runtime directory and load the config file
  strcpy(keeper_runtime_directory,".");
  // Config file variables
  const char* sname; // Filename
  const char* fname; // Filepath

  if (start_params.ignore_mods == false)
  {
      load_mods_order_config_file();
      recheck_all_mod_exist();
  }
  else
  {
      SYNCMSG("Mod loading skipped");
  }

  // Check if custom config file is set '-config <file>'
  if (start_params.overrides[Clo_ConfigFile])
  {
    // Check if config override contains either '\\' or '/'
    // This means we'll use the absolute path to the config file
    if (strchr(start_params.config_file, '\\') != NULL || strchr(start_params.config_file, '/') != NULL) {
        // Get filename
        const char *backslash = strrchr(start_params.config_file, '\\');
        const char *slash = strrchr(start_params.config_file, '/');
        const char *last_separator = backslash > slash ? backslash : slash;
        sname = last_separator ? last_separator + 1 : start_params.config_file;
        // Get filepath
        fname = start_params.config_file; // Absolute path
    } else {
        sname = start_params.config_file;
        fname = prepare_file_path(FGrp_Main, sname);
    }
  }
  else
  {
    sname = keeper_config_file;
    fname = prepare_file_path(FGrp_Main, sname);
  }

  const char *config_textname = "Base config";
  load_file_configuration(fname, sname, config_textname, 0);

  load_configuration_for_mod_all();

  if (start_params.config_overrides != NULL)
    load_string_configuration(start_params.config_overrides, strlen(start_params.config_overrides), "CLI (-cfg)");

  // Returning if the setting are valid
  return (install_info.lang_id > 0) && (install_info.inst_path[0] != '\0');
}

/** CmdLine overrides allow settings from the command line to override the default settings, or those set in the config file.
 *
 * See enum CmdLineOverrides and struct StartupParameters -> TbBool overrides[CMDLINE_OVERRIDES].
 */
void process_cmdline_overrides(void)
{
  if (flag_is_set(start_params.operation_flags, GOF_SingleLevel)) {
    clear_flag(start_params.startup_flags, SFlg_Legal | SFlg_FX | SFlg_Intro);
  }
  // Use CD for music rather than OGG files
  if (start_params.overrides[Clo_CDMusic]) {
    features_enabled &= ~Ft_NoCdMusic;
  }
}

int parse_draw_fps_config_val(const char *arg, int32_t *fps_draw_main, int32_t *fps_draw_secondary)
{
  int cnt = 0, val1 = 0, val2 = 0;
  long len = strlen(arg);
  int32_t pos = 0;
  char word_buf[32];
  for (int i=0; i<2; i++)
  {
    if (get_conf_parameter_single(arg,&pos,len,word_buf,sizeof(word_buf)) <= 0)
      break;

    switch (i)
    {
    case 0:
      if (strcasecmp(word_buf, "auto") == 0) {
        val1=-1;
        cnt++;
      } else {
        val1 = atoi(word_buf);
        if (val1 >= 0){
          cnt++;
        } else {
          i=2; // jump out for loop
          break;
        }
      }
      break;
    case 1:
        val2 = atoi(word_buf);
        if (val2 >= 0){
          cnt++;
        } else {
          i=2; // jump out for loop
          break;
        }
      break;
    }
  }

  if (cnt > 0) {
    *fps_draw_main = val1;
  }
  if (cnt > 1) {
    *fps_draw_secondary = val2;
  }

  return cnt;
}


/******************************************************************************/
