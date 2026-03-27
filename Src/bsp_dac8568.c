#include "bsp_dac8568.h"

#include <string.h>

#define BSP_DAC8568_CMD_WRITE_UPDATE_SINGLE 0x3U
#define BSP_DAC8568_CMD_WRITE_LDAC_REGISTER 0x6U
#define BSP_DAC8568_CMD_ENABLE_INTERNAL_REF 0x08000001UL
#define BSP_DAC8568_MAX_CHANNELS 8U

static bsp_dac8568_cfg_t s_cfg;
static bsp_dac8568_status_t s_status;

static void DAC8568_BitDelay(void)
{
  __NOP();
  __NOP();
  __NOP();
  __NOP();
}

static void DAC8568_ConfigureOutput(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState initial_state)
{
  GPIO_InitTypeDef gpio = {0};

  if ((port == NULL) || (pin == 0U)) {
    return;
  }

  HAL_GPIO_WritePin(port, pin, initial_state);
  gpio.Pin = pin;
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(port, &gpio);
}

static HAL_StatusTypeDef DAC8568_WriteFrame(uint32_t frame)
{
  uint32_t mask = 0x80000000UL;

  HAL_GPIO_WritePin(s_cfg.sclk_port, s_cfg.sclk_pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(s_cfg.sync_port, s_cfg.sync_pin, GPIO_PIN_RESET);
  DAC8568_BitDelay();

  while (mask != 0U) {
    HAL_GPIO_WritePin(
      s_cfg.din_port,
      s_cfg.din_pin,
      ((frame & mask) != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    DAC8568_BitDelay();
    HAL_GPIO_WritePin(s_cfg.sclk_port, s_cfg.sclk_pin, GPIO_PIN_SET);
    DAC8568_BitDelay();
    HAL_GPIO_WritePin(s_cfg.sclk_port, s_cfg.sclk_pin, GPIO_PIN_RESET);
    DAC8568_BitDelay();
    mask >>= 1;
  }

  HAL_GPIO_WritePin(s_cfg.sync_port, s_cfg.sync_pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(s_cfg.din_port, s_cfg.din_pin, GPIO_PIN_RESET);
  DAC8568_BitDelay();
  if (s_cfg.use_ldac_pin && (s_cfg.ldac_port != NULL) && (s_cfg.ldac_pin != 0U)) {
    HAL_GPIO_WritePin(s_cfg.ldac_port, s_cfg.ldac_pin, GPIO_PIN_RESET);
    DAC8568_BitDelay();
    DAC8568_BitDelay();
    HAL_GPIO_WritePin(s_cfg.ldac_port, s_cfg.ldac_pin, GPIO_PIN_SET);
    DAC8568_BitDelay();
  }
  return HAL_OK;
}

static uint16_t DAC8568_ClipCode(uint32_t code)
{
  if (code > 0xFFFFU) {
    return 0xFFFFU;
  }

  return (uint16_t)code;
}

bool bsp_dac8568_init(const bsp_dac8568_cfg_t *cfg)
{
  if ((cfg == NULL) ||
      (cfg->sclk_port == NULL) ||
      (cfg->sclk_pin == 0U) ||
      (cfg->din_port == NULL) ||
      (cfg->din_pin == 0U) ||
      (cfg->sync_port == NULL) ||
      (cfg->sync_pin == 0U)) {
    return false;
  }

  s_cfg = *cfg;
  memset(&s_status, 0, sizeof(s_status));

  DAC8568_ConfigureOutput(s_cfg.sclk_port, s_cfg.sclk_pin, GPIO_PIN_RESET);
  DAC8568_ConfigureOutput(s_cfg.din_port, s_cfg.din_pin, GPIO_PIN_RESET);
  DAC8568_ConfigureOutput(s_cfg.sync_port, s_cfg.sync_pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(s_cfg.sync_port, s_cfg.sync_pin, GPIO_PIN_SET);
  if (s_cfg.use_ldac_pin && (s_cfg.ldac_port != NULL) && (s_cfg.ldac_pin != 0U)) {
    DAC8568_ConfigureOutput(s_cfg.ldac_port, s_cfg.ldac_pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(s_cfg.ldac_port, s_cfg.ldac_pin, GPIO_PIN_SET);
  }

  if (s_cfg.enable_internal_reference) {
    if (DAC8568_WriteFrame(BSP_DAC8568_CMD_ENABLE_INTERNAL_REF) != HAL_OK) {
      return false;
    }
  }

  s_status.initialized = true;
  return true;
}

HAL_StatusTypeDef bsp_dac8568_set_channel_code(uint8_t channel_index, uint16_t code)
{
  uint32_t frame = 0U;

  if ((!s_status.initialized) || (channel_index >= BSP_DAC8568_MAX_CHANNELS)) {
    return HAL_ERROR;
  }

  frame =
    ((uint32_t)BSP_DAC8568_CMD_WRITE_UPDATE_SINGLE << 24) |
    ((uint32_t)channel_index << 20) |
    ((uint32_t)code << 4);

  if (DAC8568_WriteFrame(frame) != HAL_OK) {
    return HAL_ERROR;
  }

  s_status.channel_index = channel_index;
  s_status.output_code = code;
  return HAL_OK;
}

HAL_StatusTypeDef bsp_dac8568_set_channel_output_mv(
  uint8_t channel_index,
  int32_t output_mv,
  int32_t output_min_mv,
  int32_t output_max_mv)
{
  int32_t clipped_mv = output_mv;
  int64_t numerator = 0;
  int32_t span_mv = 0;
  uint32_t code = 0U;

  if (output_max_mv <= output_min_mv) {
    return HAL_ERROR;
  }

  if (clipped_mv < output_min_mv) {
    clipped_mv = output_min_mv;
  } else if (clipped_mv > output_max_mv) {
    clipped_mv = output_max_mv;
  }

  span_mv = output_max_mv - output_min_mv;
  numerator = (int64_t)(clipped_mv - output_min_mv) * 65535LL;
  code = (uint32_t)((numerator + (span_mv / 2)) / span_mv);

  if (bsp_dac8568_set_channel_code(channel_index, DAC8568_ClipCode(code)) != HAL_OK) {
    return HAL_ERROR;
  }

  s_status.output_mv = clipped_mv;
  return HAL_OK;
}

HAL_StatusTypeDef bsp_dac8568_override_ldac_mask(uint8_t channel_mask)
{
  const uint32_t frame =
    ((uint32_t)BSP_DAC8568_CMD_WRITE_LDAC_REGISTER << 24) |
    (uint32_t)channel_mask;

  if (!s_status.initialized) {
    return HAL_ERROR;
  }

  return DAC8568_WriteFrame(frame);
}

void bsp_dac8568_get_status(bsp_dac8568_status_t *status)
{
  if (status == NULL) {
    return;
  }

  *status = s_status;
}
