# Phase 05 Execution Report

## Status
- Complete

## Current Assessment
- Phase 05 firmware implementation is in place, passes local host build, and is now closed with external instrument validation.
- No additional software correction factor was required beyond the STM32F446 factory `VREFINT` calibration path because measured error was within approximately `1 mV` of the external DMM reading under steady board power.

## Implemented
- Added `bsp_adc_read_vrefint_raw()` in `Src/bsp_adc.c` / `Inc/bsp_adc.h`.
- Added `calib_vdda.c` / `Inc/calib_vdda.h` for:
- `VDDA` estimation from STM32F446 factory `VREFINT` calibration constants
- ADC raw-code to volts conversion helpers
- Updated `Src/app_demo.c` so each report period now:
- reads `VREFINT` through a dedicated one-shot ADC path
- updates cached `vdda_mv`
- preserves legacy raw ADC statistics fields
- adds absolute-voltage diagnostics fields
- scales captured ADC samples to volts before DSP processing
- Preserved existing Phase 04 demo structure:
- `telemetry_v1` legacy fields remain intact and ordered as before
- `demo_v1` still reports DAC frequency, status flags, feature flags, and mode
- DAC `1 kHz` self-test path remains enabled through the existing Phase 04 flow

## Voltage Convention
- `adc_mean` / `adc_min` / `adc_max`: legacy raw 12-bit ADC code fields
- `vdda_mv`: measured analog supply/reference voltage derived from `VREFINT`
- `adc_mean_mv` / `adc_min_mv` / `adc_max_mv`: frame statistics converted to millivolts using measured `VDDA`
- DSP input frame: instantaneous sample volts derived from ADC code and measured `VDDA`

## Verification Performed
- Local host configure completed with:
- `cmake --preset arm-gcc-debug`
- Local host build passed with:
- `cmake --build --preset arm-gcc-debug -v`
- No new compiler warnings were emitted from user-code compilation during the Phase 05 build.
- On-target flash and verify passed with:
- `openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program build/mzm_mainboard.elf verify reset exit"`
- Live UART capture on the local host via ST-Link VCP (`COM5`, `115200 8N1`) showed stable periodic telemetry during external-signal validation.

## Measured Runtime Evidence
- Representative `telemetry_v1` sample:
- `telemetry_v1 uptime_ms=52002 sample_rate_hz=8000 fft_len=1024 alpha=0.2 mode=rel_dBm adc_status=ok bin_1k=128 bin_2k=256 adc_mean=2050 adc_min=1231 adc_max=2883 P_1k_inst_dBm=-9.7 P_2k_inst_dBm=-58.2 P_1k_vbw_dBm=-9.7 P_2k_vbw_dBm=-57.1 peak_inst_dBm=-9.7 vrefint_raw=1517 vdda_mv=3280 adc_mean_mv=1642 adc_min_mv=986 adc_max_mv=2309`
- Representative `demo_v1` sample:
- `demo_v1 up_ms=52002 fs=8000 n=1024 a=0.2 p1=-9.7 p2=-57.1 dac=1000 vdda_mv=3280 st=0x00 feat=0x07 mode=demo_v1`
- Observed `vdda_mv` range during capture: `3270 mV` to `3283 mV`
- Observed `vrefint_raw` range during capture: `1516` to `1522`
- `st` remained `0x00` during captured loopback operation
- `feat` remained `0x07` with heartbeat, ADC/DSP, and DAC all enabled
- `dac=1000` confirmed DAC self-test path active during Phase 05 validation
- `p1` remained dominant under `PA4 -> PA0` loopback, confirming the demo signal path still works after `VREFINT` support was added
- External-input validation was then repeated with `PA4 -> PA0` disconnected, `PA0` driven from an external generator at `1 kHz`, `200 mVpp`, `1.0 V` DC offset, and `PA4` monitored separately on an oscilloscope.
- Representative `telemetry_v1` sample under external-input drive:
- `telemetry_v1 uptime_ms=1188002 sample_rate_hz=8000 fft_len=1024 alpha=0.2 mode=rel_dBm adc_status=ok bin_1k=128 bin_2k=256 adc_mean=1213 adc_min=1116 adc_max=1307 P_1k_inst_dBm=-29.2 P_2k_inst_dBm=-53.1 P_1k_vbw_dBm=-29.2 P_2k_vbw_dBm=-53.0 peak_inst_dBm=-29.2 vrefint_raw=1515 vdda_mv=3285 adc_mean_mv=973 adc_min_mv=895 adc_max_mv=1048`
- Representative `demo_v1` sample under external-input drive:
- `demo_v1 up_ms=1188002 fs=8000 n=1024 a=0.2 p1=-29.2 p2=-53.0 dac=1000 vdda_mv=3285 st=0x00 feat=0x07 mode=demo_v1`
- Observed `vdda_mv` range during external-input capture: `3246 mV` to `3285 mV`, with repeated steady readings clustered at `3278 mV`
- Under the external `1 kHz` input, `p1` remained dominant over `p2` by about `24 dB`, `st` remained `0x00`, and Phase 04 demo behavior remained intact

## External Instrument Cross-Check
- User DMM measurement of `VDDA`: `3.277 V`
- Firmware telemetry steady reading: `3278 mV`
- Absolute difference: `1 mV`
- Relative error: about `0.03%`
- Decision:
- no extra board-specific software correction was applied
- Phase 05 acceptance is satisfied by the existing factory-constant-based `VREFINT` conversion path

## Deviations / Notes
- Local machine build now uses the repository default `STM32CUBE_F4_PATH` against the installed `STM32Cube_FW_F4_V1.26.0`.
- ST-Link reported target voltage around `3.18 V` during flashing, while firmware-derived `vdda_mv` measured around `3.27-3.28 V`.
- External DMM validation at `3.277 V` aligns with firmware telemetry and indicates the ST-Link target-voltage readout is not a trustworthy acceptance reference for this phase.
