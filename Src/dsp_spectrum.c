#include "dsp_spectrum.h"

#include <math.h>
#include <string.h>

#define DSP_PI_F 3.14159265358979323846f
#define DSP_DBM_FLOOR -120.0f

static dsp_spectrum_cfg_t s_cfg;
static float s_window[DSP_MAX_FFT_LENGTH];
static float s_fft_buffer[2U * DSP_MAX_FFT_LENGTH];
static float s_power_bins[DSP_MAX_BINS];
static float s_vbw_bins[DSP_MAX_BINS];
static float s_abs_vbw_power_mw[2U];
static size_t s_bin_count;
static uint16_t s_bin_1k;
static uint16_t s_bin_2k;
static float s_window_sum;
static float s_vbw_alpha;
static bool s_initialized = false;

static bool DSP_IsPowerOfTwo(size_t value)
{
  return (value >= 2U) && ((value & (value - 1U)) == 0U);
}

static uint32_t DSP_ReverseBits(uint32_t value, uint32_t bit_count)
{
  uint32_t reversed = 0U;
  uint32_t bit;

  for (bit = 0U; bit < bit_count; ++bit) {
    reversed = (reversed << 1U) | (value & 1U);
    value >>= 1U;
  }

  return reversed;
}

static void DSP_ComputeHannWindow(size_t length)
{
  size_t i;
  const float denom = (float)(length - 1U);

  s_window_sum = 0.0f;

  for (i = 0U; i < length; ++i) {
    s_window[i] = 0.5f - 0.5f * cosf((2.0f * DSP_PI_F * (float)i) / denom);
    s_window_sum += s_window[i];
  }
}

static void DSP_FftInPlace(float *buffer, size_t length)
{
  uint32_t bit_count = 0U;
  size_t stage_length;
  size_t i;

  while ((1UL << bit_count) < length) {
    ++bit_count;
  }

  for (i = 0U; i < length; ++i) {
    const uint32_t reversed = DSP_ReverseBits((uint32_t)i, bit_count);
    if (reversed > i) {
      const float tmp_re = buffer[2U * i];
      const float tmp_im = buffer[(2U * i) + 1U];
      buffer[2U * i] = buffer[2U * reversed];
      buffer[(2U * i) + 1U] = buffer[(2U * reversed) + 1U];
      buffer[2U * reversed] = tmp_re;
      buffer[(2U * reversed) + 1U] = tmp_im;
    }
  }

  for (stage_length = 2U; stage_length <= length; stage_length <<= 1U) {
    const float angle = (-2.0f * DSP_PI_F) / (float)stage_length;
    const float wlen_re = cosf(angle);
    const float wlen_im = sinf(angle);
    size_t start;

    for (start = 0U; start < length; start += stage_length) {
      float w_re = 1.0f;
      float w_im = 0.0f;
      size_t j;

      for (j = 0U; j < (stage_length / 2U); ++j) {
        const size_t even = start + j;
        const size_t odd = even + (stage_length / 2U);
        const float odd_re = buffer[2U * odd];
        const float odd_im = buffer[(2U * odd) + 1U];
        const float t_re = (w_re * odd_re) - (w_im * odd_im);
        const float t_im = (w_re * odd_im) + (w_im * odd_re);
        const float u_re = buffer[2U * even];
        const float u_im = buffer[(2U * even) + 1U];
        const float next_w_re = (w_re * wlen_re) - (w_im * wlen_im);
        const float next_w_im = (w_re * wlen_im) + (w_im * wlen_re);

        buffer[2U * even] = u_re + t_re;
        buffer[(2U * even) + 1U] = u_im + t_im;
        buffer[2U * odd] = u_re - t_re;
        buffer[(2U * odd) + 1U] = u_im - t_im;

        w_re = next_w_re;
        w_im = next_w_im;
      }
    }
  }
}

static float DSP_PowerToRelativeDbm(float power)
{
  if (power <= 1.0e-12f) {
    return DSP_DBM_FLOOR;
  }

  return 10.0f * log10f(power);
}

static float DSP_ComputeVbwAlpha(float vbw_hz)
{
  const float frame_period_s = (float)s_cfg.fft_length / (float)s_cfg.sample_rate_hz;
  const float alpha = 1.0f - expf(-2.0f * DSP_PI_F * vbw_hz * frame_period_s);

  if (alpha <= 0.0f) {
    return 0.0f;
  }

  if (alpha >= 1.0f) {
    return 1.0f;
  }

  return alpha;
}

static float DSP_VrmsToDbm(float vrms, float reference_impedance_ohm)
{
  float power_watts;

  if ((vrms <= 0.0f) || (reference_impedance_ohm <= 0.0f)) {
    return DSP_DBM_FLOOR;
  }

  power_watts = (vrms * vrms) / reference_impedance_ohm;
  if (power_watts <= 1.0e-15f) {
    return DSP_DBM_FLOOR;
  }

  return 10.0f * log10f(power_watts / 1.0e-3f);
}

static float DSP_VrmsToMilliwatts(float vrms, float reference_impedance_ohm)
{
  if ((vrms <= 0.0f) || (reference_impedance_ohm <= 0.0f)) {
    return 0.0f;
  }

  return ((vrms * vrms) / reference_impedance_ohm) * 1000.0f;
}

static float DSP_MilliwattsToDbm(float power_mw)
{
  if (power_mw <= 1.0e-12f) {
    return DSP_DBM_FLOOR;
  }

  return 10.0f * log10f(power_mw);
}

static uint16_t DSP_ClampBin(int32_t bin)
{
  if (bin < 0) {
    return 0U;
  }

  if ((size_t)bin >= s_bin_count) {
    return (uint16_t)(s_bin_count - 1U);
  }

  return (uint16_t)bin;
}

static float DSP_ComputeToneVrms(uint16_t center_bin, uint32_t bins_each_side)
{
  int32_t bin;
  float complex_power_sum = 0.0f;

  if ((s_window_sum <= 0.0f) || (s_cfg.absolute_amplitude_calibration <= 0.0f)) {
    return 0.0f;
  }

  for (bin = (int32_t)center_bin - (int32_t)bins_each_side;
       bin <= (int32_t)center_bin + (int32_t)bins_each_side;
       ++bin) {
    const uint16_t clamped_bin = DSP_ClampBin(bin);
    const float re = s_fft_buffer[2U * clamped_bin];
    const float im = s_fft_buffer[(2U * clamped_bin) + 1U];

    complex_power_sum += (re * re) + (im * im);
  }

  return (sqrtf(2.0f * complex_power_sum) / s_window_sum) * s_cfg.absolute_amplitude_calibration;
}

bool dsp_spectrum_init(const dsp_spectrum_cfg_t *cfg)
{
  if ((cfg == NULL) || (!DSP_IsPowerOfTwo(cfg->fft_length)) ||
      (cfg->fft_length > DSP_MAX_FFT_LENGTH) || (cfg->sample_rate_hz == 0U) ||
      (cfg->vbw_hz <= 0.0f) ||
      (cfg->reference_impedance_ohm <= 0.0f) ||
      (cfg->absolute_amplitude_calibration <= 0.0f)) {
    return false;
  }

  s_cfg = *cfg;
  s_vbw_alpha = DSP_ComputeVbwAlpha(cfg->vbw_hz);
  s_bin_count = cfg->fft_length / 2U;
  s_bin_1k = (uint16_t)(((1000U * cfg->fft_length) + (cfg->sample_rate_hz / 2U)) / cfg->sample_rate_hz);
  s_bin_2k = (uint16_t)(((2000U * cfg->fft_length) + (cfg->sample_rate_hz / 2U)) / cfg->sample_rate_hz);
  if (s_bin_1k >= s_bin_count) {
    s_bin_1k = (uint16_t)(s_bin_count - 1U);
  }
  if (s_bin_2k >= s_bin_count) {
    s_bin_2k = (uint16_t)(s_bin_count - 1U);
  }

  DSP_ComputeHannWindow(cfg->fft_length);
  memset(s_vbw_bins, 0, sizeof(s_vbw_bins));
  memset(s_abs_vbw_power_mw, 0, sizeof(s_abs_vbw_power_mw));
  s_initialized = true;
  return true;
}

void dsp_vbw_update(const float *in, float *vbw, size_t bins, float alpha)
{
  size_t i;

  for (i = 0U; i < bins; ++i) {
    vbw[i] = (alpha * in[i]) + ((1.0f - alpha) * vbw[i]);
  }
}

bool dsp_process_frame(float *x, size_t n, spectrum_out_t *out)
{
  size_t i;
  float mean = 0.0f;
  float peak_power = 0.0f;
  float p_1k_abs_mw;
  float p_2k_abs_mw;

  if ((!s_initialized) || (x == NULL) || (out == NULL) || (n != s_cfg.fft_length)) {
    return false;
  }

  for (i = 0U; i < n; ++i) {
    mean += x[i];
  }
  mean /= (float)n;

  for (i = 0U; i < n; ++i) {
    s_fft_buffer[2U * i] = (x[i] - mean) * s_window[i];
    s_fft_buffer[(2U * i) + 1U] = 0.0f;
  }

  DSP_FftInPlace(s_fft_buffer, n);

  for (i = 0U; i < s_bin_count; ++i) {
    const float re = s_fft_buffer[2U * i];
    const float im = s_fft_buffer[(2U * i) + 1U];
    const float magnitude = sqrtf((re * re) + (im * im));
    const float corrected = (magnitude * s_cfg.amplitude_correction) / (float)n;
    const float power = corrected * corrected;

    s_power_bins[i] = power;
    if (power > peak_power) {
      peak_power = power;
    }
  }

  dsp_vbw_update(s_power_bins, s_vbw_bins, s_bin_count, s_vbw_alpha);

  out->bin_1k = s_bin_1k;
  out->bin_2k = s_bin_2k;
  out->p_1k_inst_dbm = DSP_PowerToRelativeDbm(s_power_bins[s_bin_1k]);
  out->p_2k_inst_dbm = DSP_PowerToRelativeDbm(s_power_bins[s_bin_2k]);
  out->p_1k_vbw_dbm = DSP_PowerToRelativeDbm(s_vbw_bins[s_bin_1k]);
  out->p_2k_vbw_dbm = DSP_PowerToRelativeDbm(s_vbw_bins[s_bin_2k]);
  out->peak_inst_dbm = DSP_PowerToRelativeDbm(peak_power);
  out->v_1k_rms = DSP_ComputeToneVrms(s_bin_1k, s_cfg.narrowband_bins_each_side);
  out->v_2k_rms = DSP_ComputeToneVrms(s_bin_2k, s_cfg.narrowband_bins_each_side);
  out->p_1k_abs_dbm = DSP_VrmsToDbm(out->v_1k_rms, s_cfg.reference_impedance_ohm);
  out->p_2k_abs_dbm = DSP_VrmsToDbm(out->v_2k_rms, s_cfg.reference_impedance_ohm);
  p_1k_abs_mw = DSP_VrmsToMilliwatts(out->v_1k_rms, s_cfg.reference_impedance_ohm);
  p_2k_abs_mw = DSP_VrmsToMilliwatts(out->v_2k_rms, s_cfg.reference_impedance_ohm);
  s_abs_vbw_power_mw[0] = (s_vbw_alpha * p_1k_abs_mw) + ((1.0f - s_vbw_alpha) * s_abs_vbw_power_mw[0]);
  s_abs_vbw_power_mw[1] = (s_vbw_alpha * p_2k_abs_mw) + ((1.0f - s_vbw_alpha) * s_abs_vbw_power_mw[1]);
  out->p_1k_abs_vbw_dbm = DSP_MilliwattsToDbm(s_abs_vbw_power_mw[0]);
  out->p_2k_abs_vbw_dbm = DSP_MilliwattsToDbm(s_abs_vbw_power_mw[1]);
  out->p_1k_abs_naive_dbm = DSP_VrmsToDbm(DSP_ComputeToneVrms(s_bin_1k, 0U), s_cfg.reference_impedance_ohm);
  out->p_2k_abs_naive_dbm = DSP_VrmsToDbm(DSP_ComputeToneVrms(s_bin_2k, 0U), s_cfg.reference_impedance_ohm);

  return true;
}
