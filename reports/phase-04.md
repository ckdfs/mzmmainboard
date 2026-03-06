# Phase 04 Execution Report

## Status
- In Progress

## Current Assessment
- Near Complete
- Remaining blockers before formal acceptance:
- `>= 30 min` continuous runtime validation
- explicit feature-toggle behavior verification on target

## Implemented
- Added `demo_v1` runtime orchestration in `Src/app_demo.c` / `Inc/app_demo.h`.
- Added feature toggles and config schema fields to `app_config_t`.
- Added unified periodic `demo_v1` telemetry while preserving legacy `telemetry_v1`.
- Added status flag plumbing for:
- ADC error / timeout / overrun
- DSP timeout / error
- DAC error / underrun
- Added reserved extension hook directories:
- `control/`
- `calib/`
- `proto/`
- Added extension-hook documentation in `docs/phase-04-extension-hooks.md`.

## Verification Performed
- Firmware builds successfully after Phase 04 integration.
- Flash + verify + reset succeeds on target.
- Board runtime validation under `PA4 -> PA0` loopback shows:
- legacy `telemetry_v1` remains stable and parseable
- compact `demo_v1` frames remain stable and parseable
- `st=0x00` under normal operation after DSP timeout false-positive fix
- `feat=0x07` with heartbeat, ADC/DSP, and DAC all enabled
- `dac=1000`
- `p1` remains dominant and stable under loopback input
- UART line length reduction materially reduced serial monitor line-splitting compared with the earlier `demo_v1` format
- Verified extension-hook boundaries now exist in:
- `control/`
- `calib/`
- `proto/`

## Pending
- Long-duration stability run (`>= 30 min`).
- Verification of feature toggle behavior on target.

## Recommended Close-Out
- Run a `>= 30 min` soak with `demo_v1` telemetry enabled.
- Validate at least one non-default feature-toggle preset on target and record resulting `feat` bitmask.
- If both pass, update Phase 04 status to `Complete` and close the checklist.
