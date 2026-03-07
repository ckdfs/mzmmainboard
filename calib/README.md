# Calibration Module Notes

## Origin
- The `calib/` directory was created in Phase 04 as a reserved module boundary.
- It became active in Phase 05 when the project added `VREFINT`-based `VDDA` estimation.

## Current Scope
- `calib_vdda.c` / `calib_vdda.h`
- compute `vdda_mv` from STM32F446 factory `VREFINT` calibration data
- convert raw 12-bit ADC codes to volts or millivolts using measured `VDDA`

## Voltage Convention Used By The Firmware
- `adc_mean` / `adc_min` / `adc_max`
- legacy telemetry fields in raw 12-bit ADC code units
- `vdda_mv`
- measured analog supply/reference voltage derived from `VREFINT`
- `adc_mean_mv` / `adc_min_mv` / `adc_max_mv`
- additive telemetry diagnostics in millivolts using measured `VDDA`
- DSP frame input
- instantaneous sample volts derived from ADC code and measured `VDDA`

## Out Of Scope For Now
- analog front-end gain/loss calibration
- absolute `Vrms` / `dBm` tone calibration
- persisted calibration storage
- host-side calibration protocol

## Related Files
- `Src/calib_vdda.c`
- `Inc/calib_vdda.h`
- `specs/phase-05-vdda-calibrated-absolute-voltage-foundation.spec.md`
- `reports/phase-05.md`
