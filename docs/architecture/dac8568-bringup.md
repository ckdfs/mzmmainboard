# DAC8568 Bring-Up Note

## Goal
- Add an external `DAC8568` output path without breaking the existing internal `PA4` DAC demo.

## Netlist-Verified Board Pins
- `PB3` -> `H1.10` (`SPI1_SCK`)
- `PB4` -> `H1.9` (used here as `DAC8568 CLR`, driven high)
- `PB5` -> `H1.8` (`SPI1_MOSI`)
- `PA3` -> `H1.15` (used here as `DAC8568 SYNC/CS`)
- `PA11` -> `H1.11` (used here as `DAC8568 LDAC`)

## Recommended Wiring
- Mainboard `H1.10 / PB3` -> module `SCLK`
- Mainboard `H1.8 / PB5` -> module `DIN`
- Mainboard `H1.15 / PA3` -> module `SYNC` or `CS`
- Mainboard `H1.11 / PA11` -> module `LDAC`
- Mainboard `H1.9 / PB4` -> module `CLR`
- Mainboard `GND` -> module `GND`

## Control Pin Defaults
- `MISO/SDO` is not required.
- `PB4` is driven high so `CLR` stays inactive during normal operation.
- `PA11` is pulsed per write to match the known-good DAC8568 module behavior.
- The current working implementation bit-bangs the write timing on:
- `PB3` for `SCLK`
- `PB5` for `DIN`
- `PA3` for `SYNC`
- This is intentionally more conservative than the STM32 hardware SPI path because it matched the validated module behavior on the bench.

## Power Caution
- The STM32 side is `3.3 V` logic.
- If the DAC8568 module expects `5 V` logic thresholds when powered from `5 V`, verify the module accepts `3.3 V` SPI highs before direct connection.
- Many amplified DAC8568 modules need extra analog supply rails to generate the advertised `-10 V` to `+10 V` output swing. Verify the module power section separately from the SPI header.

## Firmware Assumptions
- `app_config_t.dac_output_mode = APP_DAC_OUTPUT_MODE_EXTERNAL_DAC8568` selects the external DAC path.
- `dac8568_channel_index` selects channel `0..7`.
- `dac8568_output_min_mv` and `dac8568_output_max_mv` define the module's final analog range.
- `dac8568_output_mv` is interpreted in the final module-output domain, not the raw chip `0..5 V` domain.

## Default Mapping Used By Firmware
- `dac8568_output_min_mv = -10000`
- `dac8568_output_max_mv = 10000`
- `dac8568_channel_index = 0` (`DAC8568 A`)
- `dac8568_output_mv = 0`
- `dac8568_test_sweep_enable = true`
- `dac8568_test_sweep_interval_ms = 1000`
- `dac8568_test_sweep_step_mv = 1000`

This means the default bench mode is:
- all eight channels first driven to `0 V`
- channel `A` then swept in `1 V` steps at about `1 s` intervals
- channels `B-H` refreshed back to `0 V` on each sweep step

## Important Board Note
- `PA8` is also connected to on-board `U5` (`LM311`) and is therefore not a clean general-purpose chip-select source for the DAC8568 module.
- Use `PA3` for `SYNC/CS` instead of `PA8`.
