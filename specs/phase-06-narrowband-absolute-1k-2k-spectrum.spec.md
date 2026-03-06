# SPEC Phase 06: Narrowband Absolute 1 kHz / 2 kHz Spectrum Meter

## Objective
- Evolve the current FFT demo into a simplified spectrum meter specialized for `1 kHz` and `2 kHz`, reporting absolute voltage and absolute power in dBm while preserving the DAC `1 kHz` self-test path.

## Scope
- Narrowband magnitude extraction for `1 kHz` and `2 kHz`.
- Window/coherent-gain handling for absolute amplitude estimation.
- Spectral-leakage mitigation for small frequency offsets.
- Absolute `Vrms` and `dBm` reporting referenced to a documented load impedance.

## Functional Requirements
- Measurement targets:
- report absolute `1 kHz` and `2 kHz` voltage values, at minimum `Vrms`.
- report absolute `1 kHz` and `2 kHz` power in `dBm`.
- retain current relative/diagnostic telemetry unless explicitly superseded additively.
- Leakage handling:
- implement a documented method to reduce amplitude error when the input is not perfectly coherent with the FFT frame.
- acceptable approaches include:
- target-bin neighborhood integration
- interpolated-bin estimation
- Goertzel or equivalent fixed-frequency detector
- Window scaling:
- document and apply the amplitude correction required by the selected windowing method.
- absolute results must be based on calibrated volts, not raw FFT-relative units.
- Reference conventions:
- load impedance for dBm conversion must be explicit and configurable or fixed by spec, default `50 ohm`.
- telemetry must identify absolute quantities clearly, for example:
- `V1_rms`
- `V2_rms`
- `P1_dBm_abs`
- `P2_dBm_abs`
- Operating modes:
- support external measurement mode on `PA0` with `PA4 -> PA0` loopback removed.
- preserve DAC `1 kHz` output capability for self-test mode.

## Algorithm/Math Notes
- The implementation must document:
- sample rate and FFT length assumptions
- frequency-to-bin mapping
- leakage mitigation method
- window coherent gain correction
- voltage-to-power conversion formula:
- `P = Vrms^2 / R`
- `dBm = 10 * log10(P / 1 mW)`
- If exact coherent sampling is assumed for a validation case, that assumption must be stated explicitly in the report.

## Interfaces
- additive narrowband result fields in DSP/app interfaces, for example:
- `v_1k_rms`
- `v_2k_rms`
- `p_1k_dbm_abs`
- `p_2k_dbm_abs`
- configuration entries for:
- reference impedance
- leakage handling mode or estimator parameters
- any required amplitude calibration constants

## Test Procedure
1. Inject a calibrated `1 kHz` sine from a signal generator and compare measured `Vrms` and `dBm` against oscilloscope/reference calculations.
2. Inject a calibrated `2 kHz` sine and repeat validation.
3. Inject a combined `1 kHz + 2 kHz` waveform and verify both reported tones remain stable and distinguishable.
4. Repeat with a small intentional frequency offset to confirm leakage handling improves amplitude stability over single-bin naive readout.
5. Confirm DAC self-test mode still operates when selected.

## Acceptance Criteria
- Absolute `1 kHz` and `2 kHz` voltage fields are stable and parseable.
- Absolute `1 kHz` and `2 kHz` dBm fields are stable and parseable.
- Measured amplitude error is within a documented tolerance against external instrumentation.
- Dual-tone input produces valid nonzero measurements for both target tones.
- Leakage mitigation demonstrably reduces error for off-bin input compared with naive single-bin magnitude extraction.

## Acceptance Notes
- This phase is the first phase that claims simplified spectrum-meter behavior in absolute units.
- Any residual error due to analog-front-end uncertainty, source mismatch, or limited ADC ENOB must be recorded in the phase report with measured evidence.

## Exit Checklist
- [ ] Absolute `1 kHz` voltage validated
- [ ] Absolute `2 kHz` voltage validated
- [ ] Absolute `1 kHz` dBm validated
- [ ] Absolute `2 kHz` dBm validated
- [ ] Dual-tone validation completed
- [ ] Leakage-mitigation behavior documented and validated
