#ifndef CALIB_VDDA_H
#define CALIB_VDDA_H

#include <stdint.h>

uint32_t calib_compute_vdda_mv(uint16_t vrefint_raw);
float calib_adc_code_to_volts(uint16_t adc_code, uint32_t vdda_mv);
uint32_t calib_adc_code_to_millivolts(uint16_t adc_code, uint32_t vdda_mv);

#endif /* CALIB_VDDA_H */