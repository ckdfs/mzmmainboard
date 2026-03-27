#include "bsp_adc.h"

#include <stdbool.h>
#include <string.h>

#include "adc.h"
#include "dsp_spectrum.h"
#include "tim.h"

#define BSP_ADC_FRAME_CHANNEL ADC_CHANNEL_0
#define BSP_ADC_PA1_CHANNEL ADC_CHANNEL_1
#define BSP_ADC_FRAME_SAMPLE_TIME ADC_SAMPLETIME_144CYCLES
#define BSP_ADC_VREFINT_SAMPLE_TIME ADC_SAMPLETIME_480CYCLES
#define BSP_ADC_VREFINT_STABILIZATION_DELAY_MS 1U

static ADC_HandleTypeDef *s_hadc = NULL;
static uint16_t s_dma_samples[DSP_MAX_FFT_LENGTH];
static volatile bool s_capture_done = false;
static volatile bool s_capture_error = false;
static volatile uint32_t s_last_adc_error = 0U;

static uint32_t BSP_ADC_MapSampleTimeCycles(uint32_t sample_time_cycles);
static HAL_StatusTypeDef BSP_ADC_ApplyOneShotConfig(uint32_t channel, uint32_t sampling_time);
static HAL_StatusTypeDef BSP_ADC_ReadOneShotRaw(uint32_t channel, uint32_t sampling_time, uint32_t stabilization_delay_ms, uint16_t *raw_value);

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

static HAL_StatusTypeDef BSP_ADC_ApplyFrameConfig(void)
{
  ADC_ChannelConfTypeDef sConfig = {0};

  s_hadc->Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_RISING;
  s_hadc->Init.ExternalTrigConv = ADC_EXTERNALTRIGCONV_T2_TRGO;
  s_hadc->Init.DMAContinuousRequests = ENABLE;
  s_hadc->Init.EOCSelection = ADC_EOC_SINGLE_CONV;

  if (HAL_ADC_Init(s_hadc) != HAL_OK) {
    s_last_adc_error = HAL_ADC_GetError(s_hadc);
    return HAL_ERROR;
  }

  sConfig.Channel = BSP_ADC_FRAME_CHANNEL;
  sConfig.Rank = 1;
  sConfig.SamplingTime = BSP_ADC_FRAME_SAMPLE_TIME;
  if (HAL_ADC_ConfigChannel(s_hadc, &sConfig) != HAL_OK) {
    s_last_adc_error = HAL_ADC_GetError(s_hadc);
    return HAL_ERROR;
  }

  return HAL_OK;
}

static uint32_t BSP_ADC_MapSampleTimeCycles(uint32_t sample_time_cycles)
{
  switch (sample_time_cycles) {
    case 3U:
      return ADC_SAMPLETIME_3CYCLES;
    case 15U:
      return ADC_SAMPLETIME_15CYCLES;
    case 28U:
      return ADC_SAMPLETIME_28CYCLES;
    case 56U:
      return ADC_SAMPLETIME_56CYCLES;
    case 84U:
      return ADC_SAMPLETIME_84CYCLES;
    case 112U:
      return ADC_SAMPLETIME_112CYCLES;
    case 144U:
      return ADC_SAMPLETIME_144CYCLES;
    case 480U:
      return ADC_SAMPLETIME_480CYCLES;
    default:
      return 0U;
  }
}

static HAL_StatusTypeDef BSP_ADC_ApplyOneShotConfig(uint32_t channel, uint32_t sampling_time)
{
  ADC_ChannelConfTypeDef sConfig = {0};

  s_hadc->Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  s_hadc->Init.ExternalTrigConv = ADC_SOFTWARE_START;
  s_hadc->Init.DMAContinuousRequests = DISABLE;
  s_hadc->Init.EOCSelection = ADC_EOC_SINGLE_CONV;

  if (HAL_ADC_Init(s_hadc) != HAL_OK) {
    s_last_adc_error = HAL_ADC_GetError(s_hadc);
    return HAL_ERROR;
  }

  sConfig.Channel = channel;
  sConfig.Rank = 1;
  sConfig.SamplingTime = sampling_time;
  if (HAL_ADC_ConfigChannel(s_hadc, &sConfig) != HAL_OK) {
    s_last_adc_error = HAL_ADC_GetError(s_hadc);
    return HAL_ERROR;
  }

  return HAL_OK;
}

static HAL_StatusTypeDef BSP_ADC_ReadOneShotRaw(uint32_t channel, uint32_t sampling_time, uint32_t stabilization_delay_ms, uint16_t *raw_value)
{
  HAL_StatusTypeDef status = HAL_OK;

  if ((s_hadc == NULL) || (raw_value == NULL)) {
    return HAL_ERROR;
  }

  if ((s_hadc->State & HAL_ADC_STATE_REG_BUSY) != 0U) {
    return HAL_BUSY;
  }

  s_last_adc_error = 0U;
  *raw_value = 0U;

  (void)HAL_TIM_Base_Stop(&htim2);
  (void)HAL_ADC_Stop_DMA(s_hadc);
  (void)HAL_ADC_Stop(s_hadc);
  __HAL_ADC_CLEAR_FLAG(s_hadc, ADC_FLAG_EOC | ADC_FLAG_OVR | ADC_FLAG_STRT);

  if (BSP_ADC_ApplyOneShotConfig(channel, sampling_time) != HAL_OK) {
    status = HAL_ERROR;
    goto restore_frame_config;
  }

  if (stabilization_delay_ms != 0U) {
    HAL_Delay(stabilization_delay_ms);
  }

  if (HAL_ADC_Start(s_hadc) != HAL_OK) {
    s_last_adc_error = HAL_ADC_GetError(s_hadc);
    status = HAL_ERROR;
    goto restore_frame_config;
  }

  if (HAL_ADC_PollForConversion(s_hadc, 10U) != HAL_OK) {
    s_last_adc_error = HAL_ADC_GetError(s_hadc);
    status = HAL_TIMEOUT;
    goto stop_and_restore_frame_config;
  }

  *raw_value = (uint16_t)HAL_ADC_GetValue(s_hadc);

stop_and_restore_frame_config:
  (void)HAL_ADC_Stop(s_hadc);

restore_frame_config:
  if (BSP_ADC_ApplyFrameConfig() != HAL_OK) {
    status = HAL_ERROR;
  }

  return status;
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

HAL_StatusTypeDef bsp_adc_read_vrefint_raw(uint16_t *raw_value)
{
  return BSP_ADC_ReadOneShotRaw(ADC_CHANNEL_VREFINT, BSP_ADC_VREFINT_SAMPLE_TIME, BSP_ADC_VREFINT_STABILIZATION_DELAY_MS, raw_value);
}

HAL_StatusTypeDef bsp_adc_read_pa1_raw(uint32_t sample_time_cycles, uint16_t *raw_value)
{
  const uint32_t sampling_time = BSP_ADC_MapSampleTimeCycles(sample_time_cycles);

  if (sampling_time == 0U) {
    return HAL_ERROR;
  }

  return BSP_ADC_ReadOneShotRaw(BSP_ADC_PA1_CHANNEL, sampling_time, 0U, raw_value);
}

HAL_StatusTypeDef bsp_adc_read_pa1_average_raw(uint32_t sample_count, uint32_t sample_time_cycles, uint16_t *raw_value)
{
  HAL_StatusTypeDef status = HAL_OK;
  uint32_t sampling_time;
  uint32_t sum = 0U;
  uint16_t sample = 0U;
  uint32_t i;

  if ((raw_value == NULL) || (sample_count == 0U)) {
    return HAL_ERROR;
  }

  sampling_time = BSP_ADC_MapSampleTimeCycles(sample_time_cycles);
  if (sampling_time == 0U) {
    return HAL_ERROR;
  }

  *raw_value = 0U;
  for (i = 0U; i < sample_count; ++i) {
    status = BSP_ADC_ReadOneShotRaw(BSP_ADC_PA1_CHANNEL, sampling_time, 0U, &sample);
    if (status != HAL_OK) {
      return status;
    }
    sum += sample;
  }

  *raw_value = (uint16_t)((sum + (sample_count / 2U)) / sample_count);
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
