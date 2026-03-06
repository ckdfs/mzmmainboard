# Phase 04 Extension Hooks

## Runtime Baseline
- `app_config_t` now carries:
- schema version
- runtime mode
- feature toggles for heartbeat, ADC/DSP, and DAC
- DSP timeout threshold
- DAC sine defaults

## Reserved Module Boundaries
- `control/`
- future closed-loop bias control logic
- `calib/`
- future calibration constants, procedures, and persistence
- `proto/`
- future host command and telemetry protocol handling

## Demo Telemetry
- Legacy `telemetry_v1` is preserved for compatibility.
- New `demo_v1` frames add:
- runtime mode
- DAC frequency
- feature mask
- status flags
