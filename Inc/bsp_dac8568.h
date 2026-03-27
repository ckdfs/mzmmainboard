#ifndef BSP_DAC8568_H
#define BSP_DAC8568_H

#include <stdbool.h>
#include <stdint.h>

#include "main.h"
#include "spi.h"

typedef struct {
  SPI_HandleTypeDef *hspi;
  GPIO_TypeDef *sclk_port;
  uint16_t sclk_pin;
  GPIO_TypeDef *din_port;
  uint16_t din_pin;
  GPIO_TypeDef *sync_port;
  uint16_t sync_pin;
  GPIO_TypeDef *ldac_port;
  uint16_t ldac_pin;
  bool use_ldac_pin;
  bool enable_internal_reference;
} bsp_dac8568_cfg_t;

typedef struct {
  bool initialized;
  uint8_t channel_index;
  uint16_t output_code;
  int32_t output_mv;
} bsp_dac8568_status_t;

bool bsp_dac8568_init(const bsp_dac8568_cfg_t *cfg);
HAL_StatusTypeDef bsp_dac8568_set_channel_code(uint8_t channel_index, uint16_t code);
HAL_StatusTypeDef bsp_dac8568_set_channel_output_mv(
  uint8_t channel_index,
  int32_t output_mv,
  int32_t output_min_mv,
  int32_t output_max_mv);
HAL_StatusTypeDef bsp_dac8568_override_ldac_mask(uint8_t channel_mask);
void bsp_dac8568_get_status(bsp_dac8568_status_t *status);

#endif /* BSP_DAC8568_H */
