# SPEC Phase 05: VDDA-Calibrated Absolute Voltage Foundation

## Objective
- Establish a calibrated ADC voltage measurement foundation using `VREFINT` so later narrowband measurements can report absolute electrical units instead of only relative values.

## Scope
- Internal `VREFINT` measurement and `VDDA` estimation.
- ADC code-to-voltage conversion based on measured `VDDA`.
- Telemetry extension for absolute measurement foundation fields.
- Preserve existing Phase 04 demo behavior and DAC `1 kHz` output capability.

## Functional Requirements
- Internal reference handling:
- measure `VREFINT` on `ADC1` using a dedicated conversion path that does not corrupt the frame-based `PA0` capture buffer.
- compute `VDDA` in mV using STM32 factory calibration constants.
- expose the current measured supply/reference voltage as `vdda_mv`.
- Absolute sample scaling:
- convert raw ADC samples to volts using measured `VDDA` rather than a fixed `3.3 V` assumption.
- define and document the voltage convention used by telemetry and DSP helpers:
- raw sample code
- instantaneous volts
- frame statistics in volts where applicable
- Demo compatibility:
- preserve existing `telemetry_v1` and `demo_v1` fields.
- new absolute-voltage fields must be additive.
- DAC behavior:
- keep the existing `PA4` DAC `1 kHz` sine path available for self-test and loopback validation.

## Architecture Requirements
- Add a calibration-oriented interface under existing module boundaries, for example:
- `calib_vdda_*` or equivalent additive API
- ADC helper API for one-shot `VREFINT` acquisition
- Extend config/telemetry schemas without breaking existing field ordering guarantees for legacy lines.
- Keep `PA0` frame acquisition and `VREFINT` acquisition logically separated.

## Interfaces
- `bsp_adc_read_vrefint_raw(...)` or equivalent
- `calib_compute_vdda_mv(...)` or equivalent
- additive telemetry fields for `vdda_mv` and any absolute-voltage diagnostics

## Test Procedure
1. Run firmware with normal board power and confirm `vdda_mv` is reported and stable.
2. Compare `vdda_mv` against an external measurement method if available.
3. Verify loopback mode (`PA4 -> PA0`) still reports stable FFT telemetry and `st=0x00`.
4. Verify DAC self-test mode remains functional after `VREFINT` support is added.

## Acceptance Criteria
- `vdda_mv` is reported periodically and remains numerically stable under steady board power.
- Existing Phase 04 telemetry remains parseable.
- Existing `PA0` frame capture and DSP path remain functional with no new overrun or timeout behavior.
- ADC conversion to volts is implemented through measured `VDDA`, not a hardcoded reference assumption.

## Acceptance Notes
- This phase establishes the measurement foundation only; it does not yet claim calibrated absolute `1 kHz` / `2 kHz` dBm accuracy.
- External analog-front-end gain/loss and source/load impedance calibration remain deferred to the next phase.

## Exit Checklist
- [x] `VREFINT` acquisition validated
- [x] `vdda_mv` telemetry validated
- [x] Absolute voltage scaling path integrated
- [x] Phase 04 demo behavior preserved
