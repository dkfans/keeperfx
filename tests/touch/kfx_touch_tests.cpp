/* Unit tests for kfx::TouchMouse (finger touches -> mouse buttons).
 * Build with -DKFX_TOUCH_TESTS=ON, run with ctest. */
#include "kfx/input/TouchMouse.h"
#include <cstdio>
#include <string>

using kfx::TouchMouse;
using kfx::TouchMouseAction;
using kfx::TouchMouseActions;

static int failures = 0;

static std::string str(const TouchMouseActions &a)
{
    std::string s;
    for (int i = 0; i < a.count; i++)
    {
        if (!s.empty())
            s += ' ';
        switch (a.items[i])
        {
        case TouchMouseAction::LeftDown: s += "LD"; break;
        case TouchMouseAction::LeftUp: s += "LU"; break;
        case TouchMouseAction::RightDown: s += "RD"; break;
        case TouchMouseAction::RightUp: s += "RU"; break;
        case TouchMouseAction::ReleaseMotion: s += "M"; break;
        }
    }
    return s;
}

#define EXPECT(actions, expected) do { \
    std::string got_ = str(actions); \
    if (got_ != (expected)) { \
        std::printf("%s:%d: expected \"%s\", got \"%s\"\n", __FILE__, __LINE__, (expected), got_.c_str()); \
        failures++; \
    } } while (0)

#define EXPECT_TRUE(cond) do { if (!(cond)) { \
    std::printf("%s:%d: expected %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static void test_tap_is_left_click()
{
    TouchMouse t(10.0f);
    EXPECT(t.FingerDown(1, 100, 100), "");
    EXPECT_TRUE(t.HoldsMotion());
    EXPECT(t.FingerMove(1, 104, 103), ""); // jitter below the threshold
    EXPECT(t.FingerUp(1), "LD LU M");
    EXPECT_TRUE(!t.HoldsMotion());
}

static void test_drag_is_left_drag()
{
    TouchMouse t(10.0f);
    EXPECT(t.FingerDown(1, 100, 100), "");
    EXPECT(t.FingerMove(1, 115, 100), "LD M");
    EXPECT_TRUE(t.LeftPressed() && !t.HoldsMotion());
    EXPECT(t.FingerMove(1, 200, 150), "");
    EXPECT(t.FingerUp(1), "LU");
}

static void test_two_finger_tap_is_right_click()
{
    TouchMouse t(10.0f);
    EXPECT(t.FingerDown(1, 100, 100), "");
    EXPECT(t.FingerDown(2, 300, 100), ""); // undecided yet
    EXPECT_TRUE(t.HoldsMotion());
    EXPECT_TRUE(t.IsPrimary(1) && !t.IsPrimary(2));
    EXPECT(t.FingerUp(1), "RD RU M");
    EXPECT(t.FingerUp(2), "");
    // Back to idle: the next finger is a new primary.
    EXPECT(t.FingerDown(3, 50, 50), "");
    EXPECT(t.FingerUp(3), "LD LU M");
}

static void test_chord_repeated_right_clicks()
{
    TouchMouse t(10.0f);
    EXPECT(t.FingerDown(1, 100, 100), "");
    EXPECT(t.FingerDown(2, 900, 700), "");
    EXPECT(t.FingerUp(2), "RD RU M");
    // The primary stays and points; no left button when it moves or lifts.
    EXPECT(t.FingerMove(1, 150, 150), "");
    EXPECT(t.FingerDown(3, 900, 700), "");
    EXPECT(t.FingerUp(3), "RD RU M");
    EXPECT(t.FingerDown(4, 900, 700), "");
    EXPECT(t.FingerUp(4), "RD RU M");
    EXPECT(t.FingerUp(1), "");
    EXPECT(t.FingerDown(5, 10, 10), "");
    EXPECT_TRUE(t.HoldsMotion());
}

static void test_right_drag_when_only_primary_moves()
{
    TouchMouse t(10.0f);
    EXPECT(t.FingerDown(1, 100, 100), "");
    EXPECT(t.FingerDown(2, 900, 700), "");
    EXPECT(t.FingerMove(1, 110, 100), ""); // not far enough yet
    EXPECT(t.Update(0), "");
    EXPECT(t.FingerMove(1, 300, 300), "");
    EXPECT(t.Update(0), "RD M");
    EXPECT_TRUE(t.RightPressed() && !t.HoldsMotion());
    // A third finger changes nothing.
    EXPECT(t.FingerDown(3, 500, 500), "");
    EXPECT(t.FingerUp(2), "");
    EXPECT(t.FingerUp(3), "RU");
    EXPECT(t.FingerUp(1), "");
}

static void test_right_held_after_hold_time()
{
    TouchMouse t(10.0f, 300);
    EXPECT(t.FingerDown(1, 100, 100, 1000), "");
    EXPECT(t.FingerDown(2, 900, 700, 1000), "");
    EXPECT(t.Update(1200), "");
    EXPECT(t.Update(1300), "RD M");
    EXPECT_TRUE(t.RightPressed());
    EXPECT(t.Update(1400), "");
    EXPECT(t.FingerUp(2), "RU");
    EXPECT(t.FingerUp(1), "");
}

static bool near(float a, float b, float eps) { return a - b < eps && b - a < eps; }

static void test_two_finger_pan_primary_event_first()
{
    // Both fingers move in the same batch of events; the primary's motion
    // arrives first. That is a pan, not a right drag.
    TouchMouse t(10.0f);
    EXPECT(t.FingerDown(1, 100, 100), "");
    EXPECT(t.FingerDown(2, 300, 100), "");
    EXPECT(t.FingerMove(1, 100, 130), "");
    TouchMouseActions a = t.FingerMove(2, 300, 130);
    EXPECT(a, "");
    EXPECT_TRUE(t.CameraActive() && a.camera.active);
    EXPECT(t.Update(0), "");
    EXPECT(t.FingerUp(1), "");
    EXPECT(t.FingerUp(2), "");
}

static void test_two_finger_pan()
{
    TouchMouse t(10.0f);
    EXPECT(t.FingerDown(1, 100, 100), "");
    EXPECT(t.FingerDown(2, 300, 100), "");
    TouchMouseActions a = t.FingerMove(2, 300, 130);
    EXPECT(a, "");
    EXPECT_TRUE(t.CameraActive() && t.HoldsMotion());
    EXPECT_TRUE(a.camera.active && near(a.camera.pan_x, 0.0f, 0.01f) && near(a.camera.pan_y, 15.0f, 0.01f));
    a = t.FingerMove(1, 100, 130);
    EXPECT_TRUE(a.camera.active && near(a.camera.pan_y, 15.0f, 0.01f));
    EXPECT_TRUE(near(a.camera.center_x, 200.0f, 0.01f) && near(a.camera.center_y, 130.0f, 0.01f));
    // Small twists while panning do not rotate.
    EXPECT_TRUE(near(a.camera.rotate, 0.0f, 1e-6f));
    // No buttons at all, also when the fingers lift.
    EXPECT(t.FingerUp(1), "");
    EXPECT(t.FingerMove(2, 300, 200), "");
    EXPECT(t.FingerUp(2), "");
    EXPECT_TRUE(!t.CameraActive());
    EXPECT(t.FingerDown(3, 50, 50), "");
    EXPECT(t.FingerUp(3), "LD LU M");
}

static void test_pinch_and_twist()
{
    TouchMouse t(10.0f);
    EXPECT(t.FingerDown(1, 100, 100), "");
    EXPECT(t.FingerDown(2, 300, 100), "");
    // Spread: distance 200 -> 240 around the same centre.
    TouchMouseActions a = t.FingerMove(2, 320, 100);
    EXPECT_TRUE(a.camera.active && near(a.camera.scale, 220.0f / 200.0f, 0.001f));
    a = t.FingerMove(1, 80, 100);
    EXPECT_TRUE(near(a.camera.scale, 240.0f / 220.0f, 0.001f));
    // Twist the second finger clockwise on screen (downwards) by ~0.3 rad.
    a = t.FingerMove(2, 320, 100 + 240 * 0.31f);
    EXPECT_TRUE(a.camera.rotate < -0.25f && a.camera.rotate > -0.35f);
    // Once rotating, every twist applies.
    a = t.FingerMove(2, 320, 100);
    EXPECT_TRUE(a.camera.rotate > 0.25f);
    EXPECT(t.Cancel(), "");
}

static void test_second_finger_during_left_drag()
{
    TouchMouse t(10.0f);
    EXPECT(t.FingerDown(1, 100, 100), "");
    EXPECT(t.FingerMove(1, 150, 100), "LD M");
    EXPECT(t.FingerDown(2, 900, 700), "LU RD");
    EXPECT(t.FingerUp(2), "RU");
    EXPECT(t.FingerUp(1), "");
}

static void test_cancel_releases_buttons()
{
    TouchMouse t(10.0f);
    EXPECT(t.FingerDown(1, 100, 100), "");
    EXPECT(t.Cancel(), "M");
    EXPECT(t.FingerDown(1, 100, 100), "");
    EXPECT(t.FingerMove(1, 150, 100), "LD M");
    EXPECT(t.Cancel(), "LU");
    EXPECT(t.FingerDown(1, 100, 100), "");
    EXPECT(t.FingerDown(2, 100, 100), "");
    EXPECT(t.Cancel(), "M");
    EXPECT(t.FingerDown(1, 100, 100), "");
    EXPECT(t.FingerDown(2, 100, 100), "");
    EXPECT(t.FingerMove(1, 300, 300), "");
    EXPECT(t.Update(0), "RD M");
    EXPECT(t.Cancel(), "RU");
    // Late events for cancelled fingers are ignored.
    EXPECT(t.FingerUp(1), "");
    EXPECT(t.FingerUp(2), "");
    EXPECT(t.FingerDown(7, 1, 1), "");
    EXPECT_TRUE(t.HoldsMotion());
}

static void test_unknown_and_duplicate_fingers()
{
    TouchMouse t(10.0f);
    EXPECT(t.FingerUp(42), "");
    EXPECT(t.FingerMove(42, 1, 1), "");
    EXPECT(t.FingerDown(1, 100, 100), "");
    EXPECT(t.FingerDown(1, 100, 100), "");
    EXPECT_TRUE(t.HoldsMotion());
    EXPECT(t.FingerMove(2, 500, 500), "");
    EXPECT_TRUE(t.HoldsMotion());
}

int main()
{
    test_tap_is_left_click();
    test_drag_is_left_drag();
    test_two_finger_tap_is_right_click();
    test_chord_repeated_right_clicks();
    test_right_drag_when_only_primary_moves();
    test_right_held_after_hold_time();
    test_two_finger_pan();
    test_two_finger_pan_primary_event_first();
    test_pinch_and_twist();
    test_second_finger_during_left_drag();
    test_cancel_releases_buttons();
    test_unknown_and_duplicate_fingers();
    if (failures != 0)
    {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }
    std::printf("kfx_touch_tests: all passed\n");
    return 0;
}
