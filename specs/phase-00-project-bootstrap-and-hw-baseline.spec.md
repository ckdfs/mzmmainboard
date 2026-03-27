# SPEC Phase 00: Project Bootstrap and Hardware Baseline

## Objective
- Establish reproducible STM32 project baseline and lock hardware assumptions from netlist.

## Scope
- CubeMX project creation for `STM32F446RET6`.
- External HSE clock configured (`8 MHz`) and system clock plan documented.
- SWD debug path enabled.
- Pin map cross-check against `.tel` netlist.

## Inputs
- `docs/references/netlists/Netlist_Schematic1_2026-03-05.tel`
- Toolchain: `arm-none-eabi-gcc`, `cmake`, `openocd`, `stlink`

## Deliverables
- `.ioc` project file committed.
- Build system files committed (`CMakeLists.txt` or chosen reproducible build setup).
- `docs/architecture/hw-pin-baseline.md` including:
- ADC pin: `PA0`
- DAC pin: `PA4`
- SWD pins: `PA13/PA14`
- LED pin: `PC13`

## Acceptance Criteria
- Project builds in Debug and produces ELF.
- Target can be halted and flashed via SWD.
- Pin mapping table reviewed against netlist without unresolved conflicts.

## Risks and Notes
- `PA13` is mapped to `SWDIO`; reserve `PA13/PA14` for SWD debug only.

## Exit Checklist
- [x] Build success
- [x] Flash success
- [x] SWD attach success
- [x] Hardware mapping note added
