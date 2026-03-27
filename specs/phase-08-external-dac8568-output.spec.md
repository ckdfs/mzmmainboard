# SPEC Phase 08: External DAC8568 Output Path

## Objective
- Add an external `DAC8568` output path for bench-visible `-10 V` to `+10 V` generation with additive runtime telemetry.

## Scope
- Bring up a write-only `DAC8568` interface using MCU GPIO + `SPI1`.
- Support a configurable external-DAC channel select and a configurable output target expressed in final module-output millivolts.
- Preserve the existing internal `PA4` sine output mode as the default runtime behavior.
- Add additive telemetry so the active DAC output path is visible at runtime.

## Hardware Basis
- Netlist-confirmed breakout signals:
- `PB3` -> `H1.10`, `U1.55` (`SPI1_SCK`)
- `PB4` -> `H1.9`, `U1.56` (`SPI1_MISO`, optional / unused for write-only DAC8568 traffic)
- `PB5` -> `H1.8`, `U1.57` (`SPI1_MOSI`)
- `PA3` -> `H1.15`, `U1.17`
- `PA11` -> `H1.11`, `U1.44`
- Recommended signal use for this phase:
- `PB3` -> `DAC8568 SCLK`
- `PB4` -> `DAC8568 CLR`
- `PB5` -> `DAC8568 DIN`
- `PA3` -> `DAC8568 SYNC/CS`
- `PA11` -> `DAC8568 LDAC`
- `GND` -> module `GND`

## Functional Requirements
- Output behavior:
- when the external path is selected, initialize the DAC8568 and drive a configurable channel to a configurable target output voltage
- interpret the configured output target in the final module-output domain, not the raw `0 V` to `5 V` DAC-core domain
- Compatibility:
- preserve existing ADC/DSP behavior and feature flags
- preserve existing telemetry field ordering; new fields must be appended additively
- Fault handling:
- if external-DAC init or write fails, set the existing DAC status flag path
- do not regress internal-DAC underrun recovery behavior

## Architecture Requirements
- Keep CubeMX-generated peripheral init separate from user DAC logic.
- Introduce a dedicated `bsp_dac8568_*` user-module boundary for:
- SPI frame generation
- GPIO chip-select / LDAC control
- code / millivolt conversion helpers
- Extend `app_config_t` with named config entries for:
- DAC output mode select
- DAC8568 channel index
- DAC8568 target output millivolts
- DAC8568 configured minimum and maximum final output range
- Keep the external high-voltage DAC path isolated from the MCU analog pins and the board-internal `PA4` path.

## Interfaces
- Additive BSP interface examples:
- `bsp_dac8568_init(...)`
- `bsp_dac8568_set_channel_code(...)`
- `bsp_dac8568_set_channel_output_mv(...)`
- `bsp_dac8568_get_status(...)`
- Additive config fields in `app_config_t`:
- `dac_output_mode`
- `dac8568_channel_index`
- `dac8568_output_mv`
- `dac8568_output_min_mv`
- `dac8568_output_max_mv`
- Additive telemetry fields:
- `telemetry_v1`: append `dac_mode`, `dac_ch`, `dac_mv`
- `demo_v1`: append `dac_mode`, `dac_ch`, `dac_mv`

## Bring-Up Assumptions
- The attached DAC8568 module accepts `3.3 V` MCU SPI logic.
- The attached module either:
- includes the required analog rails for `-10 V` to `+10 V` output, or
- is powered/configured so the advertised output range is actually available during validation
- The selected module topology maps raw DAC midscale to approximately `0 V` final output, making:
- `dac8568_output_min_mv = -10000`
- `dac8568_output_max_mv = 10000`
- `dac8568_output_mv = 0`
- a valid first bring-up configuration

## Non-Goals
- Do not add host command parsing in this phase.
- Do not implement waveform generation through the external DAC8568 in this phase.
- Do not route the external `-10 V` to `+10 V` output back into `PA4` or other MCU analog pins.
- Do not claim final output accuracy without bench measurement against external instrumentation.

## Test Procedure
1. Verify `Debug` build passes with the external-DAC user module added.
2. Wire the DAC8568 module per the documented breakout mapping and power the module according to its analog-output requirements.
3. Validate at least one channel can be commanded to `-10 V`, `0 V`, and `+10 V` nominal targets, or to the available subset if the module/output rails are limited.
4. Measure each validation point using a DMM or oscilloscope DC readout and record the observed error.
5. Confirm runtime telemetry reports `dac_mode`, `dac_ch`, and `dac_mv` consistently while the external path is active.
6. Confirm ADC/DSP telemetry remains parseable and `st=0x00` during normal operation.

## Acceptance Criteria
- `Debug` build passes.
- The external `DAC8568` user module initializes and writes a commanded output successfully.
- New DAC telemetry fields are additive and do not break existing parsing expectations.
- Bench validation records at least three explicit DC setpoints and measured outputs for the external path.

## Acceptance Notes
- This phase establishes a controllable external DAC output foundation, not a calibrated precision source.
- If the attached module shows gain, offset, or rail-limit error, the report must record:
- reason
- impact
- mitigation or deferred follow-up

## Exit Checklist
- [x] `bsp_dac8568` module implemented
- [x] DAC mode-selection config added
- [x] Additive DAC telemetry validated
- [x] External DAC channel output validated on hardware
- [x] Bench measurement points recorded
