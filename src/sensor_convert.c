/*
 * Pure value-conversion helpers for sensor readings.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "sensor_convert.h"

struct sensor_tenths sensor_convert_tenths (int32_t val1, int32_t val2) {
    /* Combine integer and fractional parts into tenths of a unit. val2 is in
     * millionths, so dividing by 100000 yields tenths (truncating toward
     * zero). Computing a single signed total keeps the sign for values in
     * (-1, 0), e.g. -0.5 -> val1=0, val2=-500000 -> t10 = -5. */
    int32_t t10 = val1 * 10 + val2 / 100000;
    int32_t mag = (t10 < 0) ? -t10 : t10;

    struct sensor_tenths out = {
        .neg    = (t10 < 0),
        .whole  = mag / 10,
        .frac10 = mag % 10,
    };
    return out;
}

int32_t sensor_convert_milli (int32_t val1, int32_t val2) {
    return (val1 * 1000) + (val2 / 1000);
}

struct sensor_cents sensor_split_milli (int32_t milli) {
    int32_t mag = (milli < 0) ? -milli : milli;

    struct sensor_cents out = {
        .neg   = (milli < 0),
        .whole = mag / 1000,
        .cents = (mag % 1000) / 10,
    };
    return out;
}
