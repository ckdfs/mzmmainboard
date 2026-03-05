# SPEC Phase 04: Integrated Demo and Extension Hooks

## Objective
- Integrate bring-up features into one demo firmware and define stable extension points for future MZM control features.

## Scope
- Concurrent execution: LED/UART + ADC/DSP + DAC output.
- Unified scheduler/state machine.
- Config and telemetry protocol baseline.

## Functional Requirements
- Runtime mode `demo_v1`:
- LED heartbeat active
- UART periodic metrics active
- ADC spectrum processing active
- DAC 1 kHz output active
- Telemetry frame includes:
- uptime, sample rate, fft_len, alpha, p1k_dBm, p2k_dBm, dac_freq, status flags
- Fault handling:
- ADC overrun, DSP timeout, DAC underrun must set status flags and recover when possible.

## Architecture Requirements
- Introduce reserved module boundaries:
- `control/` for future bias control loops
- `calib/` for gain/offset/reference calibration
- `proto/` for host command channel
- Define `app_config_t` versioned schema and default presets.

## Acceptance Criteria
- Demo runs continuously for `>= 30 min` without crash/reset.
- Telemetry remains parseable and periodic.
- Feature toggles can independently enable/disable ADC/DSP/DAC without recompiling core app logic.

## Exit Checklist
- [ ] End-to-end demo validated
- [ ] Error/status flags verified
- [ ] Extension hooks and config schema documented
