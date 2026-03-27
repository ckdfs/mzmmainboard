#ifndef BSP_ADC_H
#define BSP_ADC_H

#include <stddef.h>
#include <stdint.h>

#include "stm32f4xx_hal.h"

void bsp_adc_init(ADC_HandleTypeDef *hadc);
HAL_StatusTypeDef adc_capture_start(float *samples, size_t count, uint32_t sample_rate_hz);
HAL_StatusTypeDef bsp_adc_read_vrefint_raw(uint16_t *raw_value);
HAL_StatusTypeDef bsp_adc_read_pa1_raw(uint32_t sample_time_cycles, uint16_t *raw_value);
HAL_StatusTypeDef bsp_adc_read_pa1_average_raw(uint32_t sample_count, uint32_t sample_time_cycles, uint16_t *raw_value);
uint32_t bsp_adc_get_last_error(void);

#endif /* BSP_ADC_H */
