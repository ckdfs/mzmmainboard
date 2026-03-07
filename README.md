# MZM Mainboard Firmware

STM32F446RET6 firmware project for phased MZM mainboard bring-up.

## Current State
- Phase 00: complete
- Phase 01: complete
- Phase 02: complete
- Phase 03: complete
- Phase 04: complete
- Phase 05: implemented and bench-validated on loopback; external voltage cross-check still pending
- Phase 06: not started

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
- `reports/`: what was actually built and measured in each phase
- `docs/README.md`: navigation for design and reference notes
- `docs/hw-pin-baseline.md`: hardware pin source-of-truth summary
- `docs/phase-04-extension-hooks.md`: reserved module-boundary rationale
- `calib/README.md`: calibration module purpose and voltage conventions

## Directory Roles
- `Src/`, `Inc/`: firmware sources and headers
- `control/`: reserved for future closed-loop control modules
- `calib/`: calibration-related modules; introduced as a reserved boundary in Phase 04 and first used in Phase 05 for `VREFINT`/`VDDA`
- `proto/`: reserved for future host command / telemetry protocol code
- `docs/references/`: raw reference material such as netlists and calibration notes

## Phase 05 Notes
- `telemetry_v1` now appends `vrefint_raw`, `vdda_mv`, `adc_mean_mv`, `adc_min_mv`, `adc_max_mv`
- `demo_v1` now appends `vdda_mv`
- ADC samples are scaled to volts from measured `VDDA` before DSP processing

## Update Rule
Update this README when phase status, build steps, or top-level directory responsibilities change.
