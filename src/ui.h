/*
 * UI Module for 01Space ESP32-C3 0.42" OLED (SSD1306 72x40)
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef APP_UI_H_
#define APP_UI_H_

#include "sensor.h"
#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Initialize display and character framebuffer.
 *
 * @return 0 on success, negative errno on failure.
 */
int ui_init (void);

/**
 * @brief Show the welcome/splash screen (brief, blocking).
 */
void ui_demo_splash (void);

/**
 * @brief Display unified dashboard with environment, merged power metrics, pump state, and distance.
 *
 * @param env Pointer to env_reading struct (or NULL)
 * @param pwr Pointer to power_reading struct (or NULL)
 * @param pump_on Current state of the pump (true if ON, false if OFF)
 * @param distance_mm Measured distance in mm, or negative if not available
 */
void ui_show_dashboard (const struct env_reading* env, const struct power_reading* pwr, bool pump_on, int32_t distance_mm);

#endif /* APP_UI_H_ */
