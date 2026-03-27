#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
  APP_DBM_MODE_RELATIVE = 0
} app_dbm_mode_t;

typedef enum {
  APP_RUNTIME_MODE_DEMO_V1 = 1
} app_runtime_mode_t;

typedef struct {
  uint32_t config_version;
  uint32_t telemetry_version;
  app_runtime_mode_t runtime_mode;
  uint32_t sample_rate_hz;
  uint32_t fft_length;
  float vbw_hz;
  uint32_t pa1_average_count;
  uint32_t pa1_sample_time_cycles;
  uint32_t dsp_timeout_ms;
  uint32_t report_interval_ms;
  uint32_t legacy_telemetry_interval_reports;
  uint32_t led_toggle_period_ms;
  uint32_t uart_baudrate;
  bool enable_heartbeat;
  bool enable_adc_dsp;
  bool enable_dac_output;
  float dac_sine_frequency_hz;
  float dac_sine_amplitude_full_scale;
  float dac_sine_offset_full_scale;
  uint32_t dac_sine_lut_length;
  float reference_impedance_ohm;
  uint32_t narrowband_bins_each_side;
  float absolute_amplitude_calibration;
  app_dbm_mode_t dbm_mode;
} app_config_t;

const app_config_t *app_config_get_default(void);

#endif /* APP_CONFIG_H */
