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

## Acceptance Notes
- Current implementation preserves legacy `telemetry_v1` and adds compact `demo_v1` frames.
- `demo_v1` currently emits:
- `up_ms`
- `fs`
- `n`
- `a`
- `p1`
- `p2`
- `dac`
- `st`
- `feat`
- `mode`
- Board validation confirms `st=0x00` under normal `PA4 -> PA0` loopback operation and `feat=0x07` with all demo features enabled.
- On-target toggle validation confirms independent feature control without recompiling core app logic:
- `feat=0x03` for heartbeat + ADC/DSP enabled, DAC disabled
- `feat=0x05` for heartbeat + DAC enabled, ADC/DSP disabled
- `feat=0x06` for ADC/DSP + DAC enabled, heartbeat disabled
- Validated toggle presets maintained `st=0x00` during runtime.

## Exit Checklist
- [x] End-to-end demo validated
- [x] Error/status flags verified
- [x] Extension hooks and config schema documented
