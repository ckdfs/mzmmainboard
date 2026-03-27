#include "app_config.h"

static const app_config_t s_app_config_default = {
  .config_version = 1U,
  .telemetry_version = 1U,
  .runtime_mode = APP_RUNTIME_MODE_DEMO_V1,
  .sample_rate_hz = 8000U,
  .fft_length = 2048U,
  .vbw_hz = 2.0f,
  .pa1_average_count = 64U,
  .pa1_sample_time_cycles = 480U,
  .dsp_timeout_ms = 50U,
  .report_interval_ms = 1000U,
  .legacy_telemetry_interval_reports = 10U,
  .led_toggle_period_ms = 500U,
  .uart_baudrate = 115200U,
  .enable_heartbeat = true,
  .enable_adc_dsp = true,
  .enable_dac_output = true,
  .dac_sine_frequency_hz = 1000.0f,
  .dac_sine_amplitude_full_scale = 0.00454545f,
  .dac_sine_offset_full_scale = 0.75757575f,
  .dac_sine_lut_length = 128U,
  .reference_impedance_ohm = 50.0f,
  .narrowband_bins_each_side = 0U,
  .absolute_amplitude_calibration = 1.0f,
  .dbm_mode = APP_DBM_MODE_RELATIVE
};

const app_config_t *app_config_get_default(void)
{
  return &s_app_config_default;
}
