#include "bsp_dac_sine.h"

#include <math.h>
#include <string.h>

#include "dac.h"
#include "tim.h"

#define BSP_DAC_SINE_2PI 6.28318530718f
#define BSP_DAC_SINE_DAC_MAX_CODE 4095U

static uint16_t s_dac_lut[BSP_DAC_SINE_MAX_LUT_LENGTH];
static dac_sine_cfg_t s_cfg = {0};
static bool s_initialized = false;
static bool s_running = false;
static volatile bool s_dma_underrun = false;

static uint32_t DAC_SineClampCode(int32_t code)
{
  if (code < 0) {
    return 0U;
  }

  if (code > (int32_t)BSP_DAC_SINE_DAC_MAX_CODE) {
    return BSP_DAC_SINE_DAC_MAX_CODE;
  }

  return (uint32_t)code;
}

static float DAC_SineGetTimerClockHz(void)
{
  const uint32_t pclk1_hz = HAL_RCC_GetPCLK1Freq();
  const uint32_t ppre1 = (RCC->CFGR & RCC_CFGR_PPRE1);

  if (ppre1 == RCC_HCLK_DIV1) {
    return (float)pclk1_hz;
  }

  return (float)(pclk1_hz * 2U);
}

static HAL_StatusTypeDef DAC_SineApplyTimerRate(float update_rate_hz)
{
  const float timer_clock_hz = DAC_SineGetTimerClockHz();
  uint32_t autoreload = 0U;

  if ((update_rate_hz <= 0.0f) || (timer_clock_hz <= update_rate_hz)) {
    return HAL_ERROR;
  }

  autoreload = (uint32_t)((timer_clock_hz / update_rate_hz) + 0.5f);
  if (autoreload == 0U) {
    return HAL_ERROR;
  }

  autoreload -= 1U;
  if (autoreload > 0xFFFFU) {
    return HAL_ERROR;
  }

  __HAL_TIM_DISABLE(&htim6);
  __HAL_TIM_SET_PRESCALER(&htim6, 0U);
  __HAL_TIM_SET_AUTORELOAD(&htim6, autoreload);
  __HAL_TIM_SET_COUNTER(&htim6, 0U);
  return HAL_OK;
}

static void DAC_SineRebuildLut(void)
{
  const float amplitude = s_cfg.amplitude_full_scale;
  const float offset = s_cfg.offset_full_scale;
  size_t i;

  for (i = 0U; i < s_cfg.lut_length; ++i) {
    const float phase = ((float)i / (float)s_cfg.lut_length) * BSP_DAC_SINE_2PI;
    const float normalized = offset + (amplitude * sinf(phase));
    const int32_t code = (int32_t)((normalized * (float)BSP_DAC_SINE_DAC_MAX_CODE) + 0.5f);

    s_dac_lut[i] = (uint16_t)DAC_SineClampCode(code);
  }
}

bool dac_sine_init(const dac_sine_cfg_t *cfg)
{
  if ((cfg == NULL) ||
      (cfg->lut_length < 8U) ||
      (cfg->lut_length > BSP_DAC_SINE_MAX_LUT_LENGTH) ||
      (cfg->frequency_hz <= 0.0f) ||
      (cfg->amplitude_full_scale < 0.0f) ||
      (cfg->offset_full_scale < 0.0f) ||
      ((cfg->offset_full_scale + cfg->amplitude_full_scale) > 1.0f) ||
      ((cfg->offset_full_scale - cfg->amplitude_full_scale) < 0.0f)) {
    return false;
  }

  s_cfg = *cfg;
  DAC_SineRebuildLut();
  s_initialized = true;
  s_running = false;
  s_dma_underrun = false;
  return true;
}

HAL_StatusTypeDef dac_sine_start(void)
{
  HAL_StatusTypeDef status;

  if (!s_initialized) {
    return HAL_ERROR;
  }

  status = DAC_SineApplyTimerRate(s_cfg.frequency_hz * (float)s_cfg.lut_length);
  if (status != HAL_OK) {
    return status;
  }

  status = HAL_DAC_Start_DMA(&hdac, DAC_CHANNEL_1, (uint32_t *)s_dac_lut, (uint32_t)s_cfg.lut_length, DAC_ALIGN_12B_R);
  if (status != HAL_OK) {
    return status;
  }

  status = HAL_TIM_Base_Start(&htim6);
  if (status == HAL_OK) {
    s_running = true;
    s_dma_underrun = false;
  }

  return status;
}

HAL_StatusTypeDef dac_sine_stop(void)
{
  (void)HAL_TIM_Base_Stop(&htim6);
  if (HAL_DAC_Stop_DMA(&hdac, DAC_CHANNEL_1) != HAL_OK) {
    return HAL_ERROR;
  }

  s_running = false;
  return HAL_OK;
}

HAL_StatusTypeDef dac_sine_restart(void)
{
  (void)dac_sine_stop();
  return dac_sine_start();
}

HAL_StatusTypeDef dac_sine_set_freq(float hz)
{
  if ((!s_initialized) || (hz <= 0.0f)) {
    return HAL_ERROR;
  }

  s_cfg.frequency_hz = hz;
  if (!s_running) {
    return HAL_OK;
  }

  return DAC_SineApplyTimerRate(s_cfg.frequency_hz * (float)s_cfg.lut_length);
}

HAL_StatusTypeDef dac_sine_set_amp_offset(float amp, float offset)
{
  if ((!s_initialized) ||
      (amp < 0.0f) ||
      (offset < 0.0f) ||
      ((offset + amp) > 1.0f) ||
      ((offset - amp) < 0.0f)) {
    return HAL_ERROR;
  }

  s_cfg.amplitude_full_scale = amp;
  s_cfg.offset_full_scale = offset;
  DAC_SineRebuildLut();
  return HAL_OK;
}

void dac_sine_get_status(dac_sine_status_t *status)
{
  if (status == NULL) {
    return;
  }

  memset(status, 0, sizeof(*status));
  if (!s_initialized) {
    return;
  }

  status->frequency_hz = s_cfg.frequency_hz;
  status->update_rate_hz = s_cfg.frequency_hz * (float)s_cfg.lut_length;
  status->amplitude_full_scale = s_cfg.amplitude_full_scale;
  status->offset_full_scale = s_cfg.offset_full_scale;
  status->lut_length = s_cfg.lut_length;
  status->running = s_running;
}

bool dac_sine_consume_underrun(void)
{
  const bool underrun = s_dma_underrun;

  s_dma_underrun = false;
  return underrun;
}

void HAL_DAC_DMAUnderrunCallbackCh1(DAC_HandleTypeDef *hdac_handle)
{
  if (hdac_handle == &hdac) {
    s_dma_underrun = true;
    s_running = false;
  }
}
