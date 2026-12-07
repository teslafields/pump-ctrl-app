/*
 * UI Module for 01Space ESP32-C3 0.42" OLED (SSD1306 72x40)
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "ui.h"

#include <stdio.h>
#include <zephyr/device.h>
#include <zephyr/display/cfb.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "font6x8.h"
#include "sensor_convert.h"

LOG_MODULE_REGISTER (ui, LOG_LEVEL_INF);

#define DISPLAY_NODE DT_CHOSEN (zephyr_display)

static const struct device* display_dev = DEVICE_DT_GET (DISPLAY_NODE);

static uint16_t x_res;
static uint16_t y_res;
static int font_small_idx = -1;
static int font_large_idx = -1;

/* Scene 1: Welcome & Splash Screen */
void ui_demo_splash (void) {
    LOG_INF ("[Scene 1] Splash Screen");

    cfb_framebuffer_clear (display_dev, false);

    /* Outer frame border */
    struct cfb_position p1 = { 0, 0 };
    struct cfb_position p2 = { x_res - 1, y_res - 1 };
    cfb_draw_rect (display_dev, &p1, &p2);

    /* Banner text */
    if (font_large_idx >= 0) {
        cfb_framebuffer_set_font (display_dev, font_large_idx);
        cfb_draw_text (display_dev, "NIDIA", 6, 4);
    }

    if (font_small_idx >= 0) {
        cfb_framebuffer_set_font (display_dev, font_small_idx);
        cfb_draw_text (display_dev, "La Bestia", 4, 26);
    }

    cfb_framebuffer_finalize (display_dev);
    k_sleep (K_MSEC (2500));
}

void ui_show_dashboard (const struct env_reading* env, const struct power_reading* pwr, bool pump_on, int32_t distance_mm) {
    cfb_framebuffer_clear (display_dev, false);

    /* Line 0 (y = 1): Environmental summary, e.g. "24.8C 46%" (sign-aware) */
    char env_str[16];
    if (env && env->is_valid) {
        snprintf (env_str, sizeof (env_str), "%s%d.%dC %2d%%",
                  env->temp_neg ? "-" : "",
                  (int)env->temp_c_int, (int)env->temp_c_dec,
                  (int)env->hum_int);
    } else {
        snprintf (env_str, sizeof (env_str), "--.-C --%%");
    }

    if (font_small_idx >= 0) {
        cfb_framebuffer_set_font (display_dev, font_small_idx);
        cfb_draw_text (display_dev, env_str, 3, 1);
    }

    /* Divider line below header */
    struct cfb_position d1 = { 0, 10 };
    struct cfb_position d2 = { x_res - 1, 10 };
    cfb_draw_line (display_dev, &d1, &d2);

    /* Line 1 (y = 12): Voltage & Current merged: "4.42V   4mA" / "4.42V 1.50A" */
    char pwr_str[32];
    if (pwr && pwr->is_valid) {
        struct sensor_cents v = sensor_split_milli (pwr->bus_voltage_mv);

        if (pwr->current_ma >= 1000 || pwr->current_ma <= -1000) {
            struct sensor_cents i = sensor_split_milli (pwr->current_ma);
            snprintf (pwr_str, sizeof (pwr_str), "%s%d.%02dV %s%d.%02dA",
                      v.neg ? "-" : "", v.whole, v.cents,
                      i.neg ? "-" : "", i.whole, i.cents);
        } else {
            snprintf (pwr_str, sizeof (pwr_str), "%s%d.%02dV %3dmA",
                      v.neg ? "-" : "", v.whole, v.cents, (int)pwr->current_ma);
        }
    } else {
        snprintf (pwr_str, sizeof (pwr_str), "--.--V  ---mA");
    }

    /* Line 2 (y = 21): Pump State: " PUMP:  OFF " / " PUMP:   ON " */
    char pump_str[16];
    snprintf (pump_str, sizeof (pump_str), pump_on ? " PUMP:   ON " : " PUMP:  OFF ");

    /* Line 3 (y = 30): Distance: "DIST:  ---mm" / "DIST: %4dmm" */
    char dist_str[32];
    if (distance_mm >= 0) {
        snprintf (dist_str, sizeof (dist_str), "DIST: %4dmm", (int)distance_mm);
    } else {
        snprintf (dist_str, sizeof (dist_str), "DIST:  ---mm");
    }

    if (font_small_idx >= 0) {
        cfb_framebuffer_set_font (display_dev, font_small_idx);
        cfb_draw_text (display_dev, pwr_str, 3, 12);
        cfb_draw_text (display_dev, pump_str, 3, 21);
        cfb_draw_text (display_dev, dist_str, 3, 30);
    }

    cfb_framebuffer_finalize (display_dev);
}

int ui_init (void) {
    int ret;

    LOG_INF ("Initializing 01Space ESP32-C3 0.42\" OLED UI...");

    if (!device_is_ready (display_dev)) {
        LOG_ERR ("Display device %s is not ready!", display_dev->name);
        return -ENODEV;
    }

    LOG_INF ("Display device %s is ready", display_dev->name);

    /* Set monochrome pixel format (MONO10 or MONO01) */
    ret = display_set_pixel_format (display_dev, PIXEL_FORMAT_MONO10);
    if (ret != 0) {
        ret = display_set_pixel_format (display_dev, PIXEL_FORMAT_MONO01);
        if (ret != 0) {
            LOG_ERR ("Failed to set pixel format: %d", ret);
            return ret;
        }
    }

    /* Initialize Character Framebuffer (CFB) */
    ret = cfb_framebuffer_init (display_dev);
    if (ret != 0) {
        LOG_ERR ("CFB initialization failed: %d", ret);
        return ret;
    }

    cfb_framebuffer_clear (display_dev, true);
    display_blanking_off (display_dev);

    x_res = cfb_get_display_parameter (display_dev, CFB_DISPLAY_WIDTH);
    y_res = cfb_get_display_parameter (display_dev, CFB_DISPLAY_HEIGHT);
    LOG_INF ("Display initialized: %d x %d pixels", x_res, y_res);

    /* Discover registered fonts */
    int num_fonts = cfb_get_numof_fonts (display_dev);
    LOG_INF ("Found %d registered fonts:", num_fonts);

    for (int idx = 0; idx < num_fonts; idx++) {
        uint8_t fw, fh;
        if (cfb_get_font_size (display_dev, idx, &fw, &fh) == 0) {
            LOG_INF ("  Font [%d]: %dx%d pixels", idx, fw, fh);
            if (fw <= 8 && fh <= 10) {
                font_small_idx = idx;
            } else if (fw <= 12 && fh <= 16) {
                font_large_idx = idx;
            }
        }
    }

    /* Fallback if needed */
    if (font_small_idx < 0) {
        font_small_idx = 0;
    }
    if (font_large_idx < 0) {
        font_large_idx = 0;
    }

    LOG_INF ("Selected Small Font: %d, Large Font: %d", font_small_idx, font_large_idx);

    return 0;
}
