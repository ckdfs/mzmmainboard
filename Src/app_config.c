#include "app_config.h"

static const app_config_t s_app_config_default = {
  .telemetry_version = 1U,
  .sample_rate_hz = 8000U,
  .fft_length = 1024U,
  .vbw_alpha = 0.2f,
  .report_interval_ms = 1000U,
  .led_toggle_period_ms = 500U,
  .uart_baudrate = 115200U,
  .dac_sine_frequency_hz = 1000.0f,
  .dac_sine_amplitude_full_scale = 0.20f,
  .dac_sine_offset_full_scale = 0.50f,
  .dac_sine_lut_length = 128U,
  .dbm_mode = APP_DBM_MODE_RELATIVE
};

const app_config_t *app_config_get_default(void)
{
  return &s_app_config_default;
}
