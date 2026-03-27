# Docs Index

Use this folder for stable design notes and reference material, not phase-by-phase execution history.

## Layout
- `architecture/`: cross-phase design notes and module-boundary rationale
- `references/netlists/`: hardware source-of-truth files
- `references/instruments/`: bench instrument manuals
- `references/components/`: component datasheets
- `references/notes/`: implementation notes and background reading

## Current Documents
- `architecture/hw-pin-baseline.md`: netlist-derived pin and clock baseline
- `architecture/phase-04-extension-hooks.md`: why `control/`, `calib/`, and `proto/` exist and how they are intended to evolve
- `architecture/dac8568-bringup.md`: external DAC8568 SPI wiring and output-range assumptions
- `references/netlists/Netlist_Schematic1_2026-03-05.tel`: hardware source-of-truth netlist
- `references/components/dac8568.pdf`: DAC8568 datasheet used for SPI frame and reference-mode checks
- `references/notes/STM32-vrefint-calibration-note.pdf`: reference note used for `VREFINT` / `VDDA` calibration work

## Keep Out
- acceptance criteria: keep those in `specs/`
- measured results and runtime evidence: keep those in `reports/`
- transient logs, CSV exports, and scope screenshots: keep them untracked unless a phase report explicitly needs them
- module-local usage notes: keep those next to the module, for example `calib/README.md`
