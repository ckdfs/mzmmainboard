# MZM Mainboard Agent Guide

## Project Goal
- Build an STM32F446RET6 firmware demo for MZM bias-control bring-up, then evolve toward closed-loop control.
- Use staged delivery with strict acceptance criteria and upgrade-safe architecture.

## Source of Truth
- Hardware connectivity: `docs/references/netlists/Netlist_Schematic1_2026-03-05.tel`
- MCU: `STM32F446RET6`, external `8 MHz` crystal.
- Netlist-confirmed key signals:
- `PA0` -> `ADC` input path (`H1.18`, `J1.2`)
- `PA4` -> `DAC` path (`H1.14`, `J2.2`)
- `PA13` -> `SWDIO` (debug pin, not recommended for LED blink use)
- `PC13` -> LED path (`LED3`)

## Required Skill Routing
- Use `stm32-dev` for project generation/build/flash/debug workflows.
- Use `uart-monitor` for capturing/saving serial log output from the target.
- Use `instruments` for controlling DHO924 oscilloscope or DG852 signal generator over LAN.
- Use `tel-netlist-reader` whenever hardware pin/net mapping needs verification.
- If user asks for new Codex capability, use `skill-creator`.

## Project-Local Skills
- This repository stores shared skills under `.agent/skills` for team use after clone.
- Available project-local skills:
- `doc` -> `.agent/skills/doc/SKILL.md`
- `jupyter-notebook` -> `.agent/skills/jupyter-notebook/SKILL.md`
- `pdf` -> `.agent/skills/pdf/SKILL.md`
- `stm32-dev` -> `.agent/skills/stm32-dev/SKILL.md`
- `tel-netlist-reader` -> `.agent/skills/tel-netlist-reader/SKILL.md`
- `uart-monitor` -> `.agent/skills/uart-monitor/SKILL.md`
- `instruments` -> `.agent/skills/instruments/SKILL.md`

## Stage-Based Delivery
- Specs are stored in `specs/` as `phase-XX-*.md`.
- Work strictly in phase order unless user explicitly reprioritizes.
- Each phase must pass all acceptance checks before starting the next phase.

## Implementation Rules
- Keep HAL/CubeMX generated code separate from user app logic.
- Place user modules in `App/` (or `Core/Src/app_*` if project template limits layout).
- Maintain explicit module boundaries:
- `bsp_*`: board-level pin/peripheral wrappers
- `dsp_*`: window, FFT, spectrum, dBm conversion, VBW averaging
- `app_*`: orchestration/state machine/CLI output
- No hardcoded "magic constants" without named config entries.

## Interface Stability Rules
- Define config structs for all tunable parameters:
- sample rate, FFT length, VBW alpha, output report interval, calibration constants
- Add versioned telemetry output format for UART logs.
- New features must be additive: do not break existing CLI/telemetry fields.

## Quality Gates (Per Phase)
- Build passes in `Debug`.
- No new compiler warnings in user code.
- Runtime test evidence captured in `reports/phase-XX.md`.
- Spec checklist updated with pass/fail and measured values.

## File/Folder Convention
- `specs/` phase specs and acceptance criteria.
- `reports/` phase execution notes, measured outputs, and generated artifacts worth keeping.
- `docs/` architecture and reference notes.
- Stable design notes belong in `docs/architecture/`; raw reference files belong in `docs/references/`.
- Only durable generated evidence belongs in `reports/generated/`.
- Transient UART logs, one-off CSV exports, and ad-hoc plots/screenshots should stay untracked unless a phase report explicitly depends on retaining them.

## Decision Log
- Any deviation from spec must be recorded in `reports/phase-XX.md` with:
- reason
- impact
- mitigation

## Next Feature Policy
- Reserve extension points for:
- MZM bias closed-loop controller (`control_*`)
- PID/Extremum-seeking algorithms
- persistent calibration parameters
- host command protocol (setpoint, lock enable, telemetry rate)
