/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file TouchMouse.h
 *     Left and right mouse buttons from finger touches.
 * @par Purpose:
 *     Turns touchscreen fingers into mouse button actions on touch-only
 *     platforms (iOS/iPadOS, Android).
 * @par Comment:
 *     The first finger (primary) points; the game cursor follows it. The
 *     primary alone gives a left click when lifted, or a left drag once it
 *     moves further than a small threshold. A second finger makes it a
 *     two-finger touch, decided by what happens next:
 *     - a finger lifts before anything moves: right click;
 *     - only the primary moves: right drag;
 *     - the second finger stays down (hold time): right button held;
 *     - the second finger moves: camera gesture (pan, pinch, twist) until
 *       all fingers lift; no buttons.
 *     While the role of the touch is undecided the cursor motion is held
 *     back, so clicks land exactly where the finger went down.
 *     No SDL dependency: the caller feeds finger positions and the time and
 *     applies the returned actions.
 * @author   KeeperFX Team
 * @date     05 Dec 2026
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#ifndef KFX_INPUT_TOUCHMOUSE_H
#define KFX_INPUT_TOUCHMOUSE_H

#include <cstdint>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

// Touch-only platforms use finger gestures for the mouse buttons; elsewhere
// SDL's own touch-to-mouse emulation is kept.
#if defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
#define KFX_TOUCH_MOUSE_BUTTONS 1
#else
#define KFX_TOUCH_MOUSE_BUTTONS 0
#endif

namespace kfx {

enum class TouchMouseAction : uint8_t {
    LeftDown,
    LeftUp,
    RightDown,
    RightUp,
    ReleaseMotion, // apply the cursor motion held back so far
};

/** Camera movement from a two-finger gesture, in the units of the finger positions. */
struct TouchCameraDelta {
    bool active = false;
    /** Movement of the fingers' centre. */
    float pan_x = 0.0f;
    float pan_y = 0.0f;
    /** Change of the distance between the fingers (>1 = spread). */
    float scale = 1.0f;
    /** Change of the angle between the fingers, radians, positive =
     *  counterclockwise on screen (y grows downwards). */
    float rotate = 0.0f;
    /** Centre of the fingers after the move. */
    float center_x = 0.0f;
    float center_y = 0.0f;
};

struct TouchMouseActions {
    static constexpr int Capacity = 4;
    TouchMouseAction items[Capacity];
    int count = 0;
    TouchCameraDelta camera;
    void Add(TouchMouseAction a) { if (count < Capacity) items[count++] = a; }
};

class TouchMouse {
public:
    /** move_threshold: distance (in the units of the finger positions) a
     *  finger has to move before it counts as moving. hold_ms: how long a
     *  still second finger takes to become a held right button. */
    explicit TouchMouse(float move_threshold = 10.0f, uint64_t hold_ms = 300)
        : m_threshold(move_threshold), m_hold_ms(hold_ms) {}

    /** camera_touch: the first finger of a touch is on the dungeon view, where
     *  moving one finger moves the camera and a finger held still for
     *  hold_ms drags with the left button (tag an area); otherwise a
     *  one-finger drag is a left drag (menus, sliders). drag_presses_left:
     *  on a camera touch, a one-finger drag is a left drag at once instead
     *  of moving the camera (e.g. while a room is chosen, to size it).
     *  Both are ignored for the other fingers. */
    TouchMouseActions FingerDown(uint64_t id, float x, float y, uint64_t now_ms = 0, bool camera_touch = false,
        bool drag_presses_left = false);
    TouchMouseActions FingerMove(uint64_t id, float x, float y);
    TouchMouseActions FingerUp(uint64_t id);
    /** All fingers are gone (e.g. the system took over the touches). */
    TouchMouseActions Cancel();
    /** Call regularly (each frame): turns a still two-finger touch into a held
     *  right button and a still finger on a camera touch into a left drag. */
    TouchMouseActions Update(uint64_t now_ms);

    /** True while cursor motion from the primary finger must be held back. */
    bool HoldsMotion() const { return m_state == State::Pending || m_state == State::TwoPending || m_state == State::Camera || m_state == State::Pan; }
    /** True if the finger is the primary one (moves the cursor). */
    bool IsPrimary(uint64_t id) const { return m_has_primary && id == m_primary; }
    bool LeftPressed() const { return m_state == State::Left; }
    bool RightPressed() const { return m_state == State::Right; }
    bool CameraActive() const { return m_state == State::Camera || m_state == State::Pan; }
    /** True while any finger is on the screen. */
    bool HasAnyFinger() const { return m_has_primary || m_num_others > 0; }

private:
    enum class State : uint8_t {
        Idle,       // no finger
        Pending,    // primary down, not moved yet: tap, drag or two fingers?
        Left,       // left button held by the primary
        TwoPending, // primary + second finger: click, right drag/hold or camera?
        Right,      // right button held until the other fingers lift
        Camera,     // camera gesture until all fingers lift
        Pan,        // camera touch: one finger moves the camera
        Pointing,   // primary down after a right click, no button
        Done,       // gesture finished, waiting for the remaining fingers to lift
    };
    static constexpr int MaxOthers = 10;
    /** What a two-finger camera gesture does; camera touches choose one at the start. */
    enum class CameraMode : uint8_t { Any, None, Zoom, Rotate };

    struct Finger {
        float start_x = 0.0f, start_y = 0.0f; // where the current decision started
        float x = 0.0f, y = 0.0f;             // latest position
        float cam_x = 0.0f, cam_y = 0.0f;     // position last used for the camera
        void Reset(float px, float py) { start_x = x = cam_x = px; start_y = y = cam_y = py; }
    };
    /** Twisting less than this (radians) is ignored, so panning and pinching do not turn the view. */
    static constexpr float RotateDeadZone = 0.2f;

    bool RemoveOther(uint64_t id);
    int FindOther(uint64_t id) const;
    bool Moved(const Finger &f, float limit) const;
    void CameraDelta(TouchCameraDelta &out);
    /** Two fingers on a camera touch moved: zoom or rotate (or not yet known)? */
    void ChooseTwoFingerGesture(TouchMouseActions &out);

    float m_threshold;
    uint64_t m_hold_ms;
    State m_state = State::Idle;
    bool m_has_primary = false;
    uint64_t m_primary = 0;
    Finger m_main;           // the primary finger
    Finger m_second;         // the finger that started the two-finger touch
    bool m_has_second = false;
    uint64_t m_two_since = 0;
    uint64_t m_down_since = 0;    // when the primary went down
    float m_rotate_pending = 0.0f;
    bool m_rotating = false;
    bool m_camera_touch = false;  // see FingerDown()
    bool m_drag_left = false;     // see FingerDown()
    bool m_no_buttons = false;    // the two-finger touch started during a one-finger pan
    CameraMode m_cam_mode = CameraMode::Any;
    uint64_t m_others[MaxOthers];
    int m_num_others = 0;
};

} // namespace kfx

#endif // KFX_INPUT_TOUCHMOUSE_H
