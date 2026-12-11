/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file CameraGesture.cpp
 *     Camera gestures from trackpads and touch screens.
 * @par Purpose:
 *     Accumulates gesture deltas between frames.
 * @par Comment:
 *     See CameraGesture.h.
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
#include "CameraGesture.h"
#include <cmath>
#include "../../post_inc.h"

namespace {

// One game zoom step changes the zoom by 100/85 (engine_camera.c).
const float ZoomStepLog = std::log(100.0f / 85.0f);
const float AngleUnitsPerRadian = 2048.0f / (2.0f * 3.14159265358979f);

struct State {
    float pan_x = 0.0f;
    float pan_y = 0.0f;
    float zoom_log = 0.0f;
    float rotate = 0.0f; // game angle units
    int32_t pivot_x = 0;
    int32_t pivot_y = 0;
    bool has_pivot = false;
};

State g_state;

int32_t take_whole(float &value)
{
    const float whole = std::trunc(value);
    value -= whole;
    return (int32_t)whole;
}

} // namespace

extern "C" void camera_gesture_add_pan(float dx, float dy)
{
    g_state.pan_x += dx;
    g_state.pan_y += dy;
}

extern "C" void camera_gesture_add_zoom(float factor, int32_t pivot_x, int32_t pivot_y)
{
    if (!(factor > 0.0f))
        return;
    g_state.zoom_log += std::log(factor);
    g_state.pivot_x = pivot_x;
    g_state.pivot_y = pivot_y;
    g_state.has_pivot = true;
}

extern "C" void camera_gesture_add_rotate(float radians, int32_t pivot_x, int32_t pivot_y)
{
    g_state.rotate += radians * AngleUnitsPerRadian;
    g_state.pivot_x = pivot_x;
    g_state.pivot_y = pivot_y;
    g_state.has_pivot = true;
}

extern "C" void camera_gesture_reset(void)
{
    g_state = State();
}

extern "C" int camera_gesture_take(struct CameraGestureInput *out)
{
    CameraGestureInput result = {};
    result.pan_x = take_whole(g_state.pan_x);
    result.pan_y = take_whole(g_state.pan_y);
    if (g_state.zoom_log >= ZoomStepLog) {
        result.zoom_steps = 1;
        g_state.zoom_log -= ZoomStepLog;
    } else if (g_state.zoom_log <= -ZoomStepLog) {
        result.zoom_steps = -1;
        g_state.zoom_log += ZoomStepLog;
    }
    result.rotate = take_whole(g_state.rotate);
    result.pivot_x = g_state.pivot_x;
    result.pivot_y = g_state.pivot_y;
    result.has_pivot = g_state.has_pivot ? 1 : 0;
    if ((result.zoom_steps == 0) && (std::fabs(g_state.zoom_log) < 1e-6f) && (result.rotate == 0) && (std::fabs(g_state.rotate) < 1.0f))
        g_state.has_pivot = false;
    if (out != nullptr)
        *out = result;
    return (result.pan_x != 0) || (result.pan_y != 0) || (result.zoom_steps != 0) || (result.rotate != 0);
}
