#include "bsp_uart.h"

#include <string.h>

#include "usart.h"

void bsp_uart_log(const char *s)
{
  const size_t len = strlen(s);

  if (len == 0U) {
    return;
  }

  (void)HAL_UART_Transmit(&huart1, (uint8_t *)s, (uint16_t)len, 100U);
}
