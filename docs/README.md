# Docs Index

Use this folder for stable design notes and hardware references, not phase-by-phase execution history.

## What Belongs Here
- hardware summaries that remain useful across phases
- architecture notes and module-boundary explanations
- reference material copied in for implementation support

## Current Documents
- `hw-pin-baseline.md`: netlist-derived pin and clock baseline
- `phase-04-extension-hooks.md`: why `control/`, `calib/`, and `proto/` exist and how they are intended to evolve
- `references/Netlist_Schematic1_2026-03-05.tel`: hardware source-of-truth netlist
- `references/*Vrefint*`: reference note used for `VREFINT` / `VDDA` calibration work

## What Does Not Belong Here
- acceptance criteria: keep those in `specs/`
- measured results and runtime evidence: keep those in `reports/`
- module-local usage notes: keep those next to the module, for example `calib/README.md`
