# Phase 04 Extension Hooks

This note explains the top-level module boundaries introduced in Phase 04.
It is about architecture intent, not current measurement results.

## Why These Boundaries Exist
- Phase 04 unified the demo into one runtime while keeping room for later features.
- The goal was to avoid mixing bring-up logic, calibration logic, and future host/control logic in `app_demo.c`.

## Reserved Top-Level Areas
- `control/`
- future closed-loop MZM bias control logic such as PID or extremum-seeking control
- `calib/`
- calibration and reference-tracking logic
- first activated in Phase 05 for `VREFINT`-based `VDDA` estimation and ADC code-to-voltage conversion
- `proto/`
- future host command, configuration, and telemetry protocol handling

## Runtime Baseline Added In Phase 04
- `app_config_t` carries:
- schema version
- runtime mode
- feature toggles for heartbeat, ADC/DSP, and DAC
- DSP timeout threshold
- DAC sine defaults

## Telemetry Compatibility Rule
- `telemetry_v1` remains the legacy compatibility line.
- `demo_v1` is the compact integrated-demo line.
- New telemetry fields should be additive and should not break existing field ordering guarantees for legacy consumers.

## Related Documents
- `specs/phase-04-demo-integration-and-extension-hooks.spec.md`
- `reports/phase-04.md`
- `calib/README.md`
