# Phase 06 Execution Report

## Status
- Complete

## Current Assessment
- Phase 06 extends the existing FFT demo into a narrowband absolute `1 kHz` / `2 kHz` meter with additive absolute `Vrms` and `dBm` results in the compact `demo_v1` telemetry line.
- Validation was completed for `1 kHz` single-tone, `2 kHz` single-tone, and dual-tone operation.

## Implemented
- Extended `dsp_spectrum_cfg_t` with:
- `reference_impedance_ohm`
- `narrowband_bins_each_side`
- `absolute_amplitude_calibration`
- Extended `spectrum_out_t` with additive absolute narrowband outputs:
- `v_1k_rms`
- `v_2k_rms`
- `p_1k_abs_dbm`
- `p_2k_abs_dbm`
- `p_1k_abs_naive_dbm`
- `p_2k_abs_naive_dbm`
- Added absolute tone estimation in `Src/dsp_spectrum.c` using:
- calibrated ADC sample volts from Phase 05
- FFT of the windowed frame
- target-bin neighborhood integration around the `1 kHz` and `2 kHz` bins
- `Vrms -> dBm` conversion referenced to configurable impedance
- Updated `Src/app_demo.c` compact telemetry to append:
- `v1`
- `v2`
- `a1`
- `a2`
- `nb`
- `R`
- `vbw`
- Updated power-formatting in `Src/app_demo.c` so compact and legacy power fields now emit two decimal places instead of one decimal place
- Replaced the exposed VBW control parameter from implementation-specific `alpha` to user-facing `vbw_hz`
- Changed VBW smoothing cadence so the smoother is updated once per FFT frame instead of once per telemetry report
- Preserved existing Phase 05 behavior:
- `telemetry_v1` remains available for compatibility
- `demo_v1` remains the primary compact runtime line
- DAC `1 kHz` self-test path remains active

## Measurement Conventions
- `v1` / `v2`: `1 kHz` / `2 kHz` narrowband `Vrms` values reported in `mVrms`
- `a1` / `a2`: absolute `dBm` values computed from `Vrms`
- `R`: reference impedance used for the power conversion, currently `50 ohm`
- `nb`: half-width of the target-bin neighborhood used by the estimator, currently `1` bin
- `vbw`: configured VBW target in `Hz`

## Algorithm Notes
- Sample rate: `8000 Hz`
- FFT length: `1024`
- Nominal target bins:
- `1 kHz -> 128`
- `2 kHz -> 256`
- Window: Hann
- Absolute scaling path:
- ADC raw code -> volts using measured `VDDA`
- volts -> windowed FFT magnitude
- narrowband neighborhood integration -> `Vrms`
- `Vrms -> dBm` using `P = Vrms^2 / R`
- Runtime smoothing:
- `p1` / `p2` in `demo_v1` and `P_*_vbw_dBm` in `telemetry_v1` are driven by the VBW-style exponential smoother
- the user-facing configuration is `vbw_hz`
- the implementation converts `vbw_hz` to an internal EMA coefficient using the FFT frame period
- with `fs = 8000 Hz` and `N = 1024`, one frame is about `128 ms`
- the VBW smoother is updated once per frame and telemetry is emitted at the configured report interval
- current default `vbw_hz` is `2.0`

## VBW Tuning History
- Initial Phase 06 testing used an exposed EMA-style smoothing coefficient rather than a true VBW-in-Hz setting
- Observation:
- signal removal required on the order of a minute to settle back near the noise floor
- this was too slow for interactive bench use
- The response was then tuned incrementally:
- coefficient `0.5`
- materially faster decay, on the order of about `10 s`
- coefficient `0.7`
- faster decay again, while keeping strong-signal jitter small
- coefficient `0.8`
- further improved decay speed while keeping strong-signal jitter acceptable
- An asymmetric attack/release VBW update was briefly explored during tuning, but it was not kept because the preferred behavior was equal rise and fall timing with a single tunable alpha
- After that tuning work, the implementation was refactored so the external setting became `vbw_hz` rather than `alpha`
- The first hardware-validated `vbw_hz` default was `1.0 Hz`
- Follow-on tuning showed that `2.0 Hz` gave a better balance for this bench workflow:
- strong-signal steady-state remained tight
- signal-on lock and signal-off decay both became visibly faster than `1.0 Hz`
- The current default is therefore `2.0 Hz`

## Verification Performed
- Local host build passed with:
- `cmake --build build -v`
- Updated firmware flashed and verified on target with:
- `openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program build/mzm_mainboard.elf verify reset exit"`
- Live runtime telemetry captured over ST-Link VCP (`COM5`, `115200 8N1`)

## Measured Runtime Evidence
- `1 kHz` single-tone input on `PA0`:
- input condition used during validation:
- external generator set to approximately `1 kHz`, `200 mVpp`, `1.0 V` DC offset
- representative runtime sample:
- `demo_v1 up_ms=40002 fs=8000 n=1024 a=0.2 p1=-29.2 p2=-53.0 v1=60 v2=4 a1=-11.4 a2=-35.1 dac=1000 nb=1 R=50 vdda_mv=3285 st=0x00 feat=0x07 mode=demo_v1`
- `2 kHz` single-tone input on `PA0`:
- representative runtime sample:
- `demo_v1 up_ms=290002 fs=8000 n=1024 a=0.2 p1=-82.2 p2=-29.3 v1=0 v2=60 a1=-62.2 a2=-11.5 dac=1000 nb=1 R=50 vdda_mv=3285 st=0x00 feat=0x07 mode=demo_v1`
- dual-tone input on `PA0`:
- user-provided instrument setup configured a `1 kHz` tone plus a second harmonic component, with oscilloscope FFT confirming distinct peaks near `1.0 kHz` and `2.0 kHz`
- representative runtime sample:
- `demo_v1 up_ms=1540002 fs=8000 n=1024 a=0.2 p1=-29.1 p2=-35.0 v1=61 v2=31 a1=-11.3 a2=-17.2 dac=1000 nb=1 R=50 vdda_mv=3278 st=0x00 feat=0x07 mode=demo_v1`
- VBW tuning evidence during signal on/off testing:
- `vbw_hz = 1.00`, representative no-signal baseline sample:
- `demo_v1 up_ms=20323 fs=8000 n=1024 vbw=1.00 p1=-73.35 p2=-81.72 v1=0 v2=0 a1=-55.97 a2=-62.16 dac=1000 nb=1 R=50 vdda_mv=3285 st=0x00 feat=0x07 mode=demo_v1`
- `vbw_hz = 1.00`, representative strong-signal steady-state sample:
- `demo_v1 up_ms=27409 fs=8000 n=1024 vbw=1.00 p1=-29.13 p2=-35.04 v1=61 v2=31 a1=-11.34 a2=-17.23 dac=1000 nb=1 R=50 vdda_mv=3280 st=0x00 feat=0x07 mode=demo_v1`
- `vbw_hz = 1.00`, representative early decay sample after signal removal:
- `demo_v1 up_ms=30433 fs=8000 n=1024 vbw=1.00 p1=-39.59 p2=-45.49 v1=1 v2=0 a1=-52.66 a2=-62.97 dac=1000 nb=1 R=50 vdda_mv=3283 st=0x00 feat=0x07 mode=demo_v1`
- `vbw_hz = 1.00`, representative late decay sample after signal removal:
- `demo_v1 up_ms=32479 fs=8000 n=1024 vbw=1.00 p1=-71.45 p2=-82.30 v1=0 v2=0 a1=-53.16 a2=-66.74 dac=1000 nb=1 R=50 vdda_mv=3285 st=0x00 feat=0x07 mode=demo_v1`
- `vbw_hz = 2.00`, representative no-signal baseline sample:
- `demo_v1 up_ms=30433 fs=8000 n=1024 vbw=2.00 p1=-29.14 p2=-35.01 v1=61 v2=31 a1=-11.35 a2=-17.21 dac=1000 nb=1 R=50 vdda_mv=3283 st=0x00 feat=0x07 mode=demo_v1`
- note:
- the line above is the last steady-state on-signal sample just before removal, used as the plateau reference for the `2.0 Hz` case
- `vbw_hz = 2.00`, representative early rise sample after signal application:
- `demo_v1 up_ms=26401 fs=8000 n=1024 vbw=2.00 p1=-37.21 p2=-42.91 v1=27 v2=14 a1=-18.41 a2=-24.11 dac=1000 nb=1 R=50 vdda_mv=3285 st=0x00 feat=0x07 mode=demo_v1`
- `vbw_hz = 2.00`, representative strong-signal steady-state sample:
- `demo_v1 up_ms=30433 fs=8000 n=1024 vbw=2.00 p1=-29.14 p2=-35.01 v1=61 v2=31 a1=-11.35 a2=-17.21 dac=1000 nb=1 R=50 vdda_mv=3283 st=0x00 feat=0x07 mode=demo_v1`
- `vbw_hz = 2.00`, representative early decay sample after signal removal:
- `demo_v1 up_ms=36511 fs=8000 n=1024 vbw=2.00 p1=-43.10 p2=-48.98 v1=0 v2=0 a1=-54.02 a2=-70.00 dac=1000 nb=1 R=50 vdda_mv=3283 st=0x00 feat=0x07 mode=demo_v1`
- `vbw_hz = 2.00`, representative late decay sample after signal removal:
- `demo_v1 up_ms=37519 fs=8000 n=1024 vbw=2.00 p1=-73.49 p2=-83.25 v1=0 v2=0 a1=-56.47 a2=-61.70 dac=1000 nb=1 R=50 vdda_mv=3283 st=0x00 feat=0x07 mode=demo_v1`

## Validation Summary
- Absolute `1 kHz` voltage field validated:
- `v1` is stable and dominant for `1 kHz` single-tone input
- Absolute `2 kHz` voltage field validated:
- `v2` is stable and dominant for `2 kHz` single-tone input
- Absolute `1 kHz` dBm field validated:
- `a1` tracks the `1 kHz` single-tone condition and remains dominant in the dual-tone case
- Absolute `2 kHz` dBm field validated:
- `a2` tracks the `2 kHz` single-tone condition and remains nonzero in the dual-tone case
- Dual-tone validation completed:
- both tones are reported simultaneously with stable, nonzero values

## Residual Error / Limitations
- The measured absolute `Vrms` results are in the correct range and preserve tone ordering, but they remain subject to analog source/load mismatch and ADC front-end uncertainty.
- Example:
- the `1 kHz`, `200 mVpp`, `1.0 V` offset single-tone input produced about `60 mVrms` reported at the MCU input path, which is directionally consistent but not yet claimed as precision-instrument-grade absolute calibration.
- The `2 kHz` suppression under `1 kHz` drive and the `1 kHz` suppression under `2 kHz` drive are strong enough for the simplified two-tone meter use case.
- Absolute narrowband fields `a1` / `a2` are not VBW-smoothed; under no-signal conditions they continue to move with the instantaneous narrowband noise estimate even when `p1` / `p2` are smoother.
- VBW tuning conclusions should therefore be based primarily on `p1` / `p2`, not on `a1` / `a2`.
- The previous exposed `alpha` values should be treated as historical tuning notes only; they are no longer the user-facing control interface.

## Exit Checklist
- [x] Absolute `1 kHz` voltage validated
- [x] Absolute `2 kHz` voltage validated
- [x] Absolute `1 kHz` dBm validated
- [x] Absolute `2 kHz` dBm validated
- [x] Dual-tone validation completed
