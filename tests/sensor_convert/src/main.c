/*
 * Unit tests for the pure sensor value-conversion helpers.
 *
 * Run on native_sim:
 *   west twister -T tests/sensor_convert -p native_sim
 * or:
 *   west build -b native_sim tests/sensor_convert && ./build/zephyr/zephyr.exe
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/ztest.h>

#include "sensor_convert.h"

ZTEST_SUITE (sensor_convert, NULL, NULL, NULL, NULL, NULL);

/* --- sensor_convert_tenths --- */

ZTEST (sensor_convert, test_tenths_positive) {
    struct sensor_tenths t = sensor_convert_tenths (24, 800000); /* 24.8 */
    zassert_false (t.neg, "24.8 should not be negative");
    zassert_equal (t.whole, 24, "whole should be 24");
    zassert_equal (t.frac10, 8, "tenths should be 8");
}

/* Regression for the sign bug: -0.5 C arrives as val1=0, val2=-500000 and must
 * keep its minus sign (previously rendered as "0.5C"). */
ZTEST (sensor_convert, test_tenths_negative_sub_one) {
    struct sensor_tenths t = sensor_convert_tenths (0, -500000); /* -0.5 */
    zassert_true (t.neg, "-0.5 must be flagged negative");
    zassert_equal (t.whole, 0, "whole should be 0");
    zassert_equal (t.frac10, 5, "tenths should be 5");
}

ZTEST (sensor_convert, test_tenths_negative_whole) {
    struct sensor_tenths t = sensor_convert_tenths (-5, -500000); /* -5.5 */
    zassert_true (t.neg, "-5.5 must be flagged negative");
    zassert_equal (t.whole, 5, "whole should be 5");
    zassert_equal (t.frac10, 5, "tenths should be 5");
}

ZTEST (sensor_convert, test_tenths_zero) {
    struct sensor_tenths t = sensor_convert_tenths (0, 0);
    zassert_false (t.neg, "0 is not negative");
    zassert_equal (t.whole, 0);
    zassert_equal (t.frac10, 0);
}

/* --- sensor_convert_milli --- */

ZTEST (sensor_convert, test_milli_voltage) {
    zassert_equal (sensor_convert_milli (5, 40000), 5040, "5.04 V -> 5040 mV");
}

ZTEST (sensor_convert, test_milli_current_small) {
    zassert_equal (sensor_convert_milli (0, 23000), 23, "0.023 A -> 23 mA");
}

ZTEST (sensor_convert, test_milli_negative) {
    zassert_equal (sensor_convert_milli (-1, -500000), -1500, "-1.5 -> -1500");
}

/* --- sensor_split_milli --- */

ZTEST (sensor_convert, test_split_voltage) {
    struct sensor_cents v = sensor_split_milli (5040); /* 5.04 V */
    zassert_false (v.neg);
    zassert_equal (v.whole, 5);
    zassert_equal (v.cents, 4);
}

ZTEST (sensor_convert, test_split_current_amp) {
    struct sensor_cents i = sensor_split_milli (1500); /* 1.50 A */
    zassert_false (i.neg);
    zassert_equal (i.whole, 1);
    zassert_equal (i.cents, 50);
}

ZTEST (sensor_convert, test_split_negative) {
    struct sensor_cents i = sensor_split_milli (-1500); /* -1.50 A */
    zassert_true (i.neg);
    zassert_equal (i.whole, 1);
    zassert_equal (i.cents, 50);
}
