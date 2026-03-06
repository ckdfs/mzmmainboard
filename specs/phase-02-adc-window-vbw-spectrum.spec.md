# SPEC Phase 02: ADC + Window + VBW-like Averaging + dBm Reporting

## Objective
- Sample analog data on `PA0`, apply window + FFT processing, perform VBW-style smoothing, and report power at `1 kHz` and `2 kHz` in dBm.

## Scope
- ADC acquisition pipeline.
- Frame buffer and FFT (`N=1024` default).
- Hann windowing.
- Magnitude/power estimation and dBm conversion.
- VBW simulation via exponential moving average per bin.

## Functional Requirements
- Sampling source: ADC channel on `PA0`.
- FFT length: default `1024`, configurable.
- Window:
- Hann window precomputed table.
- Amplitude correction factor (ACF) applied (default `2.0` for Hann).
- Spectrum:
- use `CMSIS-DSP` complex FFT path (`arm_cfft_f32`) or RFFT equivalent with same documented scaling.
- compute bins corresponding to `1 kHz` and `2 kHz` based on current sample rate.
- VBW smoothing:
- `A_vbw(k) = alpha * A_current(k) + (1 - alpha) * A_vbw_prev(k)`
- `alpha` configurable (`0 < alpha <= 1`), default `0.2`.
- Reporting:
- UART line includes `P_1k_dBm`, `P_2k_dBm`, sample rate, fft_len, alpha.
- Current implementation additionally emits diagnostic fields:
- `adc_mean`
- `adc_min`
- `adc_max`
- `P_1k_inst_dBm`
- `P_2k_inst_dBm`
- `P_1k_vbw_dBm`
- `P_2k_vbw_dBm`
- `peak_inst_dBm`

## Algorithm/Math Notes
- Power dBm reference must be explicit:
- either calibrated `R` load mapping from ADC volts to watts
- or "relative dBm" mode until hardware calibration exists
- Must document which mode is active in telemetry.

## Interfaces
- `adc_capture_start()`
- `dsp_process_frame(float* x, size_t n, spectrum_out_t* out)`
- `dsp_vbw_update(const float* in, float* vbw, size_t bins, float alpha)`
- `telemetry_emit_spectrum_point(...)`

## Test Procedure
1. Inject known sine near `1 kHz` and verify 1 kHz bin dominance.
2. Inject known sine near `2 kHz` and verify 2 kHz bin dominance.
3. Step input amplitude and verify VBW output follows exponential response.

## Acceptance Criteria
- System outputs stable numeric `P_1k_dBm` and `P_2k_dBm` once per reporting interval.
- Bin-to-frequency mapping error within one FFT bin.
- VBW alpha changes smoothing behavior as expected.
- No frame overrun at configured sample rate.

## Acceptance Notes
- Phase 02 is accepted in `relative dBm` mode.
- Current capture path uses `TIM2_TRGO + ADC1 + DMA2_Stream0`.
- Current FFT implementation uses an in-project radix-2 FFT, not `CMSIS-DSP`; this is an implementation deviation but preserves the specified behavior and interfaces for Phase 02.
- Absolute dBm calibration remains deferred to a later phase.

## Exit Checklist
- [x] ADC capture verified
- [x] FFT + window validated
- [x] VBW smoothing validated
- [x] 1 kHz/2 kHz dBm telemetry validated
