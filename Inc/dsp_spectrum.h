#ifndef DSP_SPECTRUM_H
#define DSP_SPECTRUM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DSP_MAX_FFT_LENGTH 2048U
#define DSP_MAX_BINS (DSP_MAX_FFT_LENGTH / 2U)

typedef struct {
  uint32_t sample_rate_hz;
  size_t fft_length;
  float vbw_hz;
  float amplitude_correction;
  float reference_impedance_ohm;
  uint32_t narrowband_bins_each_side;
  float absolute_amplitude_calibration;
} dsp_spectrum_cfg_t;

typedef struct {
  uint16_t bin_1k;
  uint16_t bin_2k;
  float p_1k_inst_dbm;
  float p_2k_inst_dbm;
  float p_1k_vbw_dbm;
  float p_2k_vbw_dbm;
  float peak_inst_dbm;
  float v_1k_rms;
  float v_2k_rms;
  float p_1k_abs_dbm;
  float p_2k_abs_dbm;
  float p_1k_abs_vbw_dbm;
  float p_2k_abs_vbw_dbm;
  float p_1k_abs_naive_dbm;
  float p_2k_abs_naive_dbm;
} spectrum_out_t;

bool dsp_spectrum_init(const dsp_spectrum_cfg_t *cfg);
bool dsp_process_frame(float *x, size_t n, spectrum_out_t *out);
void dsp_vbw_update(const float *in, float *vbw, size_t bins, float alpha);

#endif /* DSP_SPECTRUM_H */
