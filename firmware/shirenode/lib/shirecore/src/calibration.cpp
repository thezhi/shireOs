// SPDX-License-Identifier: Apache-2.0
#include "calibration.h"

#include <math.h>

namespace shire {

float pressure_kpa_from_altitude(float altitude_m) {
  if (!(altitude_m > -500.0f && altitude_m < 9000.0f)) return 101.325f;
  return 101.325f * powf(1.0f - 2.25577e-5f * altitude_m, 5.25588f);
}

float do_saturation_mgl(float temp_c, float pressure_kpa) {
  if (isnan(temp_c) || temp_c < -2.0f || temp_c > 45.0f) return NAN;
  const double t = temp_c;
  const double T = t + 273.15;
  // Benson and Krause (1984), APHA 4500-O: saturation at 1 atm, fresh water.
  const double ln_c = -139.34411 + 1.575701e5 / T - 6.642308e7 / (T * T) +
                      1.243800e10 / (T * T * T) - 8.621949e11 / (T * T * T * T);
  const double c_star = exp(ln_c);
  if (isnan(pressure_kpa) || pressure_kpa <= 0.0f) return static_cast<float>(c_star);
  // Pressure correction with water vapour pressure (APHA 4500-O).
  const double p_atm = pressure_kpa / 101.325;
  const double ln_pwv = 11.8571 - 3840.70 / T - 216961.0 / (T * T);
  const double pwv = exp(ln_pwv);
  const double theta = 0.000975 - 1.426e-5 * t + 6.436e-8 * t * t;
  const double factor = p_atm * ((1.0 - pwv / p_atm) * (1.0 - theta * p_atm)) /
                        ((1.0 - pwv) * (1.0 - theta));
  return static_cast<float>(c_star * factor);
}

float do_from_mv(float mv, float temp_c, float pressure_kpa, const DoCalibration& cal) {
  if (isnan(mv) || isnan(temp_c) || isnan(cal.sat_mv) || isnan(cal.sat_temp_c)) return NAN;
  const float sat_mv_now = cal.sat_mv + cal.mv_per_c * (temp_c - cal.sat_temp_c);
  const float span = sat_mv_now - cal.zero_mv;
  if (!(span > 1.0f)) return NAN;
  const float sat = do_saturation_mgl(temp_c, pressure_kpa);
  if (isnan(sat)) return NAN;
  float value = (mv - cal.zero_mv) / span * sat;
  if (value < 0.0f) value = 0.0f;
  return value;
}

float ph_from_mv(float mv, float temp_c, const PhCalibration& cal) {
  if (isnan(mv) || isnan(cal.mv7) || isnan(cal.mv4)) return NAN;
  // mV per pH unit at the calibration temperature (sign follows the board).
  const float slope_cal = (cal.mv4 - cal.mv7) / 3.0f;
  if (fabsf(slope_cal) < 1.0f) return NAN;
  const float t_cal = isnan(cal.temp_c) ? 25.0f : cal.temp_c;
  const float t_now = isnan(temp_c) ? t_cal : temp_c;
  const float slope = slope_cal * (t_now + 273.15f) / (t_cal + 273.15f);
  return 7.0f - (mv - cal.mv7) / slope;
}

float distance_cm_from_echo_us(float echo_us, float air_temp_c) {
  if (!(echo_us > 0.0f)) return NAN;
  const float t = isnan(air_temp_c) ? 25.0f : air_temp_c;
  const float speed_m_s = 331.3f + 0.606f * t;
  return echo_us * speed_m_s / 2.0f / 10000.0f;  // us * m/s -> cm, one way
}

float level_from_distance(float mount_height_cm, float distance_cm) {
  if (isnan(mount_height_cm) || isnan(distance_cm)) return NAN;
  return mount_height_cm - distance_cm;
}

float battery_from_adc(float adc_v, float divider_ratio) {
  if (isnan(adc_v) || !(divider_ratio > 0.0f)) return NAN;
  return adc_v * divider_ratio;
}

float median(float* values, size_t n) {
  size_t k = 0;
  for (size_t i = 0; i < n; ++i) {
    if (!isnan(values[i]) && !isinf(values[i])) values[k++] = values[i];
  }
  if (k == 0) return NAN;
  for (size_t i = 1; i < k; ++i) {  // insertion sort: n is small
    const float v = values[i];
    size_t j = i;
    while (j > 0 && values[j - 1] > v) {
      values[j] = values[j - 1];
      --j;
    }
    values[j] = v;
  }
  return (k % 2) ? values[k / 2] : 0.5f * (values[k / 2 - 1] + values[k / 2]);
}

}  // namespace shire
