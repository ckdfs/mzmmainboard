#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include <stdint.h>

typedef enum {
  APP_DBM_MODE_RELATIVE = 0
} app_dbm_mode_t;

typedef struct {
  uint32_t telemetry_version;
  uint32_t sample_rate_hz;
  uint32_t fft_length;
  float vbw_alpha;
  uint32_t report_interval_ms;
  uint32_t led_toggle_period_ms;
  uint32_t uart_baudrate;
  float dac_sine_frequency_hz;
  float dac_sine_amplitude_full_scale;
  float dac_sine_offset_full_scale;
  uint32_t dac_sine_lut_length;
  app_dbm_mode_t dbm_mode;
} app_config_t;

const app_config_t *app_config_get_default(void);

#endif /* APP_CONFIG_H */
