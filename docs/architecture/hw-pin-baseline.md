# HW Pin Baseline (Phase 00)

## Board and MCU
- MCU: `STM32F446RET6` (`U1`, LQFP64)
- Netlist source: `docs/references/netlists/Netlist_Schematic1_2026-03-05.tel`

## Verified Pin Mapping from Netlist
- `PA0` -> net `PA0` -> `H1.18`, `J1.2`, `U1.14` (ADC input path)
- `PA4` -> net `PA4` -> `H1.14`, `J2.2`, `U1.20` (DAC output path)
- `PB3` -> net `PB3` -> `H1.10`, `U1.55` (`SPI1_SCK` breakout)
- `PB4` -> net `PB4` -> `H1.9`, `U1.56` (`SPI1_MISO` breakout)
- `PB5` -> net `PB5` -> `H1.8`, `U1.57` (`SPI1_MOSI` breakout)
- `PA8` -> net `PA8` -> `H1.12`, `U1.41` (available GPIO on breakout)
- `PA11` -> net `PA11` -> `H1.11`, `U1.44` (available GPIO on breakout)
- `PC13` -> net `PC13` -> `R5.1`, `U1.2`; LED path through `LED3` branch on board
- `PA13` -> net `SWDIO` -> `TH1.2`, `U1.46` (debug)
- `PA14` -> net `SWCLK` -> `TH1.3`, `U1.49` (debug)
- `NRST` -> `SW1.1`, `U1.7`
- HSE crystal:
- `PH0-OSC_IN` (`U1.5`) net `$1N1` with `X1.1`
- `PH1-OSC_OUT` (`U1.6`) net `$1N2` with `X1.3`

## Phase 00 Pin Policy
- Reserve `PA13/PA14` for SWD only.
- Use `PC13` for blink/heartbeat indicator.
- Keep `PA0` and `PA4` free for ADC/DAC demo chain.

## Notes
- `PC13` is in VDD domain and may have different drive characteristics than standard GPIOs. Keep LED current conservative and verify active-high/active-low in bring-up.
