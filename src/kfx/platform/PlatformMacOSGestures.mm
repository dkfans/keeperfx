/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file PlatformMacOSGestures.mm
 *     macOS trackpad gestures that SDL does not forward.
 * @par Purpose:
 *     Local NSEvent monitor for the trackpad rotation gesture.
 * @par Comment:
 *     See PlatformMacOSGestures.h.
 * @author   KeeperFX Team
 * @date     06 Dec 2026
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#include "../../pre_inc.h"
#include "PlatformMacOSGestures.h"
#import <AppKit/AppKit.h>
#include "../../post_inc.h"

static id g_rotate_monitor = nil;
static float g_rotation = 0.0f;

extern "C" void macos_gestures_install(void)
{
    if (g_rotate_monitor != nil)
        return;
    g_rotate_monitor = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskRotate
                                                             handler:^NSEvent *(NSEvent *event) {
        g_rotation += [event rotation];
        return event;
    }];
}

extern "C" float macos_gestures_take_rotation(void)
{
    const float rotation = g_rotation;
    g_rotation = 0.0f;
    return rotation;
}
