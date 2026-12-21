// SPDX-License-Identifier: Apache-2.0
// Conversions from probe signals to water-quality values.
#pragma once

#include <math.h>
#include <stddef.h>

namespace shire {

// Standard atmosphere: air pressure (kPa) at an altitude above sea level (m).
float pressure_kpa_from_altitude(float altitude_m);

// Dissolved oxygen at 100% saturation in fresh water (mg/L), from the
// Benson and Krause (1984) equation used in APHA Standard Methods 4500-O,
// scaled for barometric pressure. Valid for about 0 to 40 C.
float do_saturation_mgl(float temp_c, float pressure_kpa);

// Galvanic DO probe calibration. The probe output rises with temperature, so
// the saturation voltage is corrected with mv_per_c. The default slope suits
// the DFRobot SEN0237 board; a two-temperature calibration replaces it.
struct DoCalibration {
  float sat_mv = NAN;      // output in air-saturated water
  float sat_temp_c = NAN;  // water temperature during that calibration
  float zero_mv = 0.0f;    // output in zero-oxygen solution (optional)
  float mv_per_c = 35.0f;  // change of saturation output per degree C
};

// Dissolved oxygen (mg/L) from a probe output in mV. Returns NAN when the
// probe is not calibrated or inputs are missing.
float do_from_mv(float mv, float temp_c, float pressure_kpa, const DoCalibration& cal);

// pH probe calibration in pH 7 and pH 4 buffers.
struct PhCalibration {
  float mv7 = NAN;
  float mv4 = NAN;
  float temp_c = 25.0f;  // buffer temperature during calibration
};

// pH from a probe output in mV, with Nernst temperature compensation.
float ph_from_mv(float mv, float temp_c, const PhCalibration& cal);

// Ultrasonic distance (cm) from a round-trip echo time, with the speed of
// sound corrected for air temperature.
float distance_cm_from_echo_us(float echo_us, float air_temp_c);

// Water level (cm) above the pond floor from a downward-looking sensor
// mounted mount_height_cm above the floor.
float level_from_distance(float mount_height_cm, float distance_cm);

// Battery voltage from the ADC voltage behind a resistor divider.
float battery_from_adc(float adc_v, float divider_ratio);

// Median of the finite values in an array; NAN if there are none.
// The array is reordered.
float median(float* values, size_t n);

}  // namespace shire
