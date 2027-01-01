/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file PlatformMacOSGestures.h
 *     macOS trackpad gestures that SDL does not forward.
 * @par Purpose:
 *     Collects the trackpad rotation gesture (two fingers twisting).
 * @par Comment:
 *     SDL forwards pinch (magnify) but not rotate; the touches themselves do
 *     not reach the game either. A local NSEvent monitor picks up the
 *     rotation; the input code takes it once per frame.
 * @author   KeeperFX Team
 * @date     06 Dec 2026
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#ifndef KFX_PLATFORM_MACOS_GESTURES_H
#define KFX_PLATFORM_MACOS_GESTURES_H

#ifdef __cplusplus
extern "C" {
#endif

/** Starts listening for trackpad rotation gestures (main thread, after SDL video init). */
void macos_gestures_install(void);
/** Rotation since the last call, degrees, positive = counterclockwise. */
float macos_gestures_take_rotation(void);

#ifdef __cplusplus
}
#endif

#endif // KFX_PLATFORM_MACOS_GESTURES_H
