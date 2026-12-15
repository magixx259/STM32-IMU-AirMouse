#ifndef MOUSE_LOGIC_H
#define MOUSE_LOGIC_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t buttons;
    int8_t x;
    int8_t y;
    int8_t wheel;
} MouseReport;

typedef struct {
    float sum[3], minimum[3], maximum[3], bias[3];
    float accel_sum[3], up[3], quiet_rate[3];
    float quiet_seconds;
    float filtered[2], pending[2];
    uint16_t samples;
    uint8_t stable_buttons, candidate_buttons;
    uint32_t button_since[2];
    bool calibrated;
} MouseLogic;

void mouse_buttons(MouseLogic *mouse, uint32_t now, uint8_t pressed);
void mouse_motion(MouseLogic *mouse, const float gyro_dps[3], const float accel_g[3], float dt_s);
void mouse_clear_motion(MouseLogic *mouse);
MouseReport mouse_report(const MouseLogic *mouse);
void mouse_report_sent(MouseLogic *mouse, MouseReport report);

#endif
