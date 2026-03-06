# MZM Mainboard Firmware

STM32F446RET6 firmware project for MZM bias-control board bring-up and phased feature delivery.

## Hardware Baseline
- MCU: `STM32F446RET6`
- External clock: `HSE 8 MHz`
- Key pins:
- `PC13`: status LED
- `PA0`: ADC input path
- `PA4`: DAC output path
- `PA9/PA10`: `USART1` TX/RX
- `PA13/PA14`: SWD debug only

Reference netlist:
- `docs/references/Netlist_Schematic1_2026-03-05.tel`

## Current Progress
- Phase 00: complete
- Project bootstrap, HSE clock, SWD flash/debug, hardware pin baseline
- Phase 01: complete
- `PC13` blink + `USART1` output (`helloworld` once per second)
- Phase 02: complete
- `TIM2_TRGO + ADC1 + DMA2_Stream0` capture, Hann window, radix-2 FFT, VBW smoothing, `telemetry_v1` relative dBm output
- Phase 03: complete
- `PA4` DAC sine path verified with `TIM6_TRGO + DAC1 + DMA1_Stream5`, `128` samples/cycle, measured about `995 Hz`
- Phase 04: complete
- `demo_v1` top-level orchestration, unified telemetry, status flags, and extension-hook boundaries are implemented and verified on target
- Phase 05: planned
- `VREFINT`/`VDDA` calibrated absolute-voltage foundation for ADC measurements
- Phase 06: planned
- narrowband absolute `1 kHz` / `2 kHz` spectrum-meter outputs with leakage mitigation and absolute `Vrms` / `dBm`
- Current state: integrated bring-up demo complete; next work is Phase 05 absolute-voltage foundation followed by Phase 06 narrowband absolute measurement

Specs and reports:
- `specs/phase-00-project-bootstrap-and-hw-baseline.spec.md`
- `specs/phase-01-blinky-uart.spec.md`
- `specs/phase-02-adc-window-vbw-spectrum.spec.md`
- `specs/phase-03-dac-sine-output.spec.md`
- `specs/phase-04-demo-integration-and-extension-hooks.spec.md`
- `specs/phase-05-vdda-calibrated-absolute-voltage-foundation.spec.md`
- `specs/phase-06-narrowband-absolute-1k-2k-spectrum.spec.md`
- `reports/phase-00.md`
- `reports/phase-01.md`
- `reports/phase-02.md`
- `reports/phase-03.md`
- `reports/phase-04.md`

## Build
```powershell
cmake -S . -B build -G Ninja "-DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-arm-none-eabi.cmake" "-DCMAKE_MAKE_PROGRAM=C:/ProgramData/chocolatey/bin/ninja.exe"
cmake --build build -v
```

Build notes:
- Local CMSIS headers are sourced from `third_party/CMSIS`.
- HAL/device/startup sources still come from `STM32CUBE_F4_PATH`.

ELF output:
- `build/mzm_mainboard.elf`

## Flash
```powershell
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program build/mzm_mainboard.elf verify reset exit"
```

## Phase 02 Quick Check
- LED on `PC13` still blinks at ~1 Hz cycle.
- `USART1` at `115200 8N1` still emits `helloworld` once per second.
- `telemetry_v1` emits `adc_status`, `adc_mean/min/max`, and `P_1k/P_2k` instant + VBW values once per report interval.

## Repository Layout
- `Src/`, `Inc/`: generated + user firmware code
- `specs/`: phase specs and acceptance criteria
- `reports/`: per-phase execution records
- `docs/`: hardware baseline and references
- `.agent/skills/`: project-local shared skills

## README Update Rule
Update this file when any of the following changes:
- Phase status changes
- Build/flash command changes
- Pin/clock baseline changes
- Output behavior or verification procedure changes
