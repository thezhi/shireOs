// SPDX-License-Identifier: Apache-2.0
#include "calibration.h"
#include "shiretest.h"

using namespace shire;

// Reference: APHA Standard Methods 4500-O table of oxygen solubility in fresh
// water at 101.325 kPa: 0 C 14.62, 20 C 9.09, 25 C 8.26, 30 C 7.56 mg/L.
SHIRE_TEST(do_saturation_matches_standard_table) {
  CHECK_NEAR(do_saturation_mgl(0.0f, 101.325f), 14.62, 0.02);
  CHECK_NEAR(do_saturation_mgl(20.0f, 101.325f), 9.09, 0.02);
  CHECK_NEAR(do_saturation_mgl(25.0f, 101.325f), 8.26, 0.02);
  CHECK_NEAR(do_saturation_mgl(30.0f, 101.325f), 7.56, 0.02);
}

SHIRE_TEST(do_saturation_falls_with_altitude) {
  const float lake = pressure_kpa_from_altitude(474.0f);  // Lake Malawi
  CHECK_NEAR(lake, 95.9, 0.3);
  const float sea = do_saturation_mgl(27.0f, 101.325f);
  const float at_lake = do_saturation_mgl(27.0f, lake);
  CHECK(at_lake < sea);
  CHECK_NEAR(at_lake / sea, lake / 101.325f, 0.01);
}

SHIRE_TEST(do_saturation_rejects_bad_temperature) {
  CHECK(isnan(do_saturation_mgl(NAN, 101.3f)));
  CHECK(isnan(do_saturation_mgl(80.0f, 101.3f)));
}

SHIRE_TEST(do_from_mv_scales_with_saturation) {
  DoCalibration cal;
  cal.sat_mv = 1600.0f;
  cal.sat_temp_c = 25.0f;
  const float sat = do_saturation_mgl(25.0f, 101.325f);
  CHECK_NEAR(do_from_mv(1600.0f, 25.0f, 101.325f, cal), sat, 1e-3);
  CHECK_NEAR(do_from_mv(800.0f, 25.0f, 101.325f, cal), sat / 2.0f, 1e-3);
  // Warmer water: saturation output rises by mv_per_c, saturation falls.
  const float warm = do_from_mv(1600.0f + 35.0f * 5.0f, 30.0f, 101.325f, cal);
  CHECK_NEAR(warm, do_saturation_mgl(30.0f, 101.325f), 1e-3);
  CHECK(do_from_mv(0.0f, 25.0f, 101.325f, cal) == 0.0f);
}

SHIRE_TEST(do_from_mv_needs_calibration) {
  DoCalibration cal;
  CHECK(isnan(do_from_mv(1500.0f, 25.0f, 101.3f, cal)));
}

SHIRE_TEST(ph_two_point_calibration) {
  PhCalibration cal;
  cal.mv7 = 1500.0f;
  cal.mv4 = 2030.0f;  // amplified board: voltage rises as pH falls
  cal.temp_c = 25.0f;
  CHECK_NEAR(ph_from_mv(1500.0f, 25.0f, cal), 7.0, 1e-4);
  CHECK_NEAR(ph_from_mv(2030.0f, 25.0f, cal), 4.0, 1e-4);
  CHECK_NEAR(ph_from_mv(1765.0f, 25.0f, cal), 5.5, 1e-4);
  CHECK_NEAR(ph_from_mv(1323.33f, 25.0f, cal), 8.0, 1e-2);
  // At pH 7 temperature does not matter (isopotential point).
  CHECK_NEAR(ph_from_mv(1500.0f, 35.0f, cal), 7.0, 1e-4);
  // Away from 7 the slope grows with temperature, so the same mV reads closer to 7.
  CHECK(ph_from_mv(2030.0f, 35.0f, cal) > 4.0f);
}

SHIRE_TEST(ph_needs_both_buffers) {
  PhCalibration cal;
  cal.mv7 = 1500.0f;
  CHECK(isnan(ph_from_mv(1600.0f, 25.0f, cal)));
}

SHIRE_TEST(ultrasonic_distance_and_level) {
  // 343.4 m/s at 20 C: 1000 us round trip = 17.17 cm.
  CHECK_NEAR(distance_cm_from_echo_us(1000.0f, 20.0f), 17.17, 0.01);
  CHECK(isnan(distance_cm_from_echo_us(0.0f, 20.0f)));
  CHECK_NEAR(level_from_distance(150.0f, 37.5f), 112.5, 1e-4);
  CHECK(isnan(level_from_distance(NAN, 37.5f)));
}

SHIRE_TEST(battery_divider) {
  CHECK_NEAR(battery_from_adc(2.05f, 2.0f), 4.10, 1e-4);
  CHECK(isnan(battery_from_adc(2.0f, 0.0f)));
}

SHIRE_TEST(median_ignores_missing_values) {
  float a[] = {5.0f, NAN, 1.0f, 9.0f, 3.0f};
  CHECK_NEAR(median(a, 5), 4.0, 1e-6);
  float b[] = {7.0f, 2.0f, 4.0f};
  CHECK_NEAR(median(b, 3), 4.0, 1e-6);
  float c[] = {NAN, NAN};
  CHECK(isnan(median(c, 2)));
}
