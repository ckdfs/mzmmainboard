#include "app_demo.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "adc.h"
#include "app_config.h"
#include "bsp_adc.h"
#include "bsp_dac8568.h"
#include "bsp_dac_sine.h"
#include "bsp_led.h"
#include "bsp_uart.h"
#include "calib_vdda.h"
#include "dsp_spectrum.h"

#define APP_HEARTBEAT_MESSAGE "helloworld\r\n"
#define APP_DEMO_TELEMETRY_BUFFER_SIZE 640U

typedef enum {
  APP_DEMO_FLAG_ADC_ERROR = (1UL << 0),
  APP_DEMO_FLAG_ADC_TIMEOUT = (1UL << 1),
  APP_DEMO_FLAG_ADC_OVERRUN = (1UL << 2),
  APP_DEMO_FLAG_DSP_TIMEOUT = (1UL << 3),
  APP_DEMO_FLAG_DSP_ERROR = (1UL << 4),
  APP_DEMO_FLAG_DAC_ERROR = (1UL << 5),
  APP_DEMO_FLAG_DAC_UNDERRUN = (1UL << 6),
  APP_DEMO_FLAG_PA1_ERROR = (1UL << 7)
} app_demo_status_flag_t;

typedef enum {
  APP_DEMO_FEATURE_HEARTBEAT = (1UL << 0),
  APP_DEMO_FEATURE_ADC_DSP = (1UL << 1),
  APP_DEMO_FEATURE_DAC = (1UL << 2)
} app_demo_feature_flag_t;

typedef struct {
  app_dac_output_mode_t mode;
  bool ready;
  uint32_t frequency_hz;
  uint32_t channel_index;
  int32_t output_mv;
} app_dac_status_t;

typedef struct {
  float mean;
  float min;
  float max;
} app_adc_stats_t;

typedef struct {
  uint32_t mean_mv;
  uint32_t min_mv;
  uint32_t max_mv;
} app_adc_voltage_stats_t;

typedef struct {
  spectrum_out_t spectrum;
  app_adc_stats_t adc_stats;
  app_adc_voltage_stats_t adc_voltage_stats;
  HAL_StatusTypeDef capture_status;
  HAL_StatusTypeDef vrefint_status;
  HAL_StatusTypeDef pa1_status;
  uint16_t vrefint_raw;
  uint16_t pa1_raw;
  uint32_t vdda_mv;
  uint32_t pa1_mv;
} app_demo_frame_result_t;

static const app_config_t *s_cfg = NULL;
static uint32_t s_last_led_toggle_ms = 0U;
static uint32_t s_last_report_ms = 0U;
static uint32_t s_last_process_ms = 0U;
static uint32_t s_frame_interval_ms = 0U;
static float s_frame[DSP_MAX_FFT_LENGTH];
static char s_telemetry_line[APP_DEMO_TELEMETRY_BUFFER_SIZE];
static bool s_adc_dsp_ready = false;
static bool s_dac_ready = false;
static bool s_have_frame = false;
static uint32_t s_status_flags = 0U;
static uint32_t s_latest_vdda_mv = 0U;
static uint16_t s_latest_vrefint_raw = 0U;
static uint16_t s_latest_pa1_raw = 0U;
static uint32_t s_latest_pa1_mv = 0U;
static uint32_t s_report_counter = 0U;
static app_dac_status_t s_dac_status;
static app_demo_frame_result_t s_latest_frame;
static uint32_t s_next_dac_sweep_ms = 0U;
static int32_t s_dac_sweep_mv = 0;
static int32_t s_dac_sweep_direction = 1;

static int32_t APP_ToDeci(float value)
{
  if (value >= 0.0f) {
    return (int32_t)((value * 10.0f) + 0.5f);
  }

  return (int32_t)((value * 10.0f) - 0.5f);
}

static int32_t APP_ToCenti(float value)
{
  if (value >= 0.0f) {
    return (int32_t)((value * 100.0f) + 0.5f);
  }

  return (int32_t)((value * 100.0f) - 0.5f);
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

static void APP_AppendSignedCenti(char *dst, size_t dst_size, const char *label, float value)
{
  const size_t used = strlen(dst);
  const int32_t scaled = APP_ToCenti(value);
  const int32_t integer = scaled / 100;
  int32_t fractional = scaled % 100;

  if (fractional < 0) {
    fractional = -fractional;
  }

  if (used >= dst_size) {
    return;
  }

  (void)snprintf(dst + used, dst_size - used, "%s%d.%02ld ", label, (int)integer, (long)fractional);
}

static void APP_AppendUnsigned(char *dst, size_t dst_size, const char *label, uint32_t value)
{
  const size_t used = strlen(dst);

  if (used >= dst_size) {
    return;
  }

  (void)snprintf(dst + used, dst_size - used, "%s%lu ", label, (unsigned long)value);
}

static void APP_AppendHex(char *dst, size_t dst_size, const char *label, uint32_t value)
{
  const size_t used = strlen(dst);

  if (used >= dst_size) {
    return;
  }

  (void)snprintf(dst + used, dst_size - used, "%s0x%02lX ", label, (unsigned long)value);
}

static void APP_SetFlag(app_demo_status_flag_t flag)
{
  s_status_flags |= (uint32_t)flag;
}

static void APP_ClearFlag(app_demo_status_flag_t flag)
{
  s_status_flags &= ~((uint32_t)flag);
}

static bool APP_ApplyExternalDacVoltage(uint8_t channel_index, int32_t output_mv)
{
  bsp_dac8568_status_t dac8568_status;

  if (bsp_dac8568_set_channel_output_mv(
        channel_index,
        output_mv,
        s_cfg->dac8568_output_min_mv,
        s_cfg->dac8568_output_max_mv) != HAL_OK) {
    APP_SetFlag(APP_DEMO_FLAG_DAC_ERROR);
    return false;
  }

  bsp_dac8568_get_status(&dac8568_status);
  s_dac_status.ready = dac8568_status.initialized;
  s_dac_status.channel_index = dac8568_status.channel_index;
  s_dac_status.output_mv = dac8568_status.output_mv;
  APP_ClearFlag(APP_DEMO_FLAG_DAC_ERROR);
  return true;
}

static bool APP_ApplyExternalDacAllOutputs(int32_t output_mv)
{
  uint8_t channel = 0U;

  for (channel = 0U; channel < 8U; ++channel) {
    if (!APP_ApplyExternalDacVoltage(channel, output_mv)) {
      return false;
    }
  }

  s_dac_status.channel_index = 0U;
  s_dac_status.output_mv = output_mv;
  return true;
}

static bool APP_ApplyExternalDacSweepFrame(int32_t active_mv)
{
  uint8_t channel = 0U;

  for (channel = 0U; channel < 8U; ++channel) {
    const int32_t channel_mv = (channel == (uint8_t)s_cfg->dac8568_channel_index) ? active_mv : 0;

    if (!APP_ApplyExternalDacVoltage(channel, channel_mv)) {
      return false;
    }
  }

  s_dac_status.channel_index = s_cfg->dac8568_channel_index;
  s_dac_status.output_mv = active_mv;
  return true;
}

static void APP_ServiceExternalDacSweep(uint32_t now)
{
  int32_t next_mv = 0;

  if ((!s_cfg->enable_dac_output) ||
      (s_cfg->dac_output_mode != APP_DAC_OUTPUT_MODE_EXTERNAL_DAC8568) ||
      (!s_cfg->dac8568_test_sweep_enable) ||
      (s_cfg->dac8568_test_sweep_interval_ms == 0U) ||
      (s_cfg->dac8568_test_sweep_step_mv <= 0)) {
    return;
  }

  if ((int32_t)(now - s_next_dac_sweep_ms) < 0) {
    return;
  }

  s_next_dac_sweep_ms = now + s_cfg->dac8568_test_sweep_interval_ms;
  next_mv = s_dac_sweep_mv + (s_dac_sweep_direction * s_cfg->dac8568_test_sweep_step_mv);

  if (next_mv >= s_cfg->dac8568_output_max_mv) {
    next_mv = s_cfg->dac8568_output_max_mv;
    s_dac_sweep_direction = -1;
  } else if (next_mv <= s_cfg->dac8568_output_min_mv) {
    next_mv = s_cfg->dac8568_output_min_mv;
    s_dac_sweep_direction = 1;
  }

  if (APP_ApplyExternalDacSweepFrame(next_mv)) {
    s_dac_sweep_mv = next_mv;
  }
}

static uint32_t APP_GetFeatureMask(void)
{
  uint32_t feature_mask = 0U;

  if (s_cfg->enable_heartbeat) {
    feature_mask |= APP_DEMO_FEATURE_HEARTBEAT;
  }
  if (s_cfg->enable_adc_dsp) {
    feature_mask |= APP_DEMO_FEATURE_ADC_DSP;
  }
  if (s_cfg->enable_dac_output) {
    feature_mask |= APP_DEMO_FEATURE_DAC;
  }

  return feature_mask;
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

static app_adc_voltage_stats_t APP_ComputeVoltageStats(const app_adc_stats_t *stats, uint32_t vdda_mv)
{
  app_adc_voltage_stats_t voltage_stats = {0U, 0U, 0U};

  if ((stats == NULL) || (vdda_mv == 0U)) {
    return voltage_stats;
  }

  voltage_stats.mean_mv = calib_adc_code_to_millivolts((uint16_t)(stats->mean + 0.5f), vdda_mv);
  voltage_stats.min_mv = calib_adc_code_to_millivolts((uint16_t)(stats->min + 0.5f), vdda_mv);
  voltage_stats.max_mv = calib_adc_code_to_millivolts((uint16_t)(stats->max + 0.5f), vdda_mv);
  return voltage_stats;
}

static void APP_ScaleFrameToVolts(float *samples, size_t count, uint32_t vdda_mv)
{
  size_t i;

  if ((samples == NULL) || (vdda_mv == 0U)) {
    return;
  }

  for (i = 0U; i < count; ++i) {
    samples[i] = calib_adc_code_to_volts((uint16_t)(samples[i] + 0.5f), vdda_mv);
  }
}

static void APP_InitSpectrumDefaults(spectrum_out_t *spectrum)
{
  if (spectrum == NULL) {
    return;
  }

  memset(spectrum, 0, sizeof(*spectrum));
  spectrum->p_1k_inst_dbm = -120.0f;
  spectrum->p_2k_inst_dbm = -120.0f;
  spectrum->p_1k_vbw_dbm = -120.0f;
  spectrum->p_2k_vbw_dbm = -120.0f;
  spectrum->peak_inst_dbm = -120.0f;
  spectrum->v_1k_rms = 0.0f;
  spectrum->v_2k_rms = 0.0f;
  spectrum->p_1k_abs_dbm = -120.0f;
  spectrum->p_2k_abs_dbm = -120.0f;
  spectrum->p_1k_abs_vbw_dbm = -120.0f;
  spectrum->p_2k_abs_vbw_dbm = -120.0f;
  spectrum->p_1k_abs_naive_dbm = -120.0f;
  spectrum->p_2k_abs_naive_dbm = -120.0f;
}

static void APP_UpdateVddaMeasurement(app_demo_frame_result_t *frame)
{
  uint16_t raw_value = 0U;
  uint32_t measured_vdda_mv = 0U;

  if (frame == NULL) {
    return;
  }

  frame->vrefint_status = bsp_adc_read_vrefint_raw(&raw_value);
  if (frame->vrefint_status == HAL_OK) {
    measured_vdda_mv = calib_compute_vdda_mv(raw_value);
    if (measured_vdda_mv != 0U) {
      s_latest_vrefint_raw = raw_value;
      s_latest_vdda_mv = measured_vdda_mv;
    }
  }

  frame->vrefint_raw = s_latest_vrefint_raw;
  frame->vdda_mv = s_latest_vdda_mv;
}

static void APP_UpdatePa1Measurement(app_demo_frame_result_t *frame)
{
  uint16_t raw_value = 0U;

  if (frame == NULL) {
    return;
  }

  frame->pa1_status = bsp_adc_read_pa1_average_raw(
    s_cfg->pa1_average_count,
    s_cfg->pa1_sample_time_cycles,
    &raw_value);
  if (frame->pa1_status == HAL_OK) {
    s_latest_pa1_raw = raw_value;
    if (frame->vdda_mv != 0U) {
      s_latest_pa1_mv = calib_adc_code_to_millivolts(raw_value, frame->vdda_mv);
    }
    APP_ClearFlag(APP_DEMO_FLAG_PA1_ERROR);
  } else {
    APP_SetFlag(APP_DEMO_FLAG_PA1_ERROR);
  }

  frame->pa1_raw = s_latest_pa1_raw;
  frame->pa1_mv = s_latest_pa1_mv;
}

static void APP_EmitLegacyTelemetry(uint32_t uptime_ms, const app_demo_frame_result_t *frame)
{
  if (frame == NULL) {
    return;
  }

  s_telemetry_line[0] = '\0';
  (void)snprintf(
    s_telemetry_line,
    sizeof(s_telemetry_line),
    "telemetry_v%lu uptime_ms=%lu sample_rate_hz=%lu fft_len=%lu vbw_hz=",
    (unsigned long)s_cfg->telemetry_version,
    (unsigned long)uptime_ms,
    (unsigned long)s_cfg->sample_rate_hz,
    (unsigned long)s_cfg->fft_length);
  APP_AppendSignedCenti(s_telemetry_line, sizeof(s_telemetry_line), "", s_cfg->vbw_hz);
  (void)snprintf(
    s_telemetry_line + strlen(s_telemetry_line),
    sizeof(s_telemetry_line) - strlen(s_telemetry_line),
    "mode=rel_dBm adc_status=%s bin_1k=%u bin_2k=%u ",
    (frame->capture_status == HAL_OK) ? "ok" : "err",
    frame->spectrum.bin_1k,
    frame->spectrum.bin_2k);
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "adc_mean=", (uint32_t)(frame->adc_stats.mean + 0.5f));
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "adc_min=", (uint32_t)(frame->adc_stats.min + 0.5f));
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "adc_max=", (uint32_t)(frame->adc_stats.max + 0.5f));
  APP_AppendSignedCenti(s_telemetry_line, sizeof(s_telemetry_line), "P_1k_inst_dBm=", frame->spectrum.p_1k_inst_dbm);
  APP_AppendSignedCenti(s_telemetry_line, sizeof(s_telemetry_line), "P_2k_inst_dBm=", frame->spectrum.p_2k_inst_dbm);
  APP_AppendSignedCenti(s_telemetry_line, sizeof(s_telemetry_line), "P_1k_vbw_dBm=", frame->spectrum.p_1k_vbw_dbm);
  APP_AppendSignedCenti(s_telemetry_line, sizeof(s_telemetry_line), "P_2k_vbw_dBm=", frame->spectrum.p_2k_vbw_dbm);
  APP_AppendSignedCenti(s_telemetry_line, sizeof(s_telemetry_line), "P_1k_abs_vbw_dBm=", frame->spectrum.p_1k_abs_vbw_dbm);
  APP_AppendSignedCenti(s_telemetry_line, sizeof(s_telemetry_line), "P_2k_abs_vbw_dBm=", frame->spectrum.p_2k_abs_vbw_dbm);
  APP_AppendSignedCenti(s_telemetry_line, sizeof(s_telemetry_line), "peak_inst_dBm=", frame->spectrum.peak_inst_dbm);
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "vrefint_raw=", frame->vrefint_raw);
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "vdda_mv=", frame->vdda_mv);
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "adc_mean_mv=", frame->adc_voltage_stats.mean_mv);
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "adc_min_mv=", frame->adc_voltage_stats.min_mv);
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "adc_max_mv=", frame->adc_voltage_stats.max_mv);
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "pa1_raw=", frame->pa1_raw);
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "pa1_mv=", frame->pa1_mv);
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "dac_mode=", (uint32_t)s_dac_status.mode);
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "dac_ch=", s_dac_status.channel_index);
  {
    const size_t used = strlen(s_telemetry_line);
    if (used < sizeof(s_telemetry_line)) {
      (void)snprintf(
        s_telemetry_line + used,
        sizeof(s_telemetry_line) - used,
        "dac_mv=%ld ",
        (long)s_dac_status.output_mv);
    }
  }
  (void)snprintf(
    s_telemetry_line + strlen(s_telemetry_line),
    sizeof(s_telemetry_line) - strlen(s_telemetry_line),
    "\r\n");
  bsp_uart_log(s_telemetry_line);
}

static bool APP_ShouldEmitLegacyTelemetry(void)
{
  if (s_cfg->legacy_telemetry_interval_reports == 0U) {
    return false;
  }

  return ((s_report_counter % s_cfg->legacy_telemetry_interval_reports) == 0U);
}

static bool APP_ShouldProcessFrame(uint32_t now)
{
  if ((!s_cfg->enable_adc_dsp) || (s_frame_interval_ms == 0U)) {
    return false;
  }

  return ((now - s_last_process_ms) >= s_frame_interval_ms);
}

static void APP_EmitDemoTelemetry(uint32_t uptime_ms, const app_demo_frame_result_t *frame)
{
  if (frame == NULL) {
    return;
  }

  s_telemetry_line[0] = '\0';
  (void)snprintf(
    s_telemetry_line,
    sizeof(s_telemetry_line),
    "demo_v1 up_ms=%lu fs=%lu n=%lu vbw=",
    (unsigned long)uptime_ms,
    (unsigned long)s_cfg->sample_rate_hz,
    (unsigned long)s_cfg->fft_length);
  APP_AppendSignedCenti(s_telemetry_line, sizeof(s_telemetry_line), "", s_cfg->vbw_hz);
  APP_AppendSignedCenti(s_telemetry_line, sizeof(s_telemetry_line), "p1=", frame->spectrum.p_1k_vbw_dbm);
  APP_AppendSignedCenti(s_telemetry_line, sizeof(s_telemetry_line), "p2=", frame->spectrum.p_2k_vbw_dbm);
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "v1=", (uint32_t)((frame->spectrum.v_1k_rms * 1000.0f) + 0.5f));
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "v2=", (uint32_t)((frame->spectrum.v_2k_rms * 1000.0f) + 0.5f));
  APP_AppendSignedCenti(s_telemetry_line, sizeof(s_telemetry_line), "a1=", frame->spectrum.p_1k_abs_dbm);
  APP_AppendSignedCenti(s_telemetry_line, sizeof(s_telemetry_line), "a2=", frame->spectrum.p_2k_abs_dbm);
  APP_AppendSignedCenti(s_telemetry_line, sizeof(s_telemetry_line), "a1s=", frame->spectrum.p_1k_abs_vbw_dbm);
  APP_AppendSignedCenti(s_telemetry_line, sizeof(s_telemetry_line), "a2s=", frame->spectrum.p_2k_abs_vbw_dbm);
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "dac=", s_dac_status.frequency_hz);
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "dac_mode=", (uint32_t)s_dac_status.mode);
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "dac_ch=", s_dac_status.channel_index);
  {
    const size_t used = strlen(s_telemetry_line);
    if (used < sizeof(s_telemetry_line)) {
      (void)snprintf(
        s_telemetry_line + used,
        sizeof(s_telemetry_line) - used,
        "dac_mv=%ld ",
        (long)s_dac_status.output_mv);
    }
  }
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "nb=", s_cfg->narrowband_bins_each_side);
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "R=", (uint32_t)(s_cfg->reference_impedance_ohm + 0.5f));
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "vdda_mv=", frame->vdda_mv);
  APP_AppendUnsigned(s_telemetry_line, sizeof(s_telemetry_line), "pa1=", frame->pa1_mv);
  APP_AppendHex(s_telemetry_line, sizeof(s_telemetry_line), "st=", s_status_flags);
  APP_AppendHex(s_telemetry_line, sizeof(s_telemetry_line), "feat=", APP_GetFeatureMask());
  (void)snprintf(
    s_telemetry_line + strlen(s_telemetry_line),
    sizeof(s_telemetry_line) - strlen(s_telemetry_line),
    "mode=demo_v1\r\n");
  bsp_uart_log(s_telemetry_line);
}

static void APP_ServiceHeartbeat(uint32_t now)
{
  if (!s_cfg->enable_heartbeat) {
    return;
  }

  if ((now - s_last_led_toggle_ms) >= s_cfg->led_toggle_period_ms) {
    s_last_led_toggle_ms = now;
    bsp_led_toggle();
  }
}

static void APP_ServiceDacFaults(void)
{
  if (!s_cfg->enable_dac_output) {
    return;
  }

  if (s_cfg->dac_output_mode != APP_DAC_OUTPUT_MODE_INTERNAL_SINE) {
    return;
  }

  if (dac_sine_consume_underrun()) {
    APP_SetFlag(APP_DEMO_FLAG_DAC_UNDERRUN);
    if (dac_sine_restart() == HAL_OK) {
      APP_ClearFlag(APP_DEMO_FLAG_DAC_ERROR);
    } else {
      APP_SetFlag(APP_DEMO_FLAG_DAC_ERROR);
    }
  }
}

static void APP_RunAdcDsp(app_demo_frame_result_t *frame)
{
  uint32_t dsp_start_ms = 0U;

  if (frame == NULL) {
    return;
  }

  APP_InitSpectrumDefaults(&frame->spectrum);
  frame->capture_status = HAL_OK;
  frame->vrefint_status = HAL_ERROR;
  frame->pa1_status = HAL_ERROR;
  frame->vrefint_raw = s_latest_vrefint_raw;
  frame->pa1_raw = s_latest_pa1_raw;
  frame->vdda_mv = s_latest_vdda_mv;
  frame->pa1_mv = s_latest_pa1_mv;
  memset(&frame->adc_stats, 0, sizeof(frame->adc_stats));
  memset(&frame->adc_voltage_stats, 0, sizeof(frame->adc_voltage_stats));

  if (!s_cfg->enable_adc_dsp) {
    return;
  }

  if (!s_adc_dsp_ready) {
    APP_SetFlag(APP_DEMO_FLAG_DSP_ERROR);
    return;
  }

  APP_UpdateVddaMeasurement(frame);
  APP_UpdatePa1Measurement(frame);
  if ((frame->vrefint_status != HAL_OK) && (frame->vdda_mv == 0U)) {
    APP_SetFlag(APP_DEMO_FLAG_ADC_ERROR);
  }

  frame->capture_status = adc_capture_start(s_frame, s_cfg->fft_length, s_cfg->sample_rate_hz);
  if (frame->capture_status != HAL_OK) {
    if (frame->capture_status == HAL_TIMEOUT) {
      APP_SetFlag(APP_DEMO_FLAG_ADC_TIMEOUT);
    } else {
      APP_SetFlag(APP_DEMO_FLAG_ADC_ERROR);
    }
    if ((bsp_adc_get_last_error() & HAL_ADC_ERROR_OVR) != 0U) {
      APP_SetFlag(APP_DEMO_FLAG_ADC_OVERRUN);
    }
    return;
  }

  APP_ClearFlag(APP_DEMO_FLAG_ADC_ERROR);
  APP_ClearFlag(APP_DEMO_FLAG_ADC_TIMEOUT);
  APP_ClearFlag(APP_DEMO_FLAG_ADC_OVERRUN);

  frame->adc_stats = APP_ComputeAdcStats(s_frame, s_cfg->fft_length);
  frame->adc_voltage_stats = APP_ComputeVoltageStats(&frame->adc_stats, frame->vdda_mv);
  APP_ScaleFrameToVolts(s_frame, s_cfg->fft_length, frame->vdda_mv);

  dsp_start_ms = HAL_GetTick();
  if (!dsp_process_frame(s_frame, s_cfg->fft_length, &frame->spectrum)) {
    APP_SetFlag(APP_DEMO_FLAG_DSP_ERROR);
    return;
  }

  APP_ClearFlag(APP_DEMO_FLAG_DSP_ERROR);
  if ((HAL_GetTick() - dsp_start_ms) > s_cfg->dsp_timeout_ms) {
    APP_SetFlag(APP_DEMO_FLAG_DSP_TIMEOUT);
  } else {
    APP_ClearFlag(APP_DEMO_FLAG_DSP_TIMEOUT);
  }
}

void app_demo_init(void)
{
  dsp_spectrum_cfg_t dsp_cfg;
  dac_sine_cfg_t dac_cfg;
  bsp_dac8568_cfg_t dac8568_cfg;
  dac_sine_status_t dac_sine_status;
  bsp_dac8568_status_t dac8568_status;

  s_cfg = app_config_get_default();
  s_status_flags = 0U;
  s_last_led_toggle_ms = HAL_GetTick();
  s_last_report_ms = HAL_GetTick();
  s_frame_interval_ms =
    (uint32_t)(((1000UL * s_cfg->fft_length) + (s_cfg->sample_rate_hz - 1UL)) / s_cfg->sample_rate_hz);
  s_last_process_ms = HAL_GetTick() - s_frame_interval_ms;
  s_latest_vdda_mv = 0U;
  s_latest_vrefint_raw = 0U;
  s_latest_pa1_raw = 0U;
  s_latest_pa1_mv = 0U;
  s_report_counter = 0U;
  s_have_frame = false;
  memset(&s_dac_status, 0, sizeof(s_dac_status));
  s_dac_status.mode = s_cfg->dac_output_mode;
  memset(&s_latest_frame, 0, sizeof(s_latest_frame));
  s_next_dac_sweep_ms = HAL_GetTick() + s_cfg->dac8568_test_sweep_interval_ms;
  s_dac_sweep_mv = s_cfg->dac8568_output_mv;
  s_dac_sweep_direction = 1;

  bsp_adc_init(&hadc1);

  dsp_cfg.sample_rate_hz = s_cfg->sample_rate_hz;
  dsp_cfg.fft_length = s_cfg->fft_length;
  dsp_cfg.vbw_hz = s_cfg->vbw_hz;
  dsp_cfg.amplitude_correction = 2.0f;
  dsp_cfg.reference_impedance_ohm = s_cfg->reference_impedance_ohm;
  dsp_cfg.narrowband_bins_each_side = s_cfg->narrowband_bins_each_side;
  dsp_cfg.absolute_amplitude_calibration = s_cfg->absolute_amplitude_calibration;
  s_adc_dsp_ready = dsp_spectrum_init(&dsp_cfg);
  if (!s_adc_dsp_ready) {
    APP_SetFlag(APP_DEMO_FLAG_DSP_ERROR);
  }

  s_dac_ready = !s_cfg->enable_dac_output;
  if (s_cfg->enable_dac_output) {
    if (s_cfg->dac_output_mode == APP_DAC_OUTPUT_MODE_INTERNAL_SINE) {
      dac_cfg.frequency_hz = s_cfg->dac_sine_frequency_hz;
      dac_cfg.amplitude_full_scale = s_cfg->dac_sine_amplitude_full_scale;
      dac_cfg.offset_full_scale = s_cfg->dac_sine_offset_full_scale;
      dac_cfg.lut_length = s_cfg->dac_sine_lut_length;
      s_dac_ready = dac_sine_init(&dac_cfg);
      if (s_dac_ready) {
        s_dac_ready = (dac_sine_start() == HAL_OK);
        if (s_dac_ready) {
          s_dac_ready = (dac_sine_set_amp_offset(
            s_cfg->dac_sine_amplitude_full_scale,
            s_cfg->dac_sine_offset_full_scale) == HAL_OK);
        }
      }
      if (s_dac_ready) {
        dac_sine_get_status(&dac_sine_status);
        s_dac_status.ready = dac_sine_status.running;
        s_dac_status.frequency_hz = (uint32_t)(dac_sine_status.frequency_hz + 0.5f);
      }
    } else {
      memset(&dac8568_cfg, 0, sizeof(dac8568_cfg));
      dac8568_cfg.hspi = &hspi1;
      dac8568_cfg.sclk_port = DAC8568_SCLK_GPIO_Port;
      dac8568_cfg.sclk_pin = DAC8568_SCLK_Pin;
      dac8568_cfg.din_port = DAC8568_DIN_GPIO_Port;
      dac8568_cfg.din_pin = DAC8568_DIN_Pin;
      dac8568_cfg.sync_port = DAC8568_SYNC_GPIO_Port;
      dac8568_cfg.sync_pin = DAC8568_SYNC_Pin;
      dac8568_cfg.ldac_port = DAC8568_LDAC_GPIO_Port;
      dac8568_cfg.ldac_pin = DAC8568_LDAC_Pin;
      dac8568_cfg.use_ldac_pin = true;
      dac8568_cfg.enable_internal_reference = true;

      s_dac_ready = bsp_dac8568_init(&dac8568_cfg);
      if (s_dac_ready) {
        s_dac_ready = APP_ApplyExternalDacSweepFrame(0);
      }
      if (s_dac_ready) {
        s_dac_ready = APP_ApplyExternalDacSweepFrame(s_cfg->dac8568_output_mv);
      }
      if (s_dac_ready) {
        bsp_dac8568_get_status(&dac8568_status);
        s_dac_status.ready = dac8568_status.initialized;
      }
    }
    if (!s_dac_ready) {
      APP_SetFlag(APP_DEMO_FLAG_DAC_ERROR);
    }
  }

  if (s_cfg->enable_heartbeat) {
    bsp_uart_log(APP_HEARTBEAT_MESSAGE);
  }
}

void app_demo_tick(void)
{
  const uint32_t now = HAL_GetTick();

  APP_ServiceHeartbeat(now);
  APP_ServiceDacFaults();
  APP_ServiceExternalDacSweep(now);

  if (APP_ShouldProcessFrame(now)) {
    s_last_process_ms = now;
    APP_RunAdcDsp(&s_latest_frame);
    s_have_frame = true;
  }

  if ((now - s_last_report_ms) >= s_cfg->report_interval_ms) {
    s_last_report_ms = now;
    ++s_report_counter;
    if (s_have_frame) {
      if (APP_ShouldEmitLegacyTelemetry()) {
        APP_EmitLegacyTelemetry(now, &s_latest_frame);
      }
      APP_EmitDemoTelemetry(now, &s_latest_frame);
    }
  }
}

void app_phase2_init(void)
{
  app_demo_init();
}

void app_phase2_tick(void)
{
  app_demo_tick();
}
