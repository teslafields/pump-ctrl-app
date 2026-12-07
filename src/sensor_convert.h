/*
 * Pure value-conversion helpers for sensor readings.
 *
 * These functions contain no hardware or Zephyr device dependencies so they
 * can be unit-tested on native_sim. See tests/sensor_convert.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef APP_SENSOR_CONVERT_H_
#define APP_SENSOR_CONVERT_H_

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Signed value split into integer and single-decimal (tenths) parts.
 */
struct sensor_tenths {
    bool    neg;      /* True if the original value was negative */
    int32_t whole;    /* Absolute integer part */
    int32_t frac10;   /* Absolute tenths (0-9) */
};

/**
 * @brief Milli-unit value split into whole units and hundredths.
 */
struct sensor_cents {
    bool    neg;      /* True if the original value was negative */
    int32_t whole;    /* Absolute whole units */
    int32_t cents;    /* Absolute hundredths (0-99) */
};

/**
 * @brief Convert a Zephyr sensor_value (val1 + val2 / 1e6) to a sign-preserving
 *        integer + tenths split, rounding toward zero.
 *
 * Handles the case where @p val1 is 0 but @p val2 is negative (e.g. -0.5 as
 * val1=0, val2=-500000) without losing the sign.
 *
 * @param val1 Integer part of the sensor_value.
 * @param val2 Fractional part in millionths (micro-units).
 * @return Sign/whole/tenths decomposition.
 */
struct sensor_tenths sensor_convert_tenths (int32_t val1, int32_t val2);

/**
 * @brief Convert a Zephyr sensor_value (val1 + val2 / 1e6) to milli-units
 *        (e.g. Volts -> millivolts, Amps -> milliamps).
 *
 * @param val1 Integer part of the sensor_value.
 * @param val2 Fractional part in millionths (micro-units).
 * @return Value in milli-units.
 */
int32_t sensor_convert_milli (int32_t val1, int32_t val2);

/**
 * @brief Split a milli-unit value into whole units and hundredths for display
 *        (e.g. 5040 mV -> 5.04 V), preserving sign.
 *
 * @param milli Value in milli-units.
 * @return Sign/whole/hundredths decomposition.
 */
struct sensor_cents sensor_split_milli (int32_t milli);

#endif /* APP_SENSOR_CONVERT_H_ */
