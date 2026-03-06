#include "app_phase2.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "adc.h"
#include "app_config.h"
#include "bsp_adc.h"
#include "bsp_dac_sine.h"
#include "bsp_led.h"
#include "bsp_uart.h"
#include "dsp_spectrum.h"

#define APP_HEARTBEAT_MESSAGE "helloworld\r\n"

static const app_config_t *s_cfg = NULL;
static uint32_t s_last_led_toggle_ms = 0U;
static uint32_t s_last_report_ms = 0U;
static float s_frame[DSP_MAX_FFT_LENGTH];
static char s_telemetry_line[280];
static bool s_phase2_ready = false;
static bool s_dac_ready = false;

typedef struct {
  float mean;
  float min;
  float max;
} app_adc_stats_t;

static int32_t APP_ToDeci(float value)
{
  if (value >= 0.0f) {
    return (int32_t)((value * 10.0f) + 0.5f);
  }

  return (int32_t)((value * 10.0f) - 0.5f);
}

static void APP_AppendSignedDeci(char *dst, size_t dst_size, const char *label, float value)
{
  const size_t used = strlen(dst);
  const int32_t scaled = APP_ToDeci(value);
  const int32_t integer = scaled / 10;
  int32_t fractional = scaled % 10;

  if (fractional < 0) {
    fractional = -fractional;
  }

  if (used >= dst_size) {
    return;
  }

  (void)snprintf(dst + used, dst_size - used, "%s%d.%01ld ", label, (int)integer, (long)fractional);
}

static void APP_AppendUnsigned(char *dst, size_t dst_size, const char *label, uint32_t value)
{
  const size_t used = strlen(dst);

  if (used >= dst_size) {
    return;
  }

  (void)snprintf(dst + used, dst_size - used, "%s%lu ", label, (unsigned long)value);
}

static app_adc_stats_t APP_ComputeAdcStats(const float *samples, size_t count)
{
  app_adc_stats_t stats = {0.0f, 0.0f, 0.0f};
  size_t i;

  if ((samples == NULL) || (count == 0U)) {
    return stats;
  }

  stats.min = samples[0];
  stats.max = samples[0];

  for (i = 0U; i < count; ++i) {
    stats.mean += samples[i];
    if (samples[i] < stats.min) {
      stats.min = samples[i];
    }
    if (samples[i] > stats.max) {
      stats.max = samples[i];
    }
  }

  stats.mean /= (float)count;
  return stats;
}

static void APP_EmitTelemetry(
  uint32_t uptime_ms,
  const spectrum_out_t *spectrum,
  const app_adc_stats_t *adc_stats,
  HAL_StatusTypeDef capture_status)
{
  if ((spectrum == NULL) || (adc_stats == NULL)) {
    return;
  }

  s_telemetry_line[0] = '\0';
  (void)snprintf(
    s_telemetry_line,
    sizeof(s_telemetry_line),
    "telemetry_v%lu uptime_ms=%lu sample_rate_hz=%lu fft_len=%lu alpha=",
    (unsigned long)s_cfg->telemetry_version,
    (unsigned long)uptime_ms,
    (unsigned long)s_cfg->sample_rate_hz,
    (unsigned long)s_cfg->fft_length);
  APP_AppendSignedDeci(s_telemetry_line, sizeof(s_telemetry_line), "", s_cfg->vbw_alpha);
  (void)snprintf(
    s_telemetry_line + strlen(s_telemetry_line),
    sizeof(s_telemetry_line) - strlen(s_telemetry_line),
    "mode=rel_dBm adc_status=%s bin_1k=%u bin_2k=%u ",
    (capture_status == HAL_OK) ? "ok" : "err",
    spectrum->bin_1k,
    spectrum->bin_2k);
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "adc_mean=", (uint32_t)(adc_stats->mean + 0.5f));
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "adc_min=", (uint32_t)(adc_stats->min + 0.5f));
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "adc_max=", (uint32_t)(adc_stats->max + 0.5f));
  APP_AppendSignedDeci(s_telemetry_line, sizeof(s_telemetry_line), "P_1k_inst_dBm=", spectrum->p_1k_inst_dbm);
  APP_AppendSignedDeci(s_telemetry_line, sizeof(s_telemetry_line), "P_2k_inst_dBm=", spectrum->p_2k_inst_dbm);
  APP_AppendSignedDeci(s_telemetry_line, sizeof(s_telemetry_line), "P_1k_vbw_dBm=", spectrum->p_1k_vbw_dbm);
  APP_AppendSignedDeci(s_telemetry_line, sizeof(s_telemetry_line), "P_2k_vbw_dBm=", spectrum->p_2k_vbw_dbm);
  APP_AppendSignedDeci(s_telemetry_line, sizeof(s_telemetry_line), "peak_inst_dBm=", spectrum->peak_inst_dbm);
  (void)snprintf(
    s_telemetry_line + strlen(s_telemetry_line),
    sizeof(s_telemetry_line) - strlen(s_telemetry_line),
    "\r\n");

  bsp_uart_log(s_telemetry_line);
}

void app_phase2_init(void)
{
  dsp_spectrum_cfg_t dsp_cfg;
  dac_sine_cfg_t dac_cfg;
  dac_sine_status_t dac_status;

  s_cfg = app_config_get_default();
  bsp_adc_init(&hadc1);

  dsp_cfg.sample_rate_hz = s_cfg->sample_rate_hz;
  dsp_cfg.fft_length = s_cfg->fft_length;
  dsp_cfg.vbw_alpha = s_cfg->vbw_alpha;
  dsp_cfg.amplitude_correction = 2.0f;
  s_phase2_ready = dsp_spectrum_init(&dsp_cfg);

  dac_cfg.frequency_hz = s_cfg->dac_sine_frequency_hz;
  dac_cfg.amplitude_full_scale = s_cfg->dac_sine_amplitude_full_scale;
  dac_cfg.offset_full_scale = s_cfg->dac_sine_offset_full_scale;
  dac_cfg.lut_length = s_cfg->dac_sine_lut_length;
  s_dac_ready = dac_sine_init(&dac_cfg);
  if (s_dac_ready) {
    s_dac_ready = (dac_sine_start() == HAL_OK);
  }

  s_last_led_toggle_ms = HAL_GetTick();
  s_last_report_ms = HAL_GetTick();
  bsp_uart_log(APP_HEARTBEAT_MESSAGE);
  dac_sine_get_status(&dac_status);
  if (s_dac_ready && dac_status.running) {
    (void)snprintf(
      s_telemetry_line,
      sizeof(s_telemetry_line),
      "dac_sine_v1 status=ok freq_hz=%lu update_rate_hz=%lu amp_fs=",
      (unsigned long)(dac_status.frequency_hz + 0.5f),
      (unsigned long)(dac_status.update_rate_hz + 0.5f));
    APP_AppendSignedDeci(s_telemetry_line, sizeof(s_telemetry_line), "", dac_status.amplitude_full_scale);
    APP_AppendSignedDeci(s_telemetry_line, sizeof(s_telemetry_line), "offset_fs=", dac_status.offset_full_scale);
    APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "lut=", dac_status.lut_length);
    (void)snprintf(
      s_telemetry_line + strlen(s_telemetry_line),
      sizeof(s_telemetry_line) - strlen(s_telemetry_line),
      "\r\n");
    bsp_uart_log(s_telemetry_line);
  } else {
    bsp_uart_log("dac_sine_v1 status=err\r\n");
  }
}

void app_phase2_tick(void)
{
  const uint32_t now = HAL_GetTick();

  if ((now - s_last_led_toggle_ms) >= s_cfg->led_toggle_period_ms) {
    s_last_led_toggle_ms = now;
    bsp_led_toggle();
  }

  if ((now - s_last_report_ms) >= s_cfg->report_interval_ms) {
    spectrum_out_t spectrum;
    app_adc_stats_t adc_stats = {0.0f, 0.0f, 0.0f};
    HAL_StatusTypeDef capture_status;

    s_last_report_ms = now;
    // bsp_uart_log(APP_HEARTBEAT_MESSAGE);

    if (!s_phase2_ready) {
      bsp_uart_log("telemetry_v1 status=init_error\r\n");
      return;
    }

    capture_status = adc_capture_start(s_frame, s_cfg->fft_length, s_cfg->sample_rate_hz);
    if (capture_status != HAL_OK) {
      spectrum.bin_1k = 0U;
      spectrum.bin_2k = 0U;
      spectrum.p_1k_inst_dbm = -120.0f;
      spectrum.p_2k_inst_dbm = -120.0f;
      spectrum.p_1k_vbw_dbm = -120.0f;
      spectrum.p_2k_vbw_dbm = -120.0f;
      spectrum.peak_inst_dbm = -120.0f;
      APP_EmitTelemetry(now, &spectrum, &adc_stats, capture_status);
      return;
    }

    adc_stats = APP_ComputeAdcStats(s_frame, s_cfg->fft_length);

    if (!dsp_process_frame(s_frame, s_cfg->fft_length, &spectrum)) {
      bsp_uart_log("telemetry_v1 status=dsp_error\r\n");
      return;
    }

    APP_EmitTelemetry(now, &spectrum, &adc_stats, capture_status);
  }
}
