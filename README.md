# MZM Mainboard Firmware

STM32F446RET6 firmware project for phased MZM mainboard bring-up.

## Current State
- Phase 00: complete
- Phase 01: complete
- Phase 02: complete
- Phase 03: complete
- Phase 04: complete
- Phase 05: complete
- Phase 06: complete
- Phase 07: complete
- Phase 08: complete

## Build
```powershell
cmake -S . -B build -G Ninja "-DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-arm-none-eabi.cmake" "-DCMAKE_MAKE_PROGRAM=C:/ProgramData/chocolatey/bin/ninja.exe"
cmake --build build -v
```

Build notes:
- `STM32CUBE_F4_PATH` is auto-detected from:
- environment variable `STM32CUBE_F4_PATH`
- `%USERPROFILE%/STM32Cube/Repository/STM32Cube_FW_F4_V1.26.0`
- `%HOME%/STM32Cube/Repository/STM32Cube_FW_F4_V1.26.0`
- If auto-detection fails, pass `-DSTM32CUBE_F4_PATH=<path>`.
- Main ELF output: `build/mzm_mainboard.elf`

## Flash
```powershell
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program build/mzm_mainboard.elf verify reset exit"
```

## Document Map
- `specs/`: phase requirements and acceptance criteria
- `reports/`: phase reports and generated artifacts worth keeping
- `docs/README.md`: navigation for design and reference notes
- `docs/architecture/hw-pin-baseline.md`: hardware pin source-of-truth summary
- `docs/architecture/phase-04-extension-hooks.md`: reserved module-boundary rationale
- `docs/architecture/dac8568-bringup.md`: external SPI DAC8568 wiring and firmware assumptions
- `calib/README.md`: calibration module purpose and voltage conventions

## Directory Roles
- `Src/`, `Inc/`: firmware sources and headers
- `control/`: reserved for future closed-loop control modules
- `calib/`: calibration-related modules; introduced as a reserved boundary in Phase 04 and first used in Phase 05 for `VREFINT`/`VDDA`
- `proto/`: reserved for future host command / telemetry protocol code
- `docs/references/`: raw reference material grouped by netlists, instruments, components, and notes

## Repo Hygiene
- Put stable design notes in `docs/architecture/` and raw reference material in `docs/references/`.
- Put phase requirements in `specs/` and phase outcomes in `reports/phase-XX.md`.
- Keep only durable generated evidence in `reports/generated/`.
- Do not commit transient UART logs, one-off CSV exports, or ad-hoc plot/image outputs unless a phase report depends on them long-term.

## Phase 05 Notes
- `telemetry_v1` now appends `vrefint_raw`, `vdda_mv`, `adc_mean_mv`, `adc_min_mv`, `adc_max_mv`
- `demo_v1` now appends `vdda_mv`
- ADC samples are scaled to volts from measured `VDDA` before DSP processing

## Phase 06 Notes
- `demo_v1` now appends compact absolute narrowband results:
- `v1` / `v2`: `1 kHz` / `2 kHz` `Vrms` in `mVrms`
- `a1` / `a2`: `1 kHz` / `2 kHz` absolute `dBm`
- `nb`: narrowband half-width in bins
- `R`: reference impedance in ohms
- DSP now reports absolute narrowband measurements using the measured `VDDA` voltage scale and a target-bin neighborhood integration method
- Compact power fields now use two decimal places to make VBW and noise-floor jitter easier to observe during bench tuning
- `VBW` is now configured in `Hz` as `vbw_hz`, not as an exposed EMA `alpha`
- VBW smoothing is updated once per FFT frame, while UART telemetry remains rate-limited by `report_interval_ms`
- Current default is `vbw_hz = 2.0`

## DAC8568 Notes
- External `DAC8568` support is available as an additive DAC output mode selected by `app_config_t.dac_output_mode`.
- Current external-DAC assumptions target a common hookup:
- `PB3` -> `SCLK`
- `PB4` -> `CLR`
- `PB5` -> `DIN`
- `PA3` -> `SYNC/CS`
- `PA11` -> `LDAC`
- The current working DAC8568 write path uses GPIO bit-bang timing rather than the STM32 hardware SPI peripheral.
- Current default external-DAC behavior:
- all channels initialize to `0 V`
- channel `A` then sweeps in `1 V` steps at about `1 s` intervals between `-10 V` and `+10 V`
- Telemetry now appends additive fields:
- `dac_mode`
- `dac_ch`
- `dac_mv`

## Update Rule
Update this README when phase status, build steps, or top-level directory responsibilities change.
