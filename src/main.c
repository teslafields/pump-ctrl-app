/*
 * Main Application Coordinator for ESP32-C3 Pump Controller
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>

#include <zephyr/drivers/i2c.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "pump.h"
#include "sensor.h"
#include "ui.h"

LOG_MODULE_REGISTER (main, LOG_LEVEL_INF);

/* Main loop cadence: fast enough for a responsive UI and ToF polling. */
#define LOOP_PERIOD_MS 100
/* Serial log cadence (independent of the loop/UI rate). */
#define LOG_PERIOD_MS 1000
/* Faster log cadence while the pump is running, for closer monitoring. */
#define LOG_PERIOD_PUMP_ON_MS 100
/* SHT3x is in single-shot mode; polling it too fast causes self-heating, so
 * read the environmental sensor at a slower rate than the main loop. */
#define ENV_PERIOD_MS 1000
/* Safety interlock: stop the pump if the measured level gets closer than this.
 * TODO: tweak this threshold against the real rig. */
#define PUMP_STOP_DISTANCE_MM 70

static K_SEM_DEFINE (refresh_sem, 0, 1);

static void pump_event_handler (bool is_on) {
    ARG_UNUSED (is_on);
    /* Wake main measurement loop immediately on pump state change */
    k_sem_give (&refresh_sem);
}

static void scan_i2c_bus (void) {
    const struct device* i2c_dev = DEVICE_DT_GET (DT_NODELABEL (i2c0));

    if (!device_is_ready (i2c_dev)) {
        LOG_ERR ("I2C0 device not ready!");
        return;
    }

    LOG_INF ("--- Scanning I2C bus (SDA: GPIO 5, SCL: GPIO 6) ---");
    int found = 0;
    for (uint8_t addr = 0x04; addr <= 0x77; addr++) {
        struct i2c_msg msg;
        uint8_t dummy = 0;

        msg.buf   = &dummy;
        msg.len   = 0U;
        msg.flags = I2C_MSG_WRITE | I2C_MSG_STOP;

        if (i2c_transfer (i2c_dev, &msg, 1, addr) == 0) {
            LOG_INF ("  [+] Found device at I2C address: 0x%02X", addr);
            found++;
        }
    }
    LOG_INF ("--- I2C scan finished. Devices found: %d ---", found);
}

int main (void) {
    int ret;
    struct env_reading env       = { 0 };
    struct power_reading pwr     = { 0 };
    struct distance_reading dist = { .distance_mm = -1, .is_valid = false };
    uint32_t last_log_time       = 0;
    uint32_t last_env_time       = 0;
    bool first_pass              = true;
    bool prev_pump_state         = false;

    LOG_INF ("Starting ESP32-C3 Pump Controller Application...");

    /* 1. Probe I2C bus to inspect connected devices */
    scan_i2c_bus ();

    /* 2. Initialize UI module */
    ret = ui_init ();
    if (ret < 0) {
        LOG_ERR ("UI initialization failed: %d", ret);
        return 0;
    }

    /* Brief splash screen */
    ui_demo_splash ();

    /* 3. Initialize SHT3x environmental sensor */
    ret = env_sensor_init ();
    if (ret < 0) {
        LOG_WRN ("Environment sensor (SHT3x) not ready (err: %d)", ret);
    }

    /* 4. Initialize INA219 power/current sensor */
    ret = power_sensor_init ();
    if (ret < 0) {
        LOG_WRN ("Power sensor (INA219) not ready (err: %d)", ret);
    }

    /* 5. Initialize Pump controller (GPIO 3 gate, GPIO 9 BOOT button) */
    ret = pump_init (pump_event_handler);
    if (ret < 0) {
        LOG_ERR ("Pump controller initialization failed (err: %d)", ret);
    }

    /* 6. Initialize VL53L4CD Time-of-Flight distance sensor */
    ret = tof_sensor_init ();
    if (ret < 0) {
        LOG_WRN ("Distance sensor (VL53L4CD) not ready (err: %d)", ret);
    }

    LOG_INF ("Entering continuous sensor measurement loop...");

    while (1) {
        uint32_t now = k_uptime_get_32 ();

        /* Environmental sensor: read at ENV_PERIOD_MS, not every loop pass,
         * to avoid SHT3x self-heating in single-shot mode. */
        if (first_pass || (now - last_env_time) >= ENV_PERIOD_MS) {
            last_env_time = now;
            ret = env_sensor_read (&env);
            if (ret < 0) {
                env.is_valid = false;
            }
        }

        /* Power and distance are cheap/non-self-heating: poll every loop. */
        ret = power_sensor_read (&pwr);
        if (ret < 0) {
            pwr.is_valid = false;
        }

        ret = tof_sensor_read (&dist);
        if (ret < 0 && ret != -EBUSY) {
            dist.is_valid    = false;
            dist.distance_mm = -1;
        }

        /* Safety interlock: stop the pump immediately if the level rises too
         * close to the sensor. */
        if (pump_is_on () && dist.is_valid && dist.distance_mm >= 0 &&
            dist.distance_mm < PUMP_STOP_DISTANCE_MM) {
            LOG_WRN ("Distance %d mm below %d mm threshold - stopping pump",
                     (int)dist.distance_mm, PUMP_STOP_DISTANCE_MM);
            pump_set_state (false);
        }

        bool current_pump_state = pump_is_on ();

        /* Trigger immediate log if pump state changed */
        bool pump_changed = (current_pump_state != prev_pump_state);
        if (pump_changed) {
            prev_pump_state = current_pump_state;
        }

        /* Update OLED UI every loop for responsiveness */
        int32_t disp_dist = (dist.is_valid && dist.distance_mm >= 0) ? dist.distance_mm : -1;
        ui_show_dashboard (&env, &pwr, current_pump_state, disp_dist);

        /* Periodic serial log: fast while the pump runs, slow otherwise, or
         * immediately on a pump state change. */
        uint32_t log_period = current_pump_state ? LOG_PERIOD_PUMP_ON_MS : LOG_PERIOD_MS;
        if (first_pass || pump_changed || (now - last_log_time) >= log_period) {
            last_log_time = now;

            const char* pump_str = current_pump_state ? "ON" : "OFF";
            char dist_str[16];
            if (dist.is_valid) {
                snprintf (dist_str, sizeof (dist_str), "%4d mm", (int)dist.distance_mm);
            } else if (dist.distance_mm >= 0) {
                /* Data arrived but range_status flagged it (out of range /
                 * low signal) -- not the same as a disconnected sensor. */
                snprintf (dist_str, sizeof (dist_str), "ERR(%u)", dist.range_status);
            } else {
                snprintf (dist_str, sizeof (dist_str), "[OFFLINE]");
            }

            const char* t_sign = env.temp_neg ? "-" : "";

            if (pwr.is_valid && env.is_valid) {
                LOG_INF ("PUMP: %3s | INA219: %d.%02d V | %4d mA  ||  SHT30: %s%d.%d C | %d.%d %%RH  ||  DIST: %s",
                         pump_str,
                         pwr.bus_voltage_mv / 1000,
                         (pwr.bus_voltage_mv % 1000) / 10,
                         pwr.current_ma,
                         t_sign, env.temp_c_int, env.temp_c_dec,
                         env.hum_int, env.hum_dec,
                         dist_str);
            } else if (pwr.is_valid) {
                LOG_INF ("PUMP: %3s | INA219: %d.%02d V | %4d mA  ||  SHT30: [OFFLINE]  ||  DIST: %s",
                         pump_str,
                         pwr.bus_voltage_mv / 1000,
                         (pwr.bus_voltage_mv % 1000) / 10,
                         pwr.current_ma,
                         dist_str);
            } else if (env.is_valid) {
                LOG_INF ("PUMP: %3s | INA219: [OFFLINE]  ||  SHT30: %s%d.%d C | %d.%d %%RH  ||  DIST: %s",
                         pump_str,
                         t_sign, env.temp_c_int, env.temp_c_dec,
                         env.hum_int, env.hum_dec,
                         dist_str);
            } else {
                LOG_WRN ("PUMP: %3s | All I2C sensors offline!  ||  DIST: %s", pump_str, dist_str);
            }
        }

        first_pass = false;

        /* Wait up to LOOP_PERIOD_MS, or wake immediately if button toggles pump */
        k_sem_take (&refresh_sem, K_MSEC (LOOP_PERIOD_MS));
    }

    return 0;
}
