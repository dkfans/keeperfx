/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file TouchMouse.cpp
 *     Left and right mouse buttons from finger touches.
 * @par Purpose:
 *     State machine turning finger events into mouse button actions.
 * @par Comment:
 *     See TouchMouse.h.
 * @author   KeeperFX Team
 * @date     05 Dec 2026
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#include "../../pre_inc.h"
#include "TouchMouse.h"
#include <cmath>
#include "../../post_inc.h"

namespace kfx {

namespace {
const float Pi = 3.14159265358979f;
}

bool TouchMouse::Moved(const Finger &f, float limit) const
{
    const float dx = f.x - f.start_x;
    const float dy = f.y - f.start_y;
    return dx * dx + dy * dy > limit * limit;
}

int TouchMouse::FindOther(uint64_t id) const
{
    for (int i = 0; i < m_num_others; i++)
        if (m_others[i] == id)
            return i;
    return -1;
}

TouchMouseActions TouchMouse::FingerDown(uint64_t id, float x, float y, uint64_t now_ms)
{
    TouchMouseActions out;
    if (m_state == State::Idle && !HasAnyFinger())
    {
        m_has_primary = true;
        m_primary = id;
        m_main.Reset(x, y);
        m_has_second = false;
        m_state = State::Pending;
        return out;
    }
    if ((m_has_primary && id == m_primary) || m_num_others >= MaxOthers || FindOther(id) >= 0)
        return out;
    m_others[m_num_others++] = id;
    switch (m_state)
    {
    case State::Pending:
    case State::Pointing:
        // A two-finger touch starts; what it is gets decided by what happens next.
        m_main.Reset(m_main.x, m_main.y);
        m_second.Reset(x, y);
        m_has_second = true;
        m_two_since = now_ms;
        m_rotate_pending = 0.0f;
        m_rotating = false;
        m_state = State::TwoPending;
        break;
    case State::Left:
        out.Add(TouchMouseAction::LeftUp);
        out.Add(TouchMouseAction::RightDown);
        m_state = State::Right;
        break;
    case State::Idle:
        // Only reachable without a primary (it lifted while others stayed).
        out.Add(TouchMouseAction::RightDown);
        m_state = State::Right;
        break;
    case State::TwoPending:
    case State::Right:
    case State::Camera:
    case State::Done:
        break;
    }
    return out;
}

void TouchMouse::CameraDelta(TouchCameraDelta &out)
{
    const float old_cx = (m_main.cam_x + m_second.cam_x) * 0.5f;
    const float old_cy = (m_main.cam_y + m_second.cam_y) * 0.5f;
    const float new_cx = (m_main.x + m_second.x) * 0.5f;
    const float new_cy = (m_main.y + m_second.y) * 0.5f;
    const float old_dx = m_second.cam_x - m_main.cam_x;
    const float old_dy = m_second.cam_y - m_main.cam_y;
    const float new_dx = m_second.x - m_main.x;
    const float new_dy = m_second.y - m_main.y;
    const float old_dist = std::sqrt(old_dx * old_dx + old_dy * old_dy);
    const float new_dist = std::sqrt(new_dx * new_dx + new_dy * new_dy);
    out.active = true;
    out.pan_x = new_cx - old_cx;
    out.pan_y = new_cy - old_cy;
    out.scale = (old_dist > 1.0f && new_dist > 1.0f) ? new_dist / old_dist : 1.0f;
    out.center_x = new_cx;
    out.center_y = new_cy;
    out.rotate = 0.0f;
    if (old_dist > 1.0f && new_dist > 1.0f)
    {
        float angle = std::atan2(new_dy, new_dx) - std::atan2(old_dy, old_dx);
        if (angle > Pi)
            angle -= 2.0f * Pi;
        else if (angle < -Pi)
            angle += 2.0f * Pi;
        // Screen y grows downwards: a growing atan2 angle turns clockwise.
        angle = -angle;
        if (m_rotating)
        {
            out.rotate = angle;
        }
        else
        {
            m_rotate_pending += angle;
            if (std::fabs(m_rotate_pending) > RotateDeadZone)
            {
                m_rotating = true;
                out.rotate = m_rotate_pending;
            }
        }
    }
    m_main.cam_x = m_main.x;
    m_main.cam_y = m_main.y;
    m_second.cam_x = m_second.x;
    m_second.cam_y = m_second.y;
}

TouchMouseActions TouchMouse::FingerMove(uint64_t id, float x, float y)
{
    TouchMouseActions out;
    Finger *f = nullptr;
    if (m_has_primary && id == m_primary)
        f = &m_main;
    else if (m_has_second && m_num_others > 0 && id == m_others[0] && FindOther(id) == 0)
        f = &m_second;
    if (f == nullptr)
        return out;
    f->x = x;
    f->y = y;
    switch (m_state)
    {
    case State::Pending:
        if (Moved(m_main, m_threshold))
        {
            // Left drag from the point where the finger went down.
            out.Add(TouchMouseAction::LeftDown);
            out.Add(TouchMouseAction::ReleaseMotion);
            m_state = State::Left;
        }
        break;
    case State::TwoPending:
        // A right drag (only the primary moves) is decided in Update(), once
        // the motion of both fingers from the same batch of events is known.
        if (Moved(m_second, m_threshold))
        {
            m_state = State::Camera;
            CameraDelta(out.camera);
        }
        break;
    case State::Camera:
        if (m_has_primary && m_has_second)
            CameraDelta(out.camera);
        break;
    default:
        break;
    }
    return out;
}

TouchMouseActions TouchMouse::FingerUp(uint64_t id)
{
    TouchMouseActions out;
    if (m_has_primary && id == m_primary)
    {
        m_has_primary = false;
        switch (m_state)
        {
        case State::Pending:
            out.Add(TouchMouseAction::LeftDown);
            out.Add(TouchMouseAction::LeftUp);
            out.Add(TouchMouseAction::ReleaseMotion);
            m_state = State::Idle;
            break;
        case State::Left:
            out.Add(TouchMouseAction::LeftUp);
            m_state = State::Idle;
            break;
        case State::Pointing:
            m_state = State::Idle;
            break;
        case State::TwoPending:
            // Two-finger tap: right click where the primary is.
            out.Add(TouchMouseAction::RightDown);
            out.Add(TouchMouseAction::RightUp);
            out.Add(TouchMouseAction::ReleaseMotion);
            m_state = State::Done;
            break;
        case State::Right:
        case State::Camera:
        case State::Done:
        case State::Idle:
            // The right button stays down until the other fingers lift.
            break;
        }
        if (!HasAnyFinger() && (m_state == State::Camera || m_state == State::Done))
            m_state = State::Idle;
        return out;
    }
    const int index = FindOther(id);
    if (index < 0)
        return out;
    const bool was_second = m_has_second && index == 0;
    RemoveOther(id);
    if (was_second)
        m_has_second = false;
    switch (m_state)
    {
    case State::TwoPending:
        if (was_second)
        {
            // Point and tap: right click at the primary, which stays and points.
            out.Add(TouchMouseAction::RightDown);
            out.Add(TouchMouseAction::RightUp);
            out.Add(TouchMouseAction::ReleaseMotion);
            m_state = State::Pointing;
        }
        break;
    case State::Right:
        if (m_num_others == 0)
        {
            out.Add(TouchMouseAction::RightUp);
            m_state = m_has_primary ? State::Pointing : State::Idle;
        }
        break;
    default:
        break;
    }
    if (!HasAnyFinger() && (m_state == State::Camera || m_state == State::Done))
        m_state = State::Idle;
    return out;
}

TouchMouseActions TouchMouse::Update(uint64_t now_ms)
{
    TouchMouseActions out;
    if (m_state != State::TwoPending)
        return out;
    // Right drag: the primary moved while the second finger only holds the
    // button. Or the second finger stays: the right button is held.
    const bool right_drag = Moved(m_main, 2.0f * m_threshold) && !Moved(m_second, 0.5f * m_threshold);
    if (right_drag || (now_ms - m_two_since >= m_hold_ms))
    {
        out.Add(TouchMouseAction::RightDown);
        out.Add(TouchMouseAction::ReleaseMotion);
        m_state = State::Right;
    }
    return out;
}

TouchMouseActions TouchMouse::Cancel()
{
    TouchMouseActions out;
    switch (m_state)
    {
    case State::Pending:
    case State::TwoPending:
        out.Add(TouchMouseAction::ReleaseMotion);
        break;
    case State::Left:
        out.Add(TouchMouseAction::LeftUp);
        break;
    case State::Right:
        out.Add(TouchMouseAction::RightUp);
        break;
    case State::Camera:
    case State::Pointing:
    case State::Done:
    case State::Idle:
        break;
    }
    m_state = State::Idle;
    m_has_primary = false;
    m_has_second = false;
    m_num_others = 0;
    return out;
}

bool TouchMouse::RemoveOther(uint64_t id)
{
    const int index = FindOther(id);
    if (index < 0)
        return false;
    // Keep the order: index 0 is the second finger of a two-finger touch.
    for (int i = index; i + 1 < m_num_others; i++)
        m_others[i] = m_others[i + 1];
    m_num_others--;
    return true;
}

} // namespace kfx
