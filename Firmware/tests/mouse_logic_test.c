#include "mouse_logic.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static const float level[3] = {0.0f, 0.0f, 1.0f};
static const float stationary[3] = {0.0f, 0.0f, 0.0f};

static void integrate(MouseLogic *mouse, const float rate[3], const float up[3],
                      unsigned samples, int counts[2])
{
    for (unsigned i = 0; i < samples; ++i) {
        mouse_motion(mouse, rate, up, 0.002f);
        const MouseReport report = mouse_report(mouse);
        counts[0] += report.x;
        counts[1] += report.y;
        mouse_report_sent(mouse, report);
    }
}

static void check_yaw_and_roll(void)
{
    const float inclined[3] = {0.48f, -0.36f, 0.80f}; /* Unit up vector for a tilted grip. */
    MouseLogic flat = {0}, tilted = {0};
    int a[2] = {0}, b[2] = {0};
    integrate(&flat, stationary, level, 300, a);
    integrate(&tilted, stationary, inclined, 300, b);
    assert(flat.calibrated && tilted.calibrated);

    const float flat_right[3] = {0.0f, 0.0f, -20.0f};
    const float tilted_right[3] = {-40.0f*inclined[0], -40.0f*inclined[1], -40.0f*inclined[2]};
    integrate(&flat, flat_right, level, 250, a);
    integrate(&tilted, tilted_right, inclined, 125, b);
    integrate(&flat, stationary, level, 40, a);
    integrate(&tilted, stationary, inclined, 40, b);
    assert(abs(a[0] - 240) <= 1 && abs(a[0] - b[0]) <= 1);
    assert(a[1] == 0 && b[1] == 0);

    const float tilted_left[3] = {40.0f*inclined[0], 40.0f*inclined[1], 40.0f*inclined[2]};
    integrate(&tilted, tilted_left, inclined, 125, b);
    integrate(&tilted, stationary, inclined, 40, b);
    assert(abs(b[0]) <= 1 && b[1] == 0);

    const float roll[3] = {0.0f, -72.0f, 0.0f};
    integrate(&flat, roll, level, 250, a);
    assert(abs(a[0] - 240) <= 1 && a[1] == 0);

    MouseLogic fine = {0};
    int small[2] = {0};
    const float fine_right[3] = {0.0f, 0.0f, -0.4f};
    integrate(&fine, stationary, level, 300, small);
    integrate(&fine, fine_right, level, 1250, small);
    integrate(&fine, stationary, level, 40, small);
    assert(abs(small[0] - 24) <= 1 && small[1] == 0);
}

int main(void)
{
    MouseLogic m = {0};
    mouse_buttons(&m, 100, 1);
    mouse_buttons(&m, 103, 0);
    mouse_buttons(&m, 105, 1);
    mouse_buttons(&m, 111, 1);
    assert(mouse_report(&m).buttons == 0);
    mouse_buttons(&m, 112, 1);
    assert(mouse_report(&m).buttons == 1);
    mouse_buttons(&m, 113, 3);
    mouse_buttons(&m, 120, 3);
    assert(mouse_report(&m).buttons == 3);
    mouse_buttons(&m, 121, 2);
    mouse_buttons(&m, 128, 2);
    assert(mouse_report(&m).buttons == 2);
    mouse_buttons(&m, 130, 0);
    mouse_buttons(&m, 137, 0);
    assert(mouse_report(&m).buttons == 0);

    float gyro[3] = {0.25f, -0.18f, 0.33f};
    for (unsigned i = 0; i < 200; ++i) {
        mouse_motion(&m, gyro, level, 0.002f);
    }
    assert(!m.calibrated && mouse_report(&m).x == 0);
    gyro[2] = 20.0f;
    mouse_motion(&m, gyro, level, 0.002f);
    for (unsigned i = 0; i < 300; ++i) {
        gyro[2] = 0.33f + (i % 2 == 0 ? 0.75f : -0.75f);
        mouse_motion(&m, gyro, level, 0.002f);
    }
    assert(m.calibrated);
    gyro[2] = 0.33f;
    for (unsigned i = 0; i < 250; ++i) {
        mouse_motion(&m, gyro, level, 0.002f);
    }
    assert(mouse_report(&m).x == 0 && mouse_report(&m).y == 0);

    gyro[2] += 100.0f;
    for (unsigned i = 0; i < 18; ++i) {
        mouse_motion(&m, gyro, level, 0.002f);
    }
    MouseReport report = mouse_report(&m);
    assert(report.x < -60 && report.y == 0);
    mouse_report_sent(&m, report);
    assert(mouse_report(&m).x == 0);
    gyro[0] -= 100.0f;
    for (unsigned i = 0; i < 100; ++i) {
        mouse_motion(&m, gyro, level, 0.002f);
    }
    report = mouse_report(&m);
    assert(report.x == -127 && report.y == -127);
    mouse_motion(&m, gyro, level, 0.020f);
    assert(mouse_report(&m).x == 0 && mouse_report(&m).y == 0);
    gyro[2] = NAN;
    mouse_motion(&m, gyro, level, 0.002f);
    assert(mouse_report(&m).x == 0);
    check_yaw_and_roll();
    puts("HID layout, buttons, calibration, yaw gain and sign, roll rejection and stale data passed");
    return 0;
}
