#include "bsp_adc.h"

#include <stdbool.h>
#include <string.h>

#include "dsp_spectrum.h"
#include "tim.h"

static ADC_HandleTypeDef *s_hadc = NULL;
static uint16_t s_dma_samples[DSP_MAX_FFT_LENGTH];
static volatile bool s_capture_done = false;
static volatile bool s_capture_error = false;
static volatile uint32_t s_last_adc_error = 0U;

static uint32_t BSP_ADC_GetTim2ClockHz(void)
{
  RCC_ClkInitTypeDef clk_config;
  uint32_t flash_latency = 0U;
  uint32_t timer_clock_hz = HAL_RCC_GetPCLK1Freq();

  HAL_RCC_GetClockConfig(&clk_config, &flash_latency);
  if (clk_config.APB1CLKDivider != RCC_HCLK_DIV1) {
    timer_clock_hz *= 2U;
  }

  return timer_clock_hz;
}

static HAL_StatusTypeDef BSP_ADC_ConfigureTriggerTimer(uint32_t sample_rate_hz)
{
  const uint32_t timer_clock_hz = BSP_ADC_GetTim2ClockHz();
  uint32_t period_ticks;

  if (sample_rate_hz == 0U) {
    return HAL_ERROR;
  }

  period_ticks = timer_clock_hz / sample_rate_hz;
  if (period_ticks == 0U) {
    return HAL_ERROR;
  }

  __HAL_TIM_DISABLE(&htim2);
  __HAL_TIM_SET_COUNTER(&htim2, 0U);
  __HAL_TIM_SET_PRESCALER(&htim2, 0U);
  __HAL_TIM_SET_AUTORELOAD(&htim2, period_ticks - 1U);
  __HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_UPDATE);
  htim2.Instance->EGR = TIM_EGR_UG;

  return HAL_OK;
}

void bsp_adc_init(ADC_HandleTypeDef *hadc)
{
  s_hadc = hadc;
  s_last_adc_error = 0U;
}

HAL_StatusTypeDef adc_capture_start(float *samples, size_t count, uint32_t sample_rate_hz)
{
  const uint32_t start_tick = HAL_GetTick();
  const uint32_t capture_time_ms = (uint32_t)(((1000UL * count) + sample_rate_hz - 1UL) / sample_rate_hz);
  const uint32_t timeout_ms = capture_time_ms + 50U;
  size_t index;

  if ((s_hadc == NULL) || (samples == NULL) || (count == 0U) || (sample_rate_hz == 0U) ||
      (count > DSP_MAX_FFT_LENGTH)) {
    return HAL_ERROR;
  }

  if (BSP_ADC_ConfigureTriggerTimer(sample_rate_hz) != HAL_OK) {
    return HAL_ERROR;
  }

  s_capture_done = false;
  s_capture_error = false;
  s_last_adc_error = 0U;
  memset(s_dma_samples, 0, count * sizeof(s_dma_samples[0]));

  __HAL_ADC_CLEAR_FLAG(s_hadc, ADC_FLAG_EOC | ADC_FLAG_OVR | ADC_FLAG_STRT);
  __HAL_DMA_DISABLE(s_hadc->DMA_Handle);
  __HAL_DMA_CLEAR_FLAG(s_hadc->DMA_Handle,
    __HAL_DMA_GET_TC_FLAG_INDEX(s_hadc->DMA_Handle) |
    __HAL_DMA_GET_HT_FLAG_INDEX(s_hadc->DMA_Handle) |
    __HAL_DMA_GET_TE_FLAG_INDEX(s_hadc->DMA_Handle) |
    __HAL_DMA_GET_DME_FLAG_INDEX(s_hadc->DMA_Handle) |
    __HAL_DMA_GET_FE_FLAG_INDEX(s_hadc->DMA_Handle));

  if (HAL_ADC_Start_DMA(s_hadc, (uint32_t *)s_dma_samples, (uint32_t)count) != HAL_OK) {
    s_last_adc_error = HAL_ADC_GetError(s_hadc);
    return HAL_ERROR;
  }

  if (HAL_TIM_Base_Start(&htim2) != HAL_OK) {
    (void)HAL_ADC_Stop_DMA(s_hadc);
    s_last_adc_error = HAL_ADC_GetError(s_hadc);
    return HAL_ERROR;
  }

  while (!s_capture_done && !s_capture_error) {
    if ((HAL_GetTick() - start_tick) > timeout_ms) {
      (void)HAL_TIM_Base_Stop(&htim2);
      (void)HAL_ADC_Stop_DMA(s_hadc);
      return HAL_TIMEOUT;
    }
  }

  (void)HAL_TIM_Base_Stop(&htim2);
  (void)HAL_ADC_Stop_DMA(s_hadc);

  if (s_capture_error) {
    return HAL_ERROR;
  }

  for (index = 0U; index < count; ++index) {
    samples[index] = (float)s_dma_samples[index];
  }

  return HAL_OK;
}

uint32_t bsp_adc_get_last_error(void)
{
  return s_last_adc_error;
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
  if (hadc == s_hadc) {
    s_capture_done = true;
  }
}

void HAL_ADC_ErrorCallback(ADC_HandleTypeDef *hadc)
{
  if (hadc == s_hadc) {
    s_last_adc_error = HAL_ADC_GetError(hadc);
    s_capture_error = true;
  }
}
