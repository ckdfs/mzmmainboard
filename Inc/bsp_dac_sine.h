#ifndef BSP_DAC_SINE_H
#define BSP_DAC_SINE_H

#include <stdbool.h>
#include <stdint.h>

#include "main.h"

#define BSP_DAC_SINE_MAX_LUT_LENGTH 128U

typedef struct {
  float frequency_hz;
  float amplitude_full_scale;
  float offset_full_scale;
  uint32_t lut_length;
} dac_sine_cfg_t;

typedef struct {
  float frequency_hz;
  float update_rate_hz;
  float amplitude_full_scale;
  float offset_full_scale;
  uint32_t lut_length;
  bool running;
} dac_sine_status_t;

bool dac_sine_init(const dac_sine_cfg_t *cfg);
HAL_StatusTypeDef dac_sine_start(void);
HAL_StatusTypeDef dac_sine_stop(void);
HAL_StatusTypeDef dac_sine_restart(void);
HAL_StatusTypeDef dac_sine_set_freq(float hz);
HAL_StatusTypeDef dac_sine_set_amp_offset(float amp, float offset);
void dac_sine_get_status(dac_sine_status_t *status);
bool dac_sine_consume_underrun(void);

#endif /* BSP_DAC_SINE_H */
