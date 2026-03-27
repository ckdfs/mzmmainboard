# SPEC Phase 07: PA1 Precision DC Voltage Monitor

## Objective
- Add a precision-oriented DC voltage measurement feature on `PA1` while preserving the existing `PA0` FFT/spectrum path and current runtime telemetry compatibility.

## Scope
- One-shot or low-rate repeated DC acquisition on `PA1` (`ADC1_IN1`).
- Averaging-based noise reduction for improved DC stability.
- Conversion of `PA1` raw ADC code to millivolts using the existing measured `VDDA` foundation from Phase 05.
- Additive telemetry extension for `PA1` DC observability.

## Hardware Basis
- Netlist-confirmed signal:
- `PA1` -> `H1.17`, `U1.15`
- Existing MCU/ADC setup:
- `.ioc` already maps `PA1` to `ADC1_IN1`
- generated GPIO init already configures `PA0` and `PA1` as analog inputs

## Functional Requirements
- Measurement behavior:
- measure `PA1` as a DC/slowly varying analog input independent of the existing `PA0` frame capture path
- do not interleave `PA1` into the FFT sample stream
- support a configurable averaging count for improved stability
- Accuracy/stability strategy:
- use a longer ADC sampling time suitable for DC measurement, especially for moderate/high source impedance
- average multiple `PA1` conversions per report/update cycle
- convert averaged raw code to `mV` using the current `vdda_mv`
- Compatibility:
- preserve existing `PA0`-based FFT capture behavior and existing `VREFINT`/`VDDA` support
- preserve existing `telemetry_v1` and `demo_v1` field ordering; new fields must be appended additively
- preserve DAC self-test behavior and current `demo_v1` orchestration

## Architecture Requirements
- Keep `PA1` DC measurement logically separate from:
- `PA0` DMA + TIM-triggered frame capture
- `VREFINT` one-shot internal reference measurement
- Extend the existing `bsp_adc_*` boundary rather than moving application logic into Cube-generated files
- Introduce named config entries for all new tunables, for example:
- `pa1_average_count`
- `pa1_sample_time`
- `pa1_report_enable`
- Reuse existing calibration helpers from `calib_vdda_*` instead of introducing a parallel voltage-conversion path

## Interfaces
- Additive BSP interface examples:
- `bsp_adc_read_pa1_raw(...)`
- `bsp_adc_read_pa1_average_raw(...)`
- Additive config entries in `app_config_t` for:
- PA1 averaging count
- PA1 sampling-time selection or equivalent named preset
- PA1 telemetry enable/disable
- Additive telemetry fields:
- `telemetry_v1`: append `pa1_raw`, `pa1_mv`
- `demo_v1`: append compact `pa1`

## Precision Plan
- Phase 07 must improve practical DC precision using the following methods:
- `VDDA`-calibrated code-to-mV conversion via existing `VREFINT` path
- multi-sample averaging on `PA1`
- long sampling time for `PA1`
- Stable-input validation against an external DMM
- The following are explicitly deferred unless needed by measured results:
- offset/gain calibration against two external reference voltages
- analog front-end RC filtering or op-amp buffering
- persistent storage of calibration constants

## Non-Goals
- Do not convert the ADC regular conversion path into scan mode for `PA0 + PA1`
- Do not alter FFT sample-rate semantics or existing narrowband math
- Do not claim precision beyond what is validated against external measurement in the report

## Test Procedure
1. Apply a stable DC input to `PA1` within the valid `0 V` to `VDDA` range and confirm telemetry reports `pa1_raw` and `pa1_mv`.
2. Repeat measurement at multiple DC levels, for example near `0.5 V`, `1.0 V`, `2.0 V`, and `3.0 V` if available.
3. Compare reported `pa1_mv` against an external DMM for each validation point.
4. Confirm `PA0` spectrum telemetry remains valid during `PA1` monitoring and that `st=0x00` under normal operation.
5. Confirm DAC self-test and existing `demo_v1` output remain functional after `PA1` support is added.
6. Compare low averaging and high averaging settings to document noise/stability tradeoffs.

## Acceptance Criteria
- `PA1` DC voltage is reported in raw code and in millivolts.
- Reported `pa1_mv` is numerically stable under a steady DC input.
- Existing `PA0` FFT/demo behavior remains functional with no regression in normal runtime operation.
- New telemetry fields are additive and do not break existing parsing expectations.
- Measured DC error against an external DMM is documented with explicit test points and observed deviation.

## Acceptance Notes
- This phase establishes a practical precision DC monitor on `PA1`; it is not yet a full calibration system.
- If measured error suggests source-impedance or front-end limitations, the report must record:
- reason
- impact
- mitigation or deferred follow-up

## Exit Checklist
- [ ] `PA1` one-shot/averaged acquisition implemented
- [ ] `pa1_raw` telemetry validated
- [ ] `pa1_mv` telemetry validated
- [ ] `PA0` FFT path regression check completed
- [ ] External DMM comparison recorded
- [ ] Averaging/stability tradeoff recorded
