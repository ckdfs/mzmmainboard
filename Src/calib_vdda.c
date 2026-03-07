#include "calib_vdda.h"

#include "stm32f4xx_ll_adc.h"

#define CALIB_ADC_FULL_SCALE_CODE 4095U

uint32_t calib_compute_vdda_mv(uint16_t vrefint_raw)
{
  if ((vrefint_raw == 0U) || (*VREFINT_CAL_ADDR == 0U)) {
    return 0U;
  }

  return (((uint32_t)(*VREFINT_CAL_ADDR) * VREFINT_CAL_VREF) + (uint32_t)(vrefint_raw / 2U)) /
         (uint32_t)vrefint_raw;
}

float calib_adc_code_to_volts(uint16_t adc_code, uint32_t vdda_mv)
{
  if (vdda_mv == 0U) {
    return 0.0f;
  }

  return ((float)adc_code * (float)vdda_mv) / ((float)CALIB_ADC_FULL_SCALE_CODE * 1000.0f);
}

uint32_t calib_adc_code_to_millivolts(uint16_t adc_code, uint32_t vdda_mv)
{
  if (vdda_mv == 0U) {
    return 0U;
  }

  return (((uint32_t)adc_code * vdda_mv) + (CALIB_ADC_FULL_SCALE_CODE / 2U)) / CALIB_ADC_FULL_SCALE_CODE;
}