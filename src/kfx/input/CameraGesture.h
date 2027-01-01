/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file CameraGesture.h
 *     Camera gestures from trackpads and touch screens.
 * @par Purpose:
 *     Collects pan, zoom and rotate gestures between frames; the dungeon view
 *     input code takes them once per frame and moves the camera.
 * @par Comment:
 *     The platform layer adds gesture deltas (trackpad scrolling and pinch on
 *     macOS; two-finger gestures on touch screens later). Positions and
 *     distances are in game screen pixels, the same units as GetMouseX().
 *     No SDL dependency.
 * @author   KeeperFX Team
 * @date     06 Dec 2026
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#ifndef KFX_INPUT_CAMERAGESTURE_H
#define KFX_INPUT_CAMERAGESTURE_H

#include <stdint.h>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

// Trackpad gestures (scroll to pan, pinch to zoom, twist to rotate) on macOS.
#if defined(__APPLE__) && !TARGET_OS_IPHONE
#define KFX_TRACKPAD_GESTURES 1
#else
#define KFX_TRACKPAD_GESTURES 0
#endif

#ifdef __cplusplus
extern "C" {
#endif

/** Gesture amounts taken for one frame. */
struct CameraGestureInput {
    /** Movement of the map content on screen, whole pixels (x right, y down). */
    int32_t pan_x;
    int32_t pan_y;
    /** Zoom steps to apply now: >0 zoom in, <0 zoom out. */
    int32_t zoom_steps;
    /** Rotation of the map content to apply now, game angle units
     *  (2048 = full turn), positive = counterclockwise on screen. */
    int32_t rotate;
    /** Screen point to zoom/rotate around; valid if has_pivot. */
    int32_t pivot_x;
    int32_t pivot_y;
    uint8_t has_pivot;
};

/** Map content moved by (dx, dy) screen pixels. */
void camera_gesture_add_pan(float dx, float dy);
/** Pinch: content scaled by factor (>1 = spread fingers = zoom in) around a screen point. */
void camera_gesture_add_zoom(float factor, int32_t pivot_x, int32_t pivot_y);
/** Twist: content rotated by radians (positive = counterclockwise on screen) around a screen point. */
void camera_gesture_add_rotate(float radians, int32_t pivot_x, int32_t pivot_y);
/** Drops everything collected so far (e.g. when the view changes). */
void camera_gesture_reset(void);
/**
 * Takes the whole amounts collected since the last call; fractions stay for
 * the next frame. At most one zoom step is returned per call, as the game
 * applies one per turn. Returns false if there is nothing to apply.
 */
int camera_gesture_take(struct CameraGestureInput *out);

#ifdef __cplusplus
}
#endif

#endif // KFX_INPUT_CAMERAGESTURE_H
