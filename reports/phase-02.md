# Phase 02 Execution Report

## Status
- Complete

## Implemented
- Added versioned Phase 02 runtime config in `Src/app_config.c` / `Inc/app_config.h`.
- Added board support wrappers:
- `Src/bsp_led.c`
- `Src/bsp_uart.c`
- `Src/bsp_adc.c`
- Added DSP pipeline module:
- `Src/dsp_spectrum.c`
- Features:
- `1024`-point default frame size
- Hann window precompute
- radix-2 FFT
- linear-power VBW smoothing with configurable `alpha`
- `1 kHz` / `2 kHz` bin mapping
- relative dBm reporting
- Added ADC frame diagnostics:
- `adc_mean`
- `adc_min`
- `adc_max`
- `P_1k_inst_dBm`
- `P_2k_inst_dBm`
- `P_1k_vbw_dBm`
- `P_2k_vbw_dBm`
- `peak_inst_dBm`
- Added application orchestration in `Src/app_phase2.c`.
- Main loop now preserves Phase 01 heartbeat and emits Phase 02 telemetry once per report interval.
- Reworked acquisition from software-polled ADC to `TIM2_TRGO + ADC1 + DMA2_Stream0`.
- Increased ADC sampling time to `144 cycles` to improve input settling margin.

## Telemetry Format
- `telemetry_v1 uptime_ms=<...> sample_rate_hz=<...> fft_len=<...> alpha=<...> mode=rel_dBm adc_status=<ok|err> bin_1k=<...> bin_2k=<...> adc_mean=<...> adc_min=<...> adc_max=<...> P_1k_inst_dBm=<...> P_2k_inst_dBm=<...> P_1k_vbw_dBm=<...> P_2k_vbw_dBm=<...> peak_inst_dBm=<...>`

## Verification Performed
- Full `cmake --build build -- -j8` succeeds outside the sandbox.
- Flash + verify + reset succeeds with OpenOCD over ST-Link.
- Runtime validation on target shows:
- `adc_status=ok`
- `1 kHz` excitation detected on `bin_1k=128`
- `2 kHz` bin remains substantially lower than `1 kHz` under driven input
- `adc_mean` tracks measured DC bias after accounting for source/load mismatch
- Representative measured telemetry under driven `1 kHz` input:
- `sample_rate_hz=8000`
- `fft_len=1024`
- `bin_1k=128`
- `bin_2k=256`
- `adc_mean≈1243` counts (`~1.00 V` at `3.3 V / 4095`)
- `P_1k_inst_dBm≈35.2`
- `P_2k_inst_dBm≈7.5..7.9`
- `P_1k - P_2k ≈ 27 dB`
- Fixed build system gap in `CMakeLists.txt`:
- linked math library `m`
- switched CMSIS include path to the repo-local `third_party/CMSIS` copy

## Verification Gaps
- dBm remains relative, not yet calibrated to a physical power reference.
- UART telemetry line length can still stress some serial monitor tools, though reduced formatting helps.
- Hardware validation still pending:
- formal VBW response characterization under stepped amplitude
- repeated measurement set with known calibrated voltage levels
- No calibrated `2 kHz` injected-tone validation was recorded in this phase report.

## Risks / Deviations
- Signal generator output is load-sensitive; with impedance mismatch the configured Vpp/Vdc can double at the ADC input.
- Impact:
- reported ADC operating point can differ significantly from the source panel setting
- Mitigation:
- validate actual PA0 voltage with DMM/scope and use `adc_mean/min/max` to cross-check runtime conditions
- FFT implementation deviation:
- used project-local radix-2 FFT instead of `CMSIS-DSP`
- Reason:
- local CMSIS-DSP integration was not required to achieve Phase 02 acceptance behavior
- Impact:
- behavior meets current acceptance needs, but performance and library alignment should be revisited if higher throughput or shared DSP code is needed
- Mitigation:
- keep `dsp_process_frame()` interface stable so `CMSIS-DSP` can replace the implementation later without breaking telemetry or app logic

## Next Actions
- Decide whether to keep `telemetry_v1` as-is or introduce a shorter `telemetry_v2` line for host tooling.
- Add calibrated voltage or dBFS reporting before absolute dBm calibration.
- If Phase 02 acceptance is considered sufficient, begin Phase 03 DAC sine output work.
