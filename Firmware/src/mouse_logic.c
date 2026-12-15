#include "mouse_logic.h"

#include <math.h>

enum { CALIBRATION_SAMPLES = 300, DEBOUNCE_MS = 7 };
#define CALIBRATION_MAX_SPAN_DPS 2.0f

#define COUNTS_PER_DEGREE 24.0f
#define RADIANS_PER_DEGREE 0.01745329252f

static float dot3(const float a[3], const float b[3])
{
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
}

static void normalize3(float v[3])
{
    const float scale = 1.0f / sqrtf(dot3(v, v));
    for (unsigned i = 0; i < 3; ++i) {
        v[i] *= scale;
    }
}

void mouse_buttons(MouseLogic *mouse, uint32_t now, uint8_t pressed)
{
    for (unsigned i = 0; i < 2; ++i) {
        const uint8_t bit = (uint8_t)(1U << i);
        if (((mouse->candidate_buttons ^ pressed) & bit) != 0U) {
            mouse->candidate_buttons ^= bit;
            mouse->button_since[i] = now;
        } else if ((uint32_t)(now - mouse->button_since[i]) >= DEBOUNCE_MS) {
            mouse->stable_buttons = (mouse->stable_buttons & (uint8_t)~bit) | (pressed & bit);
        }
    }
}

static void calibrate(MouseLogic *mouse, const float gyro[3], const float accel[3])
{
    for (unsigned i = 0; i < 3; ++i) {
        if (!isfinite(gyro[i]) || fabsf(gyro[i]) > 6.0f ||
            (mouse->samples && (gyro[i] - mouse->minimum[i] > CALIBRATION_MAX_SPAN_DPS ||
                                mouse->maximum[i] - gyro[i] > CALIBRATION_MAX_SPAN_DPS))) {
            mouse->samples = 0;
            return;
        }
    }
    for (unsigned i = 0; i < 3; ++i) {
        if (!mouse->samples) {
            mouse->sum[i] = 0;
            mouse->accel_sum[i] = 0;
            mouse->minimum[i] = mouse->maximum[i] = gyro[i];
        }
        mouse->sum[i] += gyro[i];
        mouse->accel_sum[i] += accel[i];
        mouse->minimum[i] = fminf(mouse->minimum[i], gyro[i]);
        mouse->maximum[i] = fmaxf(mouse->maximum[i], gyro[i]);
    }
    if (++mouse->samples == CALIBRATION_SAMPLES) {
        for (unsigned i = 0; i < 3; ++i) {
            mouse->bias[i] = mouse->sum[i] / CALIBRATION_SAMPLES;
            mouse->up[i] = mouse->accel_sum[i] / CALIBRATION_SAMPLES;
            mouse->quiet_rate[i] = 0.0f;
        }
        if (dot3(mouse->up, mouse->up) < 0.64f) {
            mouse->samples = 0;
            return;
        }
        normalize3(mouse->up);
        mouse->quiet_seconds = 0.0f;
        mouse->calibrated = true;
    }
}

static void track_up(MouseLogic *mouse, const float gyro[3], const float accel[3],
                     float accel_sq, bool near_gravity, float dt)
{
    const float *u = mouse->up;
    /* A fixed world vector rotates in the sensor frame at -gyro. */
    const float du[3] = {
        u[1]*gyro[2] - u[2]*gyro[1],
        u[2]*gyro[0] - u[0]*gyro[2],
        u[0]*gyro[1] - u[1]*gyro[0],
    };
    for (unsigned i = 0; i < 3; ++i) {
        mouse->up[i] += du[i] * (dt * RADIANS_PER_DEGREE);
    }
    normalize3(mouse->up);
    if (near_gravity) {
        const float scale = 1.0f / sqrtf(accel_sq);
        const float blend = dt / (0.65f + dt);
        for (unsigned i = 0; i < 3; ++i) {
            mouse->up[i] += blend * (accel[i] * scale - mouse->up[i]);
        }
        normalize3(mouse->up);
    }
}

void mouse_motion(MouseLogic *mouse, const float gyro[3], const float accel[3], float dt)
{
    if (!(dt > 0.0f && dt <= 0.012f) || !isfinite(gyro[0]) ||
        !isfinite(gyro[1]) || !isfinite(gyro[2])) {
        mouse_clear_motion(mouse);
        mouse->quiet_seconds = 0.0f;
        if (!mouse->calibrated) {
            mouse->samples = 0;
        }
        return;
    }
    const float accel_sq = dot3(accel, accel);
    const bool near_gravity = accel_sq >= 0.81f && accel_sq <= 1.21f;
    if (!mouse->calibrated) {
        if (near_gravity) {
            calibrate(mouse, gyro, accel);
        } else {
            mouse->samples = 0;
        }
        return;
    }

    float rate[3];
    bool quiet = near_gravity && dot3(mouse->up, accel) > 0.997f * sqrtf(accel_sq);
    const float quiet_blend = dt / (0.08f + dt);
    for (unsigned i = 0; i < 3; ++i) {
        rate[i] = gyro[i] - mouse->bias[i];
        mouse->quiet_rate[i] += quiet_blend * (rate[i] - mouse->quiet_rate[i]);
        quiet = quiet && fabsf(mouse->quiet_rate[i]) < 0.20f;
    }
    mouse->quiet_seconds = quiet ? fminf(0.30f, mouse->quiet_seconds + dt) : 0.0f;
    if (mouse->quiet_seconds >= 0.30f) {
        for (unsigned i = 0; i < 3; ++i) {
            mouse->bias[i] += mouse->quiet_rate[i] * (dt / 3.0f);
        }
    }
    track_up(mouse, rate, accel, accel_sq, near_gravity, dt);

    /* The case points along sensor -Y. A twist about that line does not move its aim.
       Limit the azimuth gain near the vertical, where heading becomes undefined. */
    const float up_x = mouse->up[0], up_z = mouse->up[2];
    const float horizontal_sq = fmaxf(0.25f, up_x*up_x + up_z*up_z);
    const float angular[2] = {
        -(rate[0]*up_x + rate[2]*up_z) / horizontal_sq,
        (rate[0]*up_z - rate[2]*up_x) / sqrtf(horizontal_sq),
    };
    const float blend = dt / (dt + 0.006f);
    for (unsigned i = 0; i < 2; ++i) {
        mouse->filtered[i] += blend * (angular[i] - mouse->filtered[i]);
        const float filtered_rate = mouse->filtered[i];
        if (fabsf(filtered_rate) > 0.12f) {
            const float next = mouse->pending[i] + filtered_rate * COUNTS_PER_DEGREE * dt;
            mouse->pending[i] = fmaxf(-240.0f, fminf(240.0f, next));
        }
    }
}

void mouse_clear_motion(MouseLogic *mouse)
{
    mouse->pending[0] = mouse->pending[1] = 0;
    mouse->filtered[0] = mouse->filtered[1] = 0;
}

static int8_t report_count(float pending)
{
    return (int8_t)fmaxf(-127.0f, fminf(127.0f, pending));
}

MouseReport mouse_report(const MouseLogic *mouse)
{
    return (MouseReport){mouse->stable_buttons, report_count(mouse->pending[0]),
                         report_count(mouse->pending[1]), 0};
}

void mouse_report_sent(MouseLogic *mouse, MouseReport report)
{
    mouse->pending[0] -= report.x;
    mouse->pending[1] -= report.y;
}
