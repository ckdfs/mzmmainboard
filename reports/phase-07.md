# Phase 07 Report: PA1 Precision DC Voltage Monitor

## Summary
- Added a dedicated `PA1` DC-monitor path on `ADC1_IN1` without changing the existing `PA0` DMA + TIM-triggered FFT capture flow.
- Implemented repeated `PA1` one-shot conversions with averaging and `VDDA`-calibrated millivolt conversion.
- Updated the default `PA4` DAC self-test source to `1 kHz`, `30 mVpp`, `2.5 V` offset and kept it enabled as the default board stimulus.
- Retuned the `PA0` narrowband meter to better match the oscilloscope FFT comparison workflow by moving the default FFT length to `2048` points and the default narrowband half-width to `0` bins.
- Added additive smoothed absolute-power fields so the MCU can report both instantaneous and VBW-like narrowband `dBm`.
- Extended runtime telemetry additively:
- `telemetry_v1` appends `pa1_raw`, `pa1_mv`
- `telemetry_v1` appends `P_1k_abs_vbw_dBm`, `P_2k_abs_vbw_dBm`
- `demo_v1` appends compact `pa1`, `a1s`, `a2s`

## Code Changes
- `Src/bsp_adc.c` / `Inc/bsp_adc.h`
- added `bsp_adc_read_pa1_raw(...)`
- added `bsp_adc_read_pa1_average_raw(...)`
- kept `PA0` frame capture configuration separate from `PA1` one-shot reads
- `Src/app_config.c` / `Inc/app_config.h`
- added `pa1_average_count`
- added `pa1_sample_time_cycles`
- current defaults:
- `pa1_average_count = 64`
- `pa1_sample_time_cycles = 480`
- `fft_length = 2048`
- `narrowband_bins_each_side = 0`
- `dac_sine_frequency_hz = 1000`
- `dac_sine_amplitude_full_scale = 0.00454545`
- `dac_sine_offset_full_scale = 0.75757575`
- `Src/app_demo.c`
- added cached `PA1` raw/mV state
- added additive telemetry fields
- added `PA1` read error status flag
- `Src/dsp_spectrum.c` / `Inc/dsp_spectrum.h`
- raised `DSP_MAX_FFT_LENGTH` to `2048`
- added smoothed absolute narrowband outputs `p_1k_abs_vbw_dbm` / `p_2k_abs_vbw_dbm`
- kept the existing instantaneous `a1` / `a2` outputs for compatibility

## Build Result
- Local `Debug` build passed with the existing bare-metal newlib/nosys linker warnings unchanged from prior phases.

## Runtime Validation
- Flashed firmware successfully over ST-Link.
- Captured live UART telemetry on macOS via ST-Link VCP at `115200 8N1`.
- Queried the DHO922 FFT peak table over SCPI with:
- `Sa = 2.5 MSa/s`
- `Center = 2 kHz`
- `Span = 4 kHz`
- `RBW = 5 Hz`
- Verified the default `PA4` DAC source directly on DHO922 `CH1` after correcting the probe setup.
- UART log was captured during the bench session, but raw serial logs are treated as transient runtime artifacts and are no longer kept in the repository by default.

## Representative Runtime Evidence
- `telemetry_v1 uptime_ms=31348 sample_rate_hz=8000 fft_len=1024 vbw_hz=2.00 mode=rel_dBm adc_status=ok bin_1k=128 bin_2k=256 adc_mean=436 adc_min=274 adc_max=444 P_1k_inst_dBm=-96.12 P_2k_inst_dBm=-85.32 P_1k_vbw_dBm=-94.34 P_2k_vbw_dBm=-86.18 peak_inst_dBm=-58.85 vrefint_raw=1516 vdda_mv=3283 adc_mean_mv=350 adc_min_mv=220 adc_max_mv=356 pa1_raw=1169 pa1_mv=937`
- `demo_v1 up_ms=31348 fs=8000 n=1024 vbw=2.00 p1=-94.34 p2=-86.18 v1=0 v2=0 a1=-73.86 a2=-67.49 dac=1000 nb=1 R=50 vdda_mv=3283 pa1=937 st=0x00 feat=0x07 mode=demo_v1`
- After the FFT retune:
- `demo_v1 up_ms=31704 fs=8000 n=2048 vbw=2.00 p1=-5.44 p2=-10.03 v1=756 v2=443 a1=10.58 a2=5.94 a1s=10.59 a2s=5.99 dac=1000 nb=0 R=50 vdda_mv=3320 pa1=212 st=0x00 feat=0x07 mode=demo_v1`
- `demo_v1 up_ms=32876 fs=8000 n=2048 vbw=2.00 p1=-8.97 p2=-7.44 v1=502 v2=604 a1=7.02 a2=8.63 a1s=7.06 a2s=8.59 dac=1000 nb=0 R=50 vdda_mv=3322 pa1=207 st=0x00 feat=0x07 mode=demo_v1`
- `telemetry_v1 uptime_ms=35220 sample_rate_hz=8000 fft_len=2048 vbw_hz=2.00 mode=rel_dBm adc_status=ok bin_1k=256 bin_2k=512 adc_mean=1028 adc_min=0 adc_max=4095 P_1k_inst_dBm=-8.00 P_2k_inst_dBm=-8.82 P_1k_vbw_dBm=-7.92 P_2k_vbw_dBm=-8.86 P_1k_abs_vbw_dBm=8.10 P_2k_abs_vbw_dBm=7.17 peak_inst_dBm=-6.06 vrefint_raw=1499 vdda_mv=3320 adc_mean_mv=833 adc_min_mv=0 adc_max_mv=3320 pa1_raw=261 pa1_mv=212`
- DHO922 FFT peak table during the same bench session:
- `1,3.00292kHz,-19.96dBV`
- `2,1.00585kHz,-21.45dBV`
- `3,2.00683kHz,-23.55dBV`
- DHO922 validation of the retained default `PA4` self-test output:
- `FFT source = CH1`
- `1.00707 kHz -> -39.41 dBV`
- target for a `30 mVpp` sine is about `-39.49 dBV`
- measured agreement is within about `0.08 dB`
- Additional observed `PA1` values during this capture:
- `pa1_mv` varied roughly from `935 mV` to `980 mV`
- `st` remained `0x00`

## Current Test Condition
- `PA1` was not driven from a calibrated external DC source during this first on-target validation.
- The observed `PA1` voltage should therefore be treated as a functional telemetry check, not as an accuracy claim.
- The `PA0` path was compared against the oscilloscope while the ADC frame clearly clipped (`adc_min = 0`, `adc_max = 4095`), so the captured absolute `dBm` values should not be treated as a final calibration point.

## FFT Alignment Assessment
- Scope-side FFT settings imply a `5 Hz` RBW over the `0-4 kHz` span.
- The updated MCU default moves from:
- `N = 1024`, `nb = 1`, effective rectangular integration width about `23.44 Hz`
- to `N = 2048`, `nb = 0`, single-bin width `3.90625 Hz` and Hann ENBW about `5.86 Hz`
- This makes the MCU measurement bandwidth much closer to the scope FFT view and materially reduces the algorithmic part of the mismatch.
- Even after the retune, the absolute values remain far above the scope FFT readback because the ADC capture is saturating; clipping now dominates the residual error budget.

## Acceptance Checklist
- [x] `PA1` one-shot/averaged acquisition implemented
- [x] `pa1_raw` telemetry validated
- [x] `pa1_mv` telemetry validated
- [x] `PA0` FFT path regression check completed
- [ ] External DMM comparison recorded
- [x] Averaging/stability tradeoff configuration added

## Deviations / Follow-Up
- Reason:
- no known calibrated DC source was applied to `PA1`, and the `PA0` comparison run saturated the ADC input path
- Impact:
- functional integration is validated, but absolute accuracy is not yet claimed for either `PA1` DC or `PA0` narrowband `dBm`
- Mitigation:
- next bench step should drive `PA1` with known DC levels (for example `0.5 V`, `1.0 V`, `2.0 V`) and compare `pa1_mv` against a DMM
- next `PA0` comparison should reduce input amplitude or add attenuation until `adc_min > 0` and `adc_max < 4095`, then use the new `a1s` / `a2s` fields to fit `absolute_amplitude_calibration`
